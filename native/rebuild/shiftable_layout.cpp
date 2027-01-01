#include "rebuild/shiftable_internal.h"
#include "rebuild/elf_linker.h"
#include "engine/class_data.h"
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QRegularExpression>
#include <algorithm>
#include <utility>

namespace lordly::shift {
namespace {
constexpr quint32 heap = 0x80243db0;
QString overlay(int id) { return QString("ovl_%1").arg(id, 2, 10, QChar('0')); }
bool overlap(ExportRange a, ExportRange b) { return a.begin < b.end && b.begin < a.end; }
QByteArray sha256View(const QByteArray &image, quint32 offset, quint32 size) {
    return QCryptographicHash::hash(QByteArrayView(image).sliced(qsizetype(offset), qsizetype(size)),
                                    QCryptographicHash::Sha256)
        .toHex();
}
}

bool isRodataPartName(const QString &sec) {
    static const QRegularExpression auxRo(QStringLiteral("\\.ro\\d+$"));
    return sec == ".rodata" || sec.endsWith(".rodata") || auxRo.match(sec).hasMatch();
}

Catalog::Catalog() {
    const auto data = QJsonDocument::fromJson(readBuildFile(":/game/accepted/shiftable-scopes.json")).object();
    fingerprint = data["fingerprint"].toString().toLatin1();
    romSha256 = data["romSha256"].toString().toLower().toLatin1();
    if (fingerprint != "C2FCF979927F2754CA78F4912B31BA1580194827E8E18CF65E289E9E434A201D" ||
        data["revision"] != "4a7b150ac4fea2dc79174f8ffa47779d0cdb35b7" ||
        romSha256 != "571e83396bc81e70da4c0a20313d82dbd7dfe685f2c37418c8e27f927e2cc67a")
        throw Error("Unexpected shiftable catalog identity");
    const auto addresses = data["fallbackVram"].toObject();
    for (auto i = addresses.begin(); i != addresses.end(); ++i) fallback.insert(i.key(), number(*i));
    fixed = names(data["fixedCallerRefs"]);
    const auto reverse = data["reverseCallers"].toObject();
    for (auto i = reverse.begin(); i != reverse.end(); ++i) reverseCallers[i.key()] = names(*i);
    for (const auto &v : data["producers"].toArray()) {
        const auto p = v.toObject();
        const auto path = p["source"].toString();
        const auto scope = p["scope"].toString();
        units[path] = p;
        unitScope.insert(path, scope);
        byScope[scope] << path;
        QHash<QPair<QString, QString>, quint32> symSizes;
        for (const auto &sv : p["symbols"].toArray()) {
            const auto so = sv.toObject();
            symSizes.insert({so["name"].toString(), so["section"].toString()}, number(so["size"]));
        }
        unitSymbolRetailSizes.insert(path, std::move(symSizes));
        for (const auto &sym : names(p["definedGlobals"])) symbolOwners.insert(sym, scope);
        for (const auto &sym : p["aliases"].toObject().keys()) symbolOwners.insert(sym, scope);
        for (const auto &sym : p["functionSpans"].toObject().keys()) symbolOwners.insert(sym, scope);
        const auto bss = p["bssContract"].toObject();
        for (const auto &c : bss["commonSymbols"].toArray())
            symbolOwners.insert(c.toObject()["symbol"].toString(), scope);
        for (const auto &c : bss["staticSymbols"].toArray())
            symbolOwners.insert(c.toObject()["symbol"].toString(), scope);
    }
    for (const auto &v : data["scopes"].toArray()) {
        const auto m = v.toObject();
        const auto id = m["id"].toString();
        metadata[id] = m;
        for (const auto &sym : m["boundaries"].toObject().keys()) {
            boundaries.insert(sym);
            symbolOwners.insert(sym, id);
        }
        LinkedScope s{id, "retail", m["overlayId"].toInt(-1), number(m["vramStart"]), number(m["reservationEnd"]),
                      number(m["romStart"]), number(m["romEnd"]), number(m["bssStart"]), number(m["bssEnd"])};
        s.textStart = s.start;
        s.textEnd = s.start;
        if (s.overlayId >= 0) s.textEnd = number(m["descriptor"].toObject()["textEnd"]);
        else for (const auto &unit : byScope.value(id)) {
            const auto slot = units.value(unit)["slots"].toObject()[".text"].toObject();
            s.textEnd = std::max(s.textEnd, aligned(number(slot["vramStart"]) + number(slot["bytes"])));
        }
        s.dataStart = s.textEnd;
        s.dataEnd = s.bssStart;
        retail[id] = s;
    }
    auto pair = [&](const QString &a, const QString &b, auto &pairs) {
        if (!retail.contains(a) || !retail.contains(b)) throw Error("Unknown physical scope");
        if (retail.value(a).bssEnd <= retail.value(b).start && !pairs.contains({a,b})) pairs.append({a,b});
    };
    for (const auto &v : data["overlayGroups"].toArray()) {
        QStringList group;
        for (const auto &m : v.toObject()["memberIds"].toArray()) group << overlay(m.toInt());
        groups.append(group);
        for (const auto &a : group) for (const auto &b : group) pair(a,b,overlayPairs);
    }
    for (const auto &a : metadata.keys()) {
        for (const auto &b : names(metadata.value(a)["coResidentScopes"])) {
            if (retail.value(a).overlayId >= 0 && retail.value(b).overlayId >= 0) continue;
            pair(a,b,slabPairs);
            pair(b,a,slabPairs);
        }
    }
    if (retail.size() != 50 || units.size() != 595 || groups.size() != 11 ||
        overlayPairs.size() != 73 || slabPairs.size() != 140) throw Error("Incomplete physical scope catalog");

    // Precompute O(1) coexist bitset, O(log 50) retailRomSorted, and unclaimedSpans.
    int sIdx = 0;
    QStringList scopeOrder;
    scopeOrder.reserve(retail.size());
    for (auto it = retail.cbegin(); it != retail.cend(); ++it) {
        scopeIndex.insert(it.key(), sIdx++);
        scopeOrder.append(it.key());
        retailRomSorted.append({it->romStart, it.key()});
    }
    std::sort(retailRomSorted.begin(), retailRomSorted.end(),
              [](const auto &a, const auto &b) { return a.first < b.first; });
    for (int ia = 0; ia < scopeOrder.size(); ++ia) {
        const auto &a = scopeOrder.at(ia);
        const auto ra = retail.value(a);
        const auto coRes = names(metadata.value(a)["coResidentScopes"]);
        quint64 mask = 0ULL;
        for (int ib = 0; ib < scopeOrder.size(); ++ib) {
            const auto &b = scopeOrder.at(ib);
            const auto rb = retail.value(b);
            if (ia == ib || coRes.contains(b) || ra.bssEnd <= rb.start || rb.bssEnd <= ra.start)
                mask |= (1ULL << ib);
        }
        coexistMask[size_t(ia)] = mask;
    }
    for (auto it = metadata.cbegin(); it != metadata.cend(); ++it) {
        for (const auto &uv : it.value()["unclaimed"].toArray()) {
            const auto u = uv.toObject();
            const quint32 sz = number(u["bytes"]);
            if (sz)
                unclaimedSpans.append({number(u["romStart"]), number(u["vramStart"]), sz});
        }
    }

    // Precompute verified contiguous in-place slots, including auxiliary .ro* sections
    // whose combined retail span is contiguous and uncontested by any other section or TU.
    struct OwnedSpan {
        QString owner;
        bool isRodata;
        quint32 start, end;
    };
    QVector<OwnedSpan> allSpans;
    for (auto it = units.cbegin(); it != units.cend(); ++it) {
        for (const auto &pv : it.value()["projectedCaller"].toObject()["parts"].toArray()) {
            const auto pt = pv.toObject();
            const auto s = number(pt["start"]), sz = number(pt["size"]);
            if (sz) allSpans.append({it.key(), isRodataPartName(pt["section"].toString()), s, s + sz});
        }
    }
    for (auto it = metadata.cbegin(); it != metadata.cend(); ++it) {
        for (const auto &uv : it.value()["unclaimed"].toArray()) {
            const auto u = uv.toObject();
            const auto s = number(u["romStart"]), sz = number(u["bytes"]);
            if (sz) allSpans.append({"unclaimed:" + it.key(), false, s, s + sz});
        }
    }
    for (auto it = units.cbegin(); it != units.cend(); ++it) {
        const auto &p = it.value();
        QMap<QString, InPlaceSlot> map;
        const auto slotsObj = p["slots"].toObject();
        for (const auto *sec : {".text", ".data"}) {
            const auto sl = slotsObj[sec].toObject();
            if (!sl.isEmpty())
                map.insert(QString::fromLatin1(sec),
                           {number(sl["romStart"]), number(sl["vramStart"]), number(sl["bytes"]), number(sl["align"])});
        }
        if (!p["hasAuxiliaries"].toBool()) {
            const auto sl = slotsObj[".rodata"].toObject();
            if (!sl.isEmpty())
                map.insert(".rodata",
                           {number(sl["romStart"]), number(sl["vramStart"]), number(sl["bytes"]), number(sl["align"])});
        } else {
            quint32 roMin = 0xffffffffU, roMax = 0, vramMin = 0xffffffffU, vramMax = 0;
            for (const auto &pv : p["projectedCaller"].toObject()["parts"].toArray()) {
                const auto pt = pv.toObject();
                if (!isRodataPartName(pt["section"].toString())) continue;
                const auto s = number(pt["start"]), sz = number(pt["size"]), va = number(pt["address"]);
                if (!sz) continue;
                if (s < roMin) { roMin = s; vramMin = va; }
                if (s + sz > roMax) { roMax = s + sz; vramMax = va + sz; }
            }
            if (roMin < roMax && (roMax - roMin) == (vramMax - vramMin)) {
                bool clean = true;
                for (const auto &other : std::as_const(allSpans)) {
                    if (other.owner == it.key() && other.isRodata) continue;
                    if (other.start < roMax && roMin < other.end) {
                        clean = false;
                        break;
                    }
                }
                if (clean) {
                    for (const auto &sv : p["symbols"].toArray()) {
                        const auto sym = sv.toObject();
                        if (sym["section"].toString() == ".rodata" && sym["binding"].toInt() != 0) {
                            const auto exp = fallback.value(sym["name"].toString());
                            if (!exp || vramMin + number(sym["offset"]) != exp) {
                                clean = false;
                                break;
                            }
                        }
                    }
                }
                if (clean) {
                    const auto origRo = slotsObj[".rodata"].toObject();
                    const quint32 naturalAlign = std::min(16U, vramMin & (0U - vramMin));
                    const quint32 align = origRo.isEmpty() ? naturalAlign : std::min(naturalAlign, number(origRo["align"]));
                    map.insert(".rodata", {roMin, vramMin, roMax - roMin, std::max(1U, align)});
                }
            }
        }
        inPlaceSlots.insert(it.key(), std::move(map));
    }
}

const Catalog &catalog() {
    static const Catalog data;
    return data;
}

bool Catalog::coexist(const QString &a, const QString &b) const {
    const auto ia = scopeIndex.constFind(a);
    const auto ib = scopeIndex.constFind(b);
    if (ia != scopeIndex.cend() && ib != scopeIndex.cend())
        return (coexistMask[size_t(ia.value())] & (1ULL << ib.value())) != 0ULL;
    return a == b || metadata.value(a)["coResidentScopes"].toArray().contains(b) ||
           retail.value(a).bssEnd <= retail.value(b).start || retail.value(b).bssEnd <= retail.value(a).start;
}

QString Catalog::scopeForRom(quint32 romOffset) const {
    auto it = std::upper_bound(retailRomSorted.cbegin(), retailRomSorted.cend(), romOffset,
                               [](quint32 off, const QPair<quint32, QString> &e) { return off < e.first; });
    if (it == retailRomSorted.cbegin()) return {};
    --it;
    const auto &s = retail.value(it->second);
    return (romOffset >= s.romStart && romOffset < s.romEnd) ? s.id : QString{};
}

quint32 predecessorEnd(const LinkedScope &candidate, const QString &next) {
    const auto &r = catalog().retail;
    return r.value(candidate.id).reservationEnd <= r.value(next).start ? candidate.reservationEnd : candidate.bssEnd;
}

quint32 tailOffset(quint64 imageSize, quint64 bytes) {
    const auto offset = aligned(std::max<quint64>(imageSize, retailSize));
    if (offset > maxRom || bytes > maxRom - offset) throw Error("Shifted image exceeds 64 MiB");
    return offset;
}

void checkArena(const QVector<LinkedScope> &selection, quint32 base, bool expanded) {
    int count = 1; // resource_arena_init registered the permanent heap.
    auto gap = [&](quint32 start, quint32 end) {
        if (end < start) throw Error("Overlapping arena pools or reservations");
        if (end == start) return;
        if ((start | end) & 15 || end - start < 0x20) throw Error("Arena gap cannot hold a 32-byte header");
        if (++count > (expanded ? 10 : 4)) throw Error("Resource arena directory overflow");
    };
    for (const auto &s : selection) {
        gap(base, s.start);
        if (s.reservationEnd < s.bssEnd || s.reservationEnd < s.start ||
            s.reservationEnd > (s.overlayId == 15 ? 0x801ba710U : heap))
            throw Error("Arena reservation exposes storage or enters active heap");
        base = s.reservationEnd;
    }
    gap(base, heap);
}

void checkLayout(const QMap<QString, LinkedScope> &scopes, bool expanded) {
    const auto &cat = catalog();
    if (scopes.keys() != cat.retail.keys()) throw Error("Missing physical layout");
    QVector<ExportRange> tails;
    for (auto it = scopes.begin(); it != scopes.end(); ++it) {
        const auto &s = it.value();
        const auto r = cat.retail.value(s.id);
        if (r.id.isEmpty() || it.key() != s.id ||
            (s.mode != "retail" && s.mode != "in-place" && s.mode != "full-relink") ||
            (s.mode != "retail" && !cat.metadata.value(s.id)["shiftable"].toBool()) ||
            (s.overlayId >= 0 && (s.textStart == s.textEnd || s.reservationEnd < r.reservationEnd)) ||
            r.overlayId != s.overlayId || s.start < r.start ||
            s.romStart >= s.romEnd || s.romEnd > maxRom || s.start != s.textStart ||
            s.textStart > s.textEnd || s.textEnd != s.dataStart || s.dataStart > s.dataEnd ||
            s.dataEnd != s.bssStart || s.bssStart > s.bssEnd || s.bssEnd > s.reservationEnd ||
            s.dataEnd - s.start != s.romEnd - s.romStart ||
            ((s.start | s.romStart | s.romEnd | s.textEnd | s.bssStart | s.bssEnd | s.reservationEnd) & 15))
            throw Error("Invalid DMA, cache or BSS bounds for " + s.id);
        if (s.reservationEnd > number(cat.metadata.value(s.id)["vramCeiling"]))
            throw Error("Active heap ceiling exceeded by " + s.id);
        if (s.overlayId < 0 && (s.start != r.start || s.romStart != r.romStart ||
                               s.romEnd > r.romEnd || s.bssEnd > r.bssEnd))
            throw Error("Direct DMA slab ceiling exceeded by " + s.id);
        if (s.mode != "full-relink" && s.descriptor() != r.descriptor())
            throw Error("Unexpected in-place descriptor change for " + s.id);
        if (s.romStart == r.romStart) {
            if (s.romEnd > r.romEnd) throw Error("Retail ROM slot overflow");
        } else {
            if (s.romStart < retailSize) throw Error("Invalid relocated overlay ROM range");
            for (const auto &range : std::as_const(tails))
                if (overlap(range, {s.romStart,s.romEnd})) throw Error("Overlapping tail payloads");
            tails.append({s.romStart,s.romEnd});
        }
    }
    for (const auto &[a,b] : cat.overlayPairs)
        if (predecessorEnd(scopes.value(a), b) > scopes.value(b).start)
            throw Error("Overlay reservation overlap between " + a + " and " + b);
    for (const auto &[a,b] : cat.slabPairs) {
        const auto low = scopes.value(a), high = scopes.value(b);
        if (low.bssEnd > high.start)
            throw Error("Co-resident slab overlap between " + a + " (" + hex(low.start) + ".." + hex(low.bssEnd) +
                        ") and " + b + " (" + hex(high.start) + ")");
        if (cat.retail.value(a).reservationEnd >= cat.retail.value(b).bssEnd &&
            low.reservationEnd < high.bssEnd) throw Error("Arena exposes live slab storage in " + b);
    }
    // The loader selects a subset of the first containing group. Union groups
    // include mutually exclusive slots. Replay every mask feasible in retail.
    QSet<int> seen;
    for (const auto &group : cat.groups) {
        for (int bits = 1; bits < (1 << group.size()); ++bits) {
            int mask = 0, count = 1;
            auto cursor = cat.retail.value("ovl_00").start;
            QVector<LinkedScope> selection;
            bool possible = true;
            for (int i = 0; i < group.size(); ++i) {
                if (!(bits & (1 << i))) continue;
                const auto r = cat.retail.value(group[i]);
                mask |= 1 << r.overlayId;
                if (cursor > r.start) possible = false;
                if (cursor < r.start) ++count;
                cursor = r.reservationEnd;
                selection.append(scopes.value(r.id));
            }
            if (cursor < heap) ++count;
            if (!possible || seen.contains(mask) || count > (expanded ? 10 : 4)) continue;
            seen.insert(mask);
            checkArena(selection, scopes.value("ovl_00").start, expanded);
        }
    }
}

void checkFeatures(const ShiftableFeatureConstraints &features, const ShiftableLinkResult &result) {
    const RangeIndex supersedable = RangeIndex::fromRanges(features.supersedableFixedWrites);
    QVector<ExportRange> sortedInvalidated = result.invalidatedRetailSpans;
    std::sort(sortedInvalidated.begin(), sortedInvalidated.end(), [](ExportRange a, ExportRange b) {
        return a.begin == b.begin ? a.end < b.end : a.begin < b.begin;
    });
    QVector<ExportRange> sortedWrites;
    sortedWrites.reserve(result.writes.size());
    for (const auto &w : result.writes) {
        if (!w.bytes.isEmpty())
            sortedWrites.append({qsizetype(w.offset), qsizetype(w.offset) + w.bytes.size()});
    }
    std::sort(sortedWrites.begin(), sortedWrites.end(), [](ExportRange a, ExportRange b) {
        return a.begin == b.begin ? a.end < b.end : a.begin < b.begin;
    });
    auto scanOverlaps = [&](ExportRange range, const QVector<ExportRange> &list, auto &&onOverlap) {
        auto it = std::lower_bound(list.cbegin(), list.cend(), range.begin,
                                   [](ExportRange r, qsizetype b) { return r.end <= b; });
        // Since entries in sortedInvalidated/sortedWrites are disjoint/sorted by begin,
        // upper_bound on begin finds everything starting before range.end; scan backwards only if needed.
        // Safer general bound: binary search by begin for first item with begin >= range.end, and start
        // from first item whose begin >= range.begin (minus any earlier overlapping item).
        (void)it;
        auto firstAfter = std::lower_bound(list.cbegin(), list.cend(), range.end,
                                           [](ExportRange r, qsizetype e) { return r.begin < e; });
        // In our builds, sortedWrites and sortedInvalidated are mutually disjoint sorted intervals,
        // so binary searching by end > range.begin is exact O(log N)!
        auto start = std::upper_bound(list.cbegin(), firstAfter, range.begin,
                                      [](qsizetype b, ExportRange r) { return b < r.end; });
        for (auto cur = start; cur != firstAfter; ++cur) {
            if (overlap(range, *cur))
                onOverlap({std::max(range.begin, cur->begin), std::min(range.end, cur->end)});
        }
    };

    for (const auto &range : features.fixedRomWrites) {
        if (range.begin < 0 || range.end <= range.begin || range.end > maxRom) throw Error("Invalid fixed ROM range");
        scanOverlaps(range, sortedInvalidated, [&](ExportRange inter) {
            if (!supersedable.coversRange(inter))
                throw Error("Fixed write in abandoned retail overlay slot");
        });
        scanOverlaps(range, sortedWrites, [&](ExportRange inter) {
            if (!supersedable.coversRange(inter))
                throw Error("Fixed ROM write conflict at " + hex(quint32(inter.begin)) + ".." + hex(quint32(inter.end)));
        });
    }

    if (features.fixedRamBindings.isEmpty())
        return;

    const auto &cat = catalog();
    QHash<QString, QVector<const LinkedSymbol *>> movedByScope;
    QSet<QString> scopesWithMovedTextOrOverflow;
    for (const auto &sym : result.layout.symbols) {
        if (!sym.retailVram || sym.vram == sym.retailVram)
            continue;
        const QString effScope =
            (sym.scope == QLatin1String("overflow:arena")) ? cat.unitScope.value(sym.producer) : sym.scope;
        if (effScope.isEmpty())
            continue;
        movedByScope[effScope].append(&sym);
        if (sym.section == QLatin1String(".text") || sym.scope == QLatin1String("overflow:arena"))
            scopesWithMovedTextOrOverflow.insert(effScope);
    }

    for (const auto &ref : features.fixedRamBindings) {
        const auto r = cat.retail.value(ref.scope);
        if (r.id.isEmpty() || ref.vram < r.start || !ref.bytes || quint64(ref.vram) + ref.bytes > r.bssEnd)
            throw Error("Invalid external RAM binding");
        const auto &scope = result.layout.scopes.value(ref.scope);
        if (scope.mode == "full-relink")
            throw Error("Stale fixed RAM reference into " + ref.scope + " at " + hex(ref.vram));
        const bool hasMoved =
            result.movedSymbolCounts.value(ref.scope) > 0 || scopesWithMovedTextOrOverflow.contains(ref.scope);
        if (hasMoved) {
            if (!features.allowOverflowArena || scope.mode != "in-place")
                throw Error("Stale fixed RAM reference into " + ref.scope + " at " + hex(ref.vram));
            const auto &movedList = movedByScope.value(ref.scope);
            for (const auto *symPtr : movedList) {
                const auto &sym = *symPtr;
                const quint32 symRetailRom = r.romStart + (sym.retailVram - r.start);
                const quint32 expectedTramp = 0x08000000U | ((sym.vram >> 2) & 0x03FFFFFFU);
                const bool hasTrampoline =
                    (scope.mode == "in-place" && sym.section == ".text" &&
                     result.layout.relocationWords.contains(symRetailRom) &&
                     result.layout.relocationWords.value(symRetailRom) == expectedTramp &&
                     result.layout.relocationWords.contains(symRetailRom + 4U) &&
                     result.layout.relocationWords.value(symRetailRom + 4U) == 0U);
                if (hasTrampoline && ref.vram == sym.retailVram && ref.bytes <= 4) {
                    // Relocated .text functions in in-place scopes with a verified 8-byte entry
                    // trampoline at sym.retailVram keep entry-point callers valid.
                    continue;
                }
                const auto &symMap = cat.unitSymbolRetailSizes.value(sym.producer);
                const quint32 symRetailSize = symMap.value({sym.name, sym.section}, sym.size);
                const quint64 symEnd = quint64(sym.retailVram) + std::max<quint32>(symRetailSize, 1U);
                if (ref.vram < symEnd && quint64(ref.vram) + ref.bytes > sym.retailVram)
                    throw Error("Stale fixed RAM reference into " + ref.scope + " at " + hex(ref.vram));
            }
        }
    }
}
} // namespace lordly::shift

