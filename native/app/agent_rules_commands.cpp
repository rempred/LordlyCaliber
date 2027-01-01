#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/audio_export.h"
#include "engine/custom_music.h"
#include "engine/midi_to_libmus.h"
#include "engine/project.h"
#include "engine/scenario_resources.h"
#include "engine/sound_preview.h"
#include "engine/squad_members.h"
#include <QFile>
#include <QFileInfo>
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
        const auto budget = p.estimate4MiBBudget();
        raw["stock4mbBudget"] = QJsonObject{
            {"permanentKiB", budget.permanentKiB},
            {"estimatedOverflowKiB", budget.estimatedOverflowKiB},
            {"projectedFreeHeapKiB", budget.projectedFreeHeapKiB},
            {"requiredFreeHeapKiB", Stock4MiBBudgetEstimate::requiredFreeHeapKiB},
            {"tightHeapWarnKiB", Stock4MiBBudgetEstimate::tightHeapWarnKiB},
            {"advisory", true},
            {"exceedsHardFloor", budget.exceedsHardFloor},
            {"tightWarning", budget.tightWarning},
            {"summary", budget.summary}};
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

    if (op == "graduation.oath") {
        agentRequireRev0(p, op);
        p.loadGraduationOath();
        const auto &oath = *p.graduationOath();
        QByteArray baseEnemies;
        try {
            baseEnemies = ScenarioResources::load(p.rom()).enemyData();
        } catch (const Error &) {
        }
        const auto resolved =
            baseEnemies.isEmpty() ? ResolvedGraduationTemplates{} : oath.resolveTemplates(baseEnemies);
        auto serializeMembers = [](const QByteArray &rec) {
            QJsonArray arr;
            if (rec.isEmpty()) return arr;
            for (const auto &m : squadMembers(rec)) {
                arr.append(QJsonObject{{"classId", m.classId},
                                       {"levelOffset", m.levelOffset},
                                       {"cell", m.cell},
                                       {"equipment", QJsonArray{m.equipment[0], m.equipment[1]}}});
            }
            return arr;
        };

        QJsonArray archetypesArr, rankGifts, bonusGifts, statOffsets;
        for (int a = 0; a < oath.archetypeCount(); ++a) {
            QJsonArray archRanks;
            for (int t = 0; t < GraduationOath::rankTierCount; ++t) {
                QJsonArray row;
                for (quint16 id : oath.rankGifts(a, t)) row.append(int(id));
                archRanks.append(row);
                rankGifts.append(row);
            }
            QJsonArray bonRow;
            for (quint16 id : oath.bonusGifts(a)) bonRow.append(int(id));
            bonusGifts.append(bonRow);
            QJsonArray statRow;
            for (int s = 0; s < GraduationOath::statCount; ++s)
                statRow.append(int(oath.statOffset(a, s)));
            statOffsets.append(statRow);
            archetypesArr.append(QJsonObject{
                {"index", a},
                {"name", oath.archetype(a).name},
                {"rankGifts", archRanks},
                {"bonusGifts", bonRow},
                {"statOffsets", statRow},
            });
        }

        QJsonArray questionsArr, opts;
        int flatIdx = 0;
        for (int q = 0; q < oath.questionCount(); ++q) {
            const auto &qu = oath.question(q);
            QJsonArray qOpts;
            for (int c = 0; c < qu.options.size(); ++c) {
                const auto &opt = qu.options[c];
                QJsonArray sc;
                for (quint8 v : opt.scores) sc.append(int(v));
                QJsonObject entry{{"index", flatIdx++},
                                  {"question", q},
                                  {"choice", c},
                                  {"text", opt.text},
                                  {"scores", sc}};
                qOpts.append(entry);
                opts.append(entry);
            }
            questionsArr.append(QJsonObject{
                {"index", q},
                {"prompt", qu.promptText},
                {"reply", qu.replyText},
                {"options", qOpts},
            });
        }

        QJsonArray customTpls;
        for (const auto &t : oath.customTemplates()) {
            customTpls.append(QJsonObject{
                {"id", t.id},
                {"name", t.name},
                {"templateId", resolved.customTemplateIds.value(t.id, -1)},
                {"independent", independentSquad(t.record)},
                {"members", serializeMembers(t.record)},
            });
        }
        QJsonArray oathSlots;
        for (int a = 0; a < oath.archetypeCount(); ++a) {
            for (int s = 0; s < GraduationOath::oathSquadSlots; ++s) {
                const auto &sl = oath.oathSlot(s, a);
                const auto rec = oath.effectiveSlotRecord(sl, baseEnemies);
                const int resolvedId =
                    a < resolved.oathTemplateIds.size() ? resolved.oathTemplateIds[a][s] : -1;
                oathSlots.append(QJsonObject{
                    {"slot", s},
                    {"archetype", a},
                    {"customTemplateId", sl.customTemplateId},
                    {"retailTemplateId", sl.retailTemplateId},
                    {"resolvedTemplateId", resolvedId},
                    {"members", serializeMembers(rec)},
                });
            }
        }
        QJsonArray extraSquadsArr;
        for (int i = 0; i < oath.extraStartingSquads().size(); ++i) {
            const auto &e = oath.extraStartingSquads()[i];
            const auto rec = oath.effectiveSlotRecord(e.slot, baseEnemies);
            const int resolvedId = i < resolved.extraStartingSquads.size()
                                       ? resolved.extraStartingSquads[i].templateId
                                       : -1;
            extraSquadsArr.append(QJsonObject{
                {"id", e.id},
                {"name", e.name},
                {"joinPoint", e.joinPoint == StartingJoinPoint::TennePlains ? "tennePlains" : "graduation"},
                {"conditionArchetype", e.conditionArchetype},
                {"conditionRank", e.conditionRank},
                {"applyStatBonus", e.applyStatBonus},
                {"customTemplateId", e.slot.customTemplateId},
                {"resolvedTemplateId", resolvedId},
                {"members", serializeMembers(rec)},
            });
        }
        const auto &ms = oath.magnusSlot();
        return QJsonObject{
            {"available", oath.available()},
            {"modified", oath.modified()},
            {"archetypeCount", oath.archetypeCount()},
            {"questionCount", oath.questionCount()},
            {"archetypes", archetypesArr},
            {"questions", questionsArr},
            {"options", opts},
            {"rankGifts", rankGifts},
            {"bonusGifts", bonusGifts},
            {"statOffsets", statOffsets},
            {"magnusSlot",
             QJsonObject{{"customTemplateId", ms.customTemplateId},
                         {"retailTemplateId", ms.retailTemplateId},
                         {"resolvedTemplateId", resolved.magnusTemplateId},
                         {"members", serializeMembers(oath.effectiveSlotRecord(ms, baseEnemies))}}},
            {"oathSlots", oathSlots},
            {"extraStartingSquads", extraSquadsArr},
            {"customTemplates", customTpls},
            {"state", oath.json()},
        };
    }

    if (op == "graduation.oath.set") {
        agentRequireRev0(p, op);
        p.loadGraduationOath();
        auto oath = *p.graduationOath();
        QByteArray baseEnemies;
        try {
            baseEnemies = ScenarioResources::load(p.rom()).enemyData();
        } catch (const Error &) {
        }
        auto parseMembers = [&](const QJsonArray &arr, const QByteArray &baseRec) -> QByteArray {
            if (arr.isEmpty() || arr.size() > 5)
                throw Error("members must contain 1 to 5 squad members");
            QVector<CustomMember> members;
            for (const auto &v : arr) {
                if (!v.isObject()) throw Error("Each squad member must be an object");
                const auto m = v.toObject();
                const int cid = agentBoundedInt(m["classId"], "classId", 1,
                                                int(p.records(Table::Classes).size()) - 1);
                const int lv = m.contains("levelOffset")
                                   ? agentBoundedInt(m["levelOffset"], "levelOffset", -128, 127)
                                   : 0;
                const int cell = agentBoundedInt(m["cell"], "cell", 0, 8);
                int e0 = 0, e1 = 0;
                if (m.contains("equipment")) {
                    const auto eq = m["equipment"].toArray();
                    if (eq.size() > 2) throw Error("Each member supports at most 2 equipment overrides");
                    if (eq.size() >= 1)
                        e0 = agentBoundedInt(eq[0], "equipment[0]", 0,
                                             int(p.records(Table::Items).size()) - 1);
                    if (eq.size() >= 2)
                        e1 = agentBoundedInt(eq[1], "equipment[1]", 0,
                                             int(p.records(Table::Items).size()) - 1);
                }
                members.append(CustomMember{cid, lv, cell, {e0, e1}});
            }
            validateSquadFormation(members, p.classData());
            QByteArray starter = baseRec;
            if (starter.isEmpty()) {
                starter = QByteArray(35, 0);
                put8(starter, 0, quint8(members.first().classId));
                put8(starter, 6, quint8(members.first().cell + 1));
            }
            return editSquadMembers(starter, members);
        };

        if (o["restoreRetail"].toBool(false))
            oath.restoreRetail();
        if (o.contains("state")) {
            if (!o["state"].isObject()) throw Error("state must be an object");
            oath.apply(o["state"].toObject());
        }
        if (o.contains("addArchetype")) {
            const auto a = o["addArchetype"].toObject();
            oath.addArchetype(a["name"].toString());
        }
        if (o.contains("renameArchetype")) {
            const auto a = o["renameArchetype"].toObject();
            const int idx = agentBoundedInt(a["archetype"], "archetype", 0, oath.archetypeCount() - 1);
            oath.renameArchetype(idx, a["name"].toString());
        }
        if (o.contains("removeArchetype")) {
            const int idx = agentBoundedInt(o["removeArchetype"], "removeArchetype",
                                            GraduationOath::retailArchetypeCount, oath.archetypeCount() - 1);
            oath.removeArchetype(idx);
        }
        if (o.contains("addQuestion")) {
            const auto q = o["addQuestion"].toObject();
            oath.addQuestion(q["prompt"].toString(), q["reply"].toString());
        }
        if (o.contains("removeQuestion")) {
            const int qIdx = agentBoundedInt(o["removeQuestion"], "removeQuestion", 0, oath.questionCount() - 1);
            oath.removeQuestion(qIdx);
        }
        if (o.contains("setQuestion")) {
            const auto q = o["setQuestion"].toObject();
            const int qIdx = agentBoundedInt(q["question"], "question", 0, oath.questionCount() - 1);
            if (q.contains("prompt")) oath.setQuestionPrompt(qIdx, q["prompt"].toString());
            if (q.contains("reply")) oath.setQuestionReply(qIdx, q["reply"].toString());
            if (q.contains("options")) {
                const auto arr = q["options"].toArray();
                while (oath.question(qIdx).options.size() > arr.size() &&
                       oath.question(qIdx).options.size() > GraduationOath::minChoicesPerQuestion)
                    oath.removeChoice(qIdx, int(oath.question(qIdx).options.size()) - 1);
                while (oath.question(qIdx).options.size() < arr.size())
                    oath.addChoice(qIdx);
                for (int c = 0; c < arr.size(); ++c) {
                    const auto oo = arr[c].toObject();
                    auto opt = oath.question(qIdx).options[c];
                    if (oo.contains("text")) opt.text = oo["text"].toString();
                    if (oo.contains("scores")) {
                        const auto sc = oo["scores"].toArray();
                        if (sc.size() != oath.archetypeCount())
                            throw Error("scores count must match archetypeCount");
                        opt.scores.resize(oath.archetypeCount());
                        for (int a = 0; a < oath.archetypeCount(); ++a)
                            opt.scores[a] = quint8(agentBoundedInt(sc[a], "score", 0, 255));
                    }
                    oath.setChoice(qIdx, c, opt);
                }
            }
        }
        if (o.contains("addChoice")) {
            const auto ch = o["addChoice"].toObject();
            const int qIdx = agentBoundedInt(ch["question"], "question", 0, oath.questionCount() - 1);
            const int cIdx = oath.addChoice(qIdx, ch["text"].toString());
            if (ch.contains("scores")) {
                auto opt = oath.question(qIdx).options[cIdx];
                const auto sc = ch["scores"].toArray();
                if (sc.size() != oath.archetypeCount())
                    throw Error("scores count must match archetypeCount");
                for (int a = 0; a < oath.archetypeCount(); ++a)
                    opt.scores[a] = quint8(agentBoundedInt(sc[a], "score", 0, 255));
                oath.setChoice(qIdx, cIdx, opt);
            }
        }
        if (o.contains("removeChoice")) {
            const auto ch = o["removeChoice"].toObject();
            const int qIdx = agentBoundedInt(ch["question"], "question", 0, oath.questionCount() - 1);
            const int cIdx = agentBoundedInt(ch["choice"], "choice", 0,
                                             int(oath.question(qIdx).options.size()) - 1);
            oath.removeChoice(qIdx, cIdx);
        }
        if (o.contains("options")) {
            if (!o["options"].isArray()) throw Error("options must be an array");
            for (const auto &v : o["options"].toArray()) {
                const auto entry = v.toObject();
                int qIdx = -1, cIdx = -1;
                if (entry.contains("question") && entry.contains("choice")) {
                    qIdx = agentBoundedInt(entry["question"], "question", 0, oath.questionCount() - 1);
                    cIdx = agentBoundedInt(entry["choice"], "choice", 0,
                                           int(oath.question(qIdx).options.size()) - 1);
                } else {
                    int flat = agentBoundedInt(entry["index"], "index", 0, 1000);
                    for (int q = 0; q < oath.questionCount(); ++q) {
                        if (flat < oath.question(q).options.size()) {
                            qIdx = q;
                            cIdx = flat;
                            break;
                        }
                        flat -= int(oath.question(q).options.size());
                    }
                    if (qIdx < 0) throw Error("option index out of range");
                }
                auto opt = oath.question(qIdx).options[cIdx];
                if (entry.contains("text")) opt.text = entry["text"].toString();
                if (entry.contains("scores")) {
                    const auto sc = entry["scores"].toArray();
                    if (sc.size() == 5 && oath.archetypeCount() == 4) {
                        static constexpr std::array<int, 4> kMap = {0, 1, 3, 2};
                        for (int a = 0; a < 4; ++a)
                            opt.scores[a] = quint8(agentBoundedInt(sc[kMap[a]], "score", 0, 255));
                        opt.legacyUnusedScore = quint8(agentBoundedInt(sc[4], "score", 0, 255));
                    } else if (sc.size() == oath.archetypeCount()) {
                        for (int a = 0; a < oath.archetypeCount(); ++a)
                            opt.scores[a] = quint8(agentBoundedInt(sc[a], "score", 0, 255));
                    } else {
                        throw Error("scores count must match archetypeCount");
                    }
                }
                oath.setChoice(qIdx, cIdx, opt);
            }
        }
        if (o.contains("setGifts")) {
            const auto g = o["setGifts"].toObject();
            const int arch = agentBoundedInt(g["archetype"], "archetype", 0, oath.archetypeCount() - 1);
            QVector<quint16> items;
            for (const auto &v : g["items"].toArray()) {
                const int id = agentBoundedInt(v, "itemId", 1, int(p.records(Table::Items).size()) - 1);
                items.append(quint16(id));
            }
            if (g["bonus"].toBool(false))
                oath.setBonusGifts(arch, items);
            else
                oath.setRankGifts(arch, agentBoundedInt(g["tier"], "tier", 0, GraduationOath::rankTierCount - 1), items);
        }
        if (o.contains("setGift")) {
            const auto g = o["setGift"].toObject();
            const int arch = agentBoundedInt(g["archetype"], "archetype", 0, oath.archetypeCount() - 1);
            const int itemVal = g["itemId"].toInt(-1);
            const quint16 itemId =
                (itemVal == int(GraduationOath::emptyGift) || itemVal == 0)
                    ? GraduationOath::emptyGift
                    : quint16(agentBoundedInt(g["itemId"], "itemId", 1,
                                              int(p.records(Table::Items).size()) - 1));
            if (g["bonus"].toBool(false)) {
                const int slot = agentBoundedInt(g["slot"], "slot", 0, GraduationOath::maxGiftsPerList - 1);
                oath.setBonusGift(arch, slot, itemId);
            } else {
                const int tier = agentBoundedInt(g["tier"], "tier", 0, GraduationOath::rankTierCount - 1);
                const int slot = agentBoundedInt(g["slot"], "slot", 0, GraduationOath::maxGiftsPerList - 1);
                oath.setRankGift(arch, tier, slot, itemId);
            }
        }
        if (o.contains("setStatOffset")) {
            const auto s = o["setStatOffset"].toObject();
            oath.setStatOffset(agentBoundedInt(s["archetype"], "archetype", 0, oath.archetypeCount() - 1),
                               agentBoundedInt(s["stat"], "stat", 0, 7),
                               qint8(agentBoundedInt(s["delta"], "delta", -128, 127)));
        }
        if (o.contains("addTemplate")) {
            const auto t = o["addTemplate"].toObject();
            const QString name = t["name"].toString();
            const QByteArray rec = parseMembers(t["members"].toArray(), {});
            oath.addCustomTemplate(name, rec);
        }
        if (o.contains("updateTemplate")) {
            const auto t = o["updateTemplate"].toObject();
            const QString id = t["id"].toString();
            const auto *existing = oath.findCustomTemplate(id);
            if (!existing) throw Error("Custom recruitment template not found: " + id);
            if (t.contains("name")) oath.renameCustomTemplate(id, t["name"].toString());
            if (t.contains("members"))
                oath.updateCustomTemplate(id, parseMembers(t["members"].toArray(), existing->record));
        }
        if (o.contains("removeTemplate")) {
            oath.removeCustomTemplate(o["removeTemplate"].toString());
        }
        if (o.contains("addExtraSquad")) {
            const auto e = o["addExtraSquad"].toObject();
            ExtraStartingSquad sq;
            sq.name = e["name"].toString();
            sq.joinPoint = e["joinPoint"].toString() == "tennePlains"
                               ? StartingJoinPoint::TennePlains
                               : StartingJoinPoint::Graduation;
            sq.conditionArchetype =
                e.contains("conditionArchetype")
                    ? agentBoundedInt(e["conditionArchetype"], "conditionArchetype", -1, oath.archetypeCount() - 1)
                    : -1;
            sq.conditionRank =
                e.contains("conditionRank") ? agentBoundedInt(e["conditionRank"], "conditionRank", 0, 3) : 0;
            sq.applyStatBonus = e["applyStatBonus"].toBool(true);
            if (e.contains("customTemplateId") && !e["customTemplateId"].toString().isEmpty())
                sq.slot.customTemplateId = e["customTemplateId"].toString();
            else if (e.contains("members"))
                sq.slot.editedRecord = parseMembers(e["members"].toArray(), {});
            else
                sq.slot.editedRecord = GraduationOath::makeStarterRecord(5);
            oath.addExtraStartingSquad(std::move(sq));
        }
        if (o.contains("updateExtraSquad")) {
            const auto e = o["updateExtraSquad"].toObject();
            const QString id = e["id"].toString();
            const auto *existing = oath.findExtraStartingSquad(id);
            if (!existing) throw Error("Extra starting squad not found: " + id);
            auto sq = *existing;
            if (e.contains("name")) sq.name = e["name"].toString();
            if (e.contains("joinPoint"))
                sq.joinPoint = e["joinPoint"].toString() == "tennePlains"
                                   ? StartingJoinPoint::TennePlains
                                   : StartingJoinPoint::Graduation;
            if (e.contains("conditionArchetype"))
                sq.conditionArchetype =
                    agentBoundedInt(e["conditionArchetype"], "conditionArchetype", -1, oath.archetypeCount() - 1);
            if (e.contains("conditionRank"))
                sq.conditionRank = agentBoundedInt(e["conditionRank"], "conditionRank", 0, 3);
            if (e.contains("applyStatBonus")) sq.applyStatBonus = e["applyStatBonus"].toBool(true);
            if (e.contains("customTemplateId")) {
                sq.slot.customTemplateId = e["customTemplateId"].toString();
                if (!sq.slot.customTemplateId.isEmpty()) sq.slot.editedRecord.clear();
            } else if (e.contains("members")) {
                sq.slot.customTemplateId.clear();
                sq.slot.editedRecord =
                    parseMembers(e["members"].toArray(), oath.effectiveSlotRecord(sq.slot, baseEnemies));
            }
            oath.updateExtraStartingSquad(id, sq);
        }
        if (o.contains("removeExtraSquad")) {
            oath.removeExtraStartingSquad(o["removeExtraSquad"].toString());
        }
        if (o.contains("setStartingSquad")) {
            const auto ss = o["setStartingSquad"].toObject();
            const QString target = ss["target"].toString();
            auto editSlot = [&](StartingSquadSlot cur, int defaultId) -> StartingSquadSlot {
                if (ss.contains("customTemplateId")) {
                    cur.customTemplateId = ss["customTemplateId"].toString();
                    cur.editedRecord.clear();
                } else if (ss.contains("members")) {
                    cur.customTemplateId.clear();
                    cur.retailTemplateId = defaultId;
                    cur.editedRecord =
                        parseMembers(ss["members"].toArray(), oath.effectiveSlotRecord(cur, baseEnemies));
                } else if (ss.contains("retailTemplateId")) {
                    cur.customTemplateId.clear();
                    cur.editedRecord.clear();
                    cur.retailTemplateId = agentBoundedInt(ss["retailTemplateId"], "retailTemplateId", 0, 16383);
                }
                return cur;
            };
            if (target == "magnus") {
                oath.setMagnusSlot(editSlot(oath.magnusSlot(), GraduationOath::retailMagnusTemplate));
            } else if (target == "oath") {
                const int slot = agentBoundedInt(ss["slot"], "slot", 0, 3);
                const int arch = agentBoundedInt(ss["archetype"], "archetype", 0, oath.archetypeCount() - 1);
                const int defId = arch < GraduationOath::retailArchetypeCount
                                      ? GraduationOath::retailOathTemplateId(slot, arch)
                                      : GraduationOath::retailOathTemplateId(slot, 0);
                oath.setOathSlot(slot, arch, editSlot(oath.oathSlot(slot, arch), defId));
            } else {
                throw Error("setStartingSquad.target must be \"magnus\" or \"oath\"");
            }
        }
        QSet<int> delC, delI;
        for (const auto &v : p.deletedContent().value("classes").toArray()) delC.insert(v.toInt());
        for (const auto &v : p.deletedContent().value("items").toArray()) delI.insert(v.toInt());
        oath.validate(p.classData(), int(p.records(Table::Items).size()), delC, delI);
        p.setGraduationOath(oath.json());
        edited = true;
        return rules(ctx, QJsonObject{{"op", "graduation.oath"}});
    }

    if (op == "music.instruments") {
        const QString familyFilter = o["family"].toString().trimmed();
        const QString query = o["query"].toString().trimmed();
        QJsonArray rows;
        for (const auto &info : ob64InstrumentCatalog()) {
            if (!familyFilter.isEmpty() &&
                !info.family.contains(familyFilter, Qt::CaseInsensitive))
                continue;
            if (!query.isEmpty() && !info.name.contains(query, Qt::CaseInsensitive) &&
                !info.family.contains(query, Qt::CaseInsensitive))
                continue;
            rows.append(QJsonObject{{"id", info.index},
                                    {"name", info.name},
                                    {"unityNote", info.unityNote},
                                    {"percussion", info.percussion},
                                    {"autoZoned", info.autoZoned},
                                    {"family", info.family}});
        }
        return QJsonObject{{"count", rows.size()}, {"instruments", rows}};
    }

    if (op == "music.tracks") {
        agentRequireRev0(p, op);
        p.loadCustomMusic();
        const auto &cm = *p.customMusic();
        const bool customOnly = o["customOnly"].toBool(false);
        const int onlySlot =
            o.contains("slot") ? agentBoundedInt(o["slot"], "slot", 0, CustomMusicLibrary::maxSlots - 1) : -1;
        QJsonArray rows;
        auto appendRow = [&](int slot, const CustomTrackEntry *custom) {
            if (onlySlot >= 0 && slot != onlySlot)
                return;
            if (custom) {
                QJsonObject row{
                    {"slot", slot},
                    {"name", custom->name},
                    {"custom", true},
                    {"kind", custom->kind == CustomTrackKind::VadpcmStream ? "vadpcmStream" : "libmusMidi"},
                    {"volume", custom->volume},
                    {"loop", custom->loop},
                    {"durationMs", custom->durationMs},
                    {"payloadBytes", int(custom->payload.size())},
                    {"hasMidiSource", custom->hasMidiSource()}};
                if (custom->kind == CustomTrackKind::VadpcmStream) {
                    row["sampleRate"] = custom->sampleRate;
                    row["stereo"] = custom->stereo;
                    row["loopStartMs"] = custom->loopStartMs;
                    row["loopEndMs"] = custom->loopEndMs;
                } else if (!custom->midiTweaks.isEmpty()) {
                    row["midiTweaks"] = custom->midiTweaks;
                }
                rows.append(row);
            } else if (!customOnly) {
                const auto &cat = songCatalog();
                if (slot >= 0 && slot < cat.size()) {
                    rows.append(QJsonObject{{"slot", slot},
                                            {"name", cat[slot].name},
                                            {"custom", false},
                                            {"kind", cat[slot].empty ? "empty" : "retail"},
                                            {"context", cat[slot].context}});
                }
            }
        };
        const auto &cat = songCatalog();
        for (int s = 0; s < cat.size(); ++s)
            appendRow(s, cm.track(s));
        for (auto it = cm.tracks().cbegin(); it != cm.tracks().cend(); ++it) {
            if (it.key() >= CustomMusicLibrary::firstAddedSlot)
                appendRow(it.key(), &it.value());
        }
        return QJsonObject{{"available", true},
                           {"nextAvailableSlot", cm.nextAvailableSlot()},
                           {"totalPayloadBytes", qint64(cm.totalPayloadBytes())},
                           {"tracks", rows}};
    }

    if (op == "music.midi.inspect") {
        QByteArray midiBytes;
        QJsonObject savedTweaks;
        if (o.contains("path")) {
            const QString filePath = o["path"].toString().trimmed();
            QFile f(filePath);
            if (!f.open(QIODevice::ReadOnly))
                throw Error("Could not read MIDI file: " + filePath);
            midiBytes = f.readAll();
        } else if (o.contains("slot")) {
            agentRequireRev0(p, op);
            p.loadCustomMusic();
            const int slot = agentBoundedInt(o["slot"], "slot", 0, CustomMusicLibrary::maxSlots - 1);
            const auto *entry = p.customMusic()->track(slot);
            if (!entry || !entry->hasMidiSource())
                throw Error(QString("Slot %1 does not contain a custom MIDI track with saved source MIDI").arg(slot));
            midiBytes = entry->midiSource;
            savedTweaks = entry->midiTweaks;
        } else {
            throw Error("music.midi.inspect requires either path or slot");
        }
        const auto channels = inspectMidiChannels(midiBytes);
        QJsonArray chRows;
        for (const auto &ch : channels) {
            chRows.append(QJsonObject{{"midiChannel", ch.midiChannel},
                                      {"gmProgram", ch.gmProgram},
                                      {"gmName", ch.gmName},
                                      {"noteCount", ch.noteCount},
                                      {"minKey", ch.minKey},
                                      {"maxKey", ch.maxKey},
                                      {"isPercussion", ch.isPercussion},
                                      {"ob64Instrument", ch.ob64Instrument},
                                      {"ob64Name", ch.ob64Name}});
        }
        return QJsonObject{{"channelCount", chRows.size()},
                           {"channels", chRows},
                           {"savedTweaks", savedTweaks}};
    }

    if (op == "music.midi.set") {
        agentRequireRev0(p, op);
        p.loadCustomMusic();
        auto cm = *p.customMusic();
        int slot = -1;
        if (o.contains("slot")) {
            slot = agentBoundedInt(o["slot"], "slot", 0, CustomMusicLibrary::maxSlots - 1);
        } else {
            slot = cm.nextAvailableSlot();
            if (slot < 0)
                throw Error("No free custom music slots (66..127) remain; specify a slot to replace");
        }
        const auto *existing = cm.track(slot);
        QByteArray midiBytes;
        QString defaultName;
        if (o.contains("path")) {
            const QString filePath = o["path"].toString().trimmed();
            QFile f(filePath);
            if (!f.open(QIODevice::ReadOnly))
                throw Error("Could not read MIDI file: " + filePath);
            midiBytes = f.readAll();
            defaultName = QFileInfo(filePath).completeBaseName();
        } else if (existing && existing->hasMidiSource()) {
            midiBytes = existing->midiSource;
            defaultName = existing->name;
        } else {
            throw Error(QString("music.midi.set requires path when slot %1 has no saved MIDI source").arg(slot));
        }

        const bool resetTweaks = o["resetTweaks"].toBool(false);
        MidiCompileOptions opts = (!resetTweaks && !o.contains("path") && existing && !existing->midiTweaks.isEmpty())
                                      ? MidiCompileOptions::fromJson(existing->midiTweaks)
                                      : MidiCompileOptions{};
        if (o.contains("loop")) opts.loop = o["loop"].toBool();
        else if (existing && !o.contains("path") && !resetTweaks) opts.loop = existing->loop;
        if (o.contains("loopStartTick")) opts.loopStartTick = std::max(-1, o["loopStartTick"].toInt(-1));
        if (o.contains("tempoPercent")) opts.tempoPercent = agentBoundedInt(o["tempoPercent"], "tempoPercent", 50, 200);
        if (o.contains("globalTranspose"))
            opts.globalTranspose = agentBoundedInt(o["globalTranspose"], "globalTranspose", -12, 12);
        if (o.contains("normalizeQuiet")) opts.normalizeQuiet = o["normalizeQuiet"].toBool();

        if (o.contains("channelTweaks")) {
            const auto twObj = o["channelTweaks"].toObject();
            for (auto it = twObj.begin(); it != twObj.end(); ++it) {
                bool ok = false;
                const int ch = it.key().toInt(&ok);
                if (!ok || ch < 0 || ch > 15 || !it.value().isObject())
                    throw Error("channelTweaks keys must be MIDI channels \"0\"..\"15\" mapping to tweak objects");
                const auto patch = it.value().toObject();
                MidiChannelTweak tw = opts.channelTweaks.value(ch);
                if (patch.contains("ob64Instrument"))
                    tw.ob64Instrument = agentBoundedInt(patch["ob64Instrument"], "ob64Instrument", -1, 123);
                if (patch.contains("autoZone")) tw.autoZone = patch["autoZone"].toBool();
                if (patch.contains("volumePercent"))
                    tw.volumePercent = agentBoundedInt(patch["volumePercent"], "volumePercent", 0, 200);
                if (patch.contains("transposeSemitones"))
                    tw.transposeSemitones = agentBoundedInt(patch["transposeSemitones"], "transposeSemitones", -24, 24);
                if (patch.contains("panOverride"))
                    tw.panOverride = agentBoundedInt(patch["panOverride"], "panOverride", -1, 127);
                if (patch.contains("muted")) tw.muted = patch["muted"].toBool();
                if (tw.isDefault())
                    opts.channelTweaks.remove(ch);
                else
                    opts.channelTweaks[ch] = tw;
            }
        }

        const QString name = o.contains("name") ? o["name"].toString().trimmed()
                                                : (defaultName.isEmpty() ? QString("Custom MIDI %1").arg(slot) : defaultName);
        const int volume = o.contains("volume")
                               ? agentBoundedInt(o["volume"], "volume", 0, 150)
                               : ((existing && !o.contains("path")) ? existing->volume : 100);

        const auto compiled = compileMidiToLibmus(midiBytes, opts);
        const auto entry = CustomMusicLibrary::importCompiledMidi(
            slot, name, compiled.libmusSong, compiled.durationMs, opts.loop, volume, midiBytes,
            opts.json());
        cm.setTrack(entry);
        p.setCustomMusic(cm.json());
        edited = true;

        QJsonArray chRows;
        for (const auto &ch : compiled.channels) {
            chRows.append(QJsonObject{{"midiChannel", ch.midiChannel},
                                      {"gmProgram", ch.gmProgram},
                                      {"gmName", ch.gmName},
                                      {"noteCount", ch.noteCount},
                                      {"ob64Instrument", ch.ob64Instrument},
                                      {"ob64Name", ch.ob64Name}});
        }
        return QJsonObject{{"slot", entry.slot},
                           {"name", entry.name},
                           {"volume", entry.volume},
                           {"loop", entry.loop},
                           {"durationMs", entry.durationMs},
                           {"initialBpm", compiled.initialBpm},
                           {"payloadBytes", int(entry.payload.size())},
                           {"voiceCount", compiled.channelCount},
                           {"channels", chRows},
                           {"midiTweaks", entry.midiTweaks},
                           {"warnings", QJsonArray::fromStringList(compiled.warnings)}};
    }

    if (op == "music.track.remove") {
        agentRequireRev0(p, op);
        p.loadCustomMusic();
        const int slot = agentBoundedInt(o["slot"], "slot", 0, CustomMusicLibrary::maxSlots - 1);
        auto cm = *p.customMusic();
        if (cm.contains(slot)) {
            cm.removeTrack(slot);
            p.setCustomMusic(cm.json());
            edited = true;
        }
        return QJsonObject{{"slot", slot}, {"removed", true}};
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
                                 {"stock4mbBudget", object()},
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
    registry.add(
        "graduation.oath", rules, readOnly, noPage,
        "read graduation ceremony oath questions, gift equipment, stat bonuses, starting squads and custom recruitment templates",
        {}, {},
        shape({{"available", type("boolean")},
               {"modified", type("boolean")},
               {"archetypeCount", number()},
               {"questionCount", number()},
               {"archetypes", list(object())},
               {"questions", list(object())},
               {"options", list(object())},
               {"rankGifts", list(list(number()))},
               {"bonusGifts", list(list(number()))},
               {"statOffsets", list(list(number()))},
               {"magnusSlot", object()},
               {"oathSlots", list(object())},
               {"extraStartingSquads", list(object())},
               {"customTemplates", list(object())},
               {"state", object()}},
              {"available", "modified"}),
        {},
        "Returns expandable graduation ceremony questions (1..12, with Odiron prompts, Magnus @%7 replies, and 2..8 choices), archetypes (4..16), dynamic rank (1st..4th) & bonus gift lists (up to 64 total awarded), 1st-place archetype stat offsets (applied with built-in random roll to non-Soldiers in Magnus + 4 Oath squads + opted-in extra starting squads), extra starting squads, and custom recruitment templates.");
    registry.add(
        "graduation.oath.set", rules, writesProject, noPage,
        "update or expand graduation oath questions, archetypes, gift equipment, stat bonuses, starting squads, extra starting squads, or custom recruitment templates",
        {{"restoreRetail", type("boolean")},
         {"state", object()},
         {"addArchetype", object()},
         {"renameArchetype", object()},
         {"removeArchetype", number()},
         {"addQuestion", object()},
         {"setQuestion", object()},
         {"removeQuestion", number()},
         {"addChoice", object()},
         {"removeChoice", object()},
         {"options", list(object())},
         {"setGifts", object()},
         {"setGift", object()},
         {"setStatOffset", object()},
         {"addTemplate", object()},
         {"updateTemplate", object()},
         {"removeTemplate", text()},
         {"addExtraSquad", object()},
         {"updateExtraSquad", object()},
         {"removeExtraSquad", text()},
         {"setStartingSquad", object()}},
        {},
        shape({{"available", type("boolean")}, {"modified", type("boolean")}},
              {"available", "modified"}),
        {{"setStatOffset", QJsonObject{{"archetype", 0}, {"stat", 0}, {"delta", 10}}}},
        "Supports Stock 4 MiB in-place expansion: add/remove questions (1..12, auto-syncing Cutscene 542 & Dialogue Archive 1 on export), choices (2..8), archetypes (4..16, persisting >4 ranks in lc_custom_story_flags[60..63]), variable gift lists (1st..4th + bonus, up to 64 awarded), extra starting squads at Graduation or Tenne Plains, and 5-independent-member custom templates.");

    const auto channelTweakSchema = strictShape(
        {{"ob64Instrument", boundedIntOrHex(-1, 123)},
         {"autoZone", type("boolean")},
         {"volumePercent", boundedIntOrHex(0, 200)},
         {"transposeSemitones", boundedIntOrHex(-24, 24)},
         {"panOverride", boundedIntOrHex(-1, 127)},
         {"muted", type("boolean")}},
        {});
    registry.add(
        "music.instruments", rules, readOnly, noPage,
        "list OB64's 124 bgmBank (0x2B8BA0) sample instruments with ear-verified names, families, and unity notes",
        {{"family", text()}, {"query", text()}}, {},
        shape({{"count", number()}, {"instruments", list(object())}}, {"count", "instruments"}),
        {{"family", "Brass"}},
        "Returns OB64 bgmBank indices 0..123 with unity MIDI note, percussion flag, multi-sample auto-zone flag, semantic name, and family.");
    registry.add(
        "music.tracks", rules, readOnly, noPage,
        "list retail (0..65) and custom (0..127) music tracks, payload sizes, and saved MIDI mix status",
        {{"customOnly", type("boolean")}, {"slot", boundedIntOrHex(0, 127)}}, {},
        shape({{"available", type("boolean")},
               {"nextAvailableSlot", number()},
               {"totalPayloadBytes", number()},
               {"tracks", list(object())}},
              {"available", "tracks"}),
        {{"customOnly", true}},
        "Shows all retail and custom tracks including hasMidiSource and saved midiTweaks for non-destructive MIDI re-mixing.");
    registry.add(
        "music.midi.inspect", rules, readOnly, noPage,
        "inspect channels, GM programs, note ranges, and default OB64 instrument picks for a MIDI file or saved custom MIDI slot",
        {{"path", text()}, {"slot", boundedIntOrHex(0, 127)}}, {},
        shape({{"channelCount", number()},
               {"channels", list(object())},
               {"savedTweaks", object()}},
              {"channelCount", "channels"}),
        {{"path", "song.mid"}},
        "Provide either path (a local .mid file) or slot (an existing custom MIDI track with saved source MIDI).");
    registry.add(
        "music.midi.set", rules, writesProject, noPage,
        "import a Standard MIDI file or non-destructively re-tweak an existing custom MIDI track's OB64 mix",
        {{"slot", boundedIntOrHex(0, 127)},
         {"path", text()},
         {"name", text()},
         {"volume", boundedIntOrHex(0, 150)},
         {"loop", type("boolean")},
         {"loopStartTick", boundedIntOrHex(-1, 10000000)},
         {"tempoPercent", boundedIntOrHex(50, 200)},
         {"globalTranspose", boundedIntOrHex(-12, 12)},
         {"normalizeQuiet", type("boolean")},
         {"resetTweaks", type("boolean")},
         {"channelTweaks", QJsonObject{{"type", "object"}, {"additionalProperties", channelTweakSchema}}}},
        {},
        shape({{"slot", number()},
               {"name", text()},
               {"volume", number()},
               {"loop", type("boolean")},
               {"durationMs", number()},
               {"initialBpm", number()},
               {"payloadBytes", number()},
               {"voiceCount", number()},
               {"channels", list(object())},
               {"midiTweaks", object()},
               {"warnings", list(text())}},
              {"slot", "name", "payloadBytes"}),
        {{"slot", 66},
         {"path", "song.mid"},
         {"tempoPercent", 105},
         {"channelTweaks", QJsonObject{{"0", QJsonObject{{"ob64Instrument", 79}, {"volumePercent", 90}}}}}},
        "Compiles into Stock 4 MiB compatible libmus v2.15 (<= 40 KiB) and stores the original .mid + mix tweaks inside the .lcproject archive (never bloated into the ROM) so future music.midi.set calls can tweak the slot without re-passing path.");
    registry.add(
        "music.track.remove", rules, writesProject, noPage,
        "remove a custom music track or restore a replaced retail track slot",
        {{"slot", boundedIntOrHex(0, 127)}}, {"slot"},
        shape({{"slot", number()}, {"removed", type("boolean")}}, {"slot", "removed"}),
        {{"slot", 66}},
        "Slots 0..65 restore the retail track; slots 66..127 delete the added custom slot.");
}
} // namespace lordly
