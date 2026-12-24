#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/project.h"
#include <QSet>

namespace lordly {
namespace {
QJsonValue mapCommands(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const QString op = o["op"].toString();
    if (op == "world.scenario") {
        agentRequireRev0(p, op);
        p.loadWorld();
        p.loadMapEdits();
        const auto &world = *p.world();
        const int key = agentBoundedInt(o.contains("key") ? o["key"] : o["id"], "key", 1,
                                        WorldResources::keyCount - 1);
        const auto &ws = world.scenario(key);
        const int sCount = world.siteCount(key);
        const int baseCount = world.baseSiteCount(key);
        ScenarioMap map;
        QVector<QPointF> pts;
        bool hasMap = false;
        try {
            map = ScenarioMap::load(p.rom(), key);
            pts = p.mapEdits()->points(key);
            hasMap = true;
        } catch (const Error &) {
        }
        QJsonArray sites;
        for (int row = 0; row < sCount; ++row) {
            const int townId = u16(ws.sites, 1 + row * 4);
            const int raw = u16(ws.sites, 3 + row * 4);
            const QString alleg = raw == 0                    ? "neutral"
                                  : raw == 4                  ? "enemy"
                                  : raw == 0x2012             ? "alliedHq"
                                  : raw == 0x2002 || raw == 2 ? "allied"
                                                              : "unclassified";
            QJsonObject entry{{"row", row},
                              {"townId", townId},
                              {"townName", world.townName(townId)},
                              {"allegiance", alleg == "alliedHq" ? "allied" : alleg},
                              {"allegianceRole", alleg},
                              {"deployableHq", raw == 0x2012},
                              {"allegianceRaw", raw},
                              {"added", row >= baseCount}};
            if (hasMap && row < pts.size()) {
                const QPoint grid = map.bytes(pts[row], false);
                entry["x"] = grid.x();
                entry["z"] = grid.y();
                entry["worldX"] = pts[row].x();
                entry["worldZ"] = pts[row].y();
                entry["movable"] = p.mapEdits()->canMoveSite(key, row);
            }
            sites.append(entry);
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
        return QJsonObject{{"key", key},
                           {"name", p.scenarioName(key)},
                           {"canResizeSites", world.canResizeSites(key)},
                           {"baseSiteCount", baseCount},
                           {"sites", sites},
                           {"treasures", treasures},
                           {"availableTreasureFlags", avail}};
    }

    if (op == "world.scenario.set") {
        agentRequireRev0(p, op);
        p.loadWorld();
        p.loadMapEdits();
        auto world = *p.world();
        auto mapEdits = *p.mapEdits();
        bool mapChanged = false;
        const int key = agentBoundedInt(o.contains("key") ? o["key"] : o["id"], "key", 1,
                                        WorldResources::keyCount - 1);
        auto parseAllegianceRaw = [&](const QJsonObject &spec, bool defaultAdded) -> quint16 {
            if (spec.contains("allegianceRaw")) {
                const int raw = agentBoundedInt(spec["allegianceRaw"], "allegianceRaw", 0, 65535);
                if (raw != 0 && raw != 2 && raw != 4 && raw != 0x2002 && raw != 0x2012)
                    throw Error(
                        "allegianceRaw must be 0 (neutral), 2 (allied), 4 (enemy), 0x2002 (allied stronghold), or 0x2012 (allied HQ)");
                return quint16(raw);
            }
            const QString al = spec.contains("allegiance")
                                   ? agentReqStr(spec, "allegiance")
                                   : QString(defaultAdded ? "neutral" : "allied");
            if (al == "neutral")
                return 0;
            if (al == "enemy")
                return 4;
            if (al == "alliedHq")
                return 0x2012;
            if (al == "alliedTown" || al == "alliedStronghold")
                return 0x2002;
            if (al == "allied") {
                if (spec.contains("deployableHq"))
                    return spec["deployableHq"].toBool() ? 0x2012 : 0x2002;
                if (!defaultAdded) {
                    const int row =
                        agentBoundedInt(spec["row"], "row", 0, world.siteCount(key) - 1);
                    const auto current = u16(world.scenario(key).sites, 3 + row * 4);
                    if (current == 2 || current == 0x2002 || current == 0x2012)
                        return current;
                }
                return 0x2002;
            }
            throw Error("allegiance must be neutral, allied, alliedHq, alliedStronghold, or enemy");
        };
        auto resolveSiteWorldPos = [&](const QJsonObject &spec,
                                       bool allowDefault) -> std::optional<QPointF> {
            const auto map = ScenarioMap::load(p.rom(), key);
            if (spec.contains("worldX") || spec.contains("worldZ")) {
                if (!spec["worldX"].isDouble() || !spec["worldZ"].isDouble())
                    throw Error("worldX and worldZ must be finite numbers");
                return QPointF(spec["worldX"].toDouble(), spec["worldZ"].toDouble());
            }
            const QJsonValue zVal = spec.contains("z") ? spec["z"] : spec["y"];
            if (spec.contains("x") || !zVal.isUndefined()) {
                const int gx = agentBoundedInt(spec["x"], "x", 0, 255);
                const int gz = agentBoundedInt(zVal, "z", 0, 255);
                return map.world(gx, gz);
            }
            if (allowDefault)
                return map.world(128, 128);
            return std::nullopt;
        };
        if (o["restore"].toBool(false)) {
            world.restoreScenario(key);
            if (world.canResizeSites(key) && !mapEdits.changes(key).addedSites.isEmpty()) {
                for (const int sk : mapEdits.sharedScenarios(key))
                    if (sk != key) {
                        const int base = world.baseSiteCount(sk);
                        while (world.siteCount(sk) > base)
                            world.removeSite(sk, world.siteCount(sk) - 1);
                    }
                mapEdits.clearAddedSites(key);
                mapChanged = true;
            }
        } else {
            if (o.contains("siteAllegiance")) {
                const auto sa = o["siteAllegiance"].toObject();
                const int row = agentBoundedInt(sa["row"], "row", 0, world.siteCount(key) - 1);
                world.setSiteAllegianceRaw(key, row, parseAllegianceRaw(sa, false));
            }
            auto applyAddSite = [&](const QJsonObject &spec) {
                const int townId =
                    agentBoundedInt(spec["townId"], "townId", 1, ScenarioWorld::townCount);
                const quint16 raw = parseAllegianceRaw(spec, true);
                const QPointF pt = *resolveSiteWorldPos(spec, true);
                const auto shared = mapEdits.sharedScenarios(key);
                int worldRow = -1;
                for (const int sk : shared) {
                    const int r = world.addSite(sk, townId, raw);
                    if (sk == key)
                        worldRow = r;
                }
                const int mapRow = mapEdits.addSite(key, pt);
                if (worldRow != mapRow)
                    throw Error("Scenario site table and battlefield point set are out of sync");
                mapChanged = true;
            };
            if (o.contains("addSite")) {
                if (!o["addSite"].isObject())
                    throw Error("addSite must be an object");
                applyAddSite(o["addSite"].toObject());
            }
            if (o.contains("addSites")) {
                if (!o["addSites"].isArray() || o["addSites"].toArray().isEmpty())
                    throw Error("addSites must be a nonempty array of site objects");
                for (const auto &v : o["addSites"].toArray()) {
                    if (!v.isObject())
                        throw Error("Each addSites entry must be an object");
                    applyAddSite(v.toObject());
                }
            }
            auto applySetSite = [&](const QJsonObject &spec) {
                const int row = agentBoundedInt(spec["row"], "row", 0, world.siteCount(key) - 1);
                if (spec.contains("townId"))
                    world.setSiteTown(
                        key, row,
                        agentBoundedInt(spec["townId"], "townId", 1, ScenarioWorld::townCount));
                if (spec.contains("allegiance") || spec.contains("allegianceRaw") ||
                    spec.contains("deployableHq"))
                    world.setSiteAllegianceRaw(key, row, parseAllegianceRaw(spec, false));
                if (const auto pt = resolveSiteWorldPos(spec, false)) {
                    mapEdits.moveSite(key, row, *pt);
                    mapChanged = true;
                }
            };
            if (o.contains("setSite")) {
                if (!o["setSite"].isObject())
                    throw Error("setSite must be an object");
                applySetSite(o["setSite"].toObject());
            }
            if (o.contains("setSites")) {
                if (!o["setSites"].isArray() || o["setSites"].toArray().isEmpty())
                    throw Error("setSites must be a nonempty array of site objects");
                for (const auto &v : o["setSites"].toArray()) {
                    if (!v.isObject())
                        throw Error("Each setSites entry must be an object");
                    applySetSite(v.toObject());
                }
            }
            if (o.contains("removeSiteRow")) {
                const int row = agentBoundedInt(o["removeSiteRow"], "removeSiteRow", 0,
                                                world.siteCount(key) - 1);
                for (const int sk : mapEdits.sharedScenarios(key))
                    world.removeSite(sk, row);
                mapEdits.removeAddedSite(key, row);
                mapChanged = true;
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
            if (o["addTreasure"].isObject() || o["addTreasure"].toBool()) {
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
                world.removeTreasure(
                    key, agentBoundedInt(o["removeTreasureRow"], "removeTreasureRow", 0, 15));
            }
        }
        p.setWorld(world.json());
        if (mapChanged)
            p.setMapEdits(mapEdits.json());
        edited = true;
        return mapCommands(ctx, QJsonObject{{"op", "world.scenario"}, {"key", key}});
    }

    if (op == "campaign.map") {
        agentRequireRev0(p, op);
        p.loadCampaignMap();
        p.loadTexts();
        const auto &cm = *p.campaignMap();
        QJsonArray nodes, roads, icons;
        const auto labels = cm.labels();
        const bool hasLocTexts = p.textBanks().contains("locations");
        for (int id = 1; id <= CampaignMap::nodeCount; ++id) {
            const auto pos = cm.position(id);
            const int lbl = cm.label(id);
            const int descId = id - 1;
            QJsonObject nodeObj{{"id", id},
                                {"name", cm.name(id)},
                                {"x", pos.x()},
                                {"y", pos.y()},
                                {"active", pos.x() != 0},
                                {"label", lbl},
                                {"labelText", labels.value(lbl)},
                                {"icon", cm.icon(id)},
                                {"descriptionBank", "locations"},
                                {"descriptionId", descId}};
            if (hasLocTexts && descId < p.textBanks()["locations"].entries.size())
                nodeObj["description"] = p.textBanks()["locations"].text(descId);
            nodes.append(nodeObj);
        }
        for (int r = 1; r <= cm.totalRoads(); ++r) {
            const auto ends = cm.road(r);
            if (ends.first == 0 && ends.second == 0 && cm.roadDots(r).isEmpty())
                continue;
            QJsonArray dots, waypoints;
            for (const auto &pt : cm.roadDots(r))
                dots.append(QJsonArray{pt.x(), pt.y()});
            for (const auto &pt : cm.roadWaypoints(r))
                waypoints.append(QJsonArray{pt.x(), pt.y()});
            roads.append(QJsonObject{{"id", r},
                                     {"from", ends.first},
                                     {"to", ends.second},
                                     {"waypoints", waypoints},
                                     {"dots", dots}});
        }
        for (int ic : cm.iconIds())
            icons.append(
                QJsonObject{{"id", ic}, {"name", cm.iconName(ic)}, {"kind", cm.iconKind(ic)}});
        return QJsonObject{{"nodes", nodes},
                           {"roads", roads},
                           {"icons", icons},
                           {"nodeBounds", QJsonArray{1, CampaignMap::nodeCount}},
                           {"roadCapacity", CampaignMap::roadCapacity}};
    }

    if (op == "campaign.map.set") {
        agentRequireRev0(p, op);
        p.loadCampaignMap();
        auto cm = *p.campaignMap();
        if (o["clear"].toBool() && !o.contains("startEmpty"))
            cm.startEmpty(1);
        if (o.contains("startEmpty")) {
            const int startId =
                o["startEmpty"].isBool()
                    ? (o["startEmpty"].toBool() ? 1 : 0)
                    : agentBoundedInt(o["startEmpty"], "startEmpty", 1, CampaignMap::nodeCount);
            if (startId > 0)
                cm.startEmpty(startId);
        }
        auto applyNode = [&](const QJsonObject &nd) {
            const int id = agentBoundedInt(nd["id"], "node.id", 1, CampaignMap::nodeCount);
            if (nd["clear"].toBool(false)) {
                cm.clearNode(id);
                return;
            }
            if (nd.contains("x") || nd.contains("y") || nd.contains("label")) {
                const auto curPos = cm.position(id);
                const int x = nd.contains("x")
                                  ? agentBoundedInt(nd["x"], "x", 1, CampaignMap::mapWidth - 1)
                                  : curPos.x();
                const int y = nd.contains("y")
                                  ? agentBoundedInt(nd["y"], "y", 1, CampaignMap::mapHeight - 1)
                                  : curPos.y();
                int lbl = nd.contains("label") ? agentBoundedInt(nd["label"], "label", 1, 255)
                                               : cm.label(id);
                if (lbl <= 0 && !cm.labels().isEmpty())
                    lbl = cm.labels().firstKey();
                cm.setNode(id, QPoint{x, y}, lbl);
            }
            if (nd.contains("description")) {
                if (!nd["description"].isString())
                    throw Error("node.description must be text");
                p.loadTexts();
                p.setText("locations", id - 1, nd["description"].toString());
            }
            if (nd.contains("name"))
                cm.setName(id, agentReqStr(nd, "name"));
            if (nd.contains("icon"))
                cm.setIcon(id,
                           agentBoundedInt(nd["icon"], "icon", 0, CampaignMap::iconCapacity - 1));
        };
        if (o.contains("node"))
            applyNode(o["node"].toObject());
        if (o.contains("nodes")) {
            for (const auto &nv : o["nodes"].toArray())
                applyNode(nv.toObject());
        }
        auto applyRoadPoints = [&](int rid, const QJsonObject &ro) {
            const QString ptsKey = ro.contains("waypoints") ? QStringLiteral("waypoints")
                                   : ro.contains("dots")    ? QStringLiteral("dots")
                                                            : QString{};
            if (ptsKey.isEmpty())
                return;
            const auto arr = ro[ptsKey].toArray();
            if (arr.isEmpty()) {
                cm.clearRoadDots(rid);
                return;
            }
            QVector<QPoint> pts;
            if (arr.size() == 2 && arr[0].isDouble() && arr[1].isDouble()) {
                pts.append(QPoint{agentBoundedInt(arr[0], "dot x", 1, CampaignMap::mapWidth - 1),
                                  agentBoundedInt(arr[1], "dot y", 1, CampaignMap::mapHeight - 1)});
            } else {
                for (const auto &dv : arr) {
                    const auto xy = dv.toArray();
                    if (xy.size() != 2)
                        throw Error("Each road waypoint/dot must be [x, y]");
                    pts.append(
                        QPoint{agentBoundedInt(xy[0], "dot x", 1, CampaignMap::mapWidth - 1),
                               agentBoundedInt(xy[1], "dot y", 1, CampaignMap::mapHeight - 1)});
                }
            }
            cm.setRoadDots(rid, pts);
        };
        int addedRoad = -1;
        QJsonArray addedRoadIds;
        if (o.contains("addRoad")) {
            const auto ar = o["addRoad"].toObject();
            addedRoad = cm.addRoad(agentBoundedInt(ar["from"], "from", 1, CampaignMap::nodeCount),
                                   agentBoundedInt(ar["to"], "to", 1, CampaignMap::nodeCount));
            applyRoadPoints(addedRoad, ar);
            addedRoadIds.append(addedRoad);
        }
        if (o.contains("addRoads")) {
            for (const auto &rv : o["addRoads"].toArray()) {
                const auto ar = rv.toObject();
                const int rid =
                    cm.addRoad(agentBoundedInt(ar["from"], "from", 1, CampaignMap::nodeCount),
                               agentBoundedInt(ar["to"], "to", 1, CampaignMap::nodeCount));
                applyRoadPoints(rid, ar);
                addedRoad = rid;
                addedRoadIds.append(rid);
            }
        }
        auto applySetRoad = [&](const QJsonObject &sr) {
            const int rid = agentBoundedInt(sr["id"], "id", 1, qMax(1, cm.totalRoads()));
            if (sr.contains("from") || sr.contains("to")) {
                const auto cur = cm.road(rid);
                const int from = sr.contains("from") ? agentBoundedInt(sr["from"], "from", 1,
                                                                       CampaignMap::nodeCount)
                                                     : cur.first;
                const int to = sr.contains("to")
                                   ? agentBoundedInt(sr["to"], "to", 1, CampaignMap::nodeCount)
                                   : cur.second;
                cm.setRoad(rid, from, to);
            }
            applyRoadPoints(rid, sr);
        };
        if (o.contains("setRoad"))
            applySetRoad(o["setRoad"].toObject());
        if (o.contains("setRoads")) {
            for (const auto &rv : o["setRoads"].toArray())
                applySetRoad(rv.toObject());
        }
        if (o.contains("removeRoad"))
            cm.removeRoad(
                agentBoundedInt(o["removeRoad"], "removeRoad", 1, qMax(1, cm.totalRoads())));
        p.setCampaignMap(cm.json());
        edited = true;
        return QJsonObject{{"updated", true},
                           {"addedRoadId", addedRoad},
                           {"addedRoadIds", addedRoadIds},
                           {"totalRoads", cm.totalRoads()}};
    }
    throw Error("No domain handler for " + op);
}
} // namespace

void registerMapOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const auto numVal = type("number");
    const auto scenario = shape({{"key", number()},
                                 {"name", text()},
                                 {"canResizeSites", type("boolean")},
                                 {"baseSiteCount", number()},
                                 {"sites", list(object())},
                                 {"treasures", list(object())},
                                 {"availableTreasureFlags", list(number())}},
                                {"key", "name", "canResizeSites", "baseSiteCount", "sites",
                                 "treasures", "availableTreasureFlags"});

    registry.add(
        "world.scenario", mapCommands, readOnly, noPage,
        "read a scenario's active strongholds/allegiances, coordinates and buried treasures",
        {{"key", intOrHex()}, {"id", intOrHex()}}, {}, scenario, {{"key", 1}});
    const auto allegianceEnum =
        options({"neutral", "allied", "alliedHq", "alliedTown", "alliedStronghold", "enemy"});
    const auto addSiteSchema = strictShape({{"townId", intOrHex()},
                                            {"allegiance", allegianceEnum},
                                            {"deployableHq", type("boolean")},
                                            {"allegianceRaw", intOrHex()},
                                            {"x", intOrHex()},
                                            {"z", intOrHex()},
                                            {"y", intOrHex()},
                                            {"worldX", numVal},
                                            {"worldZ", numVal}},
                                           {"townId"});
    const auto setSiteSchema = strictShape({{"row", intOrHex()},
                                            {"townId", intOrHex()},
                                            {"allegiance", allegianceEnum},
                                            {"deployableHq", type("boolean")},
                                            {"allegianceRaw", intOrHex()},
                                            {"x", intOrHex()},
                                            {"z", intOrHex()},
                                            {"y", intOrHex()},
                                            {"worldX", numVal},
                                            {"worldZ", numVal}},
                                           {"row"});
    const auto treasureProps = QJsonObject{{"x", intOrHex()},
                                           {"z", intOrHex()},
                                           {"table", options({"items", "consumables"})},
                                           {"itemId", intOrHex()}};
    auto setTreasureProps = treasureProps;
    setTreasureProps["row"] = intOrHex();
    registry.add(
        "world.scenario.set", mapCommands, writesProject, noPage,
        "update scenario site allegiance, add/edit/remove custom scenario sites/POIs, or "
        "manage treasures",
        {{"key", intOrHex()},
         {"id", intOrHex()},
         {"siteAllegiance", strictShape({{"row", intOrHex()},
                                         {"allegiance", allegianceEnum},
                                         {"deployableHq", type("boolean")},
                                         {"allegianceRaw", intOrHex()}},
                                        {"row"})},
         {"addSite", addSiteSchema},
         {"addSites", list(addSiteSchema)},
         {"setSite", setSiteSchema},
         {"setSites", list(setSiteSchema)},
         {"removeSiteRow", intOrHex()},
         {"addTreasure", either({type("boolean"), strictShape(treasureProps)})},
         {"setTreasure", strictShape(setTreasureProps, {"row"})},
         {"removeTreasureRow", intOrHex()},
         {"restore", type("boolean")}},
        {}, scenario,
        {{"key", 1}, {"siteAllegiance", QJsonObject{{"row", 1}, {"allegiance", "allied"}}}});
    registry.add(
        "campaign.map", mapCommands, readOnly, noPage,
        "read all 40 1-based campaign map nodes, roads, descriptions and location icons", {}, {},
        shape({{"nodes", list(object())},
               {"roads", list(object())},
               {"icons", list(object())},
               {"nodeBounds", list(number())},
               {"roadCapacity", number()}},
              {"nodes", "roads", "icons", "nodeBounds", "roadCapacity"}),
        {},
        "Reads 1-based campaign map nodes (1..40), roads (1..totalRoads), descriptions and icons.");
    const auto mapNodeSchema = strictShape({{"id", intOrHex()},
                                            {"name", text()},
                                            {"x", intOrHex()},
                                            {"y", intOrHex()},
                                            {"label", intOrHex()},
                                            {"icon", intOrHex()},
                                            {"description", text()},
                                            {"clear", type("boolean")}},
                                           {"id"});
    const auto addRoadSchema = strictShape({{"from", intOrHex()},
                                            {"to", intOrHex()},
                                            {"waypoints", list(list(numVal))},
                                            {"dots", list(list(intOrHex()))}},
                                           {"from", "to"});
    const auto setRoadSchema = strictShape({{"id", intOrHex()},
                                            {"from", intOrHex()},
                                            {"to", intOrHex()},
                                            {"waypoints", list(list(numVal))},
                                            {"dots", list(list(intOrHex()))}},
                                           {"id"});
    registry.add("campaign.map.set", mapCommands, writesProject, noPage,
                 "update 1-based campaign map nodes, clear/startEmpty, or add/edit/remove roads",
                 {{"node", mapNodeSchema},
                  {"nodes", list(mapNodeSchema)},
                  {"addRoad", addRoadSchema},
                  {"addRoads", list(addRoadSchema)},
                  {"setRoad", setRoadSchema},
                  {"setRoads", list(setRoadSchema)},
                  {"removeRoad", intOrHex()},
                  {"clear", type("boolean")},
                  {"startEmpty", intOrHex()}},
                 {},
                 shape({{"updated", type("boolean")},
                        {"addedRoadId", number()},
                        {"addedRoadIds", list(number())},
                        {"totalRoads", number()}},
                       {"updated", "addedRoadId", "addedRoadIds", "totalRoads"}),
                 {{"node", QJsonObject{{"id", 1}, {"name", "Winnea"}}}},
                 "clear:true starts an empty map at node 1. startEmpty selects the starting node. "
                 "node.clear removes one unconnected node.");
}
} // namespace lordly
