#include "app/agent_xrefs.h"
#include "app/agent_common.h"
#include "app/agent_disassembly.h"
#include "app/agent_knowledge.h"
#include "app/agent_targets.h"
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMutex>
#include <QMutexLocker>
#include <algorithm>

namespace lordly {
namespace {

QString hex32(qint64 value) {
    return QString("0x%1").arg(quint32(value), 8, 16, QChar('0'));
}

QString hexOffset(qint64 value) {
    return QString("0x%1").arg(value, 8, 16, QChar('0'));
}

void collectAliases(const QJsonValue &value, const QString &path, const QString &pointer,
                    QVector<IndexedAlias> &result) {
    if (value.isArray()) {
        const auto arr = value.toArray();
        for (int i = 0; i < arr.size(); ++i)
            collectAliases(arr[i], path, pointer + '/' + QString::number(i), result);
        return;
    }
    if (!value.isObject())
        return;
    const auto obj = value.toObject();
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        auto escaped = it.key();
        escaped.replace('~', "~0").replace('/', "~1");
        const auto at = pointer + '/' + escaped;
        if ((it.key() == "symbols" || it.key() == "bindings") && it.value().isObject()) {
            const auto bindings = it.value().toObject();
            for (auto b = bindings.begin(); b != bindings.end(); ++b) {
                const auto addr = agentBindingAddress(b.value());
                if (!addr)
                    continue;
                auto key = b.key();
                key.replace('~', "~0").replace('/', "~1");
                result.append(IndexedAlias{b.key(), path, at + '/' + key, *addr});
            }
        }
        collectAliases(it.value(), path, at, result);
    }
}

bool isRdramAddress(quint32 addr) {
    return (addr >= 0x80000000u && addr < 0x80800000u) ||
           (addr >= 0xa0000000u && addr < 0xa0800000u);
}

quint32 normalizeKseg0(quint32 addr) {
    return (addr >= 0xa0000000u && addr < 0xa0800000u) ? (addr - 0x20000000u) : addr;
}

} // namespace

