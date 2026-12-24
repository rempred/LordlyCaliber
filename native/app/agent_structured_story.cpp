#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/event_authoring.h"
#include "engine/event_lifter.h"
#include "engine/event_simulator.h"
#include "engine/new_campaign.h"
#include "engine/project.h"

namespace lordly {
namespace {
QJsonValue handleStory(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    auto &files = ctx.files;
    const QString op = o["op"].toString();
    if (op == "events") {
        agentRequireRev0(p, op);
        p.loadSceneEvents();
        const auto &ev = *p.sceneEvents();
        const QString query = o["query"].toString().trimmed();
        const int filterRow =
            o.contains("row") ? agentBoundedInt(o["row"], "row", 0, SceneEvents::rowCapacity - 1)
                              : -1;
        const bool allSites = o["allSites"].toBool(false);
        QJsonArray sitesArr;
        for (auto it = SceneEvents::sites().cbegin(); it != SceneEvents::sites().cend(); ++it) {
            const auto &s = it.value();
            if (filterRow >= 0 && !allSites && s.row != filterRow)
                continue;
            if (!query.isEmpty() && !s.id.contains(query, Qt::CaseInsensitive) &&
                !s.name.contains(query, Qt::CaseInsensitive) &&
                !s.mission.contains(query, Qt::CaseInsensitive))
                continue;
            sitesArr.append(QJsonObject{{"id", s.id},
                                        {"name", s.name},
                                        {"role", s.role},
                                        {"mission", s.mission},
                                        {"row", s.row},
                                        {"defaultSelector", s.selector},
                                        {"boundSelector", ev.target(s.id)}});
        }
        QJsonObject res{
            {"sites", sitesArr}, {"customFlags", ev.customFlags()}, {"flagEdits", ev.flagEdits()}};
        if (filterRow >= 0) {
            const int row = filterRow;
            QJsonArray scenKeys;
            for (int k : ev.scenarioKeys(row))
                scenKeys.append(k);
            res["rowInfo"] =
                QJsonObject{{"row", row},
                            {"missionName", ev.missionName(row)},
                            {"scenarioKeys", scenKeys},
                            {"authoringSupported", EventAuthoring::supported(row)},
                            {"isWorldMapRow", EventAuthoring::isWorldMapRow(row)},
                            {"isCampaignGlobalRow", EventAuthoring::isCampaignGlobalRow(row)},
                            {"customMissionSlot", SceneEvents::customMissionRow(row)}};
            if (o.contains("liftEntry")) {
                const int lGroup = agentBoundedInt(o["liftGroup"], "liftGroup", 0, 5);
                const int lEntry = agentBoundedInt(o["liftEntry"], "liftEntry", 0, 65534);
                const auto lifted = EventLifter::lift(ev.program(row), row, lGroup, lEntry);
                QJsonObject lo{{"ok", lifted.ok}};
                if (lifted.ok)
                    lo["tree"] = lifted.tree;
                else {
                    lo["reason"] = lifted.reason;
                    QJsonArray uArr;
                    for (int off : lifted.unsupportedOffsets)
                        uArr.append(off);
                    lo["unsupportedOffsets"] = uArr;
                }
                res["lifted"] = lo;
            }
        }
        if (o["includeCatalog"].toBool(false)) {
            QJsonObject triggers, conditions, actions;
            const auto trMap = EventAuthoring::triggers();
            for (auto it = trMap.cbegin(); it != trMap.cend(); ++it)
                triggers[QString::number(it.key())] = it.value();
            for (const auto &ct : EventAuthoring::conditionTypes())
                conditions[ct.type] = QJsonObject{{"name", ct.name}, {"group", ct.group}};
            for (const auto &at : EventAuthoring::actionTypes())
                actions[at.type] = QJsonObject{{"name", at.name}, {"group", at.group}};
            res["catalog"] = QJsonObject{
                {"triggers", triggers}, {"conditions", conditions}, {"actions", actions}};
        }
        return res;
    }

    if (op == "event.check") {
        agentRequireRev0(p, op);
        p.loadSceneEvents();
        p.loadScenePrograms();
        p.loadScenarios();
        const auto &ev = *p.sceneEvents();
        const auto &sp = *p.scenePrograms();
        QJsonObject res;
        const bool runDiag = o["diagnostics"].toBool(true);
        if (o.contains("row")) {
            const int row = agentBoundedInt(o["row"], "row", 0, SceneEvents::rowCapacity - 1);
            const auto state = o.contains("state") && o["state"].isObject()
                                   ? EventSimulationState::fromJson(o["state"].toObject())
                                   : EventSimulationState{};
            EventSimulationResult sim;
            if (EventAuthoring::isWorldMapRow(row)) {
                const int loc = agentBoundedInt(o["location"], "location", 0, 53);
                sim = EventSimulator::simulateWorldLocation(p.rom(), ev, row, loc, state);
            } else {
                const int group =
                    o.contains("group") ? agentBoundedInt(o["group"], "group", 0, 5) : 0;
                const int entry =
                    o.contains("entry") ? agentBoundedInt(o["entry"], "entry", 0, 65534) : -1;
                sim = EventSimulator::simulateGroup(p.rom(), ev, row, group, state, entry);
            }
            res["simulation"] = sim.toJson();
        }
        if (runDiag) {
            const int onlyRow =
                o.contains("row") && !o["allRowsDiagnostics"].toBool(false)
                    ? agentBoundedInt(o["row"], "row", 0, SceneEvents::rowCapacity - 1)
                    : -1;
            int templateCount = 556;
            if (p.scenarios() && p.hasClassData()) {
                templateCount = int(p.scenarios()->plan(p.classData()).enemies.size() / 35);
            }
            const auto diags = EventSimulator::diagnostics(p.rom(), ev, sp, templateCount, onlyRow);
            QJsonArray dArr;
            for (const auto &d : diags)
                dArr.append(d.toJson());
            res["diagnostics"] = dArr;
        }
        return res;
    }

    if (op == "event.set") {
        agentRequireRev0(p, op);
        p.loadSceneEvents();
        p.loadScenePrograms();
        auto ev = *p.sceneEvents();
        const auto &sp = *p.scenePrograms();
        int createdRow = -1;
        if (o.contains("bind")) {
            const auto b = o["bind"].toObject();
            ev.bind(agentReqStr(b, "site"), agentBoundedInt(b["selector"], "selector", 0, 65535),
                    sp);
        }
        if (o.contains("restoreSite"))
            ev.restore(agentReqStr(o, "restoreSite"));
        if (o.contains("unlockNodeAfter")) {
            const auto u = o["unlockNodeAfter"].toObject();
            ev.unlockNodeAfter(agentBoundedInt(u["row"], "row", 0, SceneEvents::rowCapacity - 1),
                               agentBoundedInt(u["node"], "node", 0, 48),
                               u["enabled"].toBool(true));
        }
        if (o.contains("worldRules")) {
            const auto wr = o["worldRules"].toObject();
            if (!wr["rules"].isArray())
                throw Error("worldRules.rules must be an array");
            const int node = agentBoundedInt(wr["node"], "node", 1, 40);
            if (wr.contains("replace"))
                ev.setWorldNodeReplace(node, wr["replace"].toBool());
            ev.setWorldRules(node, wr["rules"].toArray());
        }
        if (o.contains("retailSkip")) {
            const auto rs = o["retailSkip"].toObject();
            const int row = agentBoundedInt(rs["row"], "retailSkip.row", 4, SceneEvents::retailRowCount - 1);
            const int anchor = agentBoundedInt(rs["anchor"], "retailSkip.anchor", 12, 65534);
            QVector<int> offsets;
            if (rs.contains("offsets")) {
                if (!rs["offsets"].isArray())
                    throw Error("retailSkip.offsets must be an array");
                for (const auto &v : rs["offsets"].toArray())
                    offsets << agentBoundedInt(v, "retailSkip.offsets[]", 12, 65534);
            }
            ev.setRetailSkip(row, anchor, offsets, sp);
        }
        if (o.contains("createMission")) {
            const auto cm = o["createMission"].toObject();
            createdRow = ev.createMission(
                agentBoundedInt(cm["location"], "location", 1, 40),
                agentBoundedInt(cm["scenarioKey"], "scenarioKey", 1, 255), agentReqStr(cm, "name"),
                agentBoundedInt(cm["openingScene"], "openingScene", -1, 65535),
                agentBoundedInt(cm["victoryScene"], "victoryScene", -1, 65535), sp,
                cm.contains("prerequisiteFlag")
                    ? agentBoundedInt(cm["prerequisiteFlag"], "prerequisiteFlag", -1, 1024)
                    : -1);
        }
        if (o.contains("trees")) {
            if (o["trees"].isArray()) {
                if (!o.contains("row"))
                    throw Error(
                        "Top-level trees array requires top-level row (or pass trees: {row, trees: [...]})");
                ev.setTrees(agentBoundedInt(o["row"], "row", 0, SceneEvents::rowCapacity - 1),
                            o["trees"].toArray(), sp);
            } else if (o["trees"].isObject()) {
                const auto tr = o["trees"].toObject();
                if (!tr["trees"].isArray())
                    throw Error("trees.trees must be an array");
                const QJsonValue rowVal = tr.contains("row") ? tr["row"] : o["row"];
                ev.setTrees(agentBoundedInt(rowVal, "row", 0, SceneEvents::rowCapacity - 1),
                            tr["trees"].toArray(), sp);
            } else {
                throw Error(
                    "trees must be an array (with top-level row) or an object {row, trees: [...]}");
            }
        }
        if (o.contains("trigger")) {
            const auto tg = o["trigger"].toObject();
            if (!tg["trigger"].isObject())
                throw Error("trigger.trigger must be an object");
            ev.setTrigger(agentBoundedInt(tg["row"], "row", 0, SceneEvents::rowCapacity - 1),
                          agentBoundedInt(tg["entry"], "entry", 0, 65534), tg["trigger"].toObject(),
                          sp);
        }
        if (o.contains("restoreFlags"))
            ev.restoreFlags(agentBoundedInt(o["restoreFlags"], "restoreFlags", 0,
                                            SceneEvents::rowCapacity - 1));
        p.setSceneEvents(ev.json());
        edited = true;
        QJsonObject res{{"updated", true}};
        if (createdRow >= 0)
            res["createdMissionRow"] = createdRow;
        return res;
    }

    if (op == "campaign.setup") {
        agentRequireRev0(p, op);
        p.loadSceneEvents();
        const auto cur = NewCampaign::settings(*p.sceneEvents());
        auto view = cur.isEmpty() ? NewCampaign::defaults(p, 1) : cur;
        if (!o["includeSaveBytes"].toBool(false)) {
            QJsonArray slimArmies;
            for (const auto &av : view["armies"].toArray()) {
                auto a = av.toObject();
                a.remove("save");
                slimArmies.append(a);
            }
            view["armies"] = slimArmies;
        }
        if (cur.isEmpty())
            return QJsonObject{{"initialized", false}, {"defaults", view}};
        view["initialized"] = true;
        return view;
    }

    if (op == "campaign.setup.set") {
        agentRequireRev0(p, op);
        p.loadSceneEvents();
        p.loadCampaignMap();
        const auto existing = NewCampaign::settings(*p.sceneEvents());
        const bool doInit = o["initialize"].toBool(false);
        if (existing.isEmpty() && !doInit)
            throw Error("campaign.setup.set requires initialize: true to replace active squads, "
                        "deployments, story handlers and event bindings");
        const bool hasLoc = o.contains("location") || o.contains("startingLocation");
        const QJsonValue locVal = o.contains("location") ? o["location"] : o["startingLocation"];
        const int defaultLoc = hasLoc ? agentBoundedInt(locVal, "location", 1, 40)
                               : existing.contains("location") ? existing["location"].toInt(1)
                                                               : 1;
        QJsonObject cfg = existing.isEmpty() ? NewCampaign::defaults(p, defaultLoc) : existing;
        if (hasLoc) {
            cfg["location"] = defaultLoc;
            if (!o.contains("locations") && existing.isEmpty())
                cfg["locations"] = QJsonArray{defaultLoc};
        }
        if (o.contains("locations")) {
            if (!o["locations"].isArray())
                throw Error("locations must be an array of 1-based world map node IDs (1..40)");
            QJsonArray locs;
            for (const auto &lv : o["locations"].toArray())
                locs.append(agentBoundedInt(lv, "locations[]", 1, 40));
            cfg["locations"] = locs;
        }
        if (o.contains("clearWorldMap"))
            cfg["keepWorldMap"] = !o["clearWorldMap"].toBool();
        for (const char *boolKey : {"keepWorldMap", "keepScenarioMaps"}) {
            if (o.contains(QLatin1String(boolKey)))
                cfg[QLatin1String(boolKey)] = o[QLatin1String(boolKey)].toBool();
        }
        if (o.contains("excludedBattlefields")) {
            if (!o["excludedBattlefields"].isArray())
                throw Error("excludedBattlefields must be an array");
            QJsonArray ex;
            for (const auto &evVal : o["excludedBattlefields"].toArray())
                ex.append(agentBoundedInt(evVal, "excludedBattlefields[]", 1,
                                          ScenarioResources::keyCount - 1));
            cfg["excludedBattlefields"] = ex;
        }
        if (o.contains("goth") || o.contains("startingGoth")) {
            const QJsonValue gVal = o.contains("goth") ? o["goth"] : o["startingGoth"];
            cfg["goth"] = agentBoundedInt(gVal, "goth", 0, 99999999);
        }
        if (o.contains("chaos"))
            cfg["chaos"] = agentBoundedInt(o["chaos"], "chaos", 0, 100);
        if (o.contains("army"))
            cfg["army"] = agentBoundedInt(o["army"], "army", 0, NewCampaign::armyCapacity - 1);
        if (o.contains("armies")) {
            if (!o["armies"].isArray())
                throw Error("armies must be an array");
            QJsonArray nextArmies;
            for (const auto &av : o["armies"].toArray()) {
                const auto a = av.toObject();
                const int aid =
                    agentBoundedInt(a["id"], "armies[].id", 0, NewCampaign::armyCapacity - 1);
                const QString aname = agentReqStr(a, "name");
                QByteArray sraBytes;
                if (a.contains("saveFile") && !a["saveFile"].toString().isEmpty()) {
                    sraBytes = files.read(a["saveFile"].toString());
                } else if (a.contains("save") && !a["save"].toString().isEmpty()) {
                    sraBytes = QByteArray::fromBase64(a["save"].toString().toLatin1());
                } else if (!existing.isEmpty()) {
                    try {
                        sraBytes = NewCampaign::armyBytes(existing, aid);
                    } catch (const Error &) {
                        sraBytes = SaveDocument::newArmy(p).serialize();
                    }
                } else {
                    sraBytes = SaveDocument::newArmy(p).serialize();
                }
                if (a.contains("slot") || a.contains("saveFile") || a.contains("save")) {
                    auto doc = SaveDocument::open(p.runtimeRom(), sraBytes,
                                                  int(p.records(Table::Classes).size()));
                    doc.selectSlot(a.contains("slot") ? agentBoundedInt(a["slot"], "slot", 0, 1)
                                                      : 0);
                    sraBytes = doc.serializeStartingArmy();
                }
                nextArmies.append(NewCampaign::army(p, aid, aname, sraBytes));
            }
            cfg["armies"] = nextArmies;
        }
        if (doInit) {
            NewCampaign::initialize(p, cfg);
        } else {
            NewCampaign::configure(p, cfg);
            const bool world = o.contains("keepWorldMap") || o.contains("clearWorldMap");
            const bool scenarios =
                o.contains("keepScenarioMaps") && !o.contains("excludedBattlefields");
            if (world || scenarios)
                NewCampaign::applyLayoutOptions(p, world, scenarios);
        }
        edited = true;
        return handleStory(ctx, QJsonObject{{"op", "campaign.setup"}});
    }
    throw Error("No domain handler for " + op);
}
} // namespace

void registerStoryOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    registry.add(
        "events", handleStory, readOnly, noPage,
        "inspect story/scenario event sites, bindings, custom flags and authoring catalogs",
        {{"row", intOrHex()},
         {"allSites", type("boolean")},
         {"query", text()},
         {"includeCatalog", type("boolean")},
         {"liftGroup", intOrHex()},
         {"liftEntry", intOrHex()}},
        {}, object(), {{"row", 1}},
        "When row is provided, sites is filtered to that event row unless allSites is true. "
        "Pass liftGroup and liftEntry with row to attempt lossless lifting of a retail handler to an editable tree.");
    const auto eventTreeSchema = strictShape({{"id", text()},
                                              {"name", text()},
                                              {"group", intOrHex()},
                                              {"target", intOrHex()},
                                              {"relativeTo", either({text(), intOrHex()})},
                                              {"after", type("boolean")},
                                              {"nodes", list(object())},
                                              {"steps", list(object())}},
                                             {"id", "name"});
    registry.add(
        "event.set", handleStory, writesProject, noPage,
        "bind scenes, manage flags/missions/world rules or compile structured event trees",
        {{"bind", strictShape({{"site", text()}, {"selector", intOrHex()}}, {"site", "selector"})},
         {"restoreSite", text()},
         {"unlockNodeAfter", strictShape({{"row", boundedIntOrHex(2, SceneEvents::rowCapacity - 1)},
                                          {"node", boundedIntOrHex(0, 48)},
                                          {"enabled", type("boolean")}},
                                         {"row", "node"})},
         {"worldRules",
          strictShape({{"node", intOrHex()}, {"rules", list(object())}, {"replace", type("boolean")}},
                      {"node", "rules"})},
         {"retailSkip",
          strictShape({{"row", intOrHex()}, {"anchor", intOrHex()}, {"offsets", list(intOrHex())}},
                      {"row", "anchor"})},
         {"createMission",
          strictShape({{"location", boundedIntOrHex(1, 40)},
                       {"scenarioKey", intOrHex()},
                       {"name", text()},
                       {"openingScene", intOrHex()},
                       {"victoryScene", intOrHex()},
                       {"prerequisiteFlag", intOrHex()}},
                      {"location", "scenarioKey", "name", "openingScene", "victoryScene"})},
         {"row", intOrHex()},
         {"trees", QJsonObject{{"oneOf", QJsonArray{list(eventTreeSchema),
                                                    strictShape({{"row", intOrHex()},
                                                                 {"trees", list(eventTreeSchema)}},
                                                                {"row", "trees"})}},
                               {"properties",
                                QJsonObject{{"row", intOrHex()}, {"trees", list(eventTreeSchema)}}},
                               {"items", eventTreeSchema}}},
         {"trigger",
          strictShape({{"row", intOrHex()}, {"entry", intOrHex()}, {"trigger", object()}},
                      {"row", "entry", "trigger"})},
         {"restoreFlags", intOrHex()}},
        {}, object(),
        {{"unlockNodeAfter", QJsonObject{{"row", 4}, {"node", 2}, {"enabled", true}}}},
        "Supports all mission, area investigation, custom mission, and 6-group/1-group global rows "
        "(1..114 except 67 and 70, plus custom slots). "
        "Trees accept either top-level {row, trees: [...]} or nested {trees: {row, trees: [...]}}. "
        "Each tree item uses {id, name, group (0..5), optional target, nodes: [...]}. "
        "Nodes support if (optional else), choice ({scene, branches:[{answer, nodes}], optional "
        "otherwise}), "
        "scene, sceneSubstitution, flag, transientFlag, chaos, chaosDelta, days, goth, "
        "giveItem/takeItem (consumable/equipment), "
        "recruit (including custom templates 556+), removeCharacter, squadState, deathSubject, worldRoad, "
        "worldLocationState, townOwner, "
        "historyEntry, reportSection, prepareBattlefield, startBattlefield, completeMission (optional nextMission, saveMenu), stop, "
        "return, continue. "
        "Conditions support all, any, not, flag, transientFlag, chaos, answer, calendar, town, "
        "squad, squadState, visitingLeaderReady, targetLeaderDefeated, "
        "itemCount, characterInArmy, characterAlignment, goth, worldRoad, townOwner, random.");
    registry.add(
        "event.check", handleStory, readOnly, noPage,
        "simulate event handlers/groups/world routes headlessly and run campaign flag/flow "
        "diagnostics",
        {{"row", intOrHex()},
         {"group", intOrHex()},
         {"location", intOrHex()},
         {"entry", intOrHex()},
         {"state", object()},
         {"diagnostics", type("boolean")},
         {"allRowsDiagnostics", type("boolean")}},
        {},
        shape({{"diagnostics", list(object())},
               {"simulation", shape({{"row", number()},
                                     {"status", text()},
                                     {"totalSteps", number()},
                                     {"trace", list(object())},
                                     {"scenesPlayed", list(object())}},
                                    {"row", "status", "totalSteps", "trace"})}}),
        {{"row", 4}, {"group", 2}, {"state", QJsonObject{{"targetTown", 1}, {"chaos", 60}}}},
        "Runs the deterministic 256-opcode EventSimulator on a mission group, single handler "
        "entry, or World Map location (rows 0/70), "
        "returning execution trace, cutscenes launched, flag/item/recruit/Goth/Chaos/world "
        "changes, and static campaign diagnostics.");

