#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/project.h"
#include "engine/squad_members.h"
#include "engine/squad_route.h"
#include <QSet>

namespace lordly {
namespace {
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
    case SquadBehavior::WaitDormant:
        return "WaitDormant";
    case SquadBehavior::GuardAndFace:
        return "GuardAndFace";
    case SquadBehavior::AdvanceAndGuard:
        return "AdvanceAndGuard";
    case SquadBehavior::AdvanceAndDefend:
        return "AdvanceAndDefend";
    case SquadBehavior::EvadeAndIntercept:
        return "EvadeAndIntercept";
    case SquadBehavior::EvadeAndDefend:
        return "EvadeAndDefend";
    }
    return "Guard";
}

SquadBehavior parseBehavior(const QString &s) {
    if (s.compare("Guard", Qt::CaseInsensitive) == 0)
        return SquadBehavior::Guard;
    if (s.compare("Intercept", Qt::CaseInsensitive) == 0)
        return SquadBehavior::Intercept;
    if (s.compare("GuardAndFace", Qt::CaseInsensitive) == 0)
        return SquadBehavior::GuardAndFace;
    if (s.compare("Move", Qt::CaseInsensitive) == 0)
        return SquadBehavior::Move;
    if (s.compare("MoveAndAttack", Qt::CaseInsensitive) == 0)
        return SquadBehavior::MoveAndAttack;
    if (s.compare("HitAndRun", Qt::CaseInsensitive) == 0)
        return SquadBehavior::HitAndRun;
    if (s.compare("AdvanceAndGuard", Qt::CaseInsensitive) == 0)
        return SquadBehavior::AdvanceAndGuard;
    if (s.compare("AdvanceAndDefend", Qt::CaseInsensitive) == 0)
        return SquadBehavior::AdvanceAndDefend;
    if (s.compare("Evade", Qt::CaseInsensitive) == 0)
        return SquadBehavior::Evade;
    if (s.compare("EvadeAndIntercept", Qt::CaseInsensitive) == 0)
        return SquadBehavior::EvadeAndIntercept;
    if (s.compare("EvadeAndDefend", Qt::CaseInsensitive) == 0)
        return SquadBehavior::EvadeAndDefend;
    if (s.compare("Retreat", Qt::CaseInsensitive) == 0)
        return SquadBehavior::Retreat;
    throw Error("behavior must be Guard, Intercept, GuardAndFace, Move, MoveAndAttack, "
                "AdvanceAndGuard, HitAndRun, AdvanceAndDefend, Evade, EvadeAndIntercept, "
                "EvadeAndDefend, or Retreat");
}