std::shared_ptr<const AgentSymbolIndex> AgentSymbolIndex::load(const QDir &root) {
    const QString canonicalRoot = root.canonicalPath();
    if (canonicalRoot.isEmpty())
        throw Error("Missing package root directory: " + root.path());

    static QMutex cacheMutex;
    static QHash<QString, std::shared_ptr<const AgentSymbolIndex>> cache;
    {
        QMutexLocker lock(&cacheMutex);
        if (cache.contains(canonicalRoot))
            return cache.value(canonicalRoot);
    }

    auto idx = std::make_shared<AgentSymbolIndex>();
    idx->ownersDoc_ = agent_knowledge::json(root, "game/accepted/rom-owners.json");
    idx->indexDoc_ = agent_knowledge::json(root, "game/accepted/rom-index.json");
    QJsonArray imports;
    if (QFileInfo::exists(root.filePath("game/accepted/library-imports.json")))
        imports = agent_knowledge::json(root, "game/accepted/library-imports.json")["imports"].toArray();
    idx->owners_ = agent_targets::sources(idx->ownersDoc_, imports);
    if (idx->owners_.isEmpty() || !idx->indexDoc_["regions"].isArray())
        throw Error("Invalid packaged ROM ownership or index metadata");

    for (const auto &v : idx->indexDoc_["placements"].toArray()) {
        const auto p = v.toObject();
        const qint64 start = p["start"].toInteger();
        const qint64 end = p["end"].toInteger();
        const quint32 ram = quint32(p["address"].toInteger());
        PlacementSpan span{p["name"].toString(), start, end, ram,
                           quint32(ram + quint32(end - start))};
        idx->placementByName_.insert(span.name, idx->placements_.size());
        idx->placements_.append(span);
    }

    // Index all physical ROM regions first so C targets can cross-check interior splits.
    const auto rawRegions = idx->indexDoc_["regions"].toArray();
    idx->regions_.reserve(rawRegions.size());
    for (int i = 0; i < rawRegions.size(); ++i) {
        const auto r = rawRegions[i].toObject();
        IndexedRegion reg;
        reg.name = r["name"].toString();
        reg.kind = r["kind"].toString();
        reg.processor = r["processor"].toString();
        reg.assembly = r["assembly"].toString();
        reg.romOffset = r["offset"].toInteger();
        reg.size = r["size"].toInteger();
        reg.ambiguous = r["ambiguous"].toBool();
        reg.placements =
            idx->placementsForRomRange(reg.romOffset, reg.size, reg.kind == "code" && reg.processor.isEmpty());
        const int regIdx = idx->regions_.size();
        idx->regions_.append(reg);
        idx->regionsByLower_.insert(reg.name.toLower(), regIdx);
        if (!reg.assembly.isEmpty())
            idx->regionByAssembly_.insert(reg.assembly.toLower(), regIdx);
        idx->regionByRomStart_.insert(reg.romOffset, regIdx);
    }

    // Map sourcePath -> ownerIndex for fast join with library-imports.json.
    QHash<QString, int> ownerBySourcePath;
    for (int i = 0; i < idx->owners_.size(); ++i) {
        const auto owner = idx->owners_[i].toObject();
        ownerBySourcePath.insert(owner["sourcePath"].toString(), i);
    }

    // If library-imports.json is present, extract exact per-function physicalOwners.
    QHash<QString, QPair<int, QJsonObject>> importOwnerBySymbol;
    QHash<QString, QPair<int, QJsonObject>> interiorFuncToOwner;
    if (!imports.isEmpty()) {
        for (const auto &iv : imports) {
            const auto imp = iv.toObject();
            const int ownerIndex = ownerBySourcePath.value(imp["source"].toString(), -1);
            if (ownerIndex < 0)
                continue;
            for (const auto &ov : imp["owners"].toArray()) {
                const auto impOwner = ov.toObject();
                const QString sym = impOwner["symbol"].toString();
                importOwnerBySymbol.insert(sym.toLower(), {ownerIndex, impOwner});
                for (const auto &fv : impOwner["functions"].toArray()) {
                    const QString fn = fv.toString();
                    if (fn.compare(sym, Qt::CaseInsensitive) != 0)
                        interiorFuncToOwner.insert(fn.toLower(), {ownerIndex, impOwner});
                }
            }
        }
    }

    auto resolvePartPlacement = [&](int /*ownerIndex*/, qint64 romStart, qint64 size,
                                    quint32 address, bool code) -> PlacedCodeRange {
        return PlacedCodeRange{romStart, address, size,
                               idx->placementForRange(romStart, size, address), code};
    };

    // Index all accepted C targets with exact per-function ranges.
    for (int i = 0; i < idx->owners_.size(); ++i) {
        const auto owner = idx->owners_[i].toObject();
        const auto parts = owner["parts"].toArray();
        QHash<qint64, QJsonObject> codePartsByStart;
        for (const auto &pv : parts) {
            const auto p = pv.toObject();
            const qint64 pStart = p["start"].toInteger();
            const qint64 pSize = p["size"].toInteger();
            const quint32 pAddr = quint32(p["address"].toInteger());
            const bool isCode = p["code"].toInt() != 0;
            if (isCode)
                codePartsByStart.insert(pStart, p);
            else {
                // Index C-owned .rodata / .data parts for %hi/%lo resolution.
                const QString pPlacement = idx->placementForRange(pStart, pSize, pAddr);
                const QString label = owner["name"].toString() + ":" + p["section"].toString();
                RamCandidate cand{label, pPlacement, pStart, pAddr,
                                  quint32(pAddr + quint32(pSize)), true, false, false};
                idx->exactRam_.insert(pAddr, cand);
                idx->spanRam_.append(cand);
            }
            // Annotate covered physical regions with their C owner.
            auto it = idx->regionByRomStart_.upperBound(pStart);
            if (it != idx->regionByRomStart_.begin())
                --it;
            for (; it != idx->regionByRomStart_.end() && it.key() < pStart + pSize; ++it) {
                if (idx->regions_[it.value()].ownerIndex < 0) {
                    idx->regions_[it.value()].ownerIndex = i;
                    idx->regions_[it.value()].ownerSymbol = p["symbol"].toString(owner["name"].toString());
                }
            }
        }

        const auto targetRangesObj = owner["targetRanges"].toObject();
        const auto targets = owner["targets"].toArray();
        for (const auto &tv : targets) {
            const QString sym = tv.toString();
            const QString lower = sym.toLower();
            IndexedTarget target;
            target.canonicalName = sym;
            target.ownerIndex = i;
            target.entryScope = "exact";

            if (targetRangesObj.contains(sym)) {
                for (const auto &rv : targetRangesObj[sym].toArray()) {
                    const auto r = rv.toObject();
                    target.ranges.append(resolvePartPlacement(
                        i, r["start"].toInteger(), r["size"].toInteger(),
                        quint32(r["address"].toInteger()), true));
                }
            } else if (importOwnerBySymbol.contains(lower)) {
                const auto impOwner = importOwnerBySymbol.value(lower).second;
                for (const auto &pov : impOwner["physicalOwners"].toArray()) {
                    const auto po = pov.toObject();
                    const qint64 romStart = po["romStart"].toInteger();
                    const qint64 bytes = po["bytes"].toInteger();
                    if (codePartsByStart.contains(romStart)) {
                        const auto part = codePartsByStart.value(romStart);
                        target.ranges.append(resolvePartPlacement(
                            i, romStart, bytes, quint32(part["address"].toInteger()), true));
                    }
                }
            }

            if (target.ranges.isEmpty()) {
                // Fallback when single-target or library-imports.json is unavailable.
                if (targets.size() == 1) {
                    for (const auto &pv : parts) {
                        const auto p = pv.toObject();
                        if (p["code"].toInt() != 0)
                            target.ranges.append(resolvePartPlacement(
                                i, p["start"].toInteger(), p["size"].toInteger(),
                                quint32(p["address"].toInteger()), true));
                    }
                } else {
                    for (int regIdx : idx->regionsByLower_.values(lower)) {
                        const auto &reg = idx->regions_[regIdx];
                        for (const auto &pl : reg.placements)
                            target.ranges.append(pl);
                    }
                    if (target.ranges.isEmpty() && !parts.isEmpty()) {
                        const auto p = parts[0].toObject();
                        target.entryScope = "enclosing-owner";
                        target.enclosingSymbol = owner["name"].toString();
                        target.ranges.append(resolvePartPlacement(
                            i, p["start"].toInteger(), p["size"].toInteger(),
                            quint32(p["address"].toInteger()), p["code"].toInt() != 0));
                    }
                }
            }

            idx->targetsByLower_.insert(lower, target);
            for (const auto &r : target.ranges) {
                if (target.entryScope == "exact") {
                    RamCandidate cand{sym, r.placement, r.romOffset, r.ramAddress,
                                      quint32(r.ramAddress + quint32(r.size)), true, false, true};
                    idx->exactRam_.insert(r.ramAddress, cand);
                    idx->spanRam_.append(cand);
                }
            }
        }
    }

    // Index interior helper functions from library-imports.json (e.g. static/shared-section helpers).
    for (auto it = interiorFuncToOwner.begin(); it != interiorFuncToOwner.end(); ++it) {
        if (idx->targetsByLower_.contains(it.key()))
            continue;
        const int ownerIndex = it.value().first;
        const auto impOwner = it.value().second;
        QString canonical = it.key();
        for (const auto &fv : impOwner["functions"].toArray())
            if (fv.toString().compare(it.key(), Qt::CaseInsensitive) == 0)
                canonical = fv.toString();

        IndexedTarget target;
        target.canonicalName = canonical;
        target.ownerIndex = ownerIndex;
        target.enclosingSymbol = impOwner["symbol"].toString();

        // Check if rom-index.json has an exact split region for this interior function.
        for (int regIdx : idx->regionsByLower_.values(it.key())) {
            for (const auto &pl : idx->regions_[regIdx].placements)
                target.ranges.append(pl);
        }
        if (!target.ranges.isEmpty()) {
            target.entryScope = "exact";
            for (const auto &r : target.ranges) {
                RamCandidate cand{canonical, r.placement, r.romOffset, r.ramAddress,
                                  quint32(r.ramAddress + quint32(r.size)), true, false, true};
                idx->exactRam_.insert(r.ramAddress, cand);
                idx->spanRam_.append(cand);
            }
        } else {
            target.entryScope = "enclosing-owner";
            const auto parent = idx->targetsByLower_.value(target.enclosingSymbol.toLower());
            target.ranges = parent.ranges;
        }
        idx->targetsByLower_.insert(it.key(), target);
    }

    for (auto it = importOwnerBySymbol.cbegin(); it != importOwnerBySymbol.cend(); ++it) {
        const auto alias = it.value().second["ownerSymbol"].toString().toLower();
        if (!alias.isEmpty() && !idx->targetsByLower_.contains(alias) && idx->targetsByLower_.contains(it.key()))
            idx->targetsByLower_.insert(alias, idx->targetsByLower_.value(it.key()));
    }

    // Alias physical assembly owner names (e.g. func_XXXXXXXX) to semantically renamed C targets
    // when the region's ROM start matches an exact target range start.
    QHash<qint64, QString> exactTargetByRomStart;
    for (auto it = idx->targetsByLower_.constBegin(); it != idx->targetsByLower_.constEnd(); ++it) {
        const auto &t = it.value();
        if (t.entryScope == "exact" && !t.ranges.isEmpty() && t.ranges[0].romOffset >= 0)
            exactTargetByRomStart.insert(t.ranges[0].romOffset, it.key());
    }
    for (const auto &reg : idx->regions_) {
        if (reg.ownerIndex < 0 || reg.name.isEmpty())
            continue;
        const QString regLower = reg.name.toLower();
        if (idx->targetsByLower_.contains(regLower))
            continue;
        const auto matchIt = exactTargetByRomStart.constFind(reg.romOffset);
        if (matchIt != exactTargetByRomStart.cend())
            idx->targetsByLower_.insert(regLower, idx->targetsByLower_.value(matchIt.value()));
    }

    // Index physical ROM regions in RAM lookup tables.
    for (int i = 0; i < idx->regions_.size(); ++i) {
        const auto &reg = idx->regions_[i];
        if (reg.kind == "padding" || reg.name.isEmpty())
            continue;
        const bool isCode = reg.kind == "code" && reg.processor.isEmpty();
        for (const auto &pl : reg.placements) {
            RamCandidate cand{reg.name, pl.placement, reg.romOffset, pl.ramAddress,
                              quint32(pl.ramAddress + quint32(pl.size)), false, false, isCode};
            idx->exactRam_.insert(pl.ramAddress, cand);
            idx->spanRam_.append(cand);
        }
    }

    // Index adaptation aliases (including hex-string bindings).
    const auto gameFiles = agent_knowledge::packageFiles(root, "game");
    for (const auto &path : gameFiles) {
        if (!path.endsWith(".json") || path.startsWith("game/accepted/"))
            continue;
        const auto bytes = agent_knowledge::read(root, path);
        if (!bytes.contains("\"symbols\"") && !bytes.contains("\"bindings\""))
            continue;
        QJsonParseError err;
        const auto doc = QJsonDocument::fromJson(bytes, &err);
        if (err.error != QJsonParseError::NoError)
            continue;
        const int before = idx->aliases_.size();
        collectAliases(doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object()), path, {},
                       idx->aliases_);
        for (int a = before; a < idx->aliases_.size(); ++a) {
            const auto &al = idx->aliases_[a];
            idx->aliasesByLower_.insert(al.name.toLower(), a);
            idx->exactRam_.insert(
                al.ramAddress,
                RamCandidate{al.name, {}, -1, al.ramAddress, al.ramAddress + 4, false, true, true});
        }
    }

    std::sort(idx->spanRam_.begin(), idx->spanRam_.end(),
              [](const RamCandidate &a, const RamCandidate &b) {
                  if (a.ramStart != b.ramStart)
                      return a.ramStart < b.ramStart;
                  if (a.isC != b.isC)
                      return a.isC > b.isC;
                  return (a.ramEnd - a.ramStart) < (b.ramEnd - b.ramStart);
              });

    {
        QMutexLocker lock(&cacheMutex);
        cache.insert(canonicalRoot, idx);
    }
    return idx;
}