    registry.add(
        "campaign.setup", handleStory, readOnly, noPage,
        "read New Campaign mode settings, starting node/mission/Goth and starting army",
        {{"includeSaveBytes", type("boolean")}}, {}, object(), {},
        "Reads New Campaign mode settings, starting node/Goth/Chaos, and starting army summaries.");
    const auto campaignArmySchema = strictShape({{"id", intOrHex()},
                                                 {"name", text()},
                                                 {"saveFile", text()},
                                                 {"slot", boundedIntOrHex(0, 1)},
                                                 {"save", text()}},
                                                {"id", "name"});
    registry.add(
        "campaign.setup.set", handleStory, writesProject, noPage,
        "configure or disable New Campaign mode, starting node/mission/Goth and starting army",
        {{"initialize", type("boolean")},
         {"location", intOrHex()},
         {"startingLocation", intOrHex()},
         {"locations", list(intOrHex())},
         {"keepWorldMap", type("boolean")},
         {"clearWorldMap", type("boolean")},
         {"keepScenarioMaps", type("boolean")},
         {"excludedBattlefields", list(intOrHex())},
         {"goth", intOrHex()},
         {"startingGoth", intOrHex()},
         {"chaos", intOrHex()},
         {"army", intOrHex()},
         {"armies", list(campaignArmySchema)}},
        {}, object(), {{"initialize", true}, {"location", 1}, {"goth", 5000}},
        "First use requires initialize:true. Initialization replaces active squads, deployments, story handlers and bindings. Omit initialize for updates.");
}
} // namespace lordly
