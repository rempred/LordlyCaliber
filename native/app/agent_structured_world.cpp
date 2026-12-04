#include "app/agent_structured.h"
#include "engine/squad_members.h"
#include "engine/squad_route.h"
#include <QSet>

namespace lordly {
namespace {

QString siteTypeName(int code) {
    switch (code) {
    case 0x09:
        return "town";
    case 0x29:
        return "fort";
    case 0x49:
        return "bossFort";
    case 0x89:
        return "castle";
    default:
        return QString("raw_0x%1").arg(code, 2, 16, QChar('0'));
    }
}

int parseSiteType(const QString &type) {
    if (type == "town")
        return 0x09;
    if (type == "fort")
        return 0x29;
    if (type == "bossFort")
        return 0x49;
    if (type == "castle")
        return 0x89;
    throw Error("siteType must be town, fort, bossFort or castle");
}

QJsonObject serializeTown(const ScenarioWorld &world, int id) {
    const auto rec = world.town(id);
    const int moraleRaw = u8(rec, 24);
    const bool objective = moraleRaw == 255;
    const int fac = u8(rec, 25);
    const int typeRaw = u8(rec, 26);
    return {{"id", id},
            {"name", world.townName(id)},
            {"population", u16(rec, 22)},
            {"objective", objective},
            {"morale", objective ? 0 : (moraleRaw & 127)},
            {"takeoverPenalty", !objective && (moraleRaw & 0x80) != 0},
            {"siteType", siteTypeName(typeRaw)},
            {"siteTypeRaw", typeRaw},
            {"shopId", u8(rec, 27)},
            {"facilities", fac & 0x0f},
            {"hasShop", (fac & 1) != 0},
            {"hasWitchDen", (fac & 2) != 0}};
}

QString behaviorName(SquadBehavior b) {
    switch (b) {
    case SquadBehavior::Guard:
        return "Guard";
    case SquadBehavior::Intercept:
        return "Intercept";
    case SquadBehavior::Move:
        return "Move";
    case SquadBehavior::MoveAndAttack:
        return "MoveAndAttack";
    case SquadBehavior::HitAndRun:
        return "HitAndRun";
    case SquadBehavior::Evade:
        return "Evade";
    case SquadBehavior::Retreat:
        return "Retreat";
    }
    return "Guard";
}

SquadBehavior parseBehavior(const QString &s) {
    if (s.compare("Guard", Qt::CaseInsensitive) == 0)
        return SquadBehavior::Guard;
    if (s.compare("Intercept", Qt::CaseInsensitive) == 0)
        return SquadBehavior::Intercept;
    if (s.compare("Move", Qt::CaseInsensitive) == 0)
        return SquadBehavior::Move;
    if (s.compare("MoveAndAttack", Qt::CaseInsensitive) == 0)
        return SquadBehavior::MoveAndAttack;
    if (s.compare("HitAndRun", Qt::CaseInsensitive) == 0)
        return SquadBehavior::HitAndRun;
    if (s.compare("Evade", Qt::CaseInsensitive) == 0)
        return SquadBehavior::Evade;
    if (s.compare("Retreat", Qt::CaseInsensitive) == 0)
        return SquadBehavior::Retreat;
    throw Error("behavior must be Guard, Intercept, Move, MoveAndAttack, HitAndRun, Evade or Retreat");
}

QJsonArray serializeMembers(const Project &p, const QVector<CustomMember> &members) {
    QJsonArray out;
    for (const auto &m : members) {
        const QString clsName =
            (m.classId >= 0 && m.classId < p.records(Table::Classes).size())
                ? p.record(Table::Classes, m.classId).name.simplified()
                : QString();
        out.append(QJsonObject{
            {"classId", m.classId},
            {"className", clsName},
            {"levelOffset", m.levelOffset},
            {"cell", m.cell},
            {"equipment", QJsonArray{m.equipment[0], m.equipment[1]}}});
    }
    return out;
}

QVector<CustomMember> parseMembers(const Project &p, const QJsonValue &val) {
    if (!val.isArray() || val.toArray().isEmpty())
        throw Error("members must be a nonempty array of squad member objects");
    const int classLimit = int(p.records(Table::Classes).size()) - 1;
    const int itemLimit = int(p.records(Table::Items).size()) - 1;
    QVector<CustomMember> members;
    for (const auto &mv : val.toArray()) {
        if (!mv.isObject())
            throw Error("Each squad member must be an object");
        const auto m = mv.toObject();
        CustomMember cm;
        cm.classId = agentBoundedInt(m["classId"], "classId", 1, classLimit);
        cm.levelOffset = m.contains("levelOffset")
                             ? agentBoundedInt(m["levelOffset"], "levelOffset", -128, 127)
                             : 0;
        cm.cell = agentBoundedInt(m["cell"], "cell", 0, 8);
        if (m.contains("equipment")) {
            const auto eq = m["equipment"].toArray();
            if (eq.size() > 2)
                throw Error("equipment supports at most 2 item IDs");
            for (int i = 0; i < eq.size(); ++i)
                cm.equipment[i] = agentBoundedInt(eq[i], "equipment item", 0, itemLimit);
        }
        members.append(cm);
    }
    return members;
}

} // namespace

bool tryStructuredWorldOp(Project &p, const QJsonObject &o, QJsonValue &out, bool &edited) {
    const QString op = o["op"].toString();

    if (op == "shops") {
        agentRequireRev0(p, op);
        p.loadShops();
        const auto &shops = *p.shops();
        const QString query = o["query"].toString().trimmed();
        const bool includeDeleted = o["includeDeleted"].toBool(false);
        QVector<int> ids;
        if (o.contains("ids")) {
            if (!o["ids"].isArray() || o["ids"].toArray().isEmpty())
                throw Error("Expected nonempty ids array");
            for (const auto &v : o["ids"].toArray())
                ids << agentBoundedInt(v, "shop id", 1, shops.size() - 1);
        } else {
            for (int id = 1; id < shops.size(); ++id)
                if (includeDeleted || !p.contentDeleted("shops", id))
                    ids << id;
        }
        QJsonArray rows;
        for (int id : ids) {
            const auto &st = shops.stock(id);
            const auto &locs = shops.locations(id);
            QJsonArray eqArr, conArr;
            bool match = query.isEmpty();
            for (const auto &loc : locs)
                match |= loc.contains(query, Qt::CaseInsensitive);
            for (quint16 itemId : st.equipment) {
                const QString nm =
                    itemId < p.records(Table::Items).size()
                        ? p.record(Table::Items, itemId).name.simplified()
                        : QString();
                match |= nm.contains(query, Qt::CaseInsensitive);
                eqArr.append(QJsonObject{{"id", int(itemId)}, {"name", nm}});
            }
            for (quint16 conId : st.consumables) {
                const QString nm =
                    conId < p.records(Table::Consumables).size()
                        ? p.record(Table::Consumables, conId).name.simplified()
                        : QString();
                match |= nm.contains(query, Qt::CaseInsensitive);
                conArr.append(QJsonObject{{"id", int(conId)}, {"name", nm}});
            }
            if (!match)
                continue;
            rows.append(QJsonObject{{"id", id},
                                    {"custom", id >= Shops::count},
                                    {"deleted", p.contentDeleted("shops", id)},
                                    {"locations", QJsonArray::fromStringList(locs)},
                                    {"equipment", eqArr},
                                    {"consumables", conArr}});
        }
        out = rows;
        return true;
    }

    if (op == "shop.set") {
        agentRequireRev0(p, op);
        p.loadShops();
        auto shops = *p.shops();
        const int id = agentBoundedInt(o["id"], "id", 1, shops.size() - 1);
        ShopStock next = shops.stock(id);
        if (o.contains("equipment")) {
            if (!o["equipment"].isArray())
                throw Error("equipment must be an array of item IDs");
            next.equipment.clear();
            const int limit = int(p.records(Table::Items).size()) - 1;
            for (const auto &v : o["equipment"].toArray())
                next.equipment << quint16(agentBoundedInt(v, "equipment item", 1, limit));
        }
        if (o.contains("consumables")) {
            if (!o["consumables"].isArray())
                throw Error("consumables must be an array of consumable IDs");
            next.consumables.clear();
            const int limit = int(p.records(Table::Consumables).size()) - 1;
            for (const auto &v : o["consumables"].toArray())
                next.consumables << quint16(agentBoundedInt(v, "consumable item", 1, limit));
        }
        shops.setStock(id, next);
        p.setShops(shops.json());
        if (o.contains("assignTownId")) {
            p.loadWorld();
            auto world = *p.world();
            const int townId =
                agentBoundedInt(o["assignTownId"], "assignTownId", 1, ScenarioWorld::townCount);
            auto town = world.town(townId);
            if (u8(town, 24) == 255)
                throw Error("Mission objective sites cannot open shops; clear objective first.");
            put8(town, 27, quint8(id));
            put8(town, 25, quint8((u8(town, 25) & ~3) | 1));
            world.setTown(townId, town);
            p.setWorld(world.json());
        }
        edited = true;
        out = id;
        return true;
    }

    if (op == "world.towns") {
        agentRequireRev0(p, op);
        p.loadWorld();
        const auto &world = *p.world();
        const QString query = o["query"].toString().trimmed();
        QVector<int> ids;
        if (o.contains("ids")) {
            if (!o["ids"].isArray() || o["ids"].toArray().isEmpty())
                throw Error("Expected nonempty ids array");
            for (const auto &v : o["ids"].toArray())
                ids << agentBoundedInt(v, "town id", 1, ScenarioWorld::townCount);
        } else {
            for (int id = 1; id <= ScenarioWorld::townCount; ++id)
                ids << id;
        }
        QJsonArray rows;
        for (int id : ids) {
            const auto row = serializeTown(world, id);
            if (!query.isEmpty() && !row["name"].toString().contains(query, Qt::CaseInsensitive))
                continue;
            rows.append(row);
        }
        out = rows;
        return true;
    }

    if (op == "world.town.set") {
        agentRequireRev0(p, op);
        p.loadWorld();
        auto world = *p.world();
        const int id = agentBoundedInt(o["id"], "id", 1, ScenarioWorld::townCount);
        if (o["restore"].toBool(false)) {
            world.restoreTown(id);
        } else {
            auto rec = world.town(id);
            if (o.contains("name")) {
                const QString name = o["name"].toString();
                auto bytes = name.toLatin1();
                if (!o["name"].isString() || QString::fromLatin1(bytes) != name ||
                    bytes.size() > 20)
                    throw Error("Town name must be at most 20 printable ASCII characters");
                bytes.resize(20, char(0));
                rec.replace(1, 20, bytes);
            }
            if (o.contains("population"))
                put16(rec, 22, quint16(agentBoundedInt(o["population"], "population", 0, 65535)));
            if (o.contains("objective") || o.contains("morale") || o.contains("takeoverPenalty")) {
                const bool objective = o.contains("objective") ? o["objective"].toBool()
                                                               : (u8(rec, 24) == 255);
                if (objective) {
                    put8(rec, 24, 255);
                } else {
                    const int cur = u8(rec, 24) == 255 ? 50 : u8(rec, 24);
                    const bool penalty = o.contains("takeoverPenalty")
                                             ? o["takeoverPenalty"].toBool()
                                             : ((cur & 0x80) != 0);
                    const int maxMorale = penalty ? 126 : 127;
                    const int morale =
                        o.contains("morale")
                            ? agentBoundedInt(o["morale"], "morale", 0, maxMorale)
                            : std::min(cur & 127, maxMorale);
                    put8(rec, 24, quint8(morale | (penalty ? 0x80 : 0)));
                }
            }
            if (o.contains("siteType"))
                put8(rec, 26, quint8(parseSiteType(agentReqStr(o, "siteType"))));
            if (o.contains("facilities")) {
                const int low = agentBoundedInt(o["facilities"], "facilities", 0, 15);
                put8(rec, 25, quint8((u8(rec, 25) & 0xf0) | low));
            }
            if (o.contains("shopId")) {
                p.loadShops();
                const int shopId =
                    agentBoundedInt(o["shopId"], "shopId", 0, std::max(255, p.shops()->size() - 1));
                if (shopId && u8(rec, 24) == 255)
                    throw Error("Mission objectives cannot open shops; set objective:false first");
                put8(rec, 27, quint8(shopId));
                put8(rec, 25, quint8((u8(rec, 25) & ~(shopId ? 3 : 1)) | (shopId ? 1 : 0)));
            }
            world.setTown(id, rec);
        }
        p.setWorld(world.json());
        edited = true;
        out = serializeTown(*p.world(), id);
        return true;
    }

    if (op == "world.scenario") {
        agentRequireRev0(p, op);
        p.loadWorld();
        const auto &world = *p.world();
        const int key = agentBoundedInt(o["key"], "key", 1, WorldResources::keyCount - 1);
        const auto &ws = world.scenario(key);
        const int sCount = world.siteCount(key);
        QJsonArray sites;
        for (int row = 0; row < sCount; ++row) {
            const int townId = u16(ws.sites, 1 + row * 4);
            const int raw = u16(ws.sites, 3 + row * 4);
            const QString alleg = raw == 0                                     ? "neutral"
                                  : raw == 4                                   ? "enemy"
                                  : raw == 0x2012 || raw == 0x2002 || raw == 2 ? "allied"
                                                                               : "unclassified";
            sites.append(QJsonObject{{"row", row},
                                     {"townId", townId},
                                     {"townName", world.townName(townId)},
                                     {"allegiance", alleg},
                                     {"allegianceRaw", raw}});
        }
        const int tCount = ScenarioWorld::treasureCount(ws.treasures);
        QJsonArray treasures;
        for (int row = 0; row < tCount; ++row) {
            const auto rec = ScenarioWorld::treasureRecord(ws.treasures, row);
            const int tbl = u8(rec, 3);
            const int itemId = u16(rec, 4);
            const QString tableName = tbl == 1 ? "items" : tbl == 2 ? "consumables" : "unknown";
            QString itemName;
            if (tbl == 1 && itemId < p.records(Table::Items).size())
                itemName = p.record(Table::Items, itemId).name.simplified();
            else if (tbl == 2 && itemId < p.records(Table::Consumables).size())
                itemName = p.record(Table::Consumables, itemId).name.simplified();
            treasures.append(QJsonObject{{"row", row},
                                         {"flagId", u8(rec, 0)},
                                         {"x", u8(rec, 1)},
                                         {"z", u8(rec, 2)},
                                         {"table", tableName},
                                         {"itemId", itemId},
                                         {"itemName", itemName}});
        }
        QJsonArray avail;
        for (int f : world.availableTreasureFlags())
            avail.append(f);
        out = QJsonObject{{"key", key},
                          {"name", p.scenarioName(key)},
                          {"sites", sites},
                          {"treasures", treasures},
                          {"availableTreasureFlags", avail}};
        return true;
    }

    if (op == "world.scenario.set") {
        agentRequireRev0(p, op);
        p.loadWorld();
        auto world = *p.world();
        const int key = agentBoundedInt(o["key"], "key", 1, WorldResources::keyCount - 1);
        if (o["restore"].toBool(false)) {
            world.restoreScenario(key);
        } else {
            if (o.contains("siteAllegiance")) {
                const auto sa = o["siteAllegiance"].toObject();
                const int row = agentBoundedInt(sa["row"], "row", 0, world.siteCount(key) - 1);
                const QString al = agentReqStr(sa, "allegiance");
                const int code = al == "neutral" ? 0 : al == "allied" ? 1 : al == "enemy" ? 2 : -1;
                if (code < 0)
                    throw Error("allegiance must be neutral, allied or enemy");
                world.setSiteAllegiance(key, row, code);
            }
            auto applyTreasureFields = [&](int row, const QJsonObject &tr) {
                auto rec = ScenarioWorld::treasureRecord(world.scenario(key).treasures, row);
                if (tr.contains("x"))
                    put8(rec, 1, quint8(agentBoundedInt(tr["x"], "x", 0, 255)));
                if (tr.contains("z"))
                    put8(rec, 2, quint8(agentBoundedInt(tr["z"], "z", 0, 255)));
                if (tr.contains("table")) {
                    const QString t = agentReqStr(tr, "table");
                    if (t != "items" && t != "consumables")
                        throw Error("treasure table must be items or consumables");
                    put8(rec, 3, t == "items" ? 1 : 2);
                }
                if (tr.contains("itemId"))
                    put16(rec, 4, quint16(agentBoundedInt(tr["itemId"], "itemId", 1, 510)));
                world.setTreasure(key, row, rec);
            };
            if (o.contains("addTreasure")) {
                const int newRow = world.addTreasure(key);
                if (o["addTreasure"].isObject())
                    applyTreasureFields(newRow, o["addTreasure"].toObject());
            }
            if (o.contains("setTreasure")) {
                const auto tr = o["setTreasure"].toObject();
                const int row = agentBoundedInt(tr["row"], "row", 0, 15);
                applyTreasureFields(row, tr);
            }
            if (o.contains("removeTreasureRow")) {
                world.removeTreasure(key,
                                     agentBoundedInt(o["removeTreasureRow"], "removeTreasureRow", 0, 15));
            }
        }
        p.setWorld(world.json());
        edited = true;
        QJsonValue refreshed;
        bool dummy = false;
        tryStructuredWorldOp(p, QJsonObject{{"op", "world.scenario"}, {"key", key}}, refreshed,
                             dummy);
        out = refreshed;
        return true;
    }

    if (op == "campaign.map") {
        agentRequireRev0(p, op);
        p.loadCampaignMap();
        const auto &cm = *p.campaignMap();
        QJsonArray nodes, roads, icons;
        const auto labels = cm.labels();
        for (int i = 0; i < CampaignMap::nodeCount; ++i) {
            const auto pos = cm.position(i);
            const int lbl = cm.label(i);
            nodes.append(QJsonObject{{"id", i},
                                     {"name", cm.name(i)},
                                     {"x", pos.x()},
                                     {"y", pos.y()},
                                     {"label", lbl},
                                     {"labelText", labels.value(lbl)},
                                     {"icon", cm.icon(i)}});
        }
        for (int r = 0; r < cm.totalRoads(); ++r) {
            const auto ends = cm.road(r);
            if (ends.first == 0 && ends.second == 0 && cm.roadDots(r).isEmpty())
                continue;
            QJsonArray dots;
            for (const auto &pt : cm.roadDots(r))
                dots.append(QJsonArray{pt.x(), pt.y()});
            roads.append(QJsonObject{
                {"id", r}, {"from", ends.first}, {"to", ends.second}, {"dots", dots}});
        }
        for (int ic : cm.iconIds())
            icons.append(
                QJsonObject{{"id", ic}, {"name", cm.iconName(ic)}, {"kind", cm.iconKind(ic)}});
        out = QJsonObject{{"nodes", nodes}, {"roads", roads}, {"icons", icons}};
        return true;
    }

    if (op == "campaign.map.set") {
        agentRequireRev0(p, op);
        p.loadCampaignMap();
        auto cm = *p.campaignMap();
        if (o.contains("node")) {
            const auto nd = o["node"].toObject();
            const int id = agentBoundedInt(nd["id"], "node.id", 0, CampaignMap::nodeCount - 1);
            if (nd.contains("name"))
                cm.setName(id, agentReqStr(nd, "name"));
            if (nd.contains("x") || nd.contains("y") || nd.contains("label")) {
                const auto curPos = cm.position(id);
                const int x =
                    nd.contains("x") ? agentBoundedInt(nd["x"], "x", 0, CampaignMap::mapWidth) : curPos.x();
                const int y =
                    nd.contains("y") ? agentBoundedInt(nd["y"], "y", 0, CampaignMap::mapHeight) : curPos.y();
                const int lbl = nd.contains("label")
                                    ? agentBoundedInt(nd["label"], "label", 0, 255)
                                    : cm.label(id);
                cm.setNode(id, QPoint{x, y}, lbl);
            }
            if (nd.contains("icon"))
                cm.setIcon(id, agentBoundedInt(nd["icon"], "icon", 0, CampaignMap::iconCapacity - 1));
        }
        int addedRoad = -1;
        if (o.contains("addRoad")) {
            const auto ar = o["addRoad"].toObject();
            addedRoad = cm.addRoad(agentBoundedInt(ar["from"], "from", 0, CampaignMap::nodeCount - 1),
                                   agentBoundedInt(ar["to"], "to", 0, CampaignMap::nodeCount - 1));
        }
        if (o.contains("setRoad")) {
            const auto sr = o["setRoad"].toObject();
            const int rid = agentBoundedInt(sr["id"], "id", 0, cm.totalRoads() - 1);
            if (sr.contains("from") || sr.contains("to")) {
                const auto cur = cm.road(rid);
                cm.setRoad(rid,
                           sr.contains("from") ? agentBoundedInt(sr["from"], "from", 0, 39)
                                               : cur.first,
                           sr.contains("to") ? agentBoundedInt(sr["to"], "to", 0, 39)
                                             : cur.second);
            }
            if (sr.contains("dots")) {
                QVector<QPoint> pts;
                for (const auto &dv : sr["dots"].toArray()) {
                    const auto xy = dv.toArray();
                    if (xy.size() != 2)
                        throw Error("Each road dot must be [x, y]");
                    pts.append(QPoint{agentBoundedInt(xy[0], "dot x", 0, CampaignMap::mapWidth),
                                      agentBoundedInt(xy[1], "dot y", 0, CampaignMap::mapHeight)});
                }
                cm.setRoadDots(rid, pts);
            }
        }
        if (o.contains("removeRoad"))
            cm.removeRoad(agentBoundedInt(o["removeRoad"], "removeRoad", 0, cm.totalRoads() - 1));
        p.setCampaignMap(cm.json());
        edited = true;
        out = QJsonObject{{"updated", true}, {"addedRoadId", addedRoad}};
        return true;
    }

    if (op == "scenarios") {
        agentRequireRev0(p, op);
        p.loadScenarios();
        const auto &sc = *p.scenarios();
        const QString query = o["query"].toString().trimmed();
        QJsonArray rows;
        for (auto it = sc.entries().cbegin(); it != sc.entries().cend(); ++it) {
            const auto &s = it.value();
            if (!query.isEmpty() && !s.name.contains(query, Qt::CaseInsensitive) &&
                QString::number(s.key) != query)
                continue;
            rows.append(QJsonObject{
                {"key", s.key},
                {"name", s.name},
                {"startHour", s.layout.startHour()},
                {"startMinute", s.layout.startMinute()},
                {"baseLevel", s.layout.baseLevel()},
                {"squadCount", s.squads.size()},
                {"nodeCount", s.layout.nodes.size()},
                {"conditionCount", s.layout.conditions.size()},
                {"modified", s.json() != sc.original(s.key).json()}});
        }
        out = rows;
        return true;
    }

    if (op == "scenario") {
        agentRequireRev0(p, op);
        p.loadScenarios();
        const auto &sc = *p.scenarios();
        const int key = agentBoundedInt(o["key"], "key", 1, ScenarioResources::keyCount - 1);
        const auto &s = sc.scenario(key);
        const auto classes = p.classData();
        QJsonArray squads;
        for (int row = 0; row < s.squads.size(); ++row) {
            const auto &sqBytes = s.squads[row];
            const auto &dep = s.layout.deployments[row];
            const auto members = squadMembers(sqBytes);
            QJsonObject cmdObj;
            if (const auto cmd = sc.squadCommand(key, row))
                cmdObj = {{"behavior", behaviorName(cmd->behavior)}, {"x", cmd->x}, {"z", cmd->z}};
            const auto route = SquadRoute::read(s, row);
            QJsonArray routeNodes;
            for (int r : route.rows)
                routeNodes.append(r);
            squads.append(QJsonObject{
                {"row", row},
                {"deploymentId", int(u8(dep, 0) & 127)},
                {"independent", independentSquad(sqBytes)},
                {"carryingCapacity", Scenarios::carryingCapacity(sqBytes, classes)},
                {"members", serializeMembers(p, members)},
                {"command", cmdObj},
                {"routeRows", routeNodes}});
        }
        out = QJsonObject{{"key", s.key},
                          {"name", s.name},
                          {"startHour", s.layout.startHour()},
                          {"startMinute", s.layout.startMinute()},
                          {"baseLevel", s.layout.baseLevel()},
                          {"squadCount", s.squads.size()},
                          {"squads", squads}};
        return true;
    }

    if (op == "scenario.set") {
        agentRequireRev0(p, op);
        p.loadScenarios();
        auto sc = *p.scenarios();
        const auto classes = p.classData();
        const int key = agentBoundedInt(o["key"], "key", 1, ScenarioResources::keyCount - 1);
        if (o["restore"].toBool(false)) {
            sc.restore(key);
        } else {
            if (o.contains("startHour") || o.contains("startMinute")) {
                const auto &cur = sc.scenario(key).layout;
                const int hr = o.contains("startHour")
                                   ? agentBoundedInt(o["startHour"], "startHour", 0, 23)
                                   : cur.startHour();
                const int mn = o.contains("startMinute")
                                   ? agentBoundedInt(o["startMinute"], "startMinute", 0, 59)
                                   : cur.startMinute();
                sc.setStartTime(key, hr, mn, classes);
            }
            if (o.contains("baseLevel"))
                sc.setBaseLevel(key, agentBoundedInt(o["baseLevel"], "baseLevel", 1, 99), classes);
            if (o.contains("addSquadTemplateRow")) {
                const int tpl = agentBoundedInt(o["addSquadTemplateRow"], "addSquadTemplateRow", 0,
                                                sc.scenario(key).squads.size() - 1);
                sc.addSquad(key, tpl, classes);
            }
            if (o.contains("squad")) {
                const auto sq = o["squad"].toObject();
                const int row =
                    agentBoundedInt(sq["row"], "squad.row", 0, sc.scenario(key).squads.size() - 1);
                if (sq.contains("members")) {
                    const auto members = parseMembers(p, sq["members"]);
                    validateSquadFormation(members, classes);
                    const auto updated = editSquadMembers(sc.scenario(key).squads[row], members);
                    sc.setSquad(key, row, updated, classes);
                }
                if (sq.contains("command")) {
                    const auto c = sq["command"].toObject();
                    SquadCommand cmd;
                    cmd.behavior = parseBehavior(agentReqStr(c, "behavior"));
                    cmd.x = c.contains("x") ? agentBoundedInt(c["x"], "x", 0, 255) : 128;
                    cmd.z = c.contains("z") ? agentBoundedInt(c["z"], "z", 0, 255) : 128;
                    sc.setSquadCommand(key, row, cmd, classes);
                }
            }
            if (o.contains("removeSquadRow")) {
                const int row = agentBoundedInt(o["removeSquadRow"], "removeSquadRow", 0,
                                                sc.scenario(key).squads.size() - 1);
                sc.removeSquad(key, row, classes);
            }
        }
        p.setScenarios(sc.json());
        edited = true;
        QJsonValue refreshed;
        bool dummy = false;
        tryStructuredWorldOp(p, QJsonObject{{"op", "scenario"}, {"key", key}}, refreshed, dummy);
        out = refreshed;
        return true;
    }

    if (op == "encounters") {
        agentRequireRev0(p, op);
        p.loadEncounters();
        const auto &enc = *p.encounters();
        const int totalPools = int(enc.poolBytes().size()) / (enc.slotsPerPool() * 2);
        QVector<int> poolIds;
        if (o.contains("pool"))
            poolIds << agentBoundedInt(o["pool"], "pool", 0, totalPools - 1);
        else
            for (int i = 0; i < totalPools; ++i)
                poolIds << i;
        QJsonArray pools;
        for (int pool : poolIds) {
            if (!o["includeDeleted"].toBool(false) && p.contentDeleted("encounterPools", pool))
                continue;
            QJsonArray slotsArr;
            for (int s = 0; s < enc.slotsPerPool(); ++s) {
                const int c0 = enc.classAt(pool, s, 0), c1 = enc.classAt(pool, s, 1);
                slotsArr.append(QJsonObject{
                    {"slot", s},
                    {"label", enc.poolSlotLabel(s)},
                    {"firstClassId", c0},
                    {"secondClassId", c1}});
            }
            QJsonArray scenKeys;
            for (int k : enc.scenarioKeys(pool))
                scenKeys.append(k);
            pools.append(QJsonObject{{"pool", pool},
                                     {"label", enc.label(pool)},
                                     {"scenarioKeys", scenKeys},
                                     {"slots", slotsArr}});
        }
        QJsonArray terrains;
        const auto tNames = Encounters::terrainNames();
        for (int t = 0; t < Encounters::terrainCount; ++t) {
            terrains.append(QJsonObject{{"terrain", t},
                                        {"name", tNames.value(t)},
                                        {"rate", enc.rate(t)},
                                        {"lookup", enc.lookup(t)}});
        }
        const auto full = enc.json();
        QJsonObject res{{"pools", pools},
                        {"terrains", terrains},
                        {"globalRate", full["globalRate"]},
                        {"scenarioRates", full["scenarioRates"]},
                        {"customSquads", full["customSquads"]}};
        if (o["includeRewards"].toBool(false))
            res["rewards"] = full["rewards"];
        if (o["includePersuasion"].toBool(false))
            res["persuasion"] = full["persuasion"];
        out = res;
        return true;
    }

    if (op == "encounter.set") {
        agentRequireRev0(p, op);
        p.loadEncounters();
        auto enc = *p.encounters();
        const int classCount = int(p.records(Table::Classes).size());
        const int totalPools = int(enc.poolBytes().size()) / (enc.slotsPerPool() * 2);
        if (o.contains("poolSlot")) {
            const auto ps = o["poolSlot"].toObject();
            const int pool = agentBoundedInt(ps["pool"], "pool", 0, totalPools - 1);
            const int slot = agentBoundedInt(ps["slot"], "slot", 0, enc.slotsPerPool() - 1);
            const int first = agentBoundedInt(ps["firstClassId"], "firstClassId", 0, classCount - 1);
            const int second =
                agentBoundedInt(ps["secondClassId"], "secondClassId", 0, classCount - 1);
            enc.setPair(pool, slot, first, second, classCount);
        }
        if (o.contains("terrain")) {
            const auto tr = o["terrain"].toObject();
            const int t = agentBoundedInt(tr["terrain"], "terrain", 0, Encounters::terrainCount - 1);
            const int rate = tr.contains("rate") ? agentBoundedInt(tr["rate"], "rate", 0, 255)
                                                 : enc.rate(t);
            const int lookup = tr.contains("lookup")
                                   ? agentBoundedInt(tr["lookup"], "lookup", 0, 255)
                                   : enc.lookup(t);
            enc.setTerrain(t, rate, lookup);
        }
        if (o.contains("globalRate")) {
            if (!o["globalRate"].isObject())
                throw Error("globalRate must be an object");
            enc.setGlobalRate(o["globalRate"].toObject());
        }
        if (o.contains("customSquad")) {
            if (!o["customSquad"].isObject())
                throw Error("customSquad must be an object");
            enc.setCustomSquad(CustomSquad::parse(o["customSquad"].toObject(), classCount),
                               classCount);
        }
        if (o.contains("removeCustomSquad")) {
            const auto rc = o["removeCustomSquad"].toObject();
            enc.removeCustomSquad(agentBoundedInt(rc["scenarioKey"], "scenarioKey", 1, 255),
                                  agentBoundedInt(rc["terrainSlot"], "terrainSlot", 0, 31));
        }
        p.setEncounters(enc.json());
        edited = true;
        out = true;
        return true;
    }

    if (op == "training") {
        agentRequireRev0(p, op);
        p.loadTraining();
        const auto &tr = *p.training();
        const QString query = o["query"].toString().trimmed();
        const int filterNode =
            o.contains("node") ? agentBoundedInt(o["node"], "node", 1, 48) : -1;
        QJsonArray rows;
        for (int i = 0; i < tr.entries().size(); ++i) {
            const auto &row = tr.entries()[i];
            if (filterNode >= 0 && row.node != filterNode)
                continue;
            if (!query.isEmpty() && !row.name.contains(query, Qt::CaseInsensitive))
                continue;
            rows.append(QJsonObject{{"row", i},
                                    {"node", row.node},
                                    {"slot", row.slot},
                                    {"name", row.name},
                                    {"price", row.price},
                                    {"feeAtLevel10", Training::fee(10, row.price)},
                                    {"members", serializeMembers(p, squadMembers(row.squad))}});
        }
        out = rows;
        return true;
    }

    if (op == "training.set") {
        agentRequireRev0(p, op);
        p.loadTraining();
        const auto &tr = *p.training();
        int targetRow = -1;
        if (o.contains("row")) {
            targetRow = agentBoundedInt(o["row"], "row", 0, tr.entries().size() - 1);
        } else if (o.contains("node") && o.contains("slot")) {
            const int nd = agentBoundedInt(o["node"], "node", 1, 48);
            const int sl = agentBoundedInt(o["slot"], "slot", 0, 4);
            for (int i = 0; i < tr.entries().size(); ++i)
                if (tr.entries()[i].node == nd && tr.entries()[i].slot == sl)
                    targetRow = i;
            if (targetRow < 0)
                throw Error("No training opponent exists for that node and slot");
        } else {
            throw Error("training.set requires row or both node and slot");
        }
        auto full = tr.json();
        auto arr = full["opponents"].toArray();
        auto item = arr[targetRow].toObject();
        if (o.contains("price"))
            item["price"] = agentBoundedInt(o["price"], "price", 0, 255);
        if (o.contains("members")) {
            const auto members = parseMembers(p, o["members"]);
            validateSquadFormation(members, p.classData());
            const auto updated = editSquadMembers(tr.entries()[targetRow].squad, members);
            item["squad"] = QString::fromLatin1(updated.toHex());
        }
        arr[targetRow] = item;
        full["opponents"] = arr;
        p.setTraining(full);
        edited = true;
        const auto &updatedRow = p.training()->entries()[targetRow];
        out = QJsonObject{{"row", targetRow},
                          {"node", updatedRow.node},
                          {"slot", updatedRow.slot},
                          {"name", updatedRow.name},
                          {"price", updatedRow.price},
                          {"members", serializeMembers(p, squadMembers(updatedRow.squad))}};
        return true;
    }

    if (op == "battlefield") {
        agentRequireRev0(p, op);
        p.loadMapEdits();
        const auto &me = *p.mapEdits();
        const int key = agentBoundedInt(o["key"], "key", 1, ScenarioResources::keyCount - 1);
        const auto &src = me.source(key);
        const auto bnd = me.boundary(key);
        const auto pts = me.points(key);
        QJsonArray sites, peaks, cities, assets, shared;
        for (int k : me.sharedScenarios(key))
            shared.append(k);
        for (int i = 0; i < pts.size(); ++i)
            sites.append(QJsonObject{{"row", i},
                                     {"x", pts[i].x()},
                                     {"y", pts[i].y()},
                                     {"canMove", me.canMoveSite(key, i)}});
        for (const auto &pk : me.mountainPeaks(key))
            peaks.append(QJsonObject{{"x", pk.position.x()},
                                     {"y", pk.position.y()},
                                     {"height", pk.height},
                                     {"defaultHeight", pk.defaultHeight},
                                     {"addedId", pk.addedId},
                                     {"removed", pk.removed}});
        for (int i = 0; i < me.changes(key).city.size(); ++i) {
            const auto &c = me.changes(key).city[i];
            cities.append(QJsonObject{{"row", i},
                                      {"asset", c.asset},
                                      {"x", c.position.x()},
                                      {"y", c.position.y()},
                                      {"rotation", c.rotation}});
        }
        if (o["includeCityAssets"].toBool(false)) {
            for (const auto &ca : me.cityAssets())
                assets.append(QJsonObject{{"id", ca.id}, {"name", ca.name}});
        }
        QJsonObject res{{"key", key},
                        {"name", p.scenarioName(key)},
                        {"modelId", src.modelId},
                        {"sharedScenarios", shared},
                        {"boundary",
                         QJsonObject{{"x", bnd.x()},
                                     {"y", bnd.y()},
                                     {"width", bnd.width()},
                                     {"height", bnd.height()}}},
                        {"sites", sites},
                        {"mountainPeaks", peaks},
                        {"cities", cities}};
        if (o["includeCityAssets"].toBool(false))
            res["cityAssets"] = assets;
        out = res;
        return true;
    }

    if (op == "battlefield.set") {
        agentRequireRev0(p, op);
        p.loadMapEdits();
        auto me = *p.mapEdits();
        const int key = agentBoundedInt(o["key"], "key", 1, ScenarioResources::keyCount - 1);
        if (o["restore"].toBool(false)) {
            me.restore(key);
        } else {
            if (o.contains("paint")) {
                const auto pt = o["paint"].toObject();
                const int terrain = agentBoundedInt(pt["terrain"], "terrain", 0, 31);
                const double radius = pt.contains("radius") ? pt["radius"].toDouble(4.0) : 4.0;
                QVector<QPointF> stroke;
                for (const auto &sv : pt["stroke"].toArray()) {
                    const auto xy = sv.toArray();
                    if (xy.size() != 2)
                        throw Error("Each paint stroke point must be [x, y]");
                    stroke.append(QPointF{xy[0].toDouble(), xy[1].toDouble()});
                }
                if (stroke.isEmpty())
                    throw Error("paint.stroke requires at least one [x, y] coordinate");
                me.paint(key, stroke, terrain, radius);
            }
            if (o.contains("moveSite")) {
                const auto ms = o["moveSite"].toObject();
                const int row = agentBoundedInt(ms["row"], "row", 0, 255);
                me.moveSite(key, row, QPointF{ms["x"].toDouble(), ms["y"].toDouble()});
            }
            if (o.contains("boundary")) {
                const auto b = o["boundary"].toObject();
                me.setBoundary(key, QRectF{b["x"].toDouble(), b["y"].toDouble(),
                                           b["width"].toDouble(), b["height"].toDouble()});
            }
            if (o.contains("addPeak")) {
                const auto ap = o["addPeak"].toObject();
                me.addPeak(key, QPointF{ap["x"].toDouble(), ap["y"].toDouble()},
                           ap.contains("height") ? ap["height"].toDouble(1.6) : 1.6);
            }
            if (o["restorePeaks"].toBool(false))
                me.restorePeaks(key);
            if (o.contains("placeCity")) {
                const auto pc = o["placeCity"].toObject();
                me.placeCity(key, agentReqStr(pc, "asset"),
                             QPointF{pc["x"].toDouble(), pc["y"].toDouble()},
                             pc.contains("rotation") ? agentBoundedInt(pc["rotation"], "rotation", 0, 3) : 0);
            }
            if (o.contains("removeCityRow"))
                me.removeCity(key, agentBoundedInt(o["removeCityRow"], "removeCityRow", 0, 1024));
        }
        p.setMapEdits(me.json());
        edited = true;
        QJsonValue refreshed;
        bool dummy = false;
        tryStructuredWorldOp(p, QJsonObject{{"op", "battlefield"}, {"key", key}}, refreshed, dummy);
        out = refreshed;
        return true;
    }

    return false;
}

} // namespace lordly
