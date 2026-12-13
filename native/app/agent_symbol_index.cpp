#include "app/agent_symbol_index.h"
#include "app/agent_common.h"
#include "engine/rom.h"
#include <QJsonDocument>
#include <QMutex>
#include <QMutexLocker>
#include <algorithm>

namespace lordly {
const AgentOwnership &AgentSymbolIndex::ownership() const { return *ownership_; }
const QJsonObject &AgentSymbolIndex::romIndexDoc() const { return ownership_->index; }
const QJsonArray &AgentSymbolIndex::owners() const { return ownership_->owners; }
const QVector<PlacementSpan> &AgentSymbolIndex::placements() const { return placements_; }
const QVector<IndexedRegion> &AgentSymbolIndex::regions() const { return regions_; }
const QVector<IndexedAlias> &AgentSymbolIndex::aliases() const { return aliases_; }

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
    idx->ownership_ = AgentOwnership::load(root, AgentOwnership::Symbols);
    const auto &imports = idx->ownership().imports;

    for (const auto &v : idx->romIndexDoc()["placements"].toArray()) {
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
    const auto rawRegions = idx->romIndexDoc()["regions"].toArray();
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
        reg.placements = idx->placementsForRomRange(reg.romOffset, reg.size,
                                                    reg.kind == "code" && reg.processor.isEmpty());
        const int regIdx = idx->regions_.size();
        idx->regions_.append(reg);
        idx->regionsByLower_.insert(reg.name.toLower(), regIdx);
        if (!reg.assembly.isEmpty())
            idx->regionByAssembly_.insert(reg.assembly.toLower(), regIdx);
        idx->regionByRomStart_.insert(reg.romOffset, regIdx);
    }

    const auto &ownerBySourcePath = idx->ownership().ownerBySourcePath;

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

    auto resolvePartPlacement = [&](qint64 romStart, qint64 size, quint32 address,
                                    bool code) -> PlacedCodeRange {
        return PlacedCodeRange{romStart, address, size,
                               idx->placementForRange(romStart, size, address), code};
    };

    // Index all accepted C targets with exact per-function ranges.
    for (int i = 0; i < idx->owners().size(); ++i) {
        const auto owner = idx->owners()[i].toObject();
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
                RamCandidate cand{label, pPlacement, pStart, pAddr, quint32(pAddr + quint32(pSize)),
                                  true,  false,      false};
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
                    idx->regions_[it.value()].ownerSymbol =
                        p["symbol"].toString(owner["name"].toString());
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
                    target.ranges.append(
                        resolvePartPlacement(r["start"].toInteger(), r["size"].toInteger(),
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
                            romStart, bytes, quint32(part["address"].toInteger()), true));
                    }
                }
            }

            if (target.ranges.isEmpty()) {
                // Fallback when single-target or library-imports.json is unavailable.
                if (targets.size() == 1) {
                    for (const auto &pv : parts) {
                        const auto p = pv.toObject();
                        if (p["code"].toInt() != 0)
                            target.ranges.append(
                                resolvePartPlacement(p["start"].toInteger(), p["size"].toInteger(),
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
                            p["start"].toInteger(), p["size"].toInteger(),
                            quint32(p["address"].toInteger()), p["code"].toInt() != 0));
                    }
                }
            }

            idx->targetsByLower_.insert(lower, target);
            for (const auto &r : target.ranges) {
                if (target.entryScope == "exact") {
                    RamCandidate cand{sym,
                                      r.placement,
                                      r.romOffset,
                                      r.ramAddress,
                                      quint32(r.ramAddress + quint32(r.size)),
                                      true,
                                      false,
                                      true};
                    idx->exactRam_.insert(r.ramAddress, cand);
                    idx->spanRam_.append(cand);
                }
            }
        }
    }

    // Index interior helper functions from library-imports.json (e.g. static/shared-section
    // helpers).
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
                RamCandidate cand{canonical,
                                  r.placement,
                                  r.romOffset,
                                  r.ramAddress,
                                  quint32(r.ramAddress + quint32(r.size)),
                                  true,
                                  false,
                                  true};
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
        if (!alias.isEmpty() && !idx->targetsByLower_.contains(alias) &&
            idx->targetsByLower_.contains(it.key()))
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
            RamCandidate cand{reg.name,
                              pl.placement,
                              reg.romOffset,
                              pl.ramAddress,
                              quint32(pl.ramAddress + quint32(pl.size)),
                              false,
                              false,
                              isCode};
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
        agent_knowledge::collectAliases(doc.isArray() ? QJsonValue(doc.array())
                                                      : QJsonValue(doc.object()),
                                        path, {}, idx->aliases_);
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
            out.append(PlacedCodeRange{romOffset,
                                       quint32(p.ramStart + quint32(romOffset - p.romStart)), size,
                                       p.name, code});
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

    // 2. For data/effective-address accesses, resolve struct/array field offsets inside known data
    // spans.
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
} // namespace lordly
