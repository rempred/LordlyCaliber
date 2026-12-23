#include "engine/portal_spawner.h"
#include "engine/shiftable_manifest.h"
#include "engine/squad_members.h"
#include <QJsonArray>
#include <algorithm>
#include <cmath>

namespace lordly {

namespace {
bool isValidHour(int h) { return h == -1 || (h >= 0 && h <= 23); }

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
    QJsonArray hArr;
    for (int h : p.triggerHours)
        hArr.append(h);
    QJsonArray wArr;
    for (const auto &w : p.waves)
        wArr.append(waveToJson(w));
    return {
        {"scenarioKey", p.scenarioKey},
        {"name", p.name},
        {"mapX", int(p.mapX)},
        {"mapZ", int(p.mapZ)},
        {"facing", int(p.facing)},
        {"triggerHours", hArr},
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
    const auto hArr = o["triggerHours"].toArray();
    if (hArr.size() != 4)
        throw Error("Portal triggerHours must contain 4 entries");
    for (int i = 0; i < 4; ++i)
        p.triggerHours[i] = hArr[i].toInt(-1);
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
    if (wArr.isEmpty() || wArr.size() > PortalSpawner::waveCount)
        throw Error("Each portal must have 1 to 4 waves");
    for (const auto &wv : wArr)
        p.waves.append(waveFromJson(wv.toObject()));
    return p;
}

bool isSingleRetailKey54Pair(const QVector<ScenarioPortal> &portals) {
    if (portals.size() != 2)
        return false;
    for (int pi = 0; pi < 2; ++pi) {
        const auto &p = portals[pi];
        if (p.scenarioKey != 54 || p.waves.size() != 2 || p.warpEffect || p.place3dPortal ||
            p.maxActiveEnemies != 15 || p.maxTotalSpawns != 0 ||
            p.startCondition != PortalStartCondition::None ||
            p.stopCondition != PortalStopCondition::None ||
            p.routeMode != PortalRouteMode::EsetNode ||
            p.triggerHours[0] < 0 || p.triggerHours[1] < 0 ||
            p.triggerHours[2] != -1 || p.triggerHours[3] != -1) {
            return false;
        }
        for (const auto &w : p.waves) {
            if (w.dropItemId > 255)
                return false;
        }
    }
    return true;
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
    validateSquadFormation(members, classes);
}

void PortalSpawner::validateHours(const std::array<int, waveCount> &hours) {
    for (int h : hours) {
        if (h < 0 || h > 23)
            throw Error("Portal spawn trigger hours must be between 0 and 23");
    }
}

void PortalSpawner::validatePortal(const ScenarioPortal &portal, const ClassData &classes) {
    if (portal.scenarioKey < 1 || portal.scenarioKey > 66)
        throw Error("Portal scenario key must be between 1 and 66");
    if (portal.facing < 1 || portal.facing > 8)
        throw Error("Portal facing must be between 1 and 8");
    if (portal.maxActiveEnemies < 1 || portal.maxActiveEnemies > 30)
        throw Error("Portal active enemy cap must be between 1 and 30");
    bool hasAnyHour = false;
    for (int h : portal.triggerHours) {
        if (!isValidHour(h))
            throw Error("Portal trigger hours must be -1 (unused) or 0 to 23");
        if (h >= 0)
            hasAnyHour = true;
    }
    if (!hasAnyHour)
        throw Error("Each portal needs at least one active trigger hour");
    if (portal.startCondition == PortalStartCondition::StoryFlagSet && portal.startParam >= 768)
        throw Error("Portal start condition flag must be 0 to 767");
    if (portal.stopCondition == PortalStopCondition::StoryFlagSet && portal.stopParam >= 768)
        throw Error("Portal stop condition flag must be 0 to 767");
    if (portal.stopCondition == PortalStopCondition::SiteLiberated && portal.stopParam >= 20)
        throw Error("Portal stop condition site must be 0 to 19");
    if (portal.stopCondition == PortalStopCondition::UnitDefeated && portal.stopParam >= 60)
        throw Error("Portal stop condition unit must be 0 to 59");
    if (portal.waves.isEmpty() || portal.waves.size() > waveCount)
        throw Error("Each portal requires 1 to 4 waves");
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
    p.triggerHours = {3, 9, 15, 21};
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
    const std::array<PortalSpawnRow, waveCount> &rows,
    const std::array<int, waveCount> &hours) {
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
        p.triggerHours = {hours[pi], hours[pi + 2], -1, -1};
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
        hours_[pi] = p.triggerHours[0];
        hours_[pi + 2] = p.triggerHours[1];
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
    for (int i = 0; i < waveCount; ++i) {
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
    if (portals_.size() >= maxTotalPortals)
        throw Error("Campaign limit of 16 portal spawners reached");
    if (portalCountForScenario(portal.scenarioKey) >= maxPortalsPerScenario)
        throw Error("This scenario already has the maximum of 4 portal spawners");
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
    if (portal.scenarioKey != portals_[index].scenarioKey &&
        portalCountForScenario(portal.scenarioKey) >= maxPortalsPerScenario)
        throw Error("Target scenario already has 4 portal spawners");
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
    if (index < 0 || index >= waveCount)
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

void PortalSpawner::setHours(const std::array<int, waveCount> &hours) {
    validateHours(hours);
    hours_ = hours;
    if (portalCountForScenario(54) == 2) {
        const auto indices = portalIndicesForScenario(54);
        portals_[indices[0]].triggerHours = {hours[0], hours[2], -1, -1};
        portals_[indices[1]].triggerHours = {hours[1], hours[3], -1, -1};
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
    // Check if there are zero non-Key-54 portals AND Key 54 still fits the 2-portal retail shape
    // (or only rows_/hours_ were edited via the v1 API).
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

bool PortalSpawner::usesCustomStoryFlags() const {
    for (const auto &p : portals_) {
        if (p.startCondition == PortalStartCondition::StoryFlagSet && p.startParam >= 256)
            return true;
        if (p.stopCondition == PortalStopCondition::StoryFlagSet && p.stopParam >= 256)
            return true;
    }
    return false;
}

QJsonObject PortalSpawner::json() const {
    if (isRetailDefault() || isRetailKey54Only()) {
        QJsonArray rowArray;
        for (int i = 0; i < waveCount; ++i) {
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
        if (hourArr.size() != waveCount || waveArr.size() != waveCount)
            throw Error("Portal spawner requires exactly 4 trigger hours and 4 waves");
        std::array<int, waveCount> nextHours{};
        for (int i = 0; i < waveCount; ++i) {
            const double d = hourArr[i].toDouble(-1);
            if (!hourArr[i].isDouble() || d != std::floor(d))
                throw Error("Invalid portal trigger hour");
            nextHours[i] = int(d);
        }
        validateHours(nextHours);
        std::array<PortalSpawnRow, waveCount> nextRows{};
        for (int i = 0; i < waveCount; ++i) {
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
        if (arr.size() > maxTotalPortals)
            throw Error("Saved portal spawner exceeds 16-portal campaign limit");
        QVector<ScenarioPortal> nextPortals;
        QMap<int, int> perScenario;
        for (const auto &v : arr) {
            auto p = portalFromJson(v.toObject());
            validatePortal(p, classes);
            if (++perScenario[p.scenarioKey] > maxPortalsPerScenario)
                throw Error("Saved portal spawner exceeds 4 portals on one scenario");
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
