#include "app/agent_common.h"
#include "app/agent_routine_internal.h"
#include "app/agent_targets.h"
#include "engine/class_data.h"
#include "engine/user_extension.h"
#include "rebuild/shiftable_internal.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <algorithm>
#include <limits>

namespace lordly::agent_routine {
constexpr quint32 memorySize = 8 * 1024 * 1024;

QString hex(quint32 n) { return QString("0x%1").arg(n, 8, 16, QChar('0')); }
QJsonArray array(const QJsonObject &o, const QString &key, bool required) {
    if (!o.contains(key) && !required)
        return {};
    if (!o.value(key).isArray())
        throw Error(key + " must be an array");
    return o.value(key).toArray();
}
QJsonObject object(const QJsonValue &v, const QString &label) {
    if (!v.isObject())
        throw Error(label + " must be an object");
    return v.toObject();
}
quint32 physical(quint32 address, quint32 size) {
    const auto p = address & 0x1fffffff;
    if (!((address < memorySize) || (address >= 0x80000000 && address < 0x80800000) ||
          (address >= 0xa0000000 && address < 0xa0800000)) ||
        p < 0x400 || !size || quint64(p) + size > memorySize)
        throw Error("Fixture range is outside supported RDRAM: " + hex(address));
    return p;
}

bool overlaps(const Region &a, const Region &b) {
    const auto p = a.address & 0x1fffffff, q = b.address & 0x1fffffff;
    return quint64(p) < quint64(q) + b.size && quint64(q) < quint64(p) + a.size;
}
void append(QVector<Region> &regions, Region r) {
    physical(r.address, r.size);
    for (const auto &other : regions)
        if (overlaps(r, other))
            throw Error("Overlapping fixture regions at " + hex(r.address) + " and " +
                        hex(other.address));
    regions.push_back(std::move(r));
}
void overlayMemoryRegion(QVector<Region> &regions, Region mem) {
    physical(mem.address, mem.size);
    const quint32 mP = mem.address & 0x1fffffff, mEnd = mP + mem.size;
    QVector<Region> updated;
    updated.reserve(regions.size() + 2);
    for (const auto &other : regions) {
        if (!overlaps(mem, other)) {
            updated.push_back(other);
            continue;
        }
        // Reject overlaps against other explicit memory/stack regions,
        // but split read-only ROM placements so explicit memory overrides take precedence.
        if (!other.zeroFill && (other.directBytes || other.writable || other.stack))
            throw Error("Overlapping fixture regions at " + hex(mem.address) + " and " +
                        hex(other.address));
        const quint32 eP = other.address & 0x1fffffff, eEnd = eP + other.size;
        if (eP < mP) {
            Region left = other;
            left.size = mP - eP;
            left.bytes = other.bytes.left(left.size);
            updated.push_back(std::move(left));
        }
        if (eEnd > mEnd) {
            const quint32 delta = mEnd - eP;
            Region right = other;
            right.address = other.address + delta;
            right.offset = other.offset + delta;
            right.size = eEnd - mEnd;
            right.bytes = other.bytes.mid(delta, right.size);
            updated.push_back(std::move(right));
        }
    }
    updated.push_back(std::move(mem));
    regions = std::move(updated);
}
void coalesceReadOnlyRomRegion(QVector<Region> &regions, Region r) {
    physical(r.address, r.size);
    QVector<Region> pending{r};
    for (auto &existing : regions) {
        if (existing.writable || existing.directBytes)
            continue;
        QVector<Region> nextPending;
        for (const auto &seg : pending) {
            if (!overlaps(seg, existing)) {
                nextPending.push_back(seg);
                continue;
            }
            const quint32 sP = seg.address & 0x1fffffff, sEnd = sP + seg.size;
            const quint32 eP = existing.address & 0x1fffffff, eEnd = eP + existing.size;
            if (seg.executable && !existing.executable && sP >= eP && sEnd <= eEnd)
                existing.executable = true;
            if (sP < eP) {
                const quint32 leftLen = eP - sP;
                Region left = seg;
                left.size = leftLen;
                nextPending.push_back(left);
            }
            if (sEnd > eEnd) {
                const quint32 delta = eEnd - sP;
                Region right = seg;
                right.address = seg.address + delta;
                right.offset = seg.offset + delta;
                right.size = sEnd - eEnd;
                nextPending.push_back(right);
            }
        }
        pending = std::move(nextPending);
    }
    for (const auto &seg : pending)
        if (seg.size > 0)
            append(regions, seg);
}

QByteArray bytes(const QJsonObject &o) {
    if (o.contains("hex")) {
        if (!o.value("hex").isString() || o.contains("size"))
            throw Error("Memory requires either hex bytes or an explicit zero-filled size");
        const auto s = o.value("hex").toString().toLatin1();
        if (s.isEmpty() || s.size() % 2 || s.size() > 2 * 1024 * 1024)
            throw Error("Memory hex must contain 1..1048576 complete bytes without separators");
        for (const char c : s)
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
                throw Error("Memory hex contains a non-hexadecimal character");
        return QByteArray::fromHex(s);
    }
    const auto size = agentUInt32(o.value("size"), "memory.size");
    if (!size || size > 1024 * 1024)
        throw Error("Explicit zero-filled memory size must be 1..1048576");
    return QByteArray(size, 0);
}

namespace {
QJsonObject loadJsonCatalog(const QString &library, const QString &relPath, const QString &label) {
    QFile f(QDir(library).filePath(relPath));
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Cannot read bundled " + label + ": " + f.fileName());
    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        throw Error("Invalid bundled " + label);
    return doc.object();
}

QVector<Region> resolveNamedMapping(const QString &symName, const QString &library, bool entry) {
    const auto ownersDoc =
        loadJsonCatalog(library, "game/accepted/rom-owners.json", "accepted ROM owner catalog");
    QJsonObject found;
    QString target;
    for (const auto &v : agent_targets::sources(ownersDoc)) {
        const auto s = v.toObject();
        const auto match = agent_targets::resolve(s, symName);
        if (match.isEmpty() && s["name"].toString().compare(symName, Qt::CaseInsensitive))
            continue;
        if (!found.isEmpty())
            throw Error("Owner lookup is ambiguous: " + symName);
        found = s;
        target = match;
    }
    if (!found.isEmpty()) {
        const auto ranges = found["targetRanges"].toObject()[target].toArray();
        if (entry && ranges.isEmpty() && found["targets"].toArray().size() != 1)
            throw Error("Entry requires an exact target range: " + symName);
        QVector<Region> rawParts;
        auto append = [&](const QJsonObject &part, bool executable) {
            Region r;
            r.address = agentUInt32(part.value("address"), "owner.address");
            r.offset = agentUInt32(part.value("start"), "owner.start");
            r.size = agentUInt32(part.value("size"), "owner.size");
            r.executable = executable;
            rawParts.push_back(r);
        };
        for (const auto &v : ranges)
            append(v.toObject(), true);
        for (const auto &v : found["parts"].toArray()) {
            const auto part = v.toObject();
            const bool code = part["code"].toInt() != 0;
            if (!ranges.isEmpty() &&
                (code || (part.contains("symbol") && part["symbol"] != target)))
                continue;
            append(part, code);
        }
        // Coalesce contiguous code parts and keep executable code first for entry.first().address.
        QVector<Region> codeRegions, dataRegions;
        for (const auto &p : rawParts) {
            auto &bucket = p.executable ? codeRegions : dataRegions;
            if (!bucket.isEmpty() && bucket.last().address + bucket.last().size == p.address &&
                bucket.last().offset + bucket.last().size == p.offset) {
                bucket.last().size += p.size;
            } else {
                bucket.push_back(p);
            }
        }
        if (entry && codeRegions.size() != 1)
            throw Error("Entry owner has disjoint code ranges; specify explicit entry mapping");
        QVector<Region> out = codeRegions;
        out += dataRegions;
        return out;
    }

    // Fallback: check US Rev 0 rom-index.json regions (unmatched ASM functions & data symbols).
    if (QFile::exists(QDir(library).filePath("game/accepted/rom-index.json"))) {
        const auto indexDoc = loadJsonCatalog(library, "game/accepted/rom-index.json", "ROM index");
        QJsonObject matchedReg;
        for (const auto &rv : indexDoc.value("regions").toArray()) {
            const auto r = rv.toObject();
            if (r.value("name").toString().compare(symName, Qt::CaseInsensitive) == 0 ||
                r.value("assembly").toString().compare(symName, Qt::CaseInsensitive) == 0) {
                if (!matchedReg.isEmpty())
                    throw Error("Symbol lookup is ambiguous in rom-index.json: " + symName);
                matchedReg = r;
            }
        }
        if (!matchedReg.isEmpty()) {
            const quint32 rOff = agentUInt32(matchedReg.value("offset"), "region.offset");
            const quint32 rSize = agentUInt32(matchedReg.value("size"), "region.size");
            const bool isCode = matchedReg.value("kind").toString() == "code" &&
                                matchedReg.value("processor").toString().isEmpty();
            QVector<quint32> candAddrs;
            for (const auto &pv : indexDoc.value("placements").toArray()) {
                const auto p = pv.toObject();
                const quint32 pStart = agentUInt32(p.value("start"), "placement.start");
                const quint32 pEnd = agentUInt32(p.value("end"), "placement.end");
                const quint32 pAddr = agentUInt32(p.value("address"), "placement.address");
                if (rOff >= pStart && quint64(rOff) + rSize <= pEnd)
                    candAddrs.push_back(pAddr + (rOff - pStart));
            }
            if (candAddrs.size() == 1) {
                Region reg;
                reg.address = candAddrs.first();
                reg.offset = rOff;
                reg.size = rSize;
                reg.executable = entry || isCode;
                return {reg};
            }
            if (candAddrs.size() > 1)
                throw Error(
                    "Symbol " + symName +
                    " has multiple overlay placements; specify explicit offset/address/size");
        }
    }

    throw Error("Unknown accepted owner or indexed symbol: " + symName);
}
} // namespace

QVector<Region> mapping(const QJsonObject &o, const QString &library, bool entry) {
    if (o.contains("owner") || o.contains("symbol")) {
        const QString name =
            o.contains("owner") ? o.value("owner").toString() : o.value("symbol").toString();
        return resolveNamedMapping(name, library, entry);
    }
    Region r;
    r.address = agentUInt32(o.value("address"), "mapping.address");
    r.offset = agentUInt32(o.value("offset"), "mapping.offset (normalized z64 ROM)");
    r.size = agentUInt32(o.value("size"), "mapping.size");
    r.executable = entry || o.value("executable").toBool(false);
    if (!r.size || r.size > 4 * 1024 * 1024)
        throw Error("ROM mapping size must be 1..4194304");
    if (r.executable && ((r.address | r.offset | r.size) & 3))
        throw Error("Executable mappings must be word aligned");
    return {r};
}

void requireOwnerLayout(const QJsonObject &mappingObj, const Rom &rom, const QString &image) {
    if (!mappingObj.contains("owner") && !mappingObj.contains("symbol"))
        return;
    try {
        rom.requireSupported();
        if (rom.revision() != 0)
            throw Error("Bundled owner mappings describe US revision 0 only");
    } catch (const Error &e) {
        throw Error(QString("Implicit owner mapping is unavailable for the %1 ROM: %2. "
                            "Use verified explicit offset/address/size mappings for other layouts.")
                        .arg(image, QString::fromUtf8(e.what())));
    }
}

void mountPlacementForRom(const QString &placementName, const QString &library, const Rom &rom,
                          const QString &imageLabel, QVector<Region> &targetRegions) {
    if (placementName.compare("expansionPak", Qt::CaseInsensitive) == 0) {
        if (const auto ext = UserExtensionPlacement::read(rom)) {
            Region codeReg;
            codeReg.address = ext->ramAddress;
            codeReg.size = ext->loadBytes;
            codeReg.executable = true;
            codeReg.writable = true; // Expansion Pak .data globals inside payload may be mutated!
            codeReg.directBytes = true;
            codeReg.bytes = ext->payload;
            append(targetRegions, std::move(codeReg));
            if (ext->bssBytes > 0) {
                Region bssReg;
                bssReg.address = ext->ramAddress + ext->loadBytes;
                bssReg.size = ext->bssBytes;
                bssReg.writable = true;
                bssReg.directBytes = true;
                bssReg.bytes = QByteArray(qsizetype(ext->bssBytes), 0);
                append(targetRegions, std::move(bssReg));
            }
        }
        return;
    }
    if (placementName.compare("classRuntime", Qt::CaseInsensitive) == 0) {
        if (const auto cls = ClassPlacement::read(rom)) {
            const quint32 dataLen = cls->layout.end - cls->layout.indexBase;
            Region dataReg;
            dataReg.address = cls->layout.indexBase;
            dataReg.offset = cls->dataRomOffset;
            dataReg.size = dataLen;
            dataReg.executable = true;
            coalesceReadOnlyRomRegion(targetRegions, dataReg);
        }
        return;
    }
    try {
        rom.requireSupported();
        if (rom.revision() != 0)
            throw Error("Bundled placements describe US revision 0 only");
    } catch (const Error &e) {
        throw Error(QString("Named placement \"%1\" is unavailable for the %2 ROM: %3")
                        .arg(placementName, imageLabel, QString::fromUtf8(e.what())));
    }
    const auto indexDoc = loadJsonCatalog(library, "game/accepted/rom-index.json", "ROM index");
    for (const auto &pv : indexDoc.value("placements").toArray()) {
        const auto p = pv.toObject();
        if (p.value("name").toString().compare(placementName, Qt::CaseInsensitive) != 0)
            continue;
        const quint32 start = agentUInt32(p.value("start"), "placement.start");
        const quint32 end = agentUInt32(p.value("end"), "placement.end");
        const quint32 addr = agentUInt32(p.value("address"), "placement.address");
        if (end <= start)
            throw Error("Invalid placement bounds for " + placementName);
        Region r;
        r.address = addr;
        r.offset = start;
        r.size = end - start;
        r.executable = true;
        coalesceReadOnlyRomRegion(targetRegions, r);
        return;
    }
    throw Error("Unknown ROM placement: " + placementName);
}

namespace {
QString scopeFor(const LinkedLayout &layout, const Region &region) {
    for (const auto &r : shift::catalog().retail) {
        if (region.offset >= r.romStart && region.offset < r.romEnd &&
            region.address == r.start + region.offset - r.romStart && layout.scopes.value(r.id).mode != "retail")
            return r.id;
    }
    return {};
}

quint32 retailSize(const LinkedSymbol &symbol) {
    const auto p = shift::catalog().units.value(symbol.producer);
    for (const auto &v : p["symbols"].toArray()) {
        const auto row = v.toObject();
        if (row["name"] == symbol.name && row["section"] == symbol.section)
            return shift::number(row["size"]);
    }
    return symbol.size;
}
} // namespace

quint32 ImageMappings::address(quint32 retail, const QString &scope) const {
    if (!retail || !candidate || !layout) return retail;
    const LinkedSymbol *best = nullptr;
    int rank = 0;
    bool ambiguous = false;
    for (const auto &symbol : layout->symbols) {
        if ((!scope.isEmpty() && symbol.scope != scope) || !symbol.retailVram ||
            symbol.retailVram > retail) continue;
        const auto delta = retail - symbol.retailVram;
        if (delta && (delta >= symbol.size || delta >= retailSize(symbol))) continue;
        const int priority = (mounted.contains(symbol.scope) ? 4 : 0) + (!delta ? 2 : 1);
        if (priority > rank) {
            best = &symbol;
            ambiguous = false;
            rank = priority;
        } else if (priority == rank && symbol.vram + delta != best->vram + retail - best->retailVram) {
            ambiguous = true;
        }
    }
    if (ambiguous) throw Error("Ambiguous candidate fixture address " + hex(retail));
    if (best) return best->vram + (retail - best->retailVram);
    for (const auto &id : mounted) {
        if (!scope.isEmpty() && id != scope) continue;
        const auto r = shift::catalog().retail.value(id), linked = layout->scopes.value(id);
        if (linked.mode != "full-relink" || retail < r.start || retail >= r.bssEnd) continue;
        if (retail == r.start) return linked.start;
        if (retail == r.bssStart) return linked.bssStart;
        if (retail == r.dataStart) return linked.dataStart;
        throw Error("No linked symbol for candidate address " + hex(retail) + " in " + id);
    }
    return retail;
}

void ImageMappings::mount(const QString &id) {
    if (mounted.contains(id)) return;
    const auto s = candidate ? layout->scopes.value(id) : shift::catalog().retail.value(id);
    if (s.textEnd > s.start)
        append(regions, {s.start, s.textEnd - s.start, s.romStart, false, true});
    if (s.dataEnd > s.dataStart)
        append(regions, {s.dataStart, s.dataEnd - s.dataStart, s.romStart + (s.dataStart - s.start)});
    if (s.bssEnd > s.bssStart) {
        Region bss{s.bssStart, s.bssEnd - s.bssStart};
        bss.directBytes = bss.writable = bss.zeroFill = true;
        bss.bytes = QByteArray(bss.size, 0);
        append(regions, std::move(bss));
    }
    mounted.insert(id);
}

quint32 ImageMappings::add(const QJsonObject &o, const QString &library, bool entry) {
    const auto name = o.contains("owner") ? o["owner"].toString() : o["symbol"].toString();
    if (layout && !name.isEmpty() && (candidate || !entry)) {
        const LinkedSymbol *match = nullptr;
        for (const auto &symbol : layout->symbols) {
            if (symbol.name.compare(name, Qt::CaseInsensitive)) continue;
            if (match) throw Error("Ambiguous linked symbol " + name);
            match = &symbol;
        }
        if (match && (candidate || match->retailVram)) {
            if (entry && match->permissions != "rx") throw Error("Non-executable entry " + name);
            mount(match->scope);
            const auto pc = candidate ? match->vram : match->retailVram;
            if (entry && (pc % 4 || !match->size)) throw Error("Invalid linked entry " + name);
            return pc;
        }
    }
    const auto parts = mapping(o, library, entry);
    quint32 pc = 0;
    for (const auto &r : parts) {
        const auto id = layout ? scopeFor(*layout, r) : QString{};
        if (!id.isEmpty()) {
            mount(id);
            if (!entry || !r.executable) continue;
            if (candidate && !name.isEmpty()) {
                // An edited unit can remove an unreferenced function. Never enter its old slot.
                for (const auto &unit : shift::catalog().byScope.value(id)) {
                    if (!layout->producerSha256.contains(unit)) continue;
                    const auto producer = shift::catalog().units.value(unit);
                    const auto slot = producer["slots"].toObject()[".text"].toObject();
                    const auto start = slot["romStart"].toInteger();
                    if (r.offset >= start && r.offset < start + slot["bytes"].toInteger() &&
                        layout->producerSha256.value(unit) != producer["sourceSha256"].toString().toLower().toLatin1())
                        throw Error("Missing linked entry for " + name);
                }
            }
            const auto s = candidate ? layout->scopes.value(id) : shift::catalog().retail.value(id);
            pc = address(r.address, id);
            if (pc < s.textStart || pc >= s.textEnd)
                throw Error("Entry is outside executable scope " + id);
        } else {
            if (entry) append(regions, r);
            else coalesceReadOnlyRomRegion(regions, r);
            if (!pc) pc = r.address;
        }
    }
    if (entry && !pc) throw Error("Missing executable entry");
    return pc;
}

void ImageMappings::place(const QString &name, const QString &library, const Rom &rom) {
    if (layout) {
        for (const auto &s : layout->scopes) {
            const auto placement = s.overlayId < 0 ? s.id.sliced(5) : QString("descriptor %1").arg(s.overlayId);
            if (s.mode != "retail" && (!name.compare(placement, Qt::CaseInsensitive) || name == s.id)) {
                mount(s.id);
                return;
            }
        }
    }
    mountPlacementForRom(name, library, rom, candidate ? "candidate" : "original", regions);
}
} // namespace lordly::agent_routine
