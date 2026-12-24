#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/project.h"
#include <QSet>
#include <limits>

namespace lordly {
namespace {
QJsonObject consumableDefinition(int id) {
    static const auto definitions = ConsumableEffects::definitions();
    for (const auto &value : definitions)
        if (value.toObject()["itemIds"].toArray().contains(id))
            return value.toObject();
    return {};
}

QJsonObject consumableRow(const Project &p, int id) {
    const auto &effects = *p.consumableEffects();
    const auto definition = consumableDefinition(id);
    const auto modelKey = definition["key"].toString();
    const auto itemKey = QString::number(id);
    QJsonObject row{{"id", id},
                    {"name", p.record(Table::Consumables, id).name.simplified()},
                    {"modelKey", modelKey},
                    {"sharedItemIds", definition["itemIds"].toArray()},
                    {"model", effects.models().value(modelKey).toObject()},
                    {"hasTree", effects.trees().contains(itemKey)},
                    {"hasVisual", effects.visuals().contains(itemKey)}};
    if (effects.trees().contains(itemKey))
        row["tree"] = effects.trees().value(itemKey).toArray();
    return row;
}

QJsonValue rules(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const QString op = o["op"].toString();
    if (op == "consumables.effects") {
        agentRequireRev0(p, op);
        p.loadConsumableEffects();
        QVector<int> ids;
        if (o.contains("ids")) {
            if (!o["ids"].isArray() || o["ids"].toArray().isEmpty())
                throw Error("Expected nonempty ids array");
            for (const auto &v : o["ids"].toArray())
                ids << agentBoundedInt(v, "consumable id", 1,
                                       p.records(Table::Consumables).size() - 1);
        } else {
            for (int id = 1; id < p.records(Table::Consumables).size(); ++id)
                ids << id;
        }
        QJsonArray items;
        for (int id : ids)
            items.append(consumableRow(p, id));
        if (o["includeCatalog"].toBool(false))
            return QJsonObject{{"items", items},
                               {"catalog", ConsumableEffects::catalog()},
                               {"definitions", ConsumableEffects::definitions()}};
        return items;
    }

    if (op == "consumable.effect.set") {
        agentRequireRev0(p, op);
        p.loadConsumableEffects();
        const int id = agentBoundedInt(o["id"], "id", 1, p.records(Table::Consumables).size() - 1);
        if (o.contains("model")) {
            const auto key = consumableDefinition(id)["key"].toString();
            if (key.isEmpty())
                throw Error(QString("Consumable %1 has no editable model").arg(id));
            if (!o["model"].isObject())
                throw Error("model must be an object");
            p.editConsumableEffect(key, o["model"].toObject(),
                                   o["updateHealingDescription"].toBool(true));
        }
        if (o.contains("tree") || o["restoreTree"].toBool(false) ||
            o["restoreVisual"].toBool(false)) {
            auto ce = *p.consumableEffects();
            if (o["restoreTree"].toBool(false))
                ce.restoreTree(id);
            else if (o.contains("tree")) {
                if (!o["tree"].isArray())
                    throw Error("tree must be a JSON array");
                ce.setTree(id, o["tree"].toArray());
            }
            if (o["restoreVisual"].toBool(false))
                ce.restoreVisual(id);
            p.setConsumableEffects(ce.json());
        }
        edited = true;
        return consumableRow(p, id);
    }

    if (op == "rules") {
        p.loadTools();
        const auto &tools = *p.tools();
        const auto &gr = tools.gameRules();
        QJsonArray ruleDefs;
        for (const auto &d : GameRules::definitions()) {
            ruleDefs.append(QJsonObject{{"key", d.key},
                                        {"group", d.group},
                                        {"label", d.label},
                                        {"help", d.help},
                                        {"minimum", d.minimum},
                                        {"maximum", d.maximum},
                                        {"step", d.step},
                                        {"retail", d.retail},
                                        {"percent", d.percent},
                                        {"value", gr.value(d.key)},
                                        {"unavailable", gr.unavailable(d.group)}});
        }
        auto raw = tools.json();
        raw["definitions"] = ruleDefs;
        QJsonArray bfDefs;
        for (const auto &d : BugfixPack::catalog()) {
            QJsonObject entry{{"id", d.id},
                              {"catalogNumber", d.catalogNumber},
                              {"tier", d.tier},
                              {"subgroup", d.subgroup},
                              {"title", d.title},
                              {"summary", d.summary},
                              {"subBugCount", d.subBugCount},
                              {"enabled", tools.bugfixes().isEnabled(d.id)}};
            if (!d.balanceWarning.isEmpty())
                entry["balanceWarning"] = d.balanceWarning;
            bfDefs.append(entry);
        }
        raw["bugfixDefinitions"] = bfDefs;
        raw["hardwareTarget"] =
            tools.hardwareTarget() == HardwareTarget::ExpansionPak8MiB ? "8mb" : "4mb";
        raw["situationBgm"] = tools.situationBgm().json();
        raw["expansionPakRequirements"] = QJsonArray::fromStringList(p.expansionPakRequirements());
        raw["available"] = tools.available();
        if (!tools.unavailableReason().isEmpty())
            raw["unavailableReason"] = tools.unavailableReason();
        return raw;
    }

    if (op == "rules.set") {
        p.loadTools();
        auto current = p.tools()->json();
        for (const char *boolKey : {"chaosFrameCounter", "characterCardLuck", "squadMenuAlignment",
                                    "highAttackStreamSplit", "fatigueTierHud"}) {
            if (o.contains(boolKey)) {
                if (!o[boolKey].isBool())
                    throw Error(QString("%1 must be a boolean").arg(boolKey));
                current[boolKey] = o[boolKey];
            }
        }
        if (o.contains("hardwareTarget")) {
            const QString target = o["hardwareTarget"].toString();
            if (target != "4mb" && target != "8mb")
                throw Error("hardwareTarget must be \"4mb\" or \"8mb\"");
            current["hardwareTarget"] = target;
        }
        if (o.contains("battleBgm")) {
            if (!o["battleBgm"].isObject())
                throw Error("battleBgm must be an object mapping battle music slots to track IDs 0..127");
            auto merged = p.tools()->battleBgm().json();
            const auto patch = o["battleBgm"].toObject();
            for (auto it = patch.begin(); it != patch.end(); ++it)
                merged[it.key()] = agentBoundedInt(it.value(), "battleBgm." + it.key(), 0, 127);
            BattleBgmSettings::fromJson(merged);
            current["battleBgm"] = merged;
        }
        if (o.contains("situationBgm")) {
            if (!o["situationBgm"].isObject())
                throw Error("situationBgm must be an object mapping situation slots to track IDs 0..127");
            auto merged = p.tools()->situationBgm().json();
            const auto patch = o["situationBgm"].toObject();
            for (auto it = patch.begin(); it != patch.end(); ++it)
                merged[it.key()] = agentBoundedInt(it.value(), "situationBgm." + it.key(), 0, 127);
            SituationBgmSettings::fromJson(merged);
            current["situationBgm"] = merged;
        }
        if (o.contains("experienceScalePercent"))
            current["experienceScalePercent"] =
                agentBoundedInt(o["experienceScalePercent"], "experienceScalePercent", 0, 300);
        if (o.contains("gameRules")) {
            if (!o["gameRules"].isObject())
                throw Error("gameRules must be an object mapping rule keys to integers");
            auto rulesObj = current["gameRules"].toObject();
            const auto patch = o["gameRules"].toObject();
            for (auto it = patch.begin(); it != patch.end(); ++it)
                rulesObj[it.key()] = agentBoundedInt(it.value(), it.key(), -100000, 1000000);
            current["gameRules"] = rulesObj;
        }
        const bool hadFix33 =
            p.tools()->bugfixes().isEnabled("fix_leader_affinity_fallthrough_and_petrify");
        bool hasFix33 = hadFix33;
        if (o.contains("bugfixes")) {
            QSet<QString> next = p.tools()->bugfixes().enabled();
            if (o["bugfixes"].isString()) {
                const QString preset = o["bugfixes"].toString();
                if (preset == "core")
                    next = BugfixPack::corePresetIds();
                else if (preset == "recommended")
                    next = BugfixPack::recommendedPresetIds();
                else if (preset == "none" || preset == "retail")
                    next.clear();
                else
                    throw Error("Unknown bugfixes preset (expected core, recommended, or none): " + preset);
            } else if (o["bugfixes"].isArray()) {
                next.clear();
                for (const auto &v : o["bugfixes"].toArray()) {
                    if (!v.isString())
                        throw Error("bugfixes array must contain string IDs");
                    next.insert(v.toString());
                }
            } else if (o["bugfixes"].isObject()) {
                const auto obj = o["bugfixes"].toObject();
                if (obj.contains("preset")) {
                    const QString preset = obj["preset"].toString();
                    if (preset == "core")
                        next = BugfixPack::corePresetIds();
                    else if (preset == "recommended")
                        next = BugfixPack::recommendedPresetIds();
                    else if (preset == "none" || preset == "retail")
                        next.clear();
                    else
                        throw Error("Unknown bugfixes preset: " + preset);
                }
                for (const auto &v : obj["enable"].toArray())
                    next.insert(v.toString());
                for (const auto &v : obj["disable"].toArray())
                    next.remove(v.toString());
            } else {
                throw Error("bugfixes must be a preset string, array of IDs, or {preset, enable, disable} object");
            }
            hasFix33 = next.contains("fix_leader_affinity_fallthrough_and_petrify");
            QStringList sorted = next.values();
            std::sort(sorted.begin(), sorted.end());
            QJsonArray arr;
            for (const auto &id : sorted)
                arr.append(id);
            current["bugfixes"] = arr;
            if (!o.contains("leaderAffinity") && hadFix33 != hasFix33) {
                auto affinity = p.tools()->leaderAffinity();
                if ((affinity.modified() || affinity.extended()) &&
                    affinity.syncUntouchedFallthroughBaseline(hasFix33)) {
                    current["leaderAffinity"] = affinity.json();
                }
            }
        }
        if (o.contains("leaderAffinity")) {
            if (!o["leaderAffinity"].isObject())
                throw Error("leaderAffinity must be an object");
            const auto la = o["leaderAffinity"].toObject();
            if (la.contains("leader") && la.contains("group") && la.contains("strength")) {
                auto affinity = p.tools()->leaderAffinity();
                if (hasFix33 && !affinity.modified() && !affinity.extended())
                    affinity.applyFixedFallthroughBaseline();
                affinity.set(agentBoundedInt(la["leader"], "leader", 1, 255),
                             agentBoundedInt(la["group"], "group", 0, 255),
                             agentBoundedInt(la["strength"], "strength", -100, 100));
                current["leaderAffinity"] = affinity.json();
            } else if (!la.contains("version") && (la.contains("rows") || la.contains("values"))) {
                auto affinity = p.tools()->leaderAffinity();
                if (hasFix33 && !affinity.modified() && !affinity.extended())
                    affinity.applyFixedFallthroughBaseline();
                const auto rowsVal = la.contains("rows") ? la["rows"] : la["values"];
                if (!rowsVal.isObject())
                    throw Error(
                        "leaderAffinity.rows (or values) must be an object mapping class IDs to bonus arrays");
                const auto rowsObj = rowsVal.toObject();
                const int groupCount = int(affinity.groups().size());
                for (auto it = rowsObj.begin(); it != rowsObj.end(); ++it) {
                    bool ok = false;
                    const int leader = it.key().toInt(&ok);
                    if (!ok || leader < 1 || leader > 255)
                        throw Error("Invalid leaderAffinity class ID: " + it.key());
                    if (!it.value().isArray())
                        throw Error("leaderAffinity row for class " + it.key() +
                                    " must be an array");
                    const auto arr = it.value().toArray();
                    if (arr.size() > groupCount)
                        throw Error(
                            QString(
                                "leaderAffinity row for class %1 has %2 entries (max %3 groups)")
                                .arg(leader)
                                .arg(arr.size())
                                .arg(groupCount));
                    for (int g = 0; g < arr.size(); ++g)
                        affinity.set(leader, g, agentBoundedInt(arr[g], "strength", -100, 100));
                }
                current["leaderAffinity"] = affinity.json();
            } else {
                current["leaderAffinity"] = la;
            }
        }
        p.setTools(current);
        edited = true;
        return p.tools()->json();
    }
    throw Error("No domain handler for " + op);
}
} // namespace

void registerRulesOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const auto effect =
        shape({{"id", number()},
               {"name", text()},
               {"modelKey", text()},
               {"sharedItemIds", list(number())},
               {"model", object()},
               {"hasTree", type("boolean")},
               {"hasVisual", type("boolean")},
               {"tree", list(object())}},
              {"id", "name", "modelKey", "sharedItemIds", "model", "hasTree", "hasVisual"});
    const auto withCatalog =
        shape({{"items", list(effect)}, {"catalog", object()}, {"definitions", list(object())}},
              {"items", "catalog", "definitions"});
    registry.add("consumables.effects", rules, readOnly, itemPage,
                 "read consumable item effect models, trees, visuals and catalog",
                 {{"ids", list(intOrHex())}, {"includeCatalog", type("boolean")}}, {},
                 either({list(effect), withCatalog}), {{"ids", QJsonArray{1}}});
    registry.add(
        "consumable.effect.set", rules, writesProject, noPage,
        "update a consumable's effect model or tree (auto-upgrading schema and syncing "
        "descriptions)",
        {{"id", intOrHex()},
         {"model", either({strictShape({{"magnitude", number()}}, {"magnitude"}),
                           strictShape({{"minimum", number()}, {"maximum", number()}},
                                       {"minimum", "maximum"})})},
         {"updateHealingDescription", type("boolean")},
         {"tree", list(object())},
         {"restoreTree", type("boolean")},
         {"restoreVisual", type("boolean")}},
        {"id"}, effect, {{"id", 1}, {"model", QJsonObject{{"magnitude", 150}}}},
        "Returns model, modelKey and sharedItemIds. Shared models affect every listed item.");
    const auto settings = shape({{"experienceScalePercent", number()},
                                 {"gameRules", object()},
                                 {"leaderAffinity", object()},
                                 {"bugfixes", list(text())},
                                 {"bugfixDefinitions", list(object())},
                                 {"fatigueTierHud", type("boolean")},
                                 {"hardwareTarget", options({"4mb", "8mb"})},
                                 {"expansionPakRequirements", list(text())},
                                 {"battleBgm", object()},
                                 {"situationBgm", object()},
                                 {"available", type("boolean")},
                                 {"definitions", list(object())}},
                                {"experienceScalePercent", "gameRules", "leaderAffinity"});
    registry.add(
        "rules", rules, readOnly, noPage,
        "read experience scale, hardware target, optional display/audio tools, bugfixes, gameRules and affinity",
        {}, {}, settings, {},
        "Returns experienceScalePercent, hardwareTarget, expansionPakRequirements, UI/HUD toggles, "
        "battleBgm, situationBgm, bugfixes/bugfixDefinitions, gameRules with min/max/retail definitions, "
        "and leaderAffinity.");
    const QJsonObject affinityRows{{"type", "object"},
                                   {"additionalProperties", list(boundedIntOrHex(-100, 100))}};
    const auto affinityGroup =
        strictShape({{"name", text()}, {"members", list(intOrHex())}}, {"name", "members"});
    const auto trackId = boundedIntOrHex(0, 127);
    const auto battleBgmSchema = strictShape(
        {{"normal", trackId}, {"legion", trackId}, {"bossFallback", trackId},
         {"bossGroupA", trackId}, {"bossGroupB", trackId}, {"finalBoss", trackId}},
        {});
    const auto situationBgmSchema = strictShape(
        {{"introLogo", trackId}, {"titleScreen", trackId}, {"prologue", trackId},
         {"newGameMenu", trackId}, {"saveLoadMenu", trackId}, {"worldMap", trackId},
         {"organizeAndReport", trackId}, {"shopAndChurch", trackId}, {"classDemo", trackId},
         {"chapterCard", trackId}, {"stageVictory", trackId}, {"stageDefeat", trackId},
         {"battleVictory", trackId}, {"battleDefeat", trackId}},
        {});
    registry.add(
        "rules.set", rules, writesProject, noPage,
        "update experience scale, hardware target, display/audio tools, bugfixes, gameRules or leaderAffinity",
        {{"experienceScalePercent", boundedIntOrHex(0, 300)},
         {"chaosFrameCounter", type("boolean")},
         {"characterCardLuck", type("boolean")},
         {"squadMenuAlignment", type("boolean")},
         {"highAttackStreamSplit", type("boolean")},
         {"fatigueTierHud", type("boolean")},
         {"hardwareTarget", options({"4mb", "8mb"})},
         {"battleBgm", battleBgmSchema},
         {"situationBgm", situationBgmSchema},
         {"gameRules", QJsonObject{{"type", "object"}, {"additionalProperties", intOrHex()}}},
         {"bugfixes", either({text(), list(text()),
                              strictShape({{"preset", text()},
                                           {"enable", list(text())},
                                           {"disable", list(text())}},
                                          {})})},
         {"leaderAffinity", either({strictShape({{"leader", intOrHex()},
                                                 {"group", intOrHex()},
                                                 {"strength", boundedIntOrHex(-100, 100)}},
                                                {"leader", "group", "strength"}),
                                    strictShape({{"rows", affinityRows}}, {"rows"}),
                                    strictShape({{"values", affinityRows}}, {"values"}),
                                    strictShape({{"version", intOrHex()},
                                                 {"groups", list(affinityGroup)},
                                                 {"rows", affinityRows}},
                                                {"version", "rows"})})}},
        {}, settings, {{"experienceScalePercent", 150}},
        "leaderAffinity accepts single-cell {leader, group, strength}, partial row merge {rows|values: {\"<classId>\": [g0, g1, g2, g3]}}, or full v2 {version: 2, groups, rows} from rules.");
}
} // namespace lordly