QString AgentSymbolIndex::classifyCoexistence(const QString &callerPlacement,
                                              const QString &targetPlacement) const {
    if (callerPlacement.isEmpty() || targetPlacement.isEmpty())
        return "unknown-placement";
    if (callerPlacement == targetPlacement)
        return "same-placement";
    const int ai = placementByName_.value(callerPlacement, -1);
    const int bi = placementByName_.value(targetPlacement, -1);
    if (ai < 0 || bi < 0)
        return "unknown-placement";
    const auto &a = placements_[ai];
    const auto &b = placements_[bi];
    if (a.ramStart < b.ramEnd && b.ramStart < a.ramEnd)
        return "mutually-exclusive-ram-overlap";
    if (callerPlacement == "early boot" || targetPlacement == "early boot")
        return "resident-with-overlay";
    return "disjoint-ram";
}

QVector<PlacedCodeRange> AgentSymbolIndex::placementsForRomRange(qint64 romOffset, qint64 size,
                                                                 bool code) const {
    QVector<PlacedCodeRange> out;
    for (const auto &p : placements_) {
        if (romOffset >= p.romStart && romOffset + size <= p.romEnd) {
            out.append(PlacedCodeRange{
                romOffset, quint32(p.ramStart + quint32(romOffset - p.romStart)), size, p.name, code});
        }
    }
    return out;
}

QString AgentSymbolIndex::placementForRange(qint64 romOffset, qint64 size,
                                            quint32 ramAddress) const {
    for (const auto &p : placements_) {
        if (romOffset >= p.romStart && romOffset + size <= p.romEnd &&
            quint32(p.ramStart + quint32(romOffset - p.romStart)) == ramAddress)
            return p.name;
    }
    return {};
}

const IndexedTarget *AgentSymbolIndex::findTarget(const QString &name) const {
    const auto it = targetsByLower_.constFind(name.toLower());
    return it == targetsByLower_.cend() ? nullptr : &it.value();
}

const PlacementSpan *AgentSymbolIndex::findPlacement(const QString &name) const {
    const auto exact = placementByName_.constFind(name);
    if (exact != placementByName_.cend())
        return &placements_[exact.value()];
    for (const auto &span : placements_)
        if (span.name.compare(name, Qt::CaseInsensitive) == 0)
            return &span;
    return nullptr;
}

