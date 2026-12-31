#include "engine/portal_spawner.h"
#include "engine/shiftable_manifest.h"
#include "engine/squad_members.h"
#include <QJsonArray>
#include <QMap>
#include <algorithm>
#include <cmath>

namespace lordly {

namespace {
QByteArray defaultPortalSquadBytes() {
    // 1 Knight (class 5) at front-center (cell 2), level offset 0.
    QByteArray sq(35, 0);
    put8(sq, 0, 5);
    put8(sq, 1, 0);
    put8(sq, 6, 2);
    return sq;
}

QJsonObject waveToJson(const PortalWave &w) {
    return {
        {"squad", QString::fromLatin1(w.squad.toHex())},
        {"alignment", int(w.alignment)},
        {"strategy", int(w.strategy)},
        {"supplyPolicy", int(w.supplyPolicy)},
        {"dropItemId", int(w.dropItemId)},
        {"esetNodeId", int(w.esetNodeId)},
    };
}

PortalWave waveFromJson(const QJsonObject &o) {
    PortalWave w;
    const auto sHex = o["squad"].toString().toLatin1();
    const auto sBytes = QByteArray::fromHex(sHex);
    if (sBytes.size() != 35 || sBytes.toHex() != sHex.toLower())
        throw Error("Invalid saved portal wave squad bytes");
    w.squad = sBytes;
    w.alignment = quint8(std::clamp(o["alignment"].toInt(80), 0, 255));
    w.strategy = quint8(std::clamp(o["strategy"].toInt(2), 0, 255));
    w.supplyPolicy = quint8(std::clamp(o["supplyPolicy"].toInt(4), 0, 255));
    w.dropItemId = quint16(std::clamp(o["dropItemId"].toInt(0), 0, 65535));
    w.esetNodeId = quint8(std::clamp(o["esetNodeId"].toInt(4), 0, 255));
    return w;
}

QJsonObject portalToJson(const ScenarioPortal &p) {
    QJsonArray wArr;
    for (const auto &w : p.waves)
        wArr.append(waveToJson(w));
    return {
        {"scenarioKey", p.scenarioKey},
        {"name", p.name},
        {"mapX", int(p.mapX)},
        {"mapZ", int(p.mapZ)},
        {"facing", int(p.facing)},
        {"triggerHourMask", int(p.triggerHourMask & 0x00FFFFFFU)},
        {"maxActiveEnemies", int(p.maxActiveEnemies)},
        {"maxTotalSpawns", int(p.maxTotalSpawns)},
        {"warpEffect", p.warpEffect},
        {"place3dPortal", p.place3dPortal},
        {"startCondition", int(p.startCondition)},
        {"startParam", int(p.startParam)},
        {"stopCondition", int(p.stopCondition)},
        {"stopParam", int(p.stopParam)},
        {"routeMode", int(p.routeMode)},
        {"moveMode", int(p.moveMode)},
        {"idleMode", int(p.idleMode)},
        {"targetSite", int(p.targetSite)},
        {"targetX", int(p.targetX)},
        {"targetZ", int(p.targetZ)},
        {"routeEsetNode", int(p.routeEsetNode)},
        {"waves", wArr},
    };
}

ScenarioPortal portalFromJson(const QJsonObject &o) {
    ScenarioPortal p;
    p.scenarioKey = o["scenarioKey"].toInt(-1);
    p.name = o["name"].toString();
    p.mapX = quint8(std::clamp(o["mapX"].toInt(128), 0, 255));
    p.mapZ = quint8(std::clamp(o["mapZ"].toInt(128), 0, 255));
    p.facing = quint8(std::clamp(o["facing"].toInt(8), 1, 8));
    if (o.contains("triggerHourMask")) {
        p.triggerHourMask = quint32(o["triggerHourMask"].toInteger(0)) & 0x00FFFFFFU;
    } else if (o.contains("triggerHours") && o["triggerHours"].isArray()) {
        // Legacy v2 project compatibility: convert 4-slot triggerHours array into 24-bit mask.
        p.triggerHourMask = 0;
        for (const auto &hv : o["triggerHours"].toArray()) {
            const int h = hv.toInt(-1);
            if (h >= 0 && h < 24)
                p.triggerHourMask |= (1U << h);
        }
    } else {
        throw Error("Portal schedule requires triggerHourMask or triggerHours");
    }
    p.maxActiveEnemies = quint8(std::clamp(o["maxActiveEnemies"].toInt(15), 1, 30));
    p.maxTotalSpawns = quint8(std::clamp(o["maxTotalSpawns"].toInt(0), 0, 255));
    p.warpEffect = o["warpEffect"].toBool(true);
    p.place3dPortal = o["place3dPortal"].toBool(p.scenarioKey != 54);
    const int sc = o["startCondition"].toInt(0);
    if (sc < 0 || sc > int(PortalStartCondition::StoryFlagSet))
        throw Error("Invalid portal start condition");
    p.startCondition = static_cast<PortalStartCondition>(sc);
    p.startParam = quint16(std::clamp(o["startParam"].toInt(0), 0, 65535));
    const int st = o["stopCondition"].toInt(0);
    if (st < 0 || st > int(PortalStopCondition::UnitDefeated))
        throw Error("Invalid portal stop condition");
    p.stopCondition = static_cast<PortalStopCondition>(st);
    p.stopParam = quint16(std::clamp(o["stopParam"].toInt(0), 0, 65535));
    const int rm = o["routeMode"].toInt(0);
    if (rm < 0 || rm > int(PortalRouteMode::EsetNode))
        throw Error("Invalid portal route mode");
    p.routeMode = static_cast<PortalRouteMode>(rm);
    p.moveMode = quint8(std::clamp(o["moveMode"].toInt(0), 0, 2));
    p.idleMode = quint8(std::clamp(o["idleMode"].toInt(0), 0, 2));
    p.targetSite = quint8(std::clamp(o["targetSite"].toInt(0), 0, 19));
    p.targetX = quint8(std::clamp(o["targetX"].toInt(128), 0, 255));
    p.targetZ = quint8(std::clamp(o["targetZ"].toInt(128), 0, 255));
    p.routeEsetNode = quint8(std::clamp(o["routeEsetNode"].toInt(4), 0, 255));
    const auto wArr = o["waves"].toArray();
    if (wArr.isEmpty() || wArr.size() > 65535)
        throw Error("Each portal must have at least one wave");
    for (const auto &wv : wArr)
        p.waves.append(waveFromJson(wv.toObject()));
    return p;
}

bool isSingleRetailKey54Pair(const QVector<ScenarioPortal> &portals) {
    if (portals.size() != 2)
        return false;
    quint32 usedHours = 0;
    for (int pi = 0; pi < 2; ++pi) {
        const auto &p = portals[pi];
        const auto hrs = p.activeTriggerHours();
        if (p.scenarioKey != 54 || p.waves.size() != 2 || p.warpEffect || p.place3dPortal ||
            p.maxActiveEnemies != 15 || p.maxTotalSpawns != 0 ||
            p.startCondition != PortalStartCondition::None ||
            p.stopCondition != PortalStopCondition::None ||
            p.routeMode != PortalRouteMode::EsetNode ||
            hrs.size() != 2 || (usedHours & p.triggerHourMask) != 0U) {
            return false;
        }
        usedHours |= p.triggerHourMask;
        for (const auto &w : p.waves) {
            if (w.dropItemId > 255)
                return false;
        }
    }
    return true;
}

void countSquadRosterNeeds(const QByteArray &squad, int &needChars, int &needSoldiers) {
    needChars = 1;
    needSoldiers = 0;
    const quint8 c2 = u8(squad, 7);
    if (c2 != 0) {
        for (int k = 13; k <= 15; ++k) {
            if (u8(squad, k) != 0) {
                if (c2 == 1)
                    ++needSoldiers;
                else
                    ++needChars;
            }
        }
    }
    const quint8 c3 = u8(squad, 16);
    if (c3 != 0) {
        for (int k = 22; k <= 24; ++k) {
            if (u8(squad, k) != 0) {
                if (c3 == 1)
                    ++needSoldiers;
                else
                    ++needChars;
            }
        }
    }
}
} // namespace

void PortalSpawner::validateRow(const PortalSpawnRow &row, const ClassData &classes) {
    if (row.squad.size() != 35)
        throw Error("Portal squad template must be 35 bytes");
    const auto members = squadMembers(row.squad);
    if (members.isEmpty())
        throw Error("Each portal wave requires at least one squad member");
    for (const auto &m : members) {
        if (m.classId < 1 || m.classId >= classes.entries().size())
            throw Error("Portal squad member refers to an unavailable class");
    }
    if (classes.entries()[members.first().classId].fieldSpriteSlot == 0)
        throw Error("Portal wave leader class has no stage-map field sprite; choose a leader-capable class or assign a field sprite in Classes");
    validateSquadFormation(members, classes);
}

void PortalSpawner::validateHours(const std::array<int, legacyWaveCount> &hours) {
    for (int h : hours) {
        if (h < 0 || h > 23)
            throw Error("Portal spawn trigger hours must be between 0 and 23");
    }
}

void PortalSpawner::validatePortal(const ScenarioPortal &portal, const ClassData &classes) {
    if (portal.scenarioKey < 1 || portal.scenarioKey >= romDirectoryEntries)
        throw Error("Portal scenario key must be between 1 and 132");
    if (portal.facing < 1 || portal.facing > 8)
        throw Error("Portal facing must be between 1 and 8");
    if (portal.maxActiveEnemies < 1 || portal.maxActiveEnemies > 30)
        throw Error("Portal active enemy cap must be between 1 and 30");
    if ((portal.triggerHourMask & 0x00FFFFFFU) == 0U)
        throw Error("Each portal needs at least one active trigger hour");
    if (portal.startCondition == PortalStartCondition::StoryFlagSet && portal.startParam >= 768)
        throw Error("Portal start condition flag must be 0 to 767");
    if (portal.stopCondition == PortalStopCondition::StoryFlagSet && portal.stopParam >= 768)
        throw Error("Portal stop condition flag must be 0 to 767");
    if (portal.stopCondition == PortalStopCondition::SiteLiberated && portal.stopParam >= 20)
        throw Error("Portal stop condition site must be 0 to 19");
    if (portal.stopCondition == PortalStopCondition::UnitDefeated && portal.stopParam >= 60)
        throw Error("Portal stop condition unit must be 0 to 59");
    if (portal.waves.isEmpty() || portal.waves.size() > 65535)
        throw Error("Each portal requires at least one wave");
    for (const auto &w : portal.waves) {
        PortalSpawnRow tmp;
        tmp.squad = w.squad;
        validateRow(tmp, classes);
    }
}

ScenarioPortal PortalSpawner::defaultPortal(int scenarioKey, quint8 x, quint8 z,
                                            const QString &name, bool editable3d) {
    ScenarioPortal p;
    p.scenarioKey = scenarioKey;
    p.name = name.isEmpty() ? QStringLiteral("Portal") : name;
    p.mapX = x;
    p.mapZ = z;
    p.facing = 8;
    p.triggerHourMask = ScenarioPortal::defaultHourMask;
    p.maxActiveEnemies = 15;
    p.maxTotalSpawns = 0;
    p.warpEffect = true;
    p.place3dPortal = editable3d && scenarioKey != 54;
    p.routeMode = PortalRouteMode::PlayerHq;
    p.moveMode = 0;
    p.idleMode = 1;
    PortalWave w;
    w.squad = defaultPortalSquadBytes();
    w.alignment = 80;
    w.strategy = 2;
    w.supplyPolicy = 4;
    w.dropItemId = 0;
    w.esetNodeId = 4;
    p.waves.append(w);
    return p;
}

QVector<ScenarioPortal> PortalSpawner::buildRetailKey54Portals(
    const std::array<PortalSpawnRow, legacyWaveCount> &rows,
    const std::array<int, legacyWaveCount> &hours) {
    QVector<ScenarioPortal> out;
    out.reserve(2);
    for (int pi = 0; pi < 2; ++pi) {
        const auto &r0 = rows[pi];
        const auto &r1 = rows[pi + 2];
        ScenarioPortal p;
        p.scenarioKey = 54;
        p.name = pi == 0 ? QStringLiteral("West Portal") : QStringLiteral("East Portal");
        p.mapX = r0.placement[4];
        p.mapZ = r0.placement[5];
        p.facing = std::clamp<quint8>(r0.placement[6], 1, 8);
        p.triggerHourMask = ScenarioPortal::hoursMask({hours[pi], hours[pi + 2]});
        p.maxActiveEnemies = 15;
        p.maxTotalSpawns = 0;
        p.warpEffect = false;
        p.place3dPortal = false;
        p.routeMode = PortalRouteMode::EsetNode;
        p.moveMode = 0;
        p.idleMode = 0;
        p.routeEsetNode = r0.placement[2];
        for (const auto *r : {&r0, &r1}) {
            PortalWave w;
            w.squad = r->squad;
            w.alignment = r->placement[0];
            w.strategy = r->placement[1];
            w.esetNodeId = r->placement[2];
            w.supplyPolicy = r->placement[3];
            w.dropItemId = r->placement[7];
            p.waves.append(w);
        }
        out.append(p);
    }
    return out;
}

void PortalSpawner::syncPortalsFromKey54Legacy() {
    const auto rebuilt = buildRetailKey54Portals(rows_, hours_);
    QVector<ScenarioPortal> next;
    next.append(rebuilt[0]);
    next.append(rebuilt[1]);
    for (const auto &p : portals_) {
        if (p.scenarioKey != 54)
            next.append(p);
    }
    portals_ = std::move(next);
}

void PortalSpawner::syncKey54LegacyFromPortals() {
    if (!isSingleRetailKey54Pair(portals_))
        return;
    for (int pi = 0; pi < 2; ++pi) {
        const auto &p = portals_[pi];
        const auto hrs = p.activeTriggerHours();
        hours_[pi] = hrs[0];
        hours_[pi + 2] = hrs[1];
        for (int wi = 0; wi < 2; ++wi) {
            const int rowIdx = pi + wi * 2;
            const auto &w = p.waves[wi];
            rows_[rowIdx].placement = {w.alignment, w.strategy, w.esetNodeId, w.supplyPolicy,
                                       p.mapX,      p.mapZ,     p.facing,     quint8(w.dropItemId)};
            rows_[rowIdx].squad = w.squad;
        }
    }
}

PortalSpawner PortalSpawner::load(const Rom &rom) {
    rom.requireSupported();
    if (rom.revision() != 0)
        throw Error("Portal Spawner editing requires US Rev 0");
    PortalSpawner result;
    const auto manifest = ShiftableManifest::read(rom);
    QByteArray cleanBytes;
    const QByteArray *source = &rom.bytes();
    if (manifest && manifest->shiftedScopes.contains("ovl_07")) {
        cleanBytes = rom.bytes();
        ShiftableManifest::restoreShiftedWrites(cleanBytes, *manifest);
        source = &cleanBytes;
    }
    for (int i = 0; i < legacyWaveCount; ++i) {
        for (int b = 0; b < 8; ++b)
            result.retailRows_[i].placement[b] = u8(*source, placementRomOffset + i * 8 + b);
        result.retailRows_[i].squad = source->mid(templateRomOffset + i * 35, 35);
    }
    result.originalRows_ = result.retailRows_;
    result.originalHours_ = defaultHours;
    result.rows_ = result.originalRows_;
    result.hours_ = result.originalHours_;
    result.retailPortals_ = buildRetailKey54Portals(result.retailRows_, defaultHours);
    result.portals_ = result.retailPortals_;
    result.originalPortals_ = result.retailPortals_;
    if (manifest && !manifest->portalSpawner.isEmpty()) {
        const auto classes = ClassData::load(rom);
        result.apply(manifest->portalSpawner, classes);
        result.originalRows_ = result.rows_;
        result.originalHours_ = result.hours_;
        result.originalPortals_ = result.portals_;
    }
    return result;
}

QVector<int> PortalSpawner::portalIndicesForScenario(int scenarioKey) const {
    QVector<int> out;
    for (int i = 0; i < portals_.size(); ++i) {
        if (portals_[i].scenarioKey == scenarioKey)
            out.append(i);
    }
    return out;
}

int PortalSpawner::portalCountForScenario(int scenarioKey) const {
    int count = 0;
    for (const auto &p : portals_)
        if (p.scenarioKey == scenarioKey)
            ++count;
    return count;
}

int PortalSpawner::addPortal(const ScenarioPortal &portal, const ClassData &classes) {
    validatePortal(portal, classes);
    portals_.append(portal);
    if (portal.scenarioKey == 54)
        forceGeneralizedKey54_ = true;
    syncKey54LegacyFromPortals();
    return int(portals_.size()) - 1;
}

void PortalSpawner::setPortal(int index, const ScenarioPortal &portal, const ClassData &classes) {
    if (index < 0 || index >= portals_.size())
        throw Error("Choose a valid portal spawner");
    validatePortal(portal, classes);
    portals_[index] = portal;
    if (portal.scenarioKey == 54 && !isSingleRetailKey54Pair(portals_))
        forceGeneralizedKey54_ = true;
    syncKey54LegacyFromPortals();
}

void PortalSpawner::removePortal(int index) {
    if (index < 0 || index >= portals_.size())
        throw Error("Choose a valid portal spawner");
    const bool wasKey54 = portals_[index].scenarioKey == 54;
    portals_.removeAt(index);
    if (wasKey54)
        forceGeneralizedKey54_ = true;
    syncKey54LegacyFromPortals();
}

void PortalSpawner::restoreScenario(int scenarioKey) {
    QVector<ScenarioPortal> next;
    for (const auto &p : portals_) {
        if (p.scenarioKey != scenarioKey)
            next.append(p);
    }
    for (const auto &p : originalPortals_) {
        if (p.scenarioKey == scenarioKey)
            next.append(p);
    }
    portals_ = std::move(next);
    if (scenarioKey == 54) {
        rows_ = originalRows_;
        hours_ = originalHours_;
        forceGeneralizedKey54_ = false;
    }
    syncKey54LegacyFromPortals();
}

void PortalSpawner::setRow(int index, const PortalSpawnRow &row, const ClassData &classes) {
    if (index < 0 || index >= legacyWaveCount)
        throw Error("Choose portal wave 1 through 4");
    validateRow(row, classes);
    rows_[index] = row;
    // Keep portals_ aligned when Key 54 still has its 2 retail slots.
    if (portalCountForScenario(54) == 2) {
        const auto indices = portalIndicesForScenario(54);
        const int pi = index % 2;
        const int wi = index / 2;
        auto &p = portals_[indices[pi]];
        if (wi < p.waves.size()) {
            if (wi == 0) {
                p.mapX = row.placement[4];
                p.mapZ = row.placement[5];
                p.facing = std::clamp<quint8>(row.placement[6], 1, 8);
            }
            p.waves[wi].alignment = row.placement[0];
            p.waves[wi].strategy = row.placement[1];
            p.waves[wi].esetNodeId = row.placement[2];
            p.waves[wi].supplyPolicy = row.placement[3];
            p.waves[wi].dropItemId = row.placement[7];
            p.waves[wi].squad = row.squad;
        }
    }
}

void PortalSpawner::setHours(const std::array<int, legacyWaveCount> &hours) {
    validateHours(hours);
    hours_ = hours;
    if (portalCountForScenario(54) == 2) {
        const auto indices = portalIndicesForScenario(54);
        portals_[indices[0]].triggerHourMask = ScenarioPortal::hoursMask({hours[0], hours[2]});
        portals_[indices[1]].triggerHourMask = ScenarioPortal::hoursMask({hours[1], hours[3]});
    }
}

void PortalSpawner::restore() {
    rows_ = originalRows_;
    hours_ = originalHours_;
    portals_ = originalPortals_;
    forceGeneralizedKey54_ = false;
}

bool PortalSpawner::modified() const {
    return portals_ != originalPortals_ || rows_ != originalRows_ || hours_ != originalHours_;
}

bool PortalSpawner::scenarioModified(int scenarioKey) const {
    QVector<ScenarioPortal> cur, orig;
    for (const auto &p : portals_)
        if (p.scenarioKey == scenarioKey)
            cur.append(p);
    for (const auto &p : originalPortals_)
        if (p.scenarioKey == scenarioKey)
            orig.append(p);
    if (cur != orig)
        return true;
    return scenarioKey == 54 && (rows_ != originalRows_ || hours_ != originalHours_);
}

bool PortalSpawner::isRetailDefault() const {
    return portals_ == retailPortals_ && rows_ == retailRows_ && hours_ == defaultHours;
}

bool PortalSpawner::isRetailKey54Only() const {
    if (isRetailDefault())
        return false;
    if (forceGeneralizedKey54_)
        return false;
    for (const auto &p : portals_) {
        if (p.scenarioKey != 54)
            return false;
    }
    return isSingleRetailKey54Pair(portals_);
}

bool PortalSpawner::key54UsesGeneralizedRuntime() const {
    QVector<ScenarioPortal> cur54;
    for (const auto &p : portals_)
        if (p.scenarioKey == 54)
            cur54.append(p);
    if (cur54 == retailPortals_ && rows_ == retailRows_ && hours_ == defaultHours)
        return false;
    return !isSingleRetailKey54Pair(cur54) || forceGeneralizedKey54_;
}

bool PortalSpawner::needsGeneralizedRuntime() const {
    if (isRetailDefault() || isRetailKey54Only())
        return false;
    return true;
}

bool PortalSpawner::hasActiveGeneralizedPortals() const {
    if (!needsGeneralizedRuntime())
        return false;
    const bool overrideKey54 = key54UsesGeneralizedRuntime();
    for (const auto &sp : portals_) {
        if (sp.scenarioKey == 54 && !overrideKey54)
            continue;
        return true;
    }
    return false;
}

int PortalSpawner::maxActivePortalsInAnyScenario() const {
    if (!needsGeneralizedRuntime())
        return 0;
    const bool overrideKey54 = key54UsesGeneralizedRuntime();
    QMap<int, int> counts;
    int best = 0;
    for (const auto &sp : portals_) {
        if (sp.scenarioKey == 54 && !overrideKey54)
            continue;
        best = std::max(best, ++counts[sp.scenarioKey]);
    }
    return best;
}

bool PortalSpawner::usesCustomStoryFlags() const {
    for (const auto &p : portals_) {
        if (p.startCondition == PortalStartCondition::StoryFlagSet && p.startParam >= 256)
            return true;
        if (p.stopCondition == PortalStopCondition::StoryFlagSet && p.stopParam >= 256)
            return true;
    }
    return false;
}

QByteArray PortalSpawner::buildRomTable() const {
    if (!hasActiveGeneralizedPortals())
        return {};
    const bool overrideKey54 = key54UsesGeneralizedRuntime();
    QMap<int, QVector<const ScenarioPortal *>> byScenario;
    for (const auto &sp : portals_) {
        if (sp.scenarioKey == 54 && !overrideKey54)
            continue;
        if (sp.scenarioKey < 1 || sp.scenarioKey >= romDirectoryEntries)
            throw Error("Portal scenario key is outside the ROM portal directory");
        byScenario[sp.scenarioKey].append(&sp);
    }
    if (byScenario.isEmpty())
        return {};

    // Layout (all sections and records 16-byte aligned for direct N64 PI DMA):
    //   [0 .. 133*16) : LcPortalStageDir[133] (16 bytes each)
    //   Per active scenario:
    //     LcPortalDef[portal_count] (32 bytes each)
    //     LcPortalWave[total_stage_waves] (48 bytes each)
    QByteArray blob(romDirectoryEntries * 16, 0);
    for (auto it = byScenario.cbegin(); it != byScenario.cend(); ++it) {
        const int key = it.key();
        const auto &scPortals = it.value();
        if (scPortals.size() > 65535)
            throw Error("Single scenario exceeds 65,535 portal spawners");

        const quint32 portalsRel = quint32(blob.size());
        quint32 stageHourMask = 0;
        quint32 stageWaves = 0;
        QByteArray waveBytes;

        for (const auto *sp : scPortals) {
            if (sp->waves.isEmpty() || sp->waves.size() > 65535)
                throw Error("Portal wave count must be between 1 and 65,535");
            if (stageWaves + quint32(sp->waves.size()) > 65535U)
                throw Error("Scenario exceeds 65,535 total portal waves");
            const quint16 firstWave = quint16(stageWaves);
            stageHourMask |= (sp->triggerHourMask & 0x00FFFFFFU);

            QByteArray def(32, 0);
            put32(def, 0, sp->triggerHourMask & 0x00FFFFFFU);
            put16(def, 4, sp->startParam);
            put16(def, 6, sp->stopParam);
            put16(def, 8, quint16(sp->waves.size()));
            put16(def, 10, firstWave);
            put8(def, 12, sp->mapX);
            put8(def, 13, sp->mapZ);
            put8(def, 14, sp->facing);
            put8(def, 15, sp->maxActiveEnemies);
            put8(def, 16, sp->maxTotalSpawns);
            put8(def, 17, sp->warpEffect ? 1 : 0);
            put8(def, 18, quint8(sp->startCondition));
            put8(def, 19, quint8(sp->stopCondition));
            put8(def, 20, quint8(sp->routeMode));
            put8(def, 21, sp->moveMode);
            put8(def, 22, sp->idleMode);
            put8(def, 23, sp->targetSite);
            put8(def, 24, sp->targetX);
            put8(def, 25, sp->targetZ);
            blob.append(def);

            for (const auto &w : sp->waves) {
                int needChars = 1, needSoldiers = 0;
                countSquadRosterNeeds(w.squad, needChars, needSoldiers);
                QByteArray wb(48, 0);
                wb.replace(0, 35, w.squad);
                put8(wb, 35, w.alignment);
                put8(wb, 36, w.strategy);
                put8(wb, 37, w.supplyPolicy);
                put8(wb, 38, w.esetNodeId);
                put8(wb, 39, quint8(needChars));
                put8(wb, 40, quint8(needSoldiers));
                put8(wb, 41, 0);
                put16(wb, 42, w.dropItemId);
                waveBytes.append(wb);
                ++stageWaves;
            }
        }

        const quint32 wavesRel = quint32(blob.size());
        blob.append(waveBytes);

        const int dirOff = key * 16;
        put32(blob, dirOff + 0, portalsRel);
        put32(blob, dirOff + 4, wavesRel);
        put32(blob, dirOff + 8, stageHourMask);
        put16(blob, dirOff + 12, quint16(scPortals.size()));
        put16(blob, dirOff + 14, 0);
    }
    return blob;
}

QJsonObject PortalSpawner::json() const {
    if (isRetailDefault() || isRetailKey54Only()) {
        QJsonArray rowArray;
        for (int i = 0; i < legacyWaveCount; ++i) {
            QByteArray pl(8, 0);
            for (int b = 0; b < 8; ++b)
                pl[b] = char(rows_[i].placement[b]);
            rowArray.append(QJsonObject{
                {"placement", QString::fromLatin1(pl.toHex())},
                {"squad", QString::fromLatin1(rows_[i].squad.toHex())}});
        }
        QJsonArray hourArray;
        for (int h : hours_)
            hourArray.append(h);
        return {{"version", 1}, {"hours", hourArray}, {"waves", rowArray}};
    }
    QJsonArray portalArr;
    for (const auto &p : portals_)
        portalArr.append(portalToJson(p));
    return {{"version", 2}, {"portals", portalArr}};
}

void PortalSpawner::apply(const QJsonObject &value, const ClassData &classes) {
    const int ver = value["version"].toInt(0);
    if (ver == 1) {
        if (!value["hours"].isArray() || !value["waves"].isArray())
            throw Error("Invalid saved portal spawner data");
        const auto hourArr = value["hours"].toArray();
        const auto waveArr = value["waves"].toArray();
        if (hourArr.size() != legacyWaveCount || waveArr.size() != legacyWaveCount)
            throw Error("Portal spawner requires exactly 4 trigger hours and 4 waves");
        std::array<int, legacyWaveCount> nextHours{};
        for (int i = 0; i < legacyWaveCount; ++i) {
            const double d = hourArr[i].toDouble(-1);
            if (!hourArr[i].isDouble() || d != std::floor(d))
                throw Error("Invalid portal trigger hour");
            nextHours[i] = int(d);
        }
        validateHours(nextHours);
        std::array<PortalSpawnRow, legacyWaveCount> nextRows{};
        for (int i = 0; i < legacyWaveCount; ++i) {
            const auto obj = waveArr[i].toObject();
            const auto pHex = obj["placement"].toString().toLatin1();
            const auto sHex = obj["squad"].toString().toLatin1();
            const auto pBytes = QByteArray::fromHex(pHex);
            const auto sBytes = QByteArray::fromHex(sHex);
            if (pBytes.size() != 8 || pBytes.toHex() != pHex.toLower() ||
                sBytes.size() != 35 || sBytes.toHex() != sHex.toLower())
                throw Error("Invalid saved portal wave bytes");
            for (int b = 0; b < 8; ++b)
                nextRows[i].placement[b] = quint8(pBytes[b]);
            nextRows[i].squad = sBytes;
            validateRow(nextRows[i], classes);
        }
        hours_ = nextHours;
        rows_ = nextRows;
        portals_ = buildRetailKey54Portals(rows_, hours_);
        forceGeneralizedKey54_ = false;
        return;
    }
    if (ver == 2) {
        if (!value["portals"].isArray())
            throw Error("Invalid saved v2 portal spawner data");
        const auto arr = value["portals"].toArray();
        QVector<ScenarioPortal> nextPortals;
        for (const auto &v : arr) {
            auto p = portalFromJson(v.toObject());
            validatePortal(p, classes);
            nextPortals.append(std::move(p));
        }
        portals_ = std::move(nextPortals);
        rows_ = retailRows_;
        hours_ = defaultHours;
        forceGeneralizedKey54_ = !isSingleRetailKey54Pair(portals_);
        syncKey54LegacyFromPortals();
        return;
    }
    throw Error("Unsupported saved portal spawner version");
}

} // namespace lordly