QJsonArray serializeMembers(const Project &p, const QVector<CustomMember> &members) {
    QJsonArray out;
    for (const auto &m : members) {
        const QString clsName = (m.classId >= 0 && m.classId < p.records(Table::Classes).size())
                                    ? p.record(Table::Classes, m.classId).name.simplified()
                                    : QString();
        out.append(QJsonObject{{"classId", m.classId},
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

QJsonValue handleScenario(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const QString op = o["op"].toString();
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
            rows.append(QJsonObject{{"key", s.key},
                                    {"name", s.name},
                                    {"startHour", s.layout.startHour()},
                                    {"startMinute", s.layout.startMinute()},
                                    {"baseLevel", s.layout.baseLevel()},
                                    {"squadCount", s.squads.size()},
                                    {"nodeCount", s.layout.nodes.size()},
                                    {"conditionCount", s.layout.conditions.size()},
                                    {"modified", s.json() != sc.original(s.key).json()}});
        }
        return rows;
    }

    if (op == "scenario") {
        agentRequireRev0(p, op);
        p.loadScenarios();
        const auto &sc = *p.scenarios();
        const QJsonValue keyVal = o.contains("key") ? o["key"] : o["id"];
        const int key = agentBoundedInt(keyVal, "key", 1, ScenarioResources::keyCount - 1);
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
            const int legionGroup = LegionLayout::groupAt(s.layout, row);
            const int legionPattern = LegionLayout::patternAt(s.layout, row);
            const int legionLeader = LegionLayout::leaderRow(s.layout, row);
            squads.append(
                QJsonObject{{"row", row},
                            {"deploymentId", int(u8(dep, 0) & 127)},
                            {"allied", bool(u8(dep, 0) & 128)},
                            {"x", u8(dep, 3)},
                            {"z", u8(dep, 4)},
                            {"independent", independentSquad(sqBytes)},
                            {"carryingCapacity", Scenarios::carryingCapacity(sqBytes, classes)},
                            {"legionGroup", legionGroup},
                            {"legionPattern", legionPattern},
                            {"legionLeaderRow", legionLeader},
                            {"isLegionFollower", LegionLayout::isFollower(s.layout, row)},
                            {"members", serializeMembers(p, members)},
                            {"command", cmdObj},
                            {"routeRows", routeNodes}});
        }
        QJsonArray legions;
        for (const auto &l : LegionLayout::legions(s.layout)) {
            QJsonArray memberRows;
            for (int mr : l.memberRows)
                memberRows.append(mr);
            legions.append(QJsonObject{{"groupId", l.groupId},
                                       {"pattern", l.pattern},
                                       {"patternName", LegionLayout::patternName(l.pattern)},
                                       {"leaderRow", l.leaderRow},
                                       {"memberRows", memberRows}});
        }
        return QJsonObject{{"key", s.key},
                           {"name", s.name},
                           {"startHour", s.layout.startHour()},
                           {"startMinute", s.layout.startMinute()},
                           {"baseLevel", s.layout.baseLevel()},
                           {"bgmTrack", s.bgmTrack},
                           {"squadCount", s.squads.size()},
                           {"legions", legions},
                           {"squads", squads}};
    }

    if (op == "scenario.set") {
        agentRequireRev0(p, op);
        p.loadScenarios();
        auto sc = *p.scenarios();
        const auto classes = p.classData();
        const QJsonValue keyVal = o.contains("key") ? o["key"] : o["id"];
        const int key = agentBoundedInt(keyVal, "key", 1, ScenarioResources::keyCount - 1);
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
            if (o.contains("bgmTrack"))
                sc.setBgmTrack(key, agentBoundedInt(o["bgmTrack"], "bgmTrack", 0, 127));
            auto configureSquad = [&](int row, const QJsonObject &sq) {
                if (sq.contains("members")) {
                    const auto members = parseMembers(p, sq["members"]);
                    validateSquadFormation(members, classes);
                    const auto updated = editSquadMembers(sc.scenario(key).squads[row], members);
                    sc.setSquad(key, row, updated, classes);
                }
                const bool hasAllied = sq.contains("allied") || sq.contains("ally");
                if (sq.contains("allied") && sq.contains("ally") &&
                    sq["allied"].toBool() != sq["ally"].toBool())
                    throw Error("Specify only one of allied or ally (they disagree)");
                if (sq.contains("x") || sq.contains("z") || sq.contains("y") || hasAllied) {
                    auto dep = sc.scenario(key).layout.deployments[row];
                    if (hasAllied) {
                        const bool isAllied =
                            sq.contains("allied") ? sq["allied"].toBool() : sq["ally"].toBool();
                        const quint8 idBits = u8(dep, 0) & 127;
                        put8(dep, 0, quint8(idBits | (isAllied ? 128 : 0)));
                    }
                    if (sq.contains("x"))
                        put8(dep, 3, quint8(agentBoundedInt(sq["x"], "x", 0, 255)));
                    if (sq.contains("z") || sq.contains("y")) {
                        const QJsonValue zv = sq.contains("z") ? sq["z"] : sq["y"];
                        put8(dep, 4, quint8(agentBoundedInt(zv, "z", 0, 255)));
                    }
                    sc.setDeployment(key, row, dep, classes);
                }
                if (sq.contains("command")) {
                    const auto c = sq["command"].toObject();
                    SquadCommand cmd;
                    cmd.behavior = parseBehavior(agentReqStr(c, "behavior"));
                    cmd.x = c.contains("x") ? agentBoundedInt(c["x"], "x", 0, 255) : 128;
                    const QJsonValue zv = c.contains("z") ? c["z"] : c["y"];
                    cmd.z = !zv.isUndefined() ? agentBoundedInt(zv, "z", 0, 255) : 128;
                    sc.setSquadCommand(key, row, cmd, classes);
                }
                if (sq.contains("legionGroup") || sq.contains("legionPattern")) {
                    const auto &curLay = sc.scenario(key).layout;
                    const int grp = sq.contains("legionGroup")
                                        ? agentBoundedInt(sq["legionGroup"], "legionGroup", 0, 255)
                                        : LegionLayout::groupAt(curLay, row);
                    const int pat = sq.contains("legionPattern")
                                        ? agentBoundedInt(sq["legionPattern"], "legionPattern", 0, 6)
                                        : LegionLayout::patternAt(curLay, row);
                    sc.setRouteGroup(key, row, grp, pat, classes);
                }
            };
            if (o.contains("addSquadTemplateRow")) {
                const int maxTpl = int(sc.scenario(key).squads.size()) - 1;
                const int tpl =
                    agentBoundedInt(o["addSquadTemplateRow"], "addSquadTemplateRow", -1, maxTpl);
                sc.addSquad(key, tpl, classes);
            }
            auto applyAddSquad = [&](const QJsonObject &as) {
                const int maxTpl = int(sc.scenario(key).squads.size()) - 1;
                const int tpl = as.contains("templateRow")
                                    ? agentBoundedInt(as["templateRow"], "templateRow", -1, maxTpl)
                                    : -1;
                const int newRow = sc.addSquad(key, tpl, classes);
                configureSquad(newRow, as);
            };
            if (o.contains("addSquad"))
                applyAddSquad(o["addSquad"].toObject());
            if (o.contains("addSquads")) {
                for (const auto &av : o["addSquads"].toArray())
                    applyAddSquad(av.toObject());
            }
            if (o.contains("squad")) {
                const auto sq = o["squad"].toObject();
                const int row = agentBoundedInt(sq["row"], "squad.row", 0,
                                                int(sc.scenario(key).squads.size()) - 1);
                configureSquad(row, sq);
            }
            if (o.contains("squads")) {
                for (const auto &sv : o["squads"].toArray()) {
                    const auto sq = sv.toObject();
                    const int row = agentBoundedInt(sq["row"], "squad.row", 0,
                                                    int(sc.scenario(key).squads.size()) - 1);
                    configureSquad(row, sq);
                }
            }
            if (o.contains("removeSquadRow")) {
                const int row = agentBoundedInt(o["removeSquadRow"], "removeSquadRow", 0,
                                                int(sc.scenario(key).squads.size()) - 1);
                sc.removeSquad(key, row, classes);
            }
        }
        p.setScenarios(sc.json());
        edited = true;
        return handleScenario(ctx, QJsonObject{{"op", "scenario"}, {"key", key}});
    }

    if (op == "encounters") {
        agentRequireRev0(p, op);
        p.loadEncounters();
        const auto &enc = *p.encounters();
        const int totalPools = int(enc.poolBytes().size()) / (enc.slotsPerPool() * 2);
        QVector<int> poolIds;
        if (o.contains("pool"))
            poolIds << agentBoundedInt(o["pool"], "pool", 1, totalPools);
        else
            for (int i = 1; i <= totalPools; ++i)
                poolIds << i;
        QJsonArray pools;
        for (int pool : poolIds) {
            QJsonArray slotsArr;
            for (int s = 0; s < enc.slotsPerPool(); ++s) {
                if (!o["includeDeleted"].toBool(false) && p.contentDeleted("pools", s))
                    continue;
                const int c0 = enc.classAt(pool, s, 0), c1 = enc.classAt(pool, s, 1);
                slotsArr.append(QJsonObject{{"slot", s},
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
        return res;
    }

    if (op == "encounter.set") {
        agentRequireRev0(p, op);
        p.loadEncounters();
        auto enc = *p.encounters();
        const int classCount = int(p.records(Table::Classes).size());
        const int totalPools = int(enc.poolBytes().size()) / (enc.slotsPerPool() * 2);
        if (o.contains("poolSlot")) {
            const auto ps = o["poolSlot"].toObject();
            const int pool = agentBoundedInt(ps["pool"], "pool", 1, totalPools);
            const int slot = agentBoundedInt(ps["slot"], "slot", 0, enc.slotsPerPool() - 1);
            const int first =
                agentBoundedInt(ps["firstClassId"], "firstClassId", 0, classCount - 1);
            const int second =
                agentBoundedInt(ps["secondClassId"], "secondClassId", 0, classCount - 1);
            enc.setPair(pool, slot, first, second, classCount);
        }
        if (o.contains("terrain")) {
            const auto tr = o["terrain"].toObject();
            const int t =
                agentBoundedInt(tr["terrain"], "terrain", 0, Encounters::terrainCount - 1);
            const int rate =
                tr.contains("rate") ? agentBoundedInt(tr["rate"], "rate", 0, 255) : enc.rate(t);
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
        return true;
    }

    if (op == "training") {
        agentRequireRev0(p, op);
        p.loadTraining();
        const auto &tr = *p.training();
        const QString query = o["query"].toString().trimmed();
        const int filterNode = o.contains("node") ? agentBoundedInt(o["node"], "node", 1, 48) : -1;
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
        return rows;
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
        return QJsonObject{{"row", targetRow},
                           {"node", updatedRow.node},
                           {"slot", updatedRow.slot},
                           {"name", updatedRow.name},
                           {"price", updatedRow.price},
                           {"members", serializeMembers(p, squadMembers(updatedRow.squad))}};
    }
    throw Error("No domain handler for " + op);
}
} // namespace

void registerScenarioOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    registry.add("scenarios", handleScenario, readOnly, arrayPage,
                 "list scenarios with start time, base level and squad/route counts",
                 {{"query", text()}}, {}, list(object()), {});
    registry.add("scenario", handleScenario, readOnly, noPage,
                 "read a scenario's full decoded squads, 3x3 formations, equipment, AI orders and "
                 "routes",
                 {{"key", intOrHex()}, {"id", intOrHex()}}, {}, object(), {{"key", 1}});
    const auto memberSchema = strictShape({{"classId", intOrHex()},
                                           {"cell", intOrHex()},
                                           {"levelOffset", intOrHex()},
                                           {"equipment", list(intOrHex())}},
                                          {"classId", "cell"});
    const auto squadCmdSchema = strictShape(
        {{"behavior", options({"Guard", "Intercept", "GuardAndFace", "Move", "MoveAndAttack",
                               "AdvanceAndGuard", "HitAndRun", "AdvanceAndDefend", "Evade",
                               "EvadeAndIntercept", "EvadeAndDefend", "Retreat"})},
         {"x", intOrHex()},
         {"z", intOrHex()},
         {"y", intOrHex()}},
        {"behavior"});
    const auto squadEditSchema = strictShape({{"row", intOrHex()},
                                              {"members", list(memberSchema)},
                                              {"command", squadCmdSchema},
                                              {"x", intOrHex()},
                                              {"z", intOrHex()},
                                              {"y", intOrHex()},
                                              {"allied", type("boolean")},
                                              {"ally", type("boolean")},
                                              {"legionGroup", boundedIntOrHex(0, 255)},
                                              {"legionPattern", boundedIntOrHex(0, 6)}},
                                             {"row"});
    const auto addSquadSchema = strictShape({{"templateRow", intOrHex()},
                                             {"members", list(memberSchema)},
                                             {"command", squadCmdSchema},
                                             {"x", intOrHex()},
                                             {"z", intOrHex()},
                                             {"y", intOrHex()},
                                             {"allied", type("boolean")},
                                             {"ally", type("boolean")},
                                             {"legionGroup", boundedIntOrHex(0, 255)},
                                             {"legionPattern", boundedIntOrHex(0, 6)}});
    registry.add(
        "scenario.set", handleScenario, writesProject, noPage,
        "update scenario time/baseLevel/bgmTrack or add/edit/remove squads, Legions, members and AI commands",
        {{"key", intOrHex()},
         {"id", intOrHex()},
         {"startHour", intOrHex()},
         {"startMinute", intOrHex()},
         {"baseLevel", intOrHex()},
         {"bgmTrack", boundedIntOrHex(0, 127)},
         {"addSquadTemplateRow", intOrHex()},
         {"addSquad", addSquadSchema},
         {"addSquads", list(addSquadSchema)},
         {"squad", squadEditSchema},
         {"squads", list(squadEditSchema)},
         {"removeSquadRow", intOrHex()},
         {"restore", type("boolean")}},
        {}, object(), {{"key", 1}, {"baseLevel", 5}});
    registry.add(
        "encounters", handleScenario, readOnly, noPage,
        "read neutral encounter pools, terrain rates, global rate and custom squads",
        {{"pool", boundedIntOrHex(1, Encounters::poolCount)},
         {"includeDeleted", type("boolean")},
         {"includeRewards", type("boolean")},
         {"includePersuasion", type("boolean")}},
        {}, object(), {{"pool", 1}},
        "Omit pool to list all 45 1-based encounter pools (1..45), or pass pool in 1..45.");
    registry.add(
        "encounter.set", handleScenario, writesProject, noPage,
        "update encounter pool pairs, terrain rates, global rate or custom squads",
        {{"poolSlot", strictShape({{"pool", boundedIntOrHex(1, Encounters::poolCount)},
                                   {"slot", intOrHex()},
                                   {"firstClassId", intOrHex()},
                                   {"secondClassId", intOrHex()}},
                                  {"pool", "slot", "firstClassId", "secondClassId"})},
         {"terrain",
          strictShape({{"terrain", intOrHex()}, {"rate", intOrHex()}, {"lookup", intOrHex()}},
                      {"terrain"})},
         {"globalRate", object()},
         {"customSquad", object()},
         {"removeCustomSquad",
          strictShape({{"scenarioKey", intOrHex()}, {"terrainSlot", intOrHex()}},
                      {"scenarioKey", "terrainSlot"})}},
        {}, type("boolean"),
        {{"poolSlot",
          QJsonObject{{"pool", 1}, {"slot", 0}, {"firstClassId", 5}, {"secondClassId", 5}}}});
    const auto opponent = shape({{"row", number()},
                                 {"node", number()},
                                 {"slot", number()},
                                 {"name", text()},
                                 {"price", number()},
                                 {"feeAtLevel10", number()},
                                 {"members", list(object())}},
                                {"row", "node", "slot", "name", "price", "members"});
    registry.add("training", handleScenario, readOnly, arrayPage,
                 "read training opponents, price factors and 3x3 squad formations",
                 {{"node", intOrHex()}, {"query", text()}}, {}, list(opponent), {});
    registry.add("training.set", handleScenario, writesProject, noPage,
                 "update a training opponent's price factor or 3x3 squad members",
                 {{"row", intOrHex()},
                  {"node", intOrHex()},
                  {"slot", intOrHex()},
                  {"price", intOrHex()},
                  {"members", list(memberSchema)}},
                 {}, opponent, {{"row", 0}, {"price", 20}});
}
} // namespace lordly