QVector<int> AgentSymbolIndex::findRegionsByName(const QString &name) const {
    const QString lower = name.toLower();
    QVector<int> out = regionsByLower_.values(lower).toVector();
    if (out.isEmpty() && regionByAssembly_.contains(lower))
        out.append(regionByAssembly_.value(lower));
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

int AgentSymbolIndex::findRegionByRomOffset(qint64 romOffset) const {
    if (romOffset < 0)
        return -1;
    auto it = regionByRomStart_.upperBound(romOffset);
    if (it == regionByRomStart_.begin())
        return -1;
    --it;
    const auto &reg = regions_[it.value()];
    return (romOffset >= reg.romOffset && romOffset < reg.romOffset + reg.size) ? it.value() : -1;
}

QVector<int> AgentSymbolIndex::findAliasesByName(const QString &name) const {
    QVector<int> out = aliasesByLower_.values(name.toLower()).toVector();
    std::sort(out.begin(), out.end());
    return out;
}

QString AgentSymbolIndex::resolveRamSymbol(quint32 address, const QString &contextPlacement,
                                           bool codeTarget, QString *primarySymbol) const {
    if (primarySymbol)
        primarySymbol->clear();

    auto compatible = [&](const RamCandidate &c) {
        if (contextPlacement.isEmpty() || c.placement.isEmpty())
            return true;
        return classifyCoexistence(contextPlacement, c.placement) !=
               "mutually-exclusive-ram-overlap";
    };

    // 1. Check exact RAM entries.
    QList<RamCandidate> exact = exactRam_.values(address);
    QVector<RamCandidate> filtered;
    for (const auto &c : exact) {
        if (codeTarget && !c.isCode && !c.isAlias)
            continue;
        if (!compatible(c))
            continue;
        filtered.append(c);
    }

    if (!filtered.isEmpty()) {
        // Prefer C symbol over raw region symbol for the same physical ROM offset.
        QSet<qint64> cRomOffsets;
        bool hasRealPlacement = false;
        for (const auto &c : filtered) {
            if (c.isC && c.romOffset >= 0)
                cRomOffsets.insert(c.romOffset);
            if (!c.isAlias)
                hasRealPlacement = true;
        }
        QVector<RamCandidate> deduped;
        QSet<QString> seenKeys;
        for (const auto &c : filtered) {
            if (!c.isC && !c.isAlias && cRomOffsets.contains(c.romOffset))
                continue;
            if (c.isAlias && hasRealPlacement)
                continue; // Prefer canonical C/region name over duplicate module binding.
            const QString key = c.name + "@" + c.placement;
            if (seenKeys.contains(key))
                continue;
            seenKeys.insert(key);
            deduped.append(c);
        }
        // If one candidate is in the exact same placement or early boot, prioritize it.
        if (!contextPlacement.isEmpty() && deduped.size() > 1) {
            QVector<RamCandidate> local;
            for (const auto &c : deduped) {
                if (c.placement == contextPlacement || c.placement == "early boot")
                    local.append(c);
            }
            if (local.size() == 1)
                deduped = local;
        }
        std::sort(deduped.begin(), deduped.end(), [](const RamCandidate &a, const RamCandidate &b) {
            if (a.isC != b.isC)
                return a.isC > b.isC;
            return a.name < b.name;
        });
        if (deduped.size() == 1) {
            if (primarySymbol)
                *primarySymbol = deduped[0].name;
            return deduped[0].name;
        }
        QSet<QString> distinctNames;
        QStringList formatted;
        for (const auto &c : deduped) {
            distinctNames.insert(c.name);
            formatted.append(c.placement.isEmpty() ? c.name : (c.name + "@" + c.placement));
        }
        if (distinctNames.size() == 1) {
            const QString only = *distinctNames.cbegin();
            if (primarySymbol)
                *primarySymbol = only;
            return only;
        }
        if (primarySymbol)
            *primarySymbol = deduped[0].name;
        return "candidates: " + formatted.mid(0, 4).join(", ") +
               (formatted.size() > 4 ? ", ..." : "");
    }

    // 2. For data/effective-address accesses, resolve struct/array field offsets inside known data spans.
    if (!codeTarget) {
        const RamCandidate *best = nullptr;
        for (const auto &c : spanRam_) {
            if (c.ramStart > address)
                break;
            if (address < c.ramStart || address >= c.ramEnd || c.isCode || c.isAlias)
                continue;
            if (!compatible(c))
                continue;
            const quint32 delta = address - c.ramStart;
            if (delta == 0 || delta >= 0x10000u)
                continue;
            if (!best || (c.isC && !best->isC) ||
                ((c.ramEnd - c.ramStart) < (best->ramEnd - best->ramStart)))
                best = &c;
        }
        if (best) {
            const quint32 delta = address - best->ramStart;
            if (primarySymbol)
                *primarySymbol = best->name;
            return QString("%1+0x%2").arg(best->name).arg(delta, 0, 16);
        }
    }

    return {};
}

QString AgentSymbolIndex::resolveCallerSymbol(qint64 romOffset, quint32 ramAddress,
                                              const QString &placement) const {
    for (const auto &c : spanRam_) {
        if (c.ramStart > ramAddress)
            break;
        if (!c.isC || !c.isCode || ramAddress < c.ramStart || ramAddress >= c.ramEnd)
            continue;
        if (!placement.isEmpty() && !c.placement.isEmpty() && c.placement != placement)
            continue;
        if (c.romOffset >= 0 && romOffset >= c.romOffset &&
            romOffset < c.romOffset + qint64(c.ramEnd - c.ramStart))
            return c.name;
    }
    const int regIdx = findRegionByRomOffset(romOffset);
    return regIdx >= 0 ? regions_[regIdx].name : QString();
}

namespace {

struct XrefTargetSpec {
    QString label;
    QSet<QString> symbolNamesLower;
    QVector<PlacedCodeRange> targetRanges;
    QSet<quint32> exactTargetRams;
};

bool matchesTargetRange(quint32 addr, const XrefTargetSpec &spec, PlacedCodeRange *matchedOut = nullptr) {
    if (spec.exactTargetRams.contains(addr)) {
        for (const auto &r : spec.targetRanges) {
            if (r.ramAddress == addr) {
                if (matchedOut)
                    *matchedOut = r;
                return true;
            }
        }
        if (matchedOut)
            *matchedOut = PlacedCodeRange{-1, addr, 4, {}, true};
        return true;
    }
    for (const auto &r : spec.targetRanges) {
        if (r.size > 0 && addr >= r.ramAddress && addr < r.ramAddress + quint32(r.size)) {
            if (matchedOut)
                *matchedOut = r;
            return true;
        }
    }
    return false;
}

struct ScannedXrefs {
    QJsonArray incomingCalls;
    int incomingCallTotal = 0;
    QJsonArray incomingData;
    int incomingDataTotal = 0;
    QJsonArray incomingPointers;
    int incomingPointerTotal = 0;
    int unplacedCodeRegions = 0;
};

ScannedXrefs scanRomXrefs(const AgentSymbolIndex &idx, const QByteArray &romBytes,
                          const XrefTargetSpec &spec, bool wantCalls, bool wantData,
                          bool wantPointers, int limit) {
    ScannedXrefs out;
    if (romBytes.isEmpty())
        return out;

    QSet<QString> seenCalls, seenData, seenPointers;

    for (const auto &reg : idx.regions()) {
        if (reg.romOffset < 0 || reg.size < 4 || reg.romOffset + reg.size > romBytes.size() ||
            (reg.romOffset % 4) != 0)
            continue;

        const bool isCpuCode = (reg.kind == "code" && reg.processor.isEmpty());
        const bool isDataRegion = (reg.kind == "data" || reg.kind == "rodata");

        if (isCpuCode && (wantCalls || wantData)) {
            if (reg.placements.isEmpty()) {
                ++out.unplacedCodeRegions;
                continue;
            }
            for (const auto &map : reg.placements) {
                if (!wantData) {
                    // Fast JAL/J-only scan when data xrefs are not requested.
                    for (qint64 delta = 0; delta + 4 <= reg.size; delta += 4) {
                        const qint64 at = reg.romOffset + delta;
                        const quint32 word = u32(romBytes, at);
                        const int op = int(word >> 26);
                        if (op != 2 && op != 3)
                            continue;
                        const quint32 pc = map.ramAddress + quint32(delta);
                        const quint32 dest = ((pc + 4) & 0xf0000000u) | ((word & 0x03ffffffu) << 2);
                        if (!spec.exactTargetRams.contains(dest) && !matchesTargetRange(dest, spec))
                            continue;
                        PlacedCodeRange matched;
                        matchesTargetRange(dest, spec, &matched);
                        const QString key =
                            QString("%1/%2/%3").arg(at).arg(map.placement).arg(dest);
                        if (seenCalls.contains(key))
                            continue;
                        seenCalls.insert(key);
                        ++out.incomingCallTotal;
                        if (out.incomingCalls.size() < limit) {
                            const QString callerSym =
                                idx.resolveCallerSymbol(at, pc, map.placement);
                            out.incomingCalls.append(QJsonObject{
                                {"kind", op == 3 ? "encoded direct call" : "encoded direct jump"},
                                {"instruction", op == 3 ? "jal" : "j"},
                                {"romOffset", at},
                                {"romOffsetHex", hexOffset(at)},
                                {"ramAddress", qint64(pc)},
                                {"ramAddressHex", hex32(pc)},
                                {"word", qint64(word)},
                                {"targetRamAddress", qint64(dest)},
                                {"targetRamAddressHex", hex32(dest)},
                                {"callerSymbol", callerSym},
                                {"callerRegion", reg.name},
                                {"callerAssembly", reg.assembly},
                                {"callerPlacement", map.placement},
                                {"callerPlacementCount", reg.placements.size()},
                                {"targetPlacement", matched.placement},
                                {"coexistence",
                                 idx.classifyCoexistence(map.placement, matched.placement)},
                                {"evidence",
                                 "Instruction word read from normalized loaded input ROM; "
                                 "caller range and placement from shipped rom-index.json"},
                                {"next", QJsonArray{QJsonObject{{"op", "assembly"},
                                                                {"offset", std::max<qint64>(0, at - 8)},
                                                                {"size", 24},
                                                                {"address", qint64(pc - (at >= 8 ? 8 : 0))}}}}});
                        }
                    }
                } else {
                    // Full stateful block scan for both JAL/J and %hi/%lo effective addresses.
                    const auto decoded = disassembleGameBlock(
                        romBytes, qsizetype(reg.romOffset), qsizetype(reg.size), map.ramAddress,
                        true, nullptr, map.placement);
                    for (const auto &ins : decoded) {
                        if (wantCalls && ins.hasTargetAddress &&
                            (ins.access == "call" || ins.access == "jump")) {
                            PlacedCodeRange matched;
                            if (matchesTargetRange(ins.targetAddress, spec, &matched)) {
                                const QString key = QString("%1/%2/%3")
                                                        .arg(ins.offset)
                                                        .arg(map.placement)
                                                        .arg(ins.targetAddress);
                                if (!seenCalls.contains(key)) {
                                    seenCalls.insert(key);
                                    ++out.incomingCallTotal;
                                    if (out.incomingCalls.size() < limit) {
                                        const QString callerSym = idx.resolveCallerSymbol(
                                            ins.offset, ins.address, map.placement);
                                        out.incomingCalls.append(QJsonObject{
                                            {"kind", ins.access == "call" ? "encoded direct call"
                                                                          : "encoded direct jump"},
                                            {"instruction", ins.access == "call" ? "jal" : "j"},
                                            {"romOffset", ins.offset},
                                            {"romOffsetHex", hexOffset(ins.offset)},
                                            {"ramAddress", qint64(ins.address)},
                                            {"ramAddressHex", hex32(ins.address)},
                                            {"word", qint64(ins.word)},
                                            {"targetRamAddress", qint64(ins.targetAddress)},
                                            {"targetRamAddressHex", hex32(ins.targetAddress)},
                                            {"callerSymbol", callerSym},
                                            {"callerRegion", reg.name},
                                            {"callerAssembly", reg.assembly},
                                            {"callerPlacement", map.placement},
                                            {"callerPlacementCount", reg.placements.size()},
                                            {"targetPlacement", matched.placement},
                                            {"coexistence", idx.classifyCoexistence(
                                                                map.placement, matched.placement)},
                                            {"evidence",
                                             "Instruction word read from normalized loaded input "
                                             "ROM; caller range and placement from shipped "
                                             "rom-index.json"},
                                            {"next",
                                             QJsonArray{QJsonObject{{"op", "assembly"},
                                                                    {"offset", ins.offset},
                                                                    {"size", 16},
                                                                    {"address",
                                                                     qint64(ins.address)}}}}});
                                    }
                                }
                            }
                        }
                        if (wantData && ins.hasEffectiveAddress) {
                            const quint32 norm = normalizeKseg0(ins.effectiveAddress);
                            PlacedCodeRange matched;
                            if (matchesTargetRange(norm, spec, &matched)) {
                                const QString key = QString("%1/%2/%3")
                                                        .arg(ins.offset)
                                                        .arg(map.placement)
                                                        .arg(norm);
                                if (!seenData.contains(key)) {
                                    seenData.insert(key);
                                    ++out.incomingDataTotal;
                                    if (out.incomingData.size() < limit) {
                                        const QString callerSym = idx.resolveCallerSymbol(
                                            ins.offset, ins.address, map.placement);
                                        out.incomingData.append(QJsonObject{
                                            {"kind", "paired hi/lo effective address"},
                                            {"access", ins.access},
                                            {"instruction", ins.instruction},
                                            {"romOffset", ins.offset},
                                            {"romOffsetHex", hexOffset(ins.offset)},
                                            {"ramAddress", qint64(ins.address)},
                                            {"ramAddressHex", hex32(ins.address)},
                                            {"effectiveAddress", qint64(ins.effectiveAddress)},
                                            {"effectiveAddressHex", hex32(ins.effectiveAddress)},
                                            {"callerSymbol", callerSym},
                                            {"callerRegion", reg.name},
                                            {"callerPlacement", map.placement},
                                            {"targetPlacement", matched.placement},
                                            {"coexistence", idx.classifyCoexistence(
                                                                map.placement, matched.placement)}});
                                    }
                                }
                            }
                        }
                    }
                }
            }
        } else if (isDataRegion && wantPointers && !reg.placements.isEmpty()) {
            for (const auto &map : reg.placements) {
                for (qint64 delta = 0; delta + 4 <= reg.size; delta += 4) {
                    const qint64 at = reg.romOffset + delta;
                    const quint32 word = u32(romBytes, at);
                    if (!isRdramAddress(word))
                        continue;
                    const quint32 norm = normalizeKseg0(word);
                    PlacedCodeRange matched;
                    if (!matchesTargetRange(norm, spec, &matched))
                        continue;
                    const QString key = QString("%1/%2/%3").arg(at).arg(map.placement).arg(norm);
                    if (seenPointers.contains(key))
                        continue;
                    seenPointers.insert(key);
                    ++out.incomingPointerTotal;
                    if (out.incomingPointers.size() < limit) {
                        out.incomingPointers.append(QJsonObject{
                            {"kind", "data pointer word"},
                            {"romOffset", at},
                            {"romOffsetHex", hexOffset(at)},
                            {"ramAddress", qint64(map.ramAddress + quint32(delta))},
                            {"ramAddressHex", hex32(map.ramAddress + quint32(delta))},
                            {"pointerValue", qint64(word)},
                            {"pointerValueHex", hex32(word)},
                            {"dataRegion", reg.name},
                            {"dataPlacement", map.placement},
                            {"targetPlacement", matched.placement},
                            {"coexistence",
                             idx.classifyCoexistence(map.placement, matched.placement)}});
                    }
                }
            }
        }
    }
    return out;
}

void collectOutgoingFromRange(const AgentSymbolIndex &idx, const QByteArray &romBytes,
                              const PlacedCodeRange &range, QJsonArray &outgoingCalls,
                              QJsonArray &outgoingData, int limit, const QString &kind = "all") {
    if (kind == "pointers" || !range.code || range.romOffset < 0 || range.size < 4 ||
        range.romOffset + range.size > romBytes.size())
        return;
    const auto decoded =
        disassembleGameBlock(romBytes, qsizetype(range.romOffset), qsizetype(range.size),
                             range.ramAddress, true, &idx, range.placement);
    for (const auto &ins : decoded) {
        if (ins.hasTargetAddress && (ins.access == "call" || ins.access == "jump") &&
            kind != "data" && outgoingCalls.size() < limit) {
            outgoingCalls.append(QJsonObject{
                {"access", ins.access},
                {"instruction", ins.instruction},
                {"romOffset", ins.offset},
                {"romOffsetHex", hexOffset(ins.offset)},
                {"ramAddress", qint64(ins.address)},
                {"ramAddressHex", hex32(ins.address)},
                {"targetAddress", qint64(ins.targetAddress)},
                {"targetAddressHex", hex32(ins.targetAddress)},
                {"targetSymbol", ins.targetSymbol},
                {"comment", ins.comment},
                {"callerPlacement", range.placement}});
        }
        if (kind != "calls" && ins.hasEffectiveAddress && outgoingData.size() < limit) {
            outgoingData.append(QJsonObject{
                {"access", ins.access},
                {"instruction", ins.instruction},
                {"romOffset", ins.offset},
                {"romOffsetHex", hexOffset(ins.offset)},
                {"ramAddress", qint64(ins.address)},
                {"ramAddressHex", hex32(ins.address)},
                {"effectiveAddress", qint64(ins.effectiveAddress)},
                {"effectiveAddressHex", hex32(ins.effectiveAddress)},
                {"effectiveSymbol", ins.effectiveSymbol},
                {"comment", ins.comment},
                {"callerPlacement", range.placement}});
        }
    }
}

} // namespace

QJsonObject lookupAgentSymbol(const QDir &root, const QByteArray &romBytes, const QString &name,
                              const QString &placement) {
    QString trimmed = name.trimmed();
    if (trimmed.isEmpty())
        throw Error("symbol name is required");

    const auto idx = AgentSymbolIndex::load(root);
    if (!idx->findTarget(trimmed) && idx->findRegionsByName(trimmed).isEmpty()) {
        const qsizetype colonPos = trimmed.indexOf(":.");
        if (colonPos > 0)
            trimmed = trimmed.left(colonPos);
    }
    const QString lower = trimmed.toLower();

    QJsonObject ownerObj;
    QJsonObject regionObj;
    QString canonicalName = trimmed;
    QJsonArray matches;
    XrefTargetSpec spec;
    spec.label = trimmed;
    spec.symbolNamesLower.insert(lower);

    // 1. Check accepted C targets (including multi-function owners & interior helpers).
    if (const auto *target = idx->findTarget(trimmed)) {
        canonicalName = target->canonicalName;
        spec.symbolNamesLower.insert(canonicalName.toLower());
        ownerObj = idx->owners()[target->ownerIndex].toObject();
        QJsonArray matchedRanges;
        for (const auto &r : target->ranges) {
            if (!placement.isEmpty() && r.placement != placement)
                continue;
            spec.targetRanges.append(r);
            spec.exactTargetRams.insert(r.ramAddress);
            matchedRanges.append(QJsonObject{{"romOffset", r.romOffset},
                                             {"romOffsetHex", hexOffset(r.romOffset)},
                                             {"ramAddress", qint64(r.ramAddress)},
                                             {"ramAddressHex", hex32(r.ramAddress)},
                                             {"size", r.size},
                                             {"placement", r.placement}});
        }
        QJsonObject matchedTarget{{"name", target->canonicalName},
                                  {"entryScope", target->entryScope},
                                  {"ranges", matchedRanges}};
        if (!target->enclosingSymbol.isEmpty())
            matchedTarget["enclosingSymbol"] = target->enclosingSymbol;
        ownerObj["matchedTarget"] = matchedTarget;

        auto row = agent_knowledge::memberRow(ownerObj, target->ownerIndex, target->canonicalName);
        row["matchedTarget"] = matchedTarget;
        matches.append(row);
    }

    // 2. Check adaptation aliases.
    for (int aIdx : idx->findAliasesByName(trimmed)) {
        const auto &al = idx->aliases()[aIdx];
        if (ownerObj.isEmpty() && canonicalName == trimmed)
            canonicalName = al.name;
        spec.exactTargetRams.insert(al.ramAddress);
        spec.targetRanges.append(PlacedCodeRange{-1, al.ramAddress, 4, {}, true});
        matches.append(QJsonObject{
            {"kind", "alias"},
            {"name", al.name},
            {"path", al.path},
            {"ramAddress", qint64(al.ramAddress)},
            {"ramAddressHex", hex32(al.ramAddress)},
            {"ownerCandidates", agent_knowledge::ownersAt(idx->owners(), al.ramAddress)},
            {"status", "editor module binding; descriptive name is not proof of game semantics"},
            {"evidence",
             agent_knowledge::evidence(al.path, "shipped editor adaptation metadata", 0,
                                       al.jsonPointer)},
            {"next", QJsonArray{QJsonObject{{"op", "read"},
                                            {"path", al.path},
                                            {"line", 1},
                                            {"count", 80}}}}});
    }

    // 3. Check physical US Rev 0 regions (unmatched assembly functions & data symbols).
    auto regionIndices = idx->findRegionsByName(trimmed);
    if (regionIndices.isEmpty() && !spec.targetRanges.isEmpty() &&
        spec.targetRanges[0].romOffset >= 0) {
        const int byRom = idx->findRegionByRomOffset(spec.targetRanges[0].romOffset);
        if (byRom >= 0 && idx->regions()[byRom].romOffset == spec.targetRanges[0].romOffset)
            regionIndices.append(byRom);
    }
    for (int regIdx : regionIndices) {
        const auto &reg = idx->regions()[regIdx];
        if (!reg.name.isEmpty())
            spec.symbolNamesLower.insert(reg.name.toLower());
        if (ownerObj.isEmpty() && canonicalName == trimmed)
            canonicalName = reg.name;
        const auto rawReg = idx->romIndexDoc()["regions"].toArray()[regIdx].toObject();
        auto fullReg = agent_knowledge::regionRow(rawReg, idx->romIndexDoc());
        if (!placement.isEmpty()) {
            QJsonArray selected;
            for (const auto &p : fullReg["placements"].toArray())
                if (p.toObject()["name"] == placement)
                    selected.append(p);
            if (selected.isEmpty())
                continue;
            fullReg["placements"] = selected;
        }
        if (regionObj.isEmpty())
            regionObj = fullReg;
        if (ownerObj.isEmpty())
            matches.append(fullReg);
        for (const auto &pl : reg.placements) {
            if (!placement.isEmpty() && pl.placement != placement)
                continue;
            spec.exactTargetRams.insert(pl.ramAddress);
            if (ownerObj.isEmpty())
                spec.targetRanges.append(pl);
        }
    }

    // 4. Case-insensitive linker binding references across accepted C owners.
    QJsonArray referencedBy;
    QJsonArray resolvedRefs;
    int referenceTotal = 0;
    for (const auto &v : idx->owners()) {
        const auto row = v.toObject();
        const auto bindings = row["bindings"].toObject();
        for (auto b = bindings.begin(); b != bindings.end(); ++b) {
            const bool byName = spec.symbolNamesLower.contains(b.key().toLower());
            const quint32 boundAddr = quint32(b.value().toInteger());
            const bool byAddr =
                (!ownerObj.isEmpty() &&
                 ownerObj["matchedTarget"].toObject()["entryScope"] == "enclosing-owner")
                    ? false
                    : spec.exactTargetRams.contains(boundAddr);
            if (byName) {
                if (canonicalName.isEmpty())
                    canonicalName = b.key();
                if (isRdramAddress(boundAddr))
                    spec.exactTargetRams.insert(normalizeKseg0(boundAddr));
                referencedBy.append(QJsonObject{{"source", row["source"]},
                                                {"targets", row["targets"]},
                                                {"boundName", b.key()},
                                                {"linkedAddress", b.value()}});
            }
            if (byName || byAddr) {
                ++referenceTotal;
                if (resolvedRefs.size() < 100)
                    resolvedRefs.append(QJsonObject{
                        {"kind", "linker dependency"},
                        {"source", row["source"]},
                        {"targets", row["targets"]},
                        {"boundName", b.key()},
                        {"ramAddress", b.value()},
                        {"qualification",
                         "Binding metadata does not establish a call, read or write. "
                         "Address-only joins may cross overlay contexts."}});
            }
        }
    }

    if (ownerObj.isEmpty() && regionObj.isEmpty() && matches.isEmpty() && referencedBy.isEmpty() &&
        resolvedRefs.isEmpty()) {
        static const QRegularExpression romFuncSym("^func_([0-9a-fA-F]{6,8})$",
                                                   QRegularExpression::CaseInsensitiveOption);
        const auto fm = romFuncSym.match(trimmed);
        if (fm.hasMatch()) {
            bool ok = false;
            const qint64 romOff = fm.captured(1).toLongLong(&ok, 16);
            if (ok && romOff < 0x04000000LL && (romOff % 4) == 0) {
                const int regIdx = idx->findRegionByRomOffset(romOff);
                if (regIdx >= 0) {
                    const auto &reg = idx->regions()[regIdx];
                    const qint64 remSize = std::max<qint64>(4, (reg.romOffset + reg.size) - romOff);
                    canonicalName = trimmed;
                    const auto rawReg = idx->romIndexDoc()["regions"].toArray()[regIdx].toObject();
                    auto fullReg = agent_knowledge::regionRow(rawReg, idx->romIndexDoc());
                    fullReg["relation"] = "containing physical region for interior ROM offset";
                    fullReg["entryRomOffset"] = romOff;
                    fullReg["entryRomOffsetHex"] = hexOffset(romOff);
                    regionObj = fullReg;
                    matches.append(fullReg);
                    for (const auto &pl : idx->placementsForRomRange(
                             romOff, remSize, reg.kind == "code" && reg.processor.isEmpty())) {
                        spec.exactTargetRams.insert(pl.ramAddress);
                        spec.targetRanges.append(pl);
                    }
                }
            }
        }
    }

    if (ownerObj.isEmpty() && regionObj.isEmpty() && matches.isEmpty() && referencedBy.isEmpty() &&
        resolvedRefs.isEmpty()) {
        static const QRegularExpression rdramSym(
            "^([DBg]|jtbl|rodata|func)_([8aA]0[0-7][0-9a-fA-F]{5})$");
        const auto m = rdramSym.match(trimmed);
        if (m.hasMatch()) {
            bool ok = false;
            const quint32 parsed = normalizeKseg0(m.captured(2).toUInt(&ok, 16));
            if (ok && isRdramAddress(parsed)) {
                canonicalName = trimmed;
                spec.exactTargetRams.insert(parsed);
                matches.append(QJsonObject{{"kind", "ram-symbol"},
                                           {"name", trimmed},
                                           {"ramAddress", qint64(parsed)},
                                           {"ramAddressHex", hex32(parsed)}});
            }
        }
    }

    if (ownerObj.isEmpty() && regionObj.isEmpty() && matches.isEmpty() && referencedBy.isEmpty() &&
        resolvedRefs.isEmpty()) {
        throw Error("Unknown game symbol: " + trimmed);
    }

    // 5. Scan direct calls & outgoing calls/data when US Rev 0 ROM bytes are supplied.
    QJsonObject directCalls{
        {"available", !romBytes.isEmpty()},
        {"limit", 100},
        {"scope", "Direct MIPS JAL/J encodings in indexed US Rev 0 code ranges of the loaded input "
                  "ROM, using this symbol's exact placed entry address(es)."},
        {"qualification",
         "An encoded call is not proof of execution or reachability. Shared RAM addresses can "
         "target different overlay occupants; check coexistence. JALR, indirect calls and "
         "unindexed code are not covered."}};

    QJsonArray outgoingCalls, outgoingData;
    if (!romBytes.isEmpty()) {
        const bool exactCallable =
            ownerObj.isEmpty() ||
            ownerObj["matchedTarget"].toObject()["entryScope"].toString("exact") == "exact";
        if (exactCallable && !spec.exactTargetRams.isEmpty()) {
            XrefTargetSpec callSpec;
            callSpec.label = canonicalName;
            callSpec.exactTargetRams = spec.exactTargetRams;
            for (const auto &r : spec.targetRanges)
                callSpec.targetRanges.append(
                    PlacedCodeRange{r.romOffset, r.ramAddress, 4, r.placement, r.code});
            const auto scanned =
                scanRomXrefs(*idx, romBytes, callSpec, true, false, false, 100);
            directCalls["items"] = scanned.incomingCalls;
            directCalls["total"] = scanned.incomingCallTotal;
            directCalls["truncated"] = scanned.incomingCallTotal > scanned.incomingCalls.size();
            directCalls["unplacedCodeRegions"] = scanned.unplacedCodeRegions;
        } else {
            directCalls["items"] = QJsonArray{};
            directCalls["total"] = 0;
            directCalls["truncated"] = false;
            directCalls["note"] =
                "Symbol is an interior function sharing an unsplit C section; inspect its C source "
                "or callers by name in referencedBy.";
        }

        for (const auto &r : spec.targetRanges)
            collectOutgoingFromRange(*idx, romBytes, r, outgoingCalls, outgoingData, 100);
    } else {
        directCalls["reason"] = "Instruction evidence requires a US Rev 0 input ROM.";
    }

    QJsonArray nextOps{QJsonObject{{"op", "xrefs"}, {"name", canonicalName}},
                       QJsonObject{{"op", "search"}, {"query", canonicalName}, {"limit", 20}}};
    if (!ownerObj.isEmpty())
        nextOps.prepend(QJsonObject{{"op", "read"},
                                    {"path", ownerObj["source"].toString()},
                                    {"line", 1},
                                    {"count", 80}});
    else if (!regionObj.isEmpty())
        nextOps.prepend(QJsonObject{{"op", "region"}, {"name", regionObj["name"].toString()}});

    QJsonObject resolved{{"schemaVersion", 1},
                         {"name", trimmed},
                         {"canonicalName", canonicalName},
                         {"matches", matches},
                         {"references", resolvedRefs},
                         {"referenceTotal", referenceTotal},
                         {"referencesTruncated", referenceTotal > resolvedRefs.size()},
                         {"directCalls", directCalls},
                         {"outgoingCalls", outgoingCalls},
                         {"outgoingDataReferences", outgoingData},
                         {"notes", agent_knowledge::notes()},
                         {"next", nextOps}};

    QJsonObject out{{"name", trimmed},
                    {"canonicalName", canonicalName},
                    {"owner", ownerObj},
                    {"referencedBy", referencedBy},
                    {"resolved", resolved}};
    if (!regionObj.isEmpty())
        out["region"] = regionObj;
    return out;
}

QJsonObject lookupAgentSymbolRequest(const QDir &root, const QByteArray &romBytes,
                                     const QJsonObject &request) {
    const bool hasName = request.contains("name") && !request["name"].toString().trimmed().isEmpty();
    const bool hasAddress = request.contains("address");
    const bool hasOffset = request.contains("offset");
    if (int(hasName) + int(hasAddress) + int(hasOffset) != 1)
        throw Error("symbol requires exactly one of name, address, or offset");
    if (hasName)
        return lookupAgentSymbol(root, romBytes, request["name"].toString());
    const auto idx = AgentSymbolIndex::load(root);
    if (hasAddress) {
        const qint64 raw = agentUInt32(request["address"], "address");
        if (!isRdramAddress(quint32(raw)))
            throw Error("symbol address must be in KSEG0/KSEG1 RDRAM (0x80000000..0x807fffff): " +
                        hex32(raw));
        const quint32 norm = normalizeKseg0(quint32(raw));
        const QString reqPlacement = request.value("placement").toString().trimmed();

        struct AddrHit {
            QString symbol;
            QString kind;
            QString placement;
            qint64 romOffset = -1;
            qint64 offsetInSymbol = 0;
            bool exact = false;
            bool isCode = false;
            bool isC = false;
        };
        QVector<AddrHit> hits;
        for (const auto &reg : idx->regions()) {
            for (const auto &pl : reg.placements) {
                if (!reqPlacement.isEmpty() &&
                    pl.placement.compare(reqPlacement, Qt::CaseInsensitive) != 0)
                    continue;
                if (norm >= pl.ramAddress && norm < pl.ramAddress + quint32(pl.size)) {
                    const qint64 delta = qint64(norm - pl.ramAddress);
                    QString sym = !reg.ownerSymbol.isEmpty() ? reg.ownerSymbol : reg.name;
                    const qsizetype colonPos = sym.indexOf(":.");
                    if (colonPos > 0)
                        sym = sym.left(colonPos);
                    hits.append(AddrHit{sym,
                                        reg.kind,
                                        pl.placement,
                                        pl.romOffset + delta,
                                        delta,
                                        delta == 0,
                                        pl.code || reg.kind == "code",
                                        !reg.ownerSymbol.isEmpty()});
                }
            }
        }
        if (reqPlacement.isEmpty()) {
            for (const auto &al : idx->aliases()) {
                if (al.ramAddress == norm)
                    hits.append(AddrHit{al.name, QStringLiteral("alias"), {}, -1, 0, true, true, false});
            }
        }
        std::sort(hits.begin(), hits.end(), [](const AddrHit &a, const AddrHit &b) {
            if (a.exact != b.exact)
                return a.exact > b.exact;
            if (a.isCode != b.isCode)
                return a.isCode > b.isCode;
            if (a.isC != b.isC)
                return a.isC > b.isC;
            if (a.offsetInSymbol != b.offsetInSymbol)
                return a.offsetInSymbol < b.offsetInSymbol;
            return a.symbol < b.symbol;
        });

        QString primary;
        qint64 offsetInSymbol = 0;
        if (!hits.isEmpty()) {
            primary = hits.first().symbol;
            offsetInSymbol = hits.first().offsetInSymbol;
        } else {
            idx->resolveRamSymbol(norm, reqPlacement, false, &primary);
            const qsizetype colonPos = primary.indexOf(":.");
            if (colonPos > 0)
                primary = primary.left(colonPos);
            if (primary.isEmpty())
                primary = QString("D_%1").arg(norm, 8, 16, QChar('0'));
        }

        auto out = lookupAgentSymbol(root, romBytes, primary);
        out["queriedAddress"] = qint64(norm);
        out["queriedAddressHex"] = hex32(norm);
        if (offsetInSymbol > 0)
            out["offsetInSymbol"] = offsetInSymbol;
        if (!hits.isEmpty()) {
            QJsonArray candidatesJson;
            for (const auto &h : hits) {
                QJsonObject cObj{{"symbol", h.symbol},
                                 {"kind", h.kind},
                                 {"placement", h.placement},
                                 {"offsetInSymbol", h.offsetInSymbol}};
                if (h.romOffset >= 0) {
                    cObj["romOffset"] = h.romOffset;
                    cObj["romOffsetHex"] = hexOffset(h.romOffset);
                }
                candidatesJson.append(cObj);
            }
            out["addressCandidates"] = candidatesJson;
        }
        return out;
    }
    const qint64 off = agentUInt32(request["offset"], "offset");
    const int regIdx = idx->findRegionByRomOffset(off);
    if (regIdx < 0)
        throw Error("No physical ROM region covers offset " + hexOffset(off));
    const auto &reg = idx->regions()[regIdx];
    const auto requested = request["placement"].toString().trimmed();
    QString placement;
    for (const auto &pl : reg.placements)
        if (!pl.placement.compare(requested, Qt::CaseInsensitive))
            placement = pl.placement;
    if (!requested.isEmpty() && placement.isEmpty())
        throw Error("No matching placement for this ROM offset: " + requested);
    auto out = lookupAgentSymbol(root, romBytes, reg.name, placement);
    out["queriedOffset"] = off;
    out["queriedOffsetHex"] = hexOffset(off);
    out["offsetInRegion"] = off - reg.romOffset;
    return out;
}

QJsonObject queryAgentXrefs(const QDir &root, const QByteArray &romBytes,
                            const QJsonObject &request) {
    if (romBytes.isEmpty())
        throw Error("xrefs requires a US Rev 0 input ROM");
    const bool hasName = request.contains("name") && !request["name"].toString().trimmed().isEmpty();
    const bool hasAddress = request.contains("address");
    if (hasName == hasAddress)
        throw Error("xrefs requires either name or address (with space ram or rom), not both");

    const QString direction = request.contains("direction") ? request["direction"].toString() : "both";
    if (!QStringList{"incoming", "outgoing", "both"}.contains(direction))
        throw Error("xrefs direction must be incoming, outgoing or both");

    const QString kind = request.contains("kind") ? request["kind"].toString() : "all";
    if (!QStringList{"all", "calls", "data", "pointers"}.contains(kind))
        throw Error("xrefs kind must be all, calls, data or pointers");

    const qint64 limitVal =
        request.contains("limit") ? agentUInt32(request["limit"], "limit") : 100;
    if (limitVal < 1 || limitVal > 200)
        throw Error("xrefs limit must be between 1 and 200");
    const int limit = int(limitVal);
    const qint64 size = request.contains("size") ? agentUInt32(request["size"], "size") : 4;
    if (size < 1 || size > 0x100000)
        throw Error("xrefs size must be between 1 and 1048576");

    const auto idx = AgentSymbolIndex::load(root);
    XrefTargetSpec spec;
    QString canonicalName;

    if (hasName) {
        const QString name = request["name"].toString().trimmed();
        spec.label = name;
        spec.symbolNamesLower.insert(name.toLower());
        if (const auto *target = idx->findTarget(name)) {
            canonicalName = target->canonicalName;
            for (const auto &r : target->ranges) {
                spec.targetRanges.append(r);
                spec.exactTargetRams.insert(r.ramAddress);
            }
        }
        for (int aIdx : idx->findAliasesByName(name)) {
            const auto &al = idx->aliases()[aIdx];
            if (canonicalName.isEmpty())
                canonicalName = al.name;
            spec.exactTargetRams.insert(al.ramAddress);
            spec.targetRanges.append(PlacedCodeRange{-1, al.ramAddress, 4, {}, true});
        }
        for (int regIdx : idx->findRegionsByName(name)) {
            const auto &reg = idx->regions()[regIdx];
            if (canonicalName.isEmpty())
                canonicalName = reg.name;
            for (const auto &pl : reg.placements) {
                spec.exactTargetRams.insert(pl.ramAddress);
                if (spec.targetRanges.isEmpty())
                    spec.targetRanges.append(pl);
            }
        }
        if (spec.targetRanges.isEmpty() && spec.exactTargetRams.isEmpty()) {
            for (const auto &v : idx->owners()) {
                const auto bindings = v.toObject()["bindings"].toObject();
                for (auto b = bindings.begin(); b != bindings.end(); ++b) {
                    if (b.key().compare(name, Qt::CaseInsensitive) != 0)
                        continue;
                    const quint32 boundAddr = quint32(b.value().toInteger());
                    if (!isRdramAddress(boundAddr))
                        continue;
                    const quint32 norm = normalizeKseg0(boundAddr);
                    if (canonicalName.isEmpty())
                        canonicalName = b.key();
                    if (!spec.exactTargetRams.contains(norm)) {
                        spec.exactTargetRams.insert(norm);
                        spec.targetRanges.append(PlacedCodeRange{-1, norm, 4, {}, false});
                    }
                }
            }
        }
        if (spec.targetRanges.isEmpty() && spec.exactTargetRams.isEmpty()) {
            static const QRegularExpression romFuncSym("^func_([0-9a-fA-F]{6,8})$",
                                                       QRegularExpression::CaseInsensitiveOption);
            const auto fm = romFuncSym.match(name);
            if (fm.hasMatch()) {
                bool ok = false;
                const qint64 romOff = fm.captured(1).toLongLong(&ok, 16);
                if (ok && romOff < 0x04000000LL && (romOff % 4) == 0) {
                    const int regIdx = idx->findRegionByRomOffset(romOff);
                    if (regIdx >= 0) {
                        const auto &reg = idx->regions()[regIdx];
                        const qint64 remSize =
                            std::max<qint64>(4, (reg.romOffset + reg.size) - romOff);
                        canonicalName = name;
                        for (const auto &pl : idx->placementsForRomRange(
                                 romOff, remSize, reg.kind == "code" && reg.processor.isEmpty())) {
                            spec.exactTargetRams.insert(pl.ramAddress);
                            spec.targetRanges.append(pl);
                        }
                    }
                }
            }
        }
        if (spec.targetRanges.isEmpty() && spec.exactTargetRams.isEmpty()) {
            static const QRegularExpression rdramSym(
                "^([DBg]|jtbl|rodata|func)_([8aA]0[0-7][0-9a-fA-F]{5})$");
            const auto m = rdramSym.match(name);
            if (m.hasMatch()) {
                bool ok = false;
                const quint32 norm = normalizeKseg0(m.captured(2).toUInt(&ok, 16));
                if (ok && isRdramAddress(norm)) {
                    canonicalName = name;
                    spec.exactTargetRams.insert(norm);
                    spec.targetRanges.append(PlacedCodeRange{-1, norm, 4, {}, false});
                }
            }
        }
        if (spec.targetRanges.isEmpty() && spec.exactTargetRams.isEmpty())
            throw Error("Unknown game symbol or unplaced region for xrefs: " + name);
        if (request.contains("size")) {
            // An explicit byte window starts at the named entry, even for a split proof.
            auto first = spec.targetRanges.first();
            first.size = size;
            spec.targetRanges = {first};
            spec.exactTargetRams = {first.ramAddress};
        }
    } else {
        const qint64 addr = agentUInt32(request["address"], "address");
        QString space = request["space"].toString();
        if (space.isEmpty() && isRdramAddress(quint32(addr)))
            space = "ram";
        if (space != "ram" && space != "rom")
            throw Error("xrefs address requires space ram or rom");
        if (space == "rom") {
            const int regIdx = idx->findRegionByRomOffset(addr);
            const bool isCode =
                regIdx >= 0 && idx->regions()[regIdx].kind == "code" &&
                idx->regions()[regIdx].processor.isEmpty();
            for (const auto &pl : idx->placementsForRomRange(addr, size, isCode)) {
                spec.targetRanges.append(pl);
                spec.exactTargetRams.insert(pl.ramAddress);
            }
            if (spec.targetRanges.isEmpty())
                throw Error("ROM offset has no known RAM placement in rom-index.json: " +
                            hexOffset(addr));
            canonicalName = idx->resolveCallerSymbol(
                addr, spec.targetRanges[0].ramAddress, spec.targetRanges[0].placement);
        } else {
            if (!isRdramAddress(quint32(addr)))
                throw Error("RAM address must be in KSEG0/KSEG1 RDRAM (0x80000000..0x807fffff): " +
                            hex32(addr));
            const quint32 norm = normalizeKseg0(quint32(addr));
            spec.exactTargetRams.insert(norm);
            // Discover any matching physical regions at this RAM address for outgoing disassembly.
            for (const auto &reg : idx->regions()) {
                for (const auto &pl : reg.placements) {
                    if (norm >= pl.ramAddress && norm < pl.ramAddress + quint32(pl.size)) {
                        const qint64 delta = qint64(norm - pl.ramAddress);
                        spec.targetRanges.append(PlacedCodeRange{
                            pl.romOffset + delta, norm, std::min<qint64>(size, pl.size - delta),
                            pl.placement, reg.kind == "code" && reg.processor.isEmpty()});
                    }
                }
            }
            if (spec.targetRanges.isEmpty())
                spec.targetRanges.append(PlacedCodeRange{-1, norm, size, {}, false});
            idx->resolveRamSymbol(norm, {}, false, &canonicalName);
        }
        spec.label = hex32(addr);
    }

    QJsonArray targetRangeJson;
    for (const auto &r : spec.targetRanges) {
        targetRangeJson.append(QJsonObject{{"romOffset", r.romOffset},
                                           {"romOffsetHex", r.romOffset >= 0 ? hexOffset(r.romOffset) : QString()},
                                           {"ramAddress", qint64(r.ramAddress)},
                                           {"ramAddressHex", hex32(r.ramAddress)},
                                           {"size", r.size},
                                           {"placement", r.placement},
                                           {"code", r.code}});
    }

    QJsonObject result{{"schemaVersion", 1},
                       {"target", spec.label},
                       {"canonicalName", canonicalName},
                       {"ranges", targetRangeJson},
                       {"direction", direction},
                       {"kind", kind},
                       {"limit", limit}};

    if (direction == "incoming" || direction == "both") {
        const bool wantCalls = (kind == "all" || kind == "calls");
        const bool wantData = (kind == "all" || kind == "data");
        const bool wantPointers = (kind == "all" || kind == "pointers");
        // For call scanning, only match exact entry addresses when size wasn't explicitly widened,
        // or match the target range for address queries.
        XrefTargetSpec callSpec = spec;
        if (hasName && !request.contains("size")) {
            callSpec.targetRanges.clear();
            for (const auto &r : spec.targetRanges)
                callSpec.targetRanges.append(
                    PlacedCodeRange{r.romOffset, r.ramAddress, 4, r.placement, r.code});
        }
        const auto scannedCalls =
            wantCalls ? scanRomXrefs(*idx, romBytes, callSpec, true, false, false, limit)
                      : ScannedXrefs{};
        const auto scannedData =
            (wantData || wantPointers)
                ? scanRomXrefs(*idx, romBytes, spec, false, wantData, wantPointers, limit)
                : ScannedXrefs{};

        result["incomingCalls"] = QJsonObject{
            {"total", scannedCalls.incomingCallTotal},
            {"truncated", scannedCalls.incomingCallTotal > scannedCalls.incomingCalls.size()},
            {"items", scannedCalls.incomingCalls}};
        result["incomingDataAccesses"] = QJsonObject{
            {"total", scannedData.incomingDataTotal},
            {"truncated", scannedData.incomingDataTotal > scannedData.incomingData.size()},
            {"items", scannedData.incomingData}};
        result["incomingDataPointers"] = QJsonObject{
            {"total", scannedData.incomingPointerTotal},
            {"truncated", scannedData.incomingPointerTotal > scannedData.incomingPointers.size()},
            {"items", scannedData.incomingPointers}};
    }

    if (direction == "outgoing" || direction == "both") {
        QJsonArray outgoingCalls, outgoingData;
        for (const auto &r : spec.targetRanges)
            collectOutgoingFromRange(*idx, romBytes, r, outgoingCalls, outgoingData, limit, kind);
        result["outgoingCalls"] = outgoingCalls;
        result["outgoingDataAccesses"] = outgoingData;
    }

    return result;
}

} // namespace lordly