namespace lordly {
using shift::number;

QByteArray LinkedScope::descriptor() const {
    QByteArray bytes(40, 0);
    int pos = 0;
    for (auto word : {start,reservationEnd,romStart,romEnd,bssStart,bssEnd,textStart,textEnd,dataStart,dataEnd}) {
        put32(bytes, pos, word);
        pos += 4;
    }
    return bytes;
}

QJsonObject LinkedLayout::toJson() const {
    QJsonArray rows, exports, words;
    QJsonObject hashes;
    for (const auto &s : scopes)
        rows.append(QJsonArray{s.id, s.mode, s.overlayId, QString::fromLatin1(s.descriptor().toHex())});
    for (auto i = producerSha256.begin(); i != producerSha256.end(); ++i) hashes[i.key()] = QString::fromLatin1(*i);
    for (const auto &s : symbols)
        exports.append(QJsonArray{s.scope,s.producer,s.name,s.binding,s.section,s.permissions,qint64(s.retailVram),
                                  qint64(s.vram),qint64(s.romOffset),qint64(s.size),QString::fromLatin1(s.sha256)});
    for (auto i = relocationWords.begin(); i != relocationWords.end(); ++i)
        words.append(QJsonArray{qint64(i.key()),qint64(i.value())});
    QJsonObject out{{"version",1},{"fingerprint",QString::fromLatin1(fingerprint)},{"candidateSha256",QString::fromLatin1(candidateSha256)},
            {"expandedArenaDirectory",expandedArenaDirectory},{"scopes",rows},{"producers",hashes},{"symbols",exports},
            {"relocations",words}};
    if (overflow.romStart || overflow.bssBytes) {
        QJsonObject ov{
            {"ramBase", qint64(overflow.ramBase)},
            {"romStart", qint64(overflow.romStart)},
            {"romEnd", qint64(overflow.romEnd)},
            {"bssBase", qint64(overflow.bssBase)},
            {"bssBytes", qint64(overflow.bssBytes)},
            {"bootCaveRom", qint64(overflow.bootCaveRom)},
            {"bootHookRom", qint64(overflow.bootHookRom)},
            {"chainedTarget", qint64(overflow.chainedTarget)},
            {"payloadSha256", QString::fromLatin1(overflow.payloadSha256)}};
        if (overflow.arenaInitHookRom)
            ov["arenaInitHookRom"] = qint64(overflow.arenaInitHookRom);
        out["overflow"] = ov;
    }
    return out;
}

LinkedLayout LinkedLayout::fromJson(const QJsonObject &json) {
    LinkedLayout out;
    out.fingerprint = json["fingerprint"].toString().toLatin1();
    out.candidateSha256 = json["candidateSha256"].toString().toLatin1();
    out.expandedArenaDirectory = json["expandedArenaDirectory"].toBool();
    for (const auto &v : json["scopes"].toArray()) {
        const auto row = v.toArray();
        const auto b = QByteArray::fromHex(row.at(3).toString().toLatin1());
        if (b.size() != 40) throw Error("Invalid serialized scope");
        LinkedScope s{row.at(0).toString(),row.at(1).toString(),row.at(2).toInt(),u32(b,0),u32(b,4),u32(b,8),u32(b,12),
                      u32(b,16),u32(b,20),u32(b,24),u32(b,28),u32(b,32),u32(b,36)};
        out.scopes[s.id] = s;
    }
    const auto hashes = json["producers"].toObject();
    for (auto i = hashes.begin(); i != hashes.end(); ++i) out.producerSha256[i.key()] = i->toString().toLatin1();
    for (const auto &v : json["symbols"].toArray()) {
        const auto r = v.toArray();
        out.symbols.append({r.at(0).toString(),r.at(1).toString(),r.at(2).toString(),r.at(3).toString(),r.at(4).toString(),
                            r.at(5).toString(),number(r.at(6)),number(r.at(7)),number(r.at(8)),number(r.at(9)),
                            r.at(10).toString().toLatin1()});
    }
    for (const auto &v : json["relocations"].toArray()) {
        const auto r = v.toArray();
        out.relocationWords.insert(number(r.at(0)),number(r.at(1)));
    }
    if (json.contains("overflow")) {
        const auto ov = json["overflow"].toObject();
        out.overflow = {number(ov["ramBase"]), number(ov["romStart"]), number(ov["romEnd"]),
                        number(ov["bssBase"]), number(ov["bssBytes"]), number(ov["bootCaveRom"]),
                        number(ov["bootHookRom"]), number(ov["chainedTarget"]),
                        ov["payloadSha256"].toString().toLatin1(),
                        ov.contains("arenaInitHookRom") ? number(ov["arenaInitHookRom"]) : 0U};
    }
    if (out.toJson() != json || out.fingerprint != shift::catalog().fingerprint || out.candidateSha256.size() != 64)
        throw Error("Invalid serialized linked layout");
    return out;
}

void validateShiftedRomImage(const QByteArray &image, const LinkedLayout &layout,
                             const QByteArray *precomputedImageSha) {
    if (image.size() < shift::retailSize || image.size() > shift::maxRom ||
        layout.fingerprint != shift::catalog().fingerprint) throw Error("Invalid candidate identity or size");
    shift::checkLayout(layout.scopes, layout.expandedArenaDirectory);
    for (const auto &s : layout.scopes) {
        if (s.romEnd > image.size() || (s.overlayId >= 0 && image.mid(0x387c0 + s.overlayId * 40, 40) != s.descriptor()))
            throw Error("Overlay descriptor readback failed for " + s.id);
    }
    if (layout.overflow.romStart || layout.overflow.bssBytes) {
        const auto &ov = layout.overflow;
        const bool is4mb = (ov.arenaInitHookRom == shift::resourceArenaInitRom);
        if (is4mb) {
            const quint32 codeSize = ov.romEnd - ov.romStart;
            const auto classRange = ClassPlacement::readRamRange(image);
            const quint32 ceiling =
                (classRange && classRange->first > 0x80243DB0U) ? classRange->first : shift::overflow4mbCeiling;
            const quint32 bssStart = ov.bssBytes ? ov.bssBase : ceiling;
            const quint32 minRamBase =
                shift::aligned(quint64(0x80243DB0U) + 0x00150000U, 0x1000U); // Historical 1,344 KiB layouts remain readable.
            const bool legacyOverlap =
                classRange && classRange->first == 0x80243DB0U && classRange->second > ov.ramBase;
            if (ov.ramBase < minRamBase || ov.ramBase >= ceiling || (ov.ramBase & 0xFFFU) != 0 ||
                legacyOverlap ||
                ov.romStart < shift::retailSize || ov.romEnd <= ov.romStart || ov.romEnd > quint32(image.size()) ||
                quint64(ov.ramBase) + codeSize > bssStart ||
                (ov.bssBytes ? (quint64(ov.bssBase) + ov.bssBytes > ceiling)
                             : (quint64(ov.ramBase) + codeSize > ceiling)) ||
                shift::sha256View(image, ov.romStart, codeSize) != ov.payloadSha256 ||
                u32(image, ov.bootHookRom) != (0x0C000000U | ((shift::overflowBootCaveRam >> 2) & 0x03FFFFFFU)) ||
                u32(image, ov.arenaInitHookRom) != (0x08000000U | ((ov.ramBase >> 2) & 0x03FFFFFFU)) ||
                u32(image, ov.arenaInitHookRom + 4) != 0U)
                throw Error("4 MiB overflow arena readback failed");
        } else {
            const bool hasCode = ov.romStart != 0U;
            if (ov.arenaInitHookRom != 0 || ov.ramBase != shift::overflowRamBase ||
                (hasCode && (ov.romStart < shift::retailSize || ov.romEnd <= ov.romStart ||
                             ov.romEnd > quint32(image.size()) ||
                             ov.romEnd - ov.romStart > shift::overflowCodeLimit - shift::overflowRamBase ||
                             shift::sha256View(image, ov.romStart, ov.romEnd - ov.romStart) != ov.payloadSha256)) ||
                (!hasCode && (ov.romEnd != 0U || !ov.payloadSha256.isEmpty())) ||
                ov.bssBytes > shift::overflowBssLimit - shift::overflowBssBase ||
                u32(image, ov.bootHookRom) != (0x0C000000U | ((shift::overflowBootCaveRam >> 2) & 0x03FFFFFFU)))
                throw Error("Overflow arena readback failed");
        }
    }
    const auto &cat = shift::catalog();
    for (const auto &sym : layout.symbols) {
        if (sym.scope == "overflow:arena") {
            const auto &ov = layout.overflow;
            if (sym.section == ".bss") {
                if ((!ov.romStart && !ov.bssBytes) || sym.name.isEmpty() || sym.romOffset != 0 ||
                    sym.vram < ov.bssBase ||
                    quint64(sym.vram) + sym.size > quint64(ov.bssBase) + ov.bssBytes)
                    throw Error("Overflow symbol readback failed for " + sym.name);
                continue;
            }
            if (!ov.romStart || sym.name.isEmpty() || sym.vram < ov.ramBase ||
                quint64(sym.vram) + sym.size > quint64(ov.ramBase) + (ov.romEnd - ov.romStart) ||
                sym.romOffset != ov.romStart + (sym.vram - ov.ramBase) ||
                shift::sha256View(image, sym.romOffset, sym.size) != sym.sha256)
                throw Error("Overflow symbol readback failed for " + sym.name);
            continue;
        }
        const auto sIt = layout.scopes.constFind(sym.scope);
        const bool hasScope = (sIt != layout.scopes.cend());
        const LinkedScope emptyScope;
        const auto &s = hasScope ? sIt.value() : emptyScope;
        const bool bss = sym.section == ".bss";
        const bool text = sym.section == ".text";
        const bool retained = sym.producer == "retained:" + sym.scope;
        QString reason;
        if (!hasScope || s.id.isEmpty() || sym.name.isEmpty()) {
            reason = "missing scope or symbol name";
        } else if (!retained && (cat.unitScope.value(sym.producer) != sym.scope ||
                                 layout.producerSha256.value(sym.producer).size() != 64)) {
            reason = "producer scope or hash mismatch";
        } else if (!bss && !text && sym.section != ".rodata" && sym.section != ".data") {
            reason = "unsupported section " + sym.section;
        } else if (sym.permissions != (text ? "rx" : sym.section == ".rodata" ? "r" : "rw")) {
            reason = "permission mismatch (" + sym.permissions + ")";
        } else if (text && quint64(sym.vram) + sym.size > s.textEnd) {
            reason = "exceeds textEnd";
        } else if (sym.vram < (bss ? s.bssStart
                                   : (text || (s.mode == "in-place" && sym.section == ".rodata")) ? s.start : s.dataStart) ||
                   quint64(sym.vram) + sym.size > (bss ? s.bssEnd : s.dataEnd)) {
            reason = "outside section VRAM bounds";
        } else if (bss) {
            if (sym.romOffset != 0) reason = "non-zero ROM offset for .bss";
        } else if (sym.romOffset != s.romStart + sym.vram - s.start) {
            reason = QString("ROM offset mismatch (got 0x%1, expected 0x%2)")
                         .arg(sym.romOffset, 0, 16)
                         .arg(s.romStart + sym.vram - s.start, 0, 16);
        } else {
            const auto actualSha = shift::sha256View(image, sym.romOffset, sym.size);
            if (actualSha != sym.sha256) {
                reason = QString("digest mismatch (expected=%1 actual=%2)")
                             .arg(QString::fromLatin1(sym.sha256.left(12)),
                                  QString::fromLatin1(actualSha.left(12)));
            }
        }
        if (!reason.isEmpty()) {
            throw Error(QString("Symbol readback failed for %1 (scope=%2, mode=%3, section=%4, rom=0x%5, size=%6, reason=%7)")
                            .arg(sym.name, sym.scope, s.mode, sym.section)
                            .arg(sym.romOffset, 0, 16)
                            .arg(sym.size)
                            .arg(reason));
        }
    }
    QVector<const LinkedScope *> activeScopesByRom;
    activeScopesByRom.reserve(layout.scopes.size());
    for (auto it = layout.scopes.cbegin(); it != layout.scopes.cend(); ++it) {
        if (it->mode != QLatin1String("retail"))
            activeScopesByRom.append(&it.value());
    }
    std::sort(activeScopesByRom.begin(), activeScopesByRom.end(),
              [](const LinkedScope *a, const LinkedScope *b) { return a->romStart < b->romStart; });
    for (auto i = layout.relocationWords.cbegin(); i != layout.relocationWords.cend(); ++i) {
        const quint32 romAt = i.key();
        auto it = std::upper_bound(activeScopesByRom.cbegin(), activeScopesByRom.cend(), romAt,
                                   [](quint32 off, const LinkedScope *s) { return off < s->romStart; });
        const LinkedScope *owner = nullptr;
        if (it != activeScopesByRom.cbegin()) {
            const LinkedScope *cand = *std::prev(it);
            if (cand->romStart <= romAt && quint64(romAt) + 4 <= cand->romEnd)
                owner = cand;
        }
        if (!owner || romAt % 4 || u32(image, romAt) != i.value())
            throw Error(QString("Relocation readback failed at 0x%1 (expected 0x%2, actual 0x%3, owner=%4)")
                            .arg(romAt, 0, 16)
                            .arg(i.value(), 8, 16, QChar('0'))
                            .arg(romAt + 4 <= quint64(image.size()) ? u32(image, romAt) : 0U, 8, 16, QChar('0'))
                            .arg(owner ? owner->id : QString("none")));
    }
    const QByteArray actualImageSha = precomputedImageSha ? *precomputedImageSha : sha256(image);
    if (actualImageSha != layout.candidateSha256) throw Error("Candidate ROM SHA-256 readback failed");
}
} // namespace lordly
