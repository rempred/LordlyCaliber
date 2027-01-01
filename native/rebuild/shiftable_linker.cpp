#include "rebuild/shiftable_internal.h"
#include "rebuild/accepted_rom.h"
#include "engine/rom.h"
#include "engine/shiftable_manifest.h"
#include <QDir>
#include <QThread>
#include <algorithm>
#include <utility>

namespace lordly::shift {
namespace {
QByteArray canonicalRetailBytes(const QByteArray &source, const QByteArray &expectedSha,
                                bool allowExportedSource) {
    if (source.size() < retailSize || Rom::fromBytes(source).revision() != 0)
        throw Error("Shiftable linking requires a US Rev 0 source ROM");
    if (source.size() == retailSize && sha256(source) == expectedSha)
        return source;
    const auto rom = Rom::fromBytes(source);
    QByteArray out = source;
    bool hasExportSignature = source.size() > retailSize ||
                              source.mid(0x27b0000, 4) == "OBSO" ||
                              source.mid(0x27a0000, 4) == "OBHS" ||
                              source.mid(0x27c5000, 4) == "LC05" ||
                              source.mid(0x27c5b00, 4) == "LC06";
    if (const auto manifest = ShiftableManifest::read(rom)) {
        ShiftableManifest::restoreShiftedWrites(out, *manifest);
        hasExportSignature = true;
    }
    if (!allowExportedSource && !hasExportSignature)
        throw Error("Shiftable linking requires the normalized US Rev 0 source ROM");
    if (out.size() > retailSize)
        out.truncate(retailSize);
    if (sha256(out) != expectedSha) {
        restoreAcceptedRomRange(out, 0, retailSize);
        out.replace(overflowBootCaveRom, overflowBootCaveSize, QByteArray(overflowBootCaveSize, 0));
    }
    return out;
}
QByteArray buildArenaInit4mbStub(quint32 ceiling) {
    const quint32 hi = (ceiling >> 16) & 0xFFFFU;
    const quint32 lo = ceiling & 0xFFFFU;
    const quint32 words[16] = {
        0x3C080000U | hi, // lui   $t0, hi16(ceiling)
        0x35080000U | lo, // ori   $t0, $t0, lo16(ceiling)
        0x0088482BU,      // sltu  $t1, $a0, $t0
        0x15200002U,      // bne   $t1, $zero, +0x18
        0x01044823U,      // subu  $t1, $t0, $a0
        0x00002821U,      // move  $a1, $zero
        0x0125502BU,      // sltu  $t2, $t1, $a1
        0x11400002U,      // beq   $t2, $zero, +0x28
        0x00000000U,      // nop
        0x01202821U,      // move  $a1, $t1
        0x27BDFFE0U,      // addiu $sp, $sp, -0x20
        0x0801C31AU,      // j     0x80070C68
        0xAFB20018U,      // sw    $s2, 0x18($sp)
        0x00000000U,      // nop
        0x00000000U,      // nop
        0x00000000U,      // nop
    };
    QByteArray out(64, 0);
    for (int i = 0; i < 16; ++i)
        put32(out, i * 4, words[i]);
    return out;
}
} // namespace

Build::Build(const QString &tools, const QByteArray &source, bool allowExportedSource)
    : retail(canonicalRetailBytes(source, cat.romSha256, allowExportedSource)), compiler(tools),
      placements(cat.retail) {
    pool_.setMaxThreadCount(std::clamp(QThread::idealThreadCount(), 1, 12));
    unclaimedWordIndex.reserve(4096);
    for (const auto &u : std::as_const(cat.unclaimedSpans)) {
        const quint32 firstOff = aligned(u.vramStart, 4U) - u.vramStart;
        for (quint32 i = firstOff; i + 4U <= u.bytes; i += 4U) {
            const quint32 romOff = u.romStart + i;
            if (romOff + 4U <= quint32(retail.size()))
                unclaimedWordIndex.append({u32(retail, romOff), romOff});
        }
    }
    std::sort(unclaimedWordIndex.begin(), unclaimedWordIndex.end());
}

QString Build::nextWorkSubdir() const {
    if (!workRoot_.isValid())
        throw Error("Cannot stage shiftable build workspace");
    const QString sub = workRoot_.path() + "/j" + QString::number(jobSeq_.fetch_add(1, std::memory_order_relaxed));
    if (!QDir().mkdir(sub))
        throw Error("Cannot create shiftable job directory");
    return sub;
}

std::optional<quint32> Build::findUnclaimedPointerInto(quint32 vramStart, quint32 vramEnd) const {
    auto it = std::lower_bound(
        unclaimedWordIndex.cbegin(), unclaimedWordIndex.cend(), QPair<quint32, quint32>{vramStart, 0U},
        [](const QPair<quint32, quint32> &e, const QPair<quint32, quint32> &k) { return e.first < k.first; });
    if (it == unclaimedWordIndex.cend() || it->first >= vramEnd)
        return std::nullopt;
    quint32 minRom = it->second;
    for (++it; it != unclaimedWordIndex.cend() && it->first < vramEnd; ++it)
        if (it->second < minRom) minRom = it->second;
    return minRom;
}

Addresses Build::waveCExternalForScope(const QString &scope) const {
    Addresses result;
    for (const auto &sym : externalSymbolOverrides) {
        if (!sym.coexistWithScope.isEmpty() && !cat.coexist(scope, sym.coexistWithScope))
            continue;
        result[sym.name] = sym.vram;
    }
    return result;
}

bool Build::isSupersedableByte(qsizetype romPos) const {
    return supersedableIndex.containsByte(romPos);
}

bool Build::isFixedRomWriteByte(qsizetype romPos) const {
    return fixedRomWriteIndex.containsByte(romPos);
}

bool Build::isUserPatchRange(qsizetype romStart, quint32 bytes) const {
    return userPatchIndex.overlapsRange(romStart, bytes);
}

bool Build::isProtectedLiveByte(qsizetype romPos) const {
    return protectedLiveIndex.containsByte(romPos);
}

bool Build::isProtectedLiveRange(qsizetype romStart, quint32 bytes) const {
    return protectedLiveIndex.overlapsRange(romStart, bytes);
}

bool Build::hasLiveModifiedRange(qsizetype romStart, quint32 bytes) const {
    return liveImage && liveModifiedNonSupersededIndex.overlapsRange(romStart, bytes);
}

void Build::checkEdits() {
    prepare(edits.keys(), false);
    callers = cat.reverseCallers;
    QMap<QString, QSet<QString>> removed;
    QMap<QString, QString> providers;
    for (auto i = cat.units.begin(); i != cat.units.end(); ++i) {
        auto definitions = names((*i)["definedGlobals"]);
        auto references = names((*i)["undefinedRefs"]);
        if (edits.contains(i.key())) {
            const Elf fresh(raw.value(i.key()));
            removed[i.key()] = definitions - fresh.defined;
            definitions = fresh.defined;
            for (const auto &sym : std::as_const(references)) callers[sym].remove(i.key());
            references = fresh.refs;
            for (const auto &sym : std::as_const(references)) callers[sym].insert(i.key());
            const auto bss = (*i)["bssContract"].toObject();
            for (const auto &v : bss["commonSymbols"].toArray()) {
                const auto spec = v.toObject();
                for (const auto &sym : fresh.symbols) {
                    if (sym.name != spec["symbol"].toString()) continue;
                    if (sym.section != "COMMON" || sym.size != number(spec["bytes"]) ||
                        sym.value != number(spec["align"]) || number(spec["vram"]) % sym.value)
                        throw Error("Changed COMMON size or alignment for " + sym.name);
                }
            }
        }
        for (const auto &sym : std::as_const(definitions)) {
            if (providers.contains(sym)) throw Error("Duplicate global " + sym);
            providers[sym] = i.key();
        }
        refs[i.key()] = references;
    }
    symbolProviders = providers;
    for (auto it = removed.cbegin(); it != removed.cend(); ++it) {
        const auto p = cat.units.value(it.key());
        const auto scope = p["scope"].toString();
        const auto aliases = p["aliases"].toObject();
        auto missing = it.value();
        for (auto a = aliases.begin(); a != aliases.end(); ++a)
            if (missing.contains(a->toObject()["symbol"].toString())) missing.insert(a.key());
        for (const auto &name : std::as_const(missing)) {
            if (cat.fixed.contains(name)) throw Error("Removed global used by early boot " + name);
            for (const auto &unit : callers.value(name)) {
                if (cat.coexist(cat.units.value(unit)["scope"].toString(), scope))
                    throw Error("Removed global " + name + " still has live caller " + unit);
            }
        }
    }
}

void Build::checkMoved() const {
    auto symbolOwner = cat.symbolOwners;
    for (const auto &out : outputs) {
        for (const auto &sym : out.symbols)
            if (sym.binding != "LOCAL")
                symbolOwner.insert(sym.name, out.scope.id);
    }
    for (const auto &out : outputs) {
        const auto &id = out.scope.id;
        if (out.moved.isEmpty() && out.scope.mode != "full-relink") continue;
        const auto r = cat.retail.value(id);
        if (const auto hit = findUnclaimedPointerInto(r.start, r.bssEnd))
            throw Error("Unrelocated ASM pointer at " + hex(*hit) + " into " + id);
        if (out.scope.mode != "full-relink") continue;
        Addresses defined;
        for (const auto &sym : out.symbols) defined.insert(sym.name, sym.vram);
        // Test actual linker assignments. A resident caller can legitimately import
        // a moved symbol belonging to a mutually exclusive overlay that shares the
        // same retail VRAM base as this scope.
        for (const auto &other : outputs) {
            if (!cat.coexist(other.scope.id, id)) continue;
            for (auto it = other.imports.begin(); it != other.imports.end(); ++it) {
                if (cat.boundaries.contains(it.key()) || defined.value(it.key()) == *it) continue;
                const auto ownerScope = symbolOwner.value(it.key());
                if (other.scope.id != id && !ownerScope.isEmpty() && ownerScope != id &&
                    !cat.coexist(ownerScope, id))
                    continue;
                if (*it >= out.scope.start && *it < out.scope.bssEnd)
                    throw Error("Fixed storage collision for " + it.key() + " in " + id);
            }
        }
    }
}

void Build::converge() {
    const QSet<QString> initialDirty = dirty;
    const int tierCount = require4mbOverflow ? int(std::size(overflow4mbTiers)) : 1;

    // 2-pass exact-sizing for 4 MiB tiers: link once at the largest headroom-valid tier
    // to measure exact overflow consumption, then re-link once at the tightest matching
    // 4 KiB tier (reusing noFullRelink decisions).
    int maxFitTier = 0;
    if (require4mbOverflow) {
        maxFitTier = -1;
        for (int t = 0; t < tierCount; ++t) {
            const quint32 tierSize = overflow4mbTiers[t];
            if (tierSize < active4mbCeiling - arenaFloor &&
                quint64(arenaFloor) + overflow4mbMinHeapHeadroom <= active4mbCeiling - tierSize) {
                maxFitTier = t;
            }
        }
        if (quint64(arenaFloor) + overflow4mbMinHeapHeadroom > active4mbCeiling) {
            throw Error(QString("4 MiB Stock N64 target has insufficient free Arena 0 heap headroom "
                                "(heap starts at %1, ceiling %2, heap needs %3 KiB). "
                                "Switch Target N64 Hardware to 8 MiB Expansion Pak or disable some features.")
                            .arg(hex(arenaFloor))
                            .arg(hex(active4mbCeiling))
                            .arg(overflow4mbMinHeapHeadroom / 1024U));
        }
    }

    struct PureScopeKey {
        QString id;
        quint32 start = 0;
        Addresses external;
        bool operator<(const PureScopeKey &o) const {
            if (id != o.id) return id < o.id;
            if (start != o.start) return start < o.start;
            return external < o.external;
        }
    };
    QMap<PureScopeKey, Output> pureInPlaceCache;

    QSet<QString> persistedNoFullRelink;
    OverflowTierFull exhaustedInfo;
    auto runTier = [&](int tier) -> bool {
        if (require4mbOverflow) {
            const quint32 tierSize = overflow4mbTiers[tier];
            const quint32 sliceBase = active4mbCeiling - tierSize;
            overflowIn4mb = true;
            activeOverflowRamBase = sliceBase;
            activeOverflowCodeLimit = active4mbCeiling;
            activeOverflowBssBase = active4mbCeiling;
            activeOverflowBssLimit = active4mbCeiling;
        } else {
            overflowIn4mb = false;
            activeOverflowRamBase = overflowRamBase;
            activeOverflowCodeLimit = overflowCodeLimit;
            activeOverflowBssBase = overflowBssBase;
            activeOverflowBssLimit = overflowBssLimit;
        }

        auto resetCursors = [&]() {
            overflowUsed = false;
            overflowCodePayload.clear();
            overflowCodeAllocs.clear();
            overflowBssAllocs.clear();
            if (overflowIn4mb) {
                overflowCodeCursor = activeOverflowRamBase + overflow4mbArenaStubBytes;
                overflowBssCursor = active4mbCeiling;
                overflowBssFloor = active4mbCeiling;
            } else {
                overflowCodeCursor = activeOverflowRamBase;
                overflowBssCursor = activeOverflowBssBase;
                overflowBssFloor = active4mbCeiling;
            }
        };

        QSet<QString> &noFullRelink = persistedNoFullRelink;
        try {
            for (int attempt = 0; attempt < 8; ++attempt) {
                dirty = initialDirty;
                outputs.clear();
                placements = cat.retail;
                resetCursors();
                bool restart = false;
                QMap<QString, Addresses> previousInputs;
                for (int pass = 0; pass < 8; ++pass) {
                    bool changed = false;
                    auto order = dirty.values();
                    std::sort(order.begin(), order.end(), [&](const QString &a, const QString &b) {
                        const auto x = cat.retail.value(a).start, y = cat.retail.value(b).start;
                        return x == y ? a < b : x < y;
                    });
                    // Order scopes that define new cross-scope global helpers ahead of their consumers.
                    QMap<QString, QSet<QString>> newDeps;
                    for (const auto &scopeId : std::as_const(order)) {
                        for (const auto &unit : cat.byScope.value(scopeId)) {
                            if (!edits.contains(unit)) continue;
                            for (const auto &sym : refs.value(unit)) {
                                if (cat.fallback.contains(sym)) continue;
                                const auto provUnit = symbolProviders.value(sym);
                                if (provUnit.isEmpty()) continue;
                                const auto provScope = cat.units.value(provUnit)["scope"].toString();
                                if (!provScope.isEmpty() && provScope != scopeId && dirty.contains(provScope))
                                    newDeps[scopeId].insert(provScope);
                            }
                        }
                    }
                    if (!newDeps.isEmpty()) {
                        for (int iter = 0; iter < order.size(); ++iter) {
                            bool swapped = false;
                            for (int i = 0; i < order.size(); ++i) {
                                const auto &deps = newDeps.value(order[i]);
                                for (int j = i + 1; j < order.size(); ++j) {
                                    if (deps.contains(order[j])) {
                                        const QString prov = order.takeAt(j);
                                        order.insert(i, prov);
                                        swapped = true;
                                        break;
                                    }
                                }
                                if (swapped) break;
                            }
                            if (!swapped) break;
                        }
                    }
                    for (const auto &id : std::as_const(order)) {
                        auto scope = cat.retail.value(id);
                        for (const auto &[a,b] : cat.overlayPairs)
                            if (id == b) scope.start = std::max(scope.start, predecessorEnd(placements.value(a), b));
                        Addresses external;
                        for (const auto &sym : std::as_const(rebindSymbolOverrides)) {
                            if (!sym.coexistWithScope.isEmpty() && !cat.coexist(id, sym.coexistWithScope))
                                continue;
                            for (const auto &unit : callers.value(sym.name)) {
                                if (cat.units.value(unit)["scope"] == id) {
                                    external[sym.name] = sym.vram;
                                    break;
                                }
                            }
                        }
                        for (auto it = outputs.cbegin(); it != outputs.cend(); ++it) {
                            if (!cat.coexist(id, it.key())) continue;
                            for (auto sym = it->moved.begin(); sym != it->moved.end(); ++sym) {
                                if (it.key() == id && it->scope.mode == "full-relink") continue;
                                for (const auto &unit : callers.value(sym.key())) {
                                    if (cat.units.value(unit)["scope"] == id) external[sym.key()] = sym.value();
                                }
                            }
                        }
                        if (outputs.contains(id) && placements.value(id).start == scope.start && previousInputs.value(id) == external)
                            continue;
                        auto banFullRelinkFeeders = [&]() -> bool {
                            if (!allowOverflowArena || external.isEmpty())
                                return false;
                            QSet<QString> roots;
                            for (auto it = outputs.cbegin(); it != outputs.cend(); ++it) {
                                if (it->scope.mode != "full-relink") continue;
                                for (auto sym = it->moved.cbegin(); sym != it->moved.cend(); ++sym) {
                                    if (external.contains(sym.key())) {
                                        roots.insert(it.key());
                                        break;
                                    }
                                }
                            }
                            bool bannedAny = false;
                            QStringList queue = roots.values();
                            QSet<QString> visited = roots;
                            while (!queue.isEmpty()) {
                                const QString cur = queue.takeFirst();
                                if (!noFullRelink.contains(cur)) {
                                    noFullRelink.insert(cur);
                                    bannedAny = true;
                                }
                                for (const auto &[a, b] : cat.overlayPairs) {
                                    if (b == cur && !visited.contains(a) &&
                                        outputs.value(a).scope.mode == "full-relink" &&
                                        predecessorEnd(placements.value(a), b) > cat.retail.value(b).start) {
                                        visited.insert(a);
                                        queue.append(a);
                                    }
                                }
                            }
                            return bannedAny;
                        };
                        Output next;
                        next.scope = scope;
                        bool inPlaceOk = false;
                        const PureScopeKey cacheKey{id, scope.start, external};
                        if (auto cit = pureInPlaceCache.constFind(cacheKey); cit != pureInPlaceCache.cend()) {
                            next = cit.value();
                            inPlaceOk = true;
                        } else {
                            try {
                                inPlaceOk = tryLinkScopeInPlace(next, external, false);
                            } catch (const Error &) {
                                if (banFullRelinkFeeders()) {
                                    restart = true;
                                    break;
                                }
                                throw;
                            }
                            if (inPlaceOk)
                                pureInPlaceCache.insert(cacheKey, next);
                        }
                        if (!inPlaceOk) {
                            const bool preferFullRelink =
                                !allowOverflowArena ||
                                (!noFullRelink.contains(id) && scope.overlayId >= 0 &&
                                 !fixedRamPinnedScopes.contains(id) && !fixedRomPinnedScopes.contains(id));
                            bool linkedFull = false;
                            if (preferFullRelink) {
                                try {
                                    next = {};
                                    next.scope = scope;
                                    auto combined = waveCExternalForScope(id);
                                    for (auto it = external.cbegin(); it != external.cend(); ++it)
                                        combined[it.key()] = it.value();
                                    linkModScope(next, combined);
                                    bool fits = true;
                                    if (allowOverflowArena) {
                                        if (next.scope.reservationEnd > number(cat.metadata.value(id)["vramCeiling"]))
                                            fits = false;
                                        for (auto it = next.moved.cbegin(); fits && it != next.moved.cend(); ++it)
                                            if (cat.fixed.contains(it.key())) fits = false;
                                        for (const auto &[a, b] : cat.slabPairs) {
                                            if (!fits) break;
                                            const auto low = (a == id) ? next.scope : placements.value(a);
                                            const auto high = (b == id) ? next.scope : placements.value(b);
                                            if (low.bssEnd > high.start) fits = false;
                                            if (cat.retail.value(a).reservationEnd >= cat.retail.value(b).bssEnd &&
                                                low.reservationEnd < high.bssEnd) fits = false;
                                        }
                                        for (const auto &[a, b] : cat.overlayPairs) {
                                            if (!fits) break;
                                            const quint32 pushedStart = predecessorEnd(next.scope, b);
                                            if (a == id && pushedStart > placements.value(b).start) {
                                                const auto rb = cat.retail.value(b);
                                                const quint32 bSpan = std::max(rb.reservationEnd, placements.value(b).reservationEnd) - rb.start;
                                                if (!cat.metadata.value(b)["shiftable"].toBool() ||
                                                    fixedRamPinnedScopes.contains(b) || fixedRomPinnedScopes.contains(b) ||
                                                    quint64(pushedStart) + bSpan > number(cat.metadata.value(b)["vramCeiling"]))
                                                    fits = false;
                                            }
                                        }
                                        if (fits) {
                                            const auto r = cat.retail.value(id);
                                            if (findUnclaimedPointerInto(r.start, r.bssEnd).has_value())
                                                fits = false;
                                        }
                                    }
                                    linkedFull = fits;
                                } catch (const Error &) {
                                    if (!allowOverflowArena) throw;
                                    linkedFull = false;
                                }
                            }
                            if (!linkedFull) {
                                if (allowOverflowArena && scope.start != cat.retail.value(id).start) {
                                    bool bannedAny = false;
                                    for (const auto &[a, b] : cat.overlayPairs) {
                                        if (b == id && predecessorEnd(placements.value(a), b) > cat.retail.value(id).start &&
                                            outputs.value(a).scope.mode == "full-relink" && !noFullRelink.contains(a)) {
                                            noFullRelink.insert(a);
                                            bannedAny = true;
                                        }
                                    }
                                    if (bannedAny) {
                                        restart = true;
                                        break;
                                    }
                                }
                                next = {};
                                next.scope = scope;
                                try {
                                    if (!tryLinkScopeInPlace(next, external, true))
                                        throw Error("Overflow arena linking failed for " + id);
                                } catch (const Error &) {
                                    if (banFullRelinkFeeders()) {
                                        restart = true;
                                        break;
                                    }
                                    throw;
                                }
                            }
                        }
                        for (auto it = next.moved.cbegin(); it != next.moved.cend(); ++it) {
                            if (cat.fixed.contains(it.key())) throw Error("Moved symbol referenced by early-boot-linear: " + it.key());
                            for (const auto &unit : callers.value(it.key())) {
                                const auto caller = cat.units.value(unit)["scope"].toString();
                                if (cat.coexist(caller, id)) dirty.insert(caller);
                            }
                        }
                        for (const auto &[a,b] : cat.overlayPairs)
                            if (a == id && predecessorEnd(next.scope,b) > placements.value(b).start) dirty.insert(b);
                        placements[id] = next.scope;
                        Addresses recordedInput = external;
                        if (next.scope.mode == "in-place") {
                            for (auto sym = next.moved.cbegin(); sym != next.moved.cend(); ++sym) {
                                for (const auto &unit : callers.value(sym.key())) {
                                    if (cat.units.value(unit)["scope"] == id) {
                                        recordedInput[sym.key()] = sym.value();
                                        break;
                                    }
                                }
                            }
                        }
                        previousInputs[id] = std::move(recordedInput);
                        outputs[id] = std::move(next);
                        changed = true;
                    }
                    if (restart) break;
                    if (!changed) {
                        if (allowOverflowArena) {
                            QStringList bad;
                            auto symbolOwner = cat.symbolOwners;
                            for (const auto &out : std::as_const(outputs))
                                for (const auto &sym : out.symbols)
                                    if (sym.binding != "LOCAL")
                                        symbolOwner.insert(sym.name, out.scope.id);
                            for (const auto &out : std::as_const(outputs)) {
                                if (out.scope.mode != "full-relink") continue;
                                const auto &id = out.scope.id;
                                Addresses defined;
                                for (const auto &sym : out.symbols) defined.insert(sym.name, sym.vram);
                                bool ok = true;
                                for (const auto &other : std::as_const(outputs)) {
                                    if (!ok || !cat.coexist(other.scope.id, id)) continue;
                                    for (auto it = other.imports.begin(); it != other.imports.end(); ++it) {
                                        if (cat.boundaries.contains(it.key()) || defined.value(it.key()) == *it) continue;
                                        const auto ownerScope = symbolOwner.value(it.key());
                                        if (other.scope.id != id && !ownerScope.isEmpty() && ownerScope != id &&
                                            !cat.coexist(ownerScope, id))
                                            continue;
                                        if (*it >= out.scope.start && *it < out.scope.bssEnd) {
                                            ok = false;
                                            break;
                                        }
                                    }
                                }
                                if (!ok) bad << id;
                            }
                            if (bad.isEmpty()) {
                                auto trial = placements;
                                quint64 simSize = std::max<quint64>(liveImage ? liveImage->size() : retailSize, retailSize);
                                for (const auto &out : std::as_const(outputs)) {
                                    if (out.scope.mode != "full-relink") continue;
                                    auto s = out.scope;
                                    const quint32 len = quint32(out.payload.size());
                                    if (len > s.romEnd - s.romStart && s.overlayId >= 0) {
                                        s.romStart = tailOffset(simSize, len);
                                        simSize = quint64(s.romStart) + len;
                                    }
                                    s.romEnd = s.romStart + len;
                                    trial[s.id] = s;
                                }
                                try {
                                    checkLayout(trial, expandedArenaDir);
                                } catch (const Error &) {
                                    for (const auto &out : std::as_const(outputs))
                                        if (out.scope.mode == "full-relink")
                                            bad << out.scope.id;
                                }
                            }
                            if (!bad.isEmpty()) {
                                for (const auto &id : std::as_const(bad))
                                    noFullRelink.insert(id);
                                restart = true;
                                break;
                            }
                        }
                        return true;
                    }
                }
                if (!restart)
                    throw Error("Shiftable link did not converge in eight passes");
            }
            throw Error("Shiftable link did not converge after overflow fallback retries");
        } catch (const OverflowTierFull &ex) {
            exhaustedInfo = ex;
            return false;
        }
    };

    if (!require4mbOverflow) {
        if (!runTier(0))
            throw Error("Overflow arena exhausted while linking " + exhaustedInfo.unit);
        return;
    }

    // Even a single page can be too much. Measure before rejecting a zero-spill link.
    if (!runTier(std::max(0, maxFitTier)) ||
        (maxFitTier < 0 && (!overflowCodePayload.isEmpty() || overflowBssFloor < active4mbCeiling))) {
        if (maxFitTier + 1 < tierCount) {
            throw Error(QString("4 MiB Stock N64 target has insufficient free Arena 0 heap headroom "
                                "(heap starts at %1, ceiling %2, slice needs >%3 KiB). "
                                "Switch Target N64 Hardware to 8 MiB Expansion Pak or disable some features.")
                            .arg(hex(arenaFloor))
                            .arg(hex(active4mbCeiling))
                            .arg(maxFitTier < 0 ? 0U : overflow4mbTiers[maxFitTier] / 1024U));
        }
        const quint32 usedBytes =
            (overflowCodeCursor - activeOverflowRamBase) + (active4mbCeiling - overflowBssFloor);
        QStringList allocSummary;
        for (auto it = overflowCodeAllocs.cbegin(); it != overflowCodeAllocs.cend(); ++it)
            allocSummary << QString("%1(%2B)").arg(it.key()).arg(it.value().second);
        throw Error(QString("Enabled code patches and bugfixes exceeded the %1 KiB 4 MiB Stock N64 overflow ceiling "
                            "(used %2 B, needed +%3 B for %4; allocs: %5). "
                            "Switch Target N64 Hardware to 8 MiB Expansion Pak in Rules and Balance -> Display and options, "
                            "or disable some code patches/bugfixes.")
                        .arg(overflow4mbTiers[tierCount - 1] / 1024U)
                        .arg(usedBytes)
                        .arg(exhaustedInfo.needed)
                        .arg(exhaustedInfo.unit, allocSummary.join(", ")));
    }
    if (overflowCodePayload.isEmpty() && overflowBssFloor == active4mbCeiling)
        return;

    const quint32 measuredBytes =
        (overflowCodeCursor - activeOverflowRamBase) + (active4mbCeiling - overflowBssFloor);
    int bestTier = 0;
    while (bestTier < maxFitTier && overflow4mbTiers[bestTier] < measuredBytes)
        ++bestTier;
    if (bestTier == maxFitTier)
        return;

    for (int t = bestTier; t <= maxFitTier; ++t) {
        if (runTier(t))
            return;
    }
    throw Error("4 MiB Stock N64 overflow tight-pack failed unexpectedly");
}

ShiftableLinkResult Build::run(QByteArray &image, const QVector<ShiftableOverride> &overrides,
                               const ShiftableFeatureConstraints &features, bool finalizeChecksum,
                               const ShiftableProgressCallback &progressCallback,
                               bool validateOutput) {
    if (image.size() < retailSize || image.size() > maxRom) throw Error("Invalid live image size or 64 MiB overflow");
    liveImage = &image;
    progress = progressCallback;
    externalSymbolOverrides = features.externalSymbols;
    rebindSymbolOverrides = features.rebindExternalSymbols;
    for (const auto &sym : std::as_const(rebindSymbolOverrides))
        externalSymbolOverrides.append(sym);
    supersedableRanges = features.supersedableFixedWrites;
    fixedRomWriteRanges = features.fixedRomWrites;
    userPatchRanges = features.userPatchRanges;
    supersedableIndex = RangeIndex::fromRanges(supersedableRanges);
    fixedRomWriteIndex = RangeIndex::fromRanges(fixedRomWriteRanges);
    userPatchIndex = RangeIndex::fromRanges(userPatchRanges);
    {
        const qsizetype common = std::min(retail.size(), image.size());
        QVector<ExportRange> liveDiffs;
        if (common > 0) {
            auto rawDiffs = RomWriter::changedRanges(retail, image);
            for (auto r : rawDiffs) {
                if (r.begin >= common) continue;
                r.end = std::min(r.end, common);
                if (r.end > r.begin) liveDiffs.append(r);
            }
        }
        liveModifiedNonSupersededIndex = RangeIndex::fromRanges(
            RomWriter::subtractRanges(liveDiffs, supersedableIndex.ranges));
        QVector<ExportRange> protSource = liveDiffs;
        for (auto r : std::as_const(fixedRomWriteIndex.ranges)) {
            if (r.begin < 0) r.begin = 0;
            if (r.end > r.begin) protSource.append(r);
        }
        protectedLiveIndex = RangeIndex::fromRanges(
            RomWriter::subtractRanges(protSource, supersedableIndex.ranges));
    }
    headerOverrides = features.headerOverrides;
    allowOverflowArena = features.allowOverflowArena;
    require4mbOverflow = features.require4mbOverflow;
    arenaFloor = std::max(0x80243DB0U, features.arenaFloor);
    active4mbCeiling = features.arenaCeiling ? features.arenaCeiling : overflow4mbCeiling;
    if (require4mbOverflow &&
        (active4mbCeiling > overflow4mbCeiling || active4mbCeiling <= arenaFloor ||
         (active4mbCeiling & 0xFFFU) != 0))
        throw Error("Invalid 4 MiB Arena 0 ceiling " + hex(active4mbCeiling));
    expandedArenaDir = features.expandedArenaDirectory;
    fixedRamPinnedScopes.clear();
    fixedRamPinnedRanges.clear();
    fixedRomPinnedScopes.clear();
    for (const auto &b : features.fixedRamBindings) {
        fixedRamPinnedScopes.insert(b.scope);
        fixedRamPinnedRanges[b.scope].append({b.vram, b.bytes});
    }
    for (auto it = cat.retail.cbegin(); it != cat.retail.cend(); ++it) {
        if (it->romEnd > it->romStart &&
            isProtectedLiveRange(qsizetype(it->romStart), it->romEnd - it->romStart))
            fixedRomPinnedScopes.insert(it.key());
    }
    overflowCodeCursor = overflowRamBase;
    overflowBssCursor = overflowBssBase;
    overflowCodePayload.clear();
    auto admit = [&](const QString &id) {
        if (!cat.metadata.value(id)["shiftable"].toBool()) throw Error("Fixed or unknown placement " + id);
        dirty.insert(id);
    };
    for (const auto &edit : overrides) {
        if (!edit.forceScope.isEmpty()) {
            admit(edit.forceScope);
            forced.insert(edit.forceScope);
        }
        if (edit.unit.isEmpty() && !edit.forceScope.isEmpty()) continue;
        const auto p = cat.units.value(edit.unit);
        if (p.isEmpty() || edits.contains(edit.unit) || edit.source.isEmpty() || edit.source.contains('\0') ||
            edit.expectedSourceSha256.toUpper() != p["sourceSha256"].toString().toLatin1())
            throw Error("Invalid or stale shiftable source override " + edit.unit);
        admit(p["scope"].toString());
        edits[edit.unit] = edit.source;
    }
    for (const auto &sym : std::as_const(rebindSymbolOverrides)) {
        for (const auto &unit : cat.reverseCallers.value(sym.name)) {
            const auto scopeId = cat.units.value(unit)["scope"].toString();
            if (scopeId.isEmpty() || !cat.metadata.value(scopeId)["shiftable"].toBool())
                continue;
            if (!sym.coexistWithScope.isEmpty() && !cat.coexist(scopeId, sym.coexistWithScope))
                continue;
            admit(scopeId);
        }
    }
    const auto requested = dirty;
    if (!dirty.isEmpty()) {
        compiler.authenticate();
        checkEdits();
        // Pre-batch all guaranteed in-place unedited callers for rebindSymbolOverrides
        // in one parallel prepare() pass instead of serializing 1-2 units per scope.
        if (!rebindSymbolOverrides.isEmpty()) {
            QSet<QString> editedScopes;
            for (auto it = edits.cbegin(); it != edits.cend(); ++it)
                editedScopes.insert(cat.unitScope.value(it.key()));
            QStringList initialCallers;
            QSet<QString> seenCaller;
            for (const auto &sym : std::as_const(rebindSymbolOverrides)) {
                for (const auto &unit : callers.value(sym.name)) {
                    if (edits.contains(unit) || seenCaller.contains(unit)) continue;
                    const QString sc = cat.unitScope.value(unit);
                    if (sc.isEmpty() || !dirty.contains(sc) || forced.contains(sc)) continue;
                    if (!sym.coexistWithScope.isEmpty() && !cat.coexist(sc, sym.coexistWithScope)) continue;
                    const bool guaranteedInPlace =
                        !editedScopes.contains(sc) || cat.retail.value(sc).overlayId < 0 ||
                        fixedRamPinnedScopes.contains(sc) || fixedRomPinnedScopes.contains(sc);
                    if (guaranteedInPlace) {
                        seenCaller.insert(unit);
                        initialCallers.append(unit);
                    }
                }
            }
            if (!initialCallers.isEmpty())
                prepare(initialCallers, true);
        }
        converge();
    }

    ShiftableLinkResult result;
    auto &layout = result.layout;
    layout.fingerprint = cat.fingerprint;
    layout.expandedArenaDirectory = features.expandedArenaDirectory;
    quint64 size = image.size();
    for (auto &out : outputs) {
        auto &s = out.scope;
        const auto retailScope = cat.retail.value(s.id);
        if (!requested.contains(s.id)) result.cascadedScopes << s.id;
        for (const auto &skipped : std::as_const(out.skippedWaveCSymbols))
            if (!result.skippedWaveCSymbols.contains(skipped))
                result.skippedWaveCSymbols.append(skipped);
        QSet<QString> movedSyms;
        for (auto mi = out.moved.cbegin(); mi != out.moved.cend(); ++mi)
            movedSyms.insert(mi.key());
        for (const auto &sym : std::as_const(out.symbols))
            if (sym.section == ".text" && sym.retailVram && sym.vram != sym.retailVram)
                movedSyms.insert(sym.name);
        for (const auto &sym : std::as_const(out.overflowSymbols))
            if (sym.retailVram && sym.vram != sym.retailVram)
                movedSyms.insert(sym.name);
        result.movedSymbolCounts[s.id] = int(movedSyms.size());
        if (s.mode == "full-relink") {
            const auto length = quint32(out.payload.size());
            if (length > s.romEnd - s.romStart && s.overlayId >= 0) {
                result.invalidatedRetailSpans.append({s.romStart,s.romEnd});
                s.romStart = tailOffset(size, length);
                if (s.romStart > size) result.writes.append({quint32(size), QByteArray(s.romStart - size, char(-1))});
                size = quint64(s.romStart) + length;
                result.relocatedToTail[s.id] = s.romStart;
            }
            s.romEnd = s.romStart + length;
            result.writes.append({s.romStart,out.payload});
            if (s.overlayId >= 0) {
                result.updatedDescriptors.insert(s.overlayId, s.descriptor());
                result.writes.append({quint32(0x387c0 + s.overlayId * 40), s.descriptor()});
            }
        } else {
            for (const auto &w : std::as_const(out.writes)) {
                if (w.offset < retailScope.romStart || w.offset + w.bytes.size() > retailScope.romEnd)
                    throw Error("In-place write outside retail DMA slot");
                result.writes.append(w);
            }
        }
        placements[s.id] = s;
        QVector<ExportRange> outWriteSpans;
        if (s.mode == "in-place") {
            outWriteSpans.reserve(out.writes.size());
            for (const auto &w : std::as_const(out.writes))
                if (!w.bytes.isEmpty())
                    outWriteSpans.append({qsizetype(w.offset), qsizetype(w.offset) + w.bytes.size()});
        }
        const RangeIndex outWriteIndex = RangeIndex::fromRanges(std::move(outWriteSpans));
        for (auto it = out.words.cbegin(); it != out.words.cend(); ++it) {
            if (it.key() < s.start || quint64(it.key()) + 4 > s.dataEnd) throw Error("Relocation outside DMA range");
            const quint32 romAt = s.romStart + (it.key() - s.start);
            if (s.mode == "in-place" && !outWriteIndex.overlapsRange(qsizetype(romAt), 4U)) continue;
            layout.relocationWords[romAt] = *it;
        }
        for (auto sym : std::as_const(out.symbols)) {
            // In-place scopes emit minimal changed-span writes; only register symbols
            // that actually moved or overlap emitted writes so untouched sibling functions
            // owned by other features remain uncontested during ROM readback validation.
            if (s.mode == "in-place") {
                if (sym.section != ".bss") {
                    const quint32 symRom = s.romStart + (sym.vram - s.start);
                    if (sym.vram == sym.retailVram && !outWriteIndex.overlapsRange(qsizetype(symRom), sym.size)) continue;
                }
            }
            if (sym.section != ".bss") sym.romOffset = s.romStart + (sym.vram - s.start);
            if (!sym.producer.isEmpty() && producerHashes.contains(sym.producer))
                layout.producerSha256[sym.producer] = producerHashes.value(sym.producer);
            layout.symbols.append(sym);
        }
    }
    const quint32 ovfBssBase = overflowIn4mb ? overflowBssFloor : activeOverflowBssBase;
    const quint32 ovfBssBytes =
        overflowIn4mb ? (active4mbCeiling - overflowBssFloor) : (overflowBssCursor - activeOverflowBssBase);
    const bool hasOverflowBss = ovfBssBytes > 0U;
    if (overflowUsed && (!overflowCodePayload.isEmpty() || hasOverflowBss)) {
        if (overflowIn4mb) {
            if (u32(retail, resourceArenaInitRom) != 0x27BDFFE0U ||
                u32(retail, resourceArenaInitRom + 4) != 0xAFB20018U)
                throw Error("Unexpected retail prologue at resource_arena_init (z64 0x1060)");
            if (overflowCodePayload.size() < qsizetype(overflow4mbArenaStubBytes))
                overflowCodePayload.resize(qsizetype(overflow4mbArenaStubBytes), 0);
            overflowCodePayload.replace(0, qsizetype(overflow4mbArenaStubBytes),
                                        buildArenaInit4mbStub(activeOverflowRamBase));
        }
        const quint32 ovfBytes = quint32(aligned(overflowCodePayload.size(), 16));
        quint32 ovfRomStart = 0U;
        if (ovfBytes) {
            overflowCodePayload.resize(qsizetype(ovfBytes), 0);
            ovfRomStart = tailOffset(size, ovfBytes);
            if (ovfRomStart > size)
                result.writes.append({quint32(size), QByteArray(ovfRomStart - size, char(-1))});
            result.writes.append({ovfRomStart, overflowCodePayload});
            size = quint64(ovfRomStart) + ovfBytes;
        }

        // Verify the early-boot cave is empty in retail and chain the cold-boot heap init call.
        if (retail.mid(overflowBootCaveRom, overflowBootCaveSize) != QByteArray(overflowBootCaveSize, 0))
            throw Error("Early-boot overflow loader cave is not empty in retail ROM");
        const quint32 prevJal = u32(image, overflowBootHookRom);
        if ((prevJal >> 26) != 3U)
            throw Error("Unexpected cold-boot hook instruction at z64 0x25A8");
        const quint32 chainedTarget = 0x80000000U | ((prevJal & 0x03FFFFFFU) << 2);

        const QString dmaLoad = ovfBytes
            ? QString("lc_raw_dma_read(%1U, (void *)%2U, %3U);").arg(ovfRomStart).arg(activeOverflowRamBase).arg(ovfBytes)
            : QString();
        const QString icacheInval = ovfBytes
            ? QString("lc_inval_icache((void *)%1U, %2U);").arg(activeOverflowRamBase).arg(ovfBytes)
            : QString();
        const QString bssClear = ovfBssBytes
            ? QString("lc_bzero((void *)%1U, %2U);").arg(ovfBssBase).arg(ovfBssBytes)
            : QString();
        const QByteArray loaderSource = (overflowIn4mb
            ? QString(
                "typedef unsigned int u32;\n"
                "void lc_raw_dma_read(u32, void *, u32);\n"
                "void lc_bzero(void *, u32);\n"
                "void lc_inval_icache(void *, u32);\n"
                "void lc_orig_boot(u32, u32);\n"
                "void lc_boot_overflow(u32 start, u32 size) {\n"
                "    %1\n"
                "    %2\n"
                "    %3\n"
                "    lc_orig_boot(start, size);\n"
                "}\n")
            : QString(
                "typedef unsigned int u32;\n"
                "void lc_raw_dma_read(u32, void *, u32);\n"
                "void lc_bzero(void *, u32);\n"
                "void lc_inval_icache(void *, u32);\n"
                "void lc_orig_boot(u32, u32);\n"
                "void lc_boot_overflow(u32 start, u32 size) {\n"
                "    if (*(volatile u32 *)0x80000318U >= 0x800000U) {\n"
                "        %1\n"
                "        %2\n"
                "        %3\n"
                "    }\n"
                "    lc_orig_boot(start, size);\n"
                "}\n"))
            .arg(dmaLoad, bssClear, icacheInval)
            .toLatin1();
        QTemporaryDir loaderDir;
        if (!loaderDir.isValid()) throw Error("Cannot stage overflow boot loader");
        const auto loaderMod = compiler.compileModule(
            loaderSource, loaderDir.path(), "shiftable_overflow_boot", overflowBootCaveRam, {},
            {{"lc_raw_dma_read", 0x8009da50U},
             {"lc_bzero", 0x80093380U},
             {"lc_inval_icache", 0x800900c0U},
             {"lc_orig_boot", chainedTarget}});
        if (loaderMod.entries.value("lc_boot_overflow") != overflowBootCaveRam ||
            quint32(loaderMod.bytes.size()) > overflowBootCaveSize)
            throw Error("Overflow boot loader exceeded its early-boot cave (" +
                        QString::number(loaderMod.bytes.size()) + " > " +
                        QString::number(overflowBootCaveSize) + " bytes)");
        QByteArray caveBytes = loaderMod.bytes;
        caveBytes.append(QByteArray(overflowBootCaveSize - caveBytes.size(), 0));
        result.writes.append({overflowBootCaveRom, caveBytes});

        QByteArray hookWord(4, 0);
        const quint32 newJal = 0x0C000000U | ((overflowBootCaveRam >> 2) & 0x03FFFFFFU);
        put32(hookWord, 0, newJal);
        result.writes.append({overflowBootHookRom, hookWord});

        if (overflowIn4mb) {
            QByteArray arenaJump(8, 0);
            put32(arenaJump, 0, 0x08000000U | ((activeOverflowRamBase >> 2) & 0x03FFFFFFU));
            put32(arenaJump, 4, 0U);
            result.writes.append({resourceArenaInitRom, arenaJump});
        }

        layout.overflow = {activeOverflowRamBase, ovfRomStart, ovfBytes ? (ovfRomStart + ovfBytes) : 0U,
                           ovfBssBase, ovfBssBytes, overflowBootCaveRom,
                           overflowBootHookRom, chainedTarget,
                           ovfBytes ? sha256(overflowCodePayload) : QByteArray(),
                           overflowIn4mb ? resourceArenaInitRom : 0U};
        for (const auto &out : std::as_const(outputs)) {
            for (auto sym : std::as_const(out.overflowSymbols)) {
                if (sym.section != ".bss")
                    sym.romOffset = ovfRomStart + (sym.vram - activeOverflowRamBase);
                if (!sym.producer.isEmpty() && producerHashes.contains(sym.producer))
                    layout.producerSha256[sym.producer] = producerHashes.value(sym.producer);
                layout.symbols.append(sym);
            }
        }
    }
    layout.scopes = placements;
    checkLayout(placements, features.expandedArenaDirectory);
    checkFeatures(features, result);
    checkMoved();
    result.skippedWaveCSymbols.sort();
    for (const auto &span : std::as_const(result.invalidatedRetailSpans)) {
        if (span.end > span.begin && isProtectedLiveRange(span.begin, quint32(span.end - span.begin)))
            throw Error("Live ROM conflict in abandoned retail overlay slot " + hex(quint32(span.begin)));
    }
    {
        QVector<ExportRange> spans;
        spans.reserve(result.writes.size());
        for (const auto &write : std::as_const(result.writes)) {
            if (write.bytes.isEmpty()) continue;
            spans.append({qsizetype(write.offset), qsizetype(write.offset) + write.bytes.size()});
        }
        std::sort(spans.begin(), spans.end(),
                  [](ExportRange a, ExportRange b) { return a.begin == b.begin ? a.end < b.end : a.begin < b.begin; });
        for (int i = 1; i < spans.size(); ++i) {
            if (spans[i - 1].end > spans[i].begin)
                throw Error("Overlapping shiftable ROM writes at " + hex(quint32(spans[i].begin)));
        }
    }
    QByteArray candidate = image;
    candidate.resize(qsizetype(size), char(-1));
    for (const auto &write : std::as_const(result.writes)) {
        const auto end = write.offset + write.bytes.size();
        if (end > candidate.size())
            throw Error("Live ROM conflict at " + hex(write.offset));
        if (write.offset < retailSize) {
            const auto checkEnd = std::min<qsizetype>(end, retailSize);
            if (const auto hit = protectedLiveIndex.firstOverlapByte(qsizetype(write.offset), checkEnd))
                throw Error("Live ROM conflict at " + hex(quint32(*hit)));
        }
        candidate.replace(write.offset, write.bytes.size(), write.bytes);
    }
    if (finalizeChecksum) Rom::updateChecksum(candidate);
    if (candidate.mid(16,8) != image.mid(16,8)) result.writes.append({16,candidate.mid(16,8)});
    if (validateOutput) {
        layout.candidateSha256 = sha256(candidate);
        validateShiftedRomImage(candidate, layout, &layout.candidateSha256);
    }
    result.cacheHits = compiler.reusedUnits();
    result.cacheMisses = compiler.compiledUnits();
    image = std::move(candidate);
    return result;
}
} // namespace lordly::shift

namespace lordly {
ShiftableLinkResult ShiftableLinker::link(const QByteArray &normalizedRetail, QByteArray &image,
                                         const QVector<ShiftableOverride> &edits,
                                         const ShiftableFeatureConstraints &constraints, bool finalizeChecksum,
                                         const ShiftableProgressCallback &progress, bool validateOutput) const {
    return shift::Build(toolsRoot_, normalizedRetail, constraints.allowOverflowArena)
        .run(image, edits, constraints, finalizeChecksum, progress, validateOutput);
}
} // namespace lordly
