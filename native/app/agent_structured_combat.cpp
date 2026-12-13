#include "app/agent_structured.h"
#include "engine/animation_file_import.h"
#include "engine/combat_animation_edit.h"
#include <QSet>
#include <limits>

namespace lordly {
namespace {

const QStringList kCompatibilityNames{
    "Male",   "Female", "Angels / undead", "Hawkmen / other small creatures",
    "Dragons", "Beasts", "Golems",          "Goblins / ogres / Gorgon"};

QJsonArray compatibilityArray(int mask) {
    QJsonArray out;
    for (int bit = 0; bit < kCompatibilityNames.size(); ++bit)
        if (mask & (1 << bit))
            out.append(kCompatibilityNames[bit]);
    return out;
}

QJsonObject mapToJsonObject(const QMap<int, QString> &map) {
    QJsonObject out;
    for (auto it = map.cbegin(); it != map.cend(); ++it)
        out[QString::number(it.key())] = it.value();
    return out;
}

QJsonObject serializeAttack(const Project &p, const AttackData &attacks, int id) {
    const auto &a = attacks.entry(id);
    const int elem = a.data.size() > 1 ? u8(a.data, 1) : 0;
    const int eff = a.data.size() > 3 ? u8(a.data, 3) : 0;
    const int calc = a.data.size() > 4 ? u8(a.data, 4) : 0;
    QJsonObject links;
    for (auto it = a.spellLinks.cbegin(); it != a.spellLinks.cend(); ++it)
        links[QString::number(it.key())] = it.value();
    return {{"id", id},
            {"name", AttackData::displayName(a)},
            {"custom", id >= AttackData::retailCount},
            {"deleted", p.contentDeleted("attacks", id)},
            {"isTemplate", AttackData::isTemplate(a.behavior)},
            {"executionFamily", a.data.isEmpty() ? 0 : int(u8(a.data, 0))},
            {"element", elem},
            {"elementName", AttackData::elements().value(elem, QString("ID %1").arg(elem))},
            {"effect", eff},
            {"effectName", AttackData::effects().value(eff, QString("ID %1").arg(eff))},
            {"calculation", calc},
            {"calculationName",
             AttackData::calculations().value(calc, QString("ID %1").arg(calc))},
            {"powerPercent", a.powerPercent},
            {"targetPattern", a.targetPattern},
            {"targetSide", a.targetSide},
            {"targetMask", a.targetMask},
            {"strikeCount", a.strikeCount},
            {"playback", a.playback},
            {"status", a.status},
            {"statusName",
             a.status < 0 ? QString("Game rule")
                          : AttackData::statuses().value(a.status, QString("ID %1").arg(a.status))},
            {"condition", a.condition},
            {"chance", a.chance},
            {"afterEffect", a.afterEffect},
            {"afterBasis", a.afterBasis},
            {"afterPercent", a.afterPercent},
            {"spellLinks", links},
            {"behaviorOrigin", a.behavior},
            {"animationOrigin", a.animation},
            {"hasCustomCaption", !a.caption.isEmpty()},
            {"hasVisualEdits", a.visual.modified()},
            {"rawDataHex", QString::fromLatin1(a.data.toHex())}};
}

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

QJsonObject serializePromotionClass(const Project &p, const Promotion &promo,
                                    const QMap<int, QString> &familyNames, int classId) {
    const auto assignments = promo.families["assignments"].toArray();
    const int familyId = classId < assignments.size() ? assignments[classId].toInt() : 0;
    const int mask = classId < promo.masks.size() ? u8(promo.masks, classId) : 0;
    const bool listed =
        classId < promo.flags.size() ? (u8(promo.flags, classId) & 0x80) != 0 : false;
    auto gateAt = [&](int f) {
        const int idx = classId * 8 + f;
        return idx < promo.gates.size() ? int(u8(promo.gates, idx)) : 0;
    };
    return {{"id", classId},
            {"name", p.record(Table::Classes, classId).name.simplified()},
            {"deleted", p.contentDeleted("classes", classId)},
            {"familyId", familyId},
            {"familyName", familyNames.value(familyId, QString::number(familyId))},
            {"promotable", familyId != 0},
            {"gates",
             QJsonObject{{"str", gateAt(0)},
                         {"vit", gateAt(1)},
                         {"int", gateAt(2)},
                         {"men", gateAt(3)},
                         {"agi", gateAt(4)},
                         {"dex", gateAt(5)},
                         {"alignmentMin", gateAt(6)},
                         {"alignmentMax", gateAt(7)}}},
            {"compatibilityMask", mask},
            {"compatibilityCategories", compatibilityArray(mask)},
            {"equipmentSetListed", listed}};
}

int parseSideFlags(const QJsonObject &o, const QString &sideKey = "side",
                   const QString &altKey = "alternate") {
    const QString side = agentReqStr(o, sideKey);
    if (side != "player" && side != "enemy")
        throw Error(sideKey + " must be player or enemy");
    int flags = side == "player" ? 0 : 3;
    if (o[altKey].toBool(false))
        flags ^= 2;
    return flags;
}

int parseMotionOrAttack(const QJsonObject &o, const QString &motionKey = "motion",
                        const QString &attackKey = "attack") {
    if (o.contains(motionKey) == o.contains(attackKey))
        throw Error("Choose exactly one of " + motionKey + " or " + attackKey);
    if (o.contains(motionKey)) {
        const int pose = agentBoundedInt(o[motionKey], motionKey, 0, 255);
        if (!combatMotions().values().contains(pose))
            throw Error("Unknown combat motion selector: " + QString::number(pose));
        return combatMotions().key(pose);
    }
    return agentBoundedInt(o[attackKey], attackKey, 0, 254);
}

} // namespace

bool tryStructuredCombatOp(Project &p, const QJsonObject &o, QJsonValue &out, bool &edited) {
    const QString op = o["op"].toString();

    if (op == "attacks") {
        agentRequireRev0(p, op);
        p.loadAttacks();
        const auto &attacks = *p.attacks();
        const QString query = o["query"].toString().trimmed();
        const bool includeDeleted = o["includeDeleted"].toBool(false);
        QVector<int> ids;
        if (o.contains("ids")) {
            if (!o["ids"].isArray() || o["ids"].toArray().isEmpty())
                throw Error("Expected nonempty ids array");
            for (const auto &v : o["ids"].toArray())
                ids << agentBoundedInt(v, "attack id", 1, attacks.entries().size() - 1);
        } else {
            for (int id = 1; id < attacks.entries().size(); ++id)
                if (includeDeleted || !p.contentDeleted("attacks", id))
                    ids << id;
        }
        QJsonArray rows;
        for (int id : ids) {
            const auto row = serializeAttack(p, attacks, id);
            if (!query.isEmpty() && !row["name"].toString().contains(query, Qt::CaseInsensitive))
                continue;
            rows.append(row);
        }
        if (o["includeChoices"].toBool(false)) {
            out = QJsonObject{
                {"items", rows},
                {"choices", QJsonObject{{"elements", mapToJsonObject(AttackData::elements())},
                                        {"effects", mapToJsonObject(AttackData::effects())},
                                        {"calculations", mapToJsonObject(AttackData::calculations())},
                                        {"statuses", mapToJsonObject(AttackData::statuses())}}}};
        } else {
            out = rows;
        }
        return true;
    }

    if (op == "attack.set") {
        agentRequireRev0(p, op);
        p.loadAttacks();
        auto attacks = *p.attacks();
        const int id = agentBoundedInt(o["id"], "id", 1, attacks.entries().size() - 1);
        if (o.contains("name"))
            attacks.rename(id, agentReqStr(o, "name"), o["sharedName"].toBool(false));
        if (o["restoreCaption"].toBool(false))
            attacks.restoreCaption(id);

        auto entry = attacks.entry(id);
        bool entryChanged = false;
        auto setDByte = [&](const char *key, int offset, int maxVal = 255) {
            if (!o.contains(key))
                return;
            put8(entry.data, offset, quint8(agentBoundedInt(o[key], key, 0, maxVal)));
            entryChanged = true;
        };
        setDByte("element", 1);
        setDByte("effect", 3);
        setDByte("calculation", 4);
        auto setField = [&](const char *key, int &dest, int low, int high) {
            if (!o.contains(key))
                return;
            dest = agentBoundedInt(o[key], key, low, high);
            entryChanged = true;
        };
        setField("powerPercent", entry.powerPercent, 0, 1000);
        setField("targetPattern", entry.targetPattern, 0, 12);
        setField("targetSide", entry.targetSide, 0, 3);
        setField("targetMask", entry.targetMask, 0, 511);
        setField("strikeCount", entry.strikeCount, 1, AttackData::maximumStrikes);
        setField("playback", entry.playback, 0, 1);
        setField("status", entry.status, -1, 255);
        setField("condition", entry.condition, 0, 2);
        setField("chance", entry.chance, 0, 100);
        setField("afterEffect", entry.afterEffect, -1, 2);
        setField("afterBasis", entry.afterBasis, 0, 3);
        setField("afterPercent", entry.afterPercent, 0, 1000);
        if (o.contains("spellLinks")) {
            if (!o["spellLinks"].isObject())
                throw Error("spellLinks must be an object mapping original spell IDs to replacements");
            QMap<int, int> links;
            const auto obj = o["spellLinks"].toObject();
            for (auto it = obj.begin(); it != obj.end(); ++it) {
                bool ok = false;
                const int src = it.key().toInt(&ok);
                if (!ok)
                    throw Error("Invalid spellLinks key: " + it.key());
                links[src] = agentBoundedInt(it.value(), "spellLinks target", 1,
                                             attacks.entries().size() - 1);
            }
            entry.spellLinks = links;
            entryChanged = true;
        }
        if (entryChanged)
            attacks.set(id, entry);
        p.setAttacks(attacks.json());
        edited = true;
        out = serializeAttack(p, *p.attacks(), id);
        return true;
    }

    if (op == "promotions") {
        agentRequireRev0(p, op);
        p.loadPromotion();
        const auto &promo = *p.promotion();
        QMap<int, QString> familyNames;
        QJsonArray familiesOut;
        for (const auto &fv : promo.families["families"].toArray()) {
            const auto f = fv.toObject();
            const int fid = f["id"].toInt();
            const QString fname = Promotion::familyName(f);
            familyNames[fid] = fname;
            familiesOut.append(
                QJsonObject{{"id", fid}, {"name", fname}, {"behavior", f["behavior"].toInt()}});
        }
        const QString query = o["query"].toString().trimmed();
        const bool includeDeleted = o["includeDeleted"].toBool(false);
        QVector<int> ids;
        if (o.contains("ids")) {
            if (!o["ids"].isArray() || o["ids"].toArray().isEmpty())
                throw Error("Expected nonempty ids array");
            for (const auto &v : o["ids"].toArray())
                ids << agentBoundedInt(v, "class id", 1, p.records(Table::Classes).size() - 1);
        } else {
            for (int id = 1; id < p.records(Table::Classes).size(); ++id)
                if (includeDeleted || !p.contentDeleted("classes", id))
                    ids << id;
        }
        QJsonArray classRows;
        for (int id : ids) {
            const auto row = serializePromotionClass(p, promo, familyNames, id);
            if (!query.isEmpty() && !row["name"].toString().contains(query, Qt::CaseInsensitive) &&
                !row["familyName"].toString().contains(query, Qt::CaseInsensitive))
                continue;
            classRows.append(row);
        }
        QJsonObject res{{"classes", classRows}};
        if (o["includeFamilies"].toBool(true)) {
            res["families"] = familiesOut;
            res["links"] = promo.families["links"].toArray();
        }
        if (o["includeAutomatic"].toBool(true))
            res["automatic"] = promo.json()["automatic"];
        if (o["includeDayNight"].toBool(o["includeAutomatic"].toBool(true)))
            res["dayNight"] = p.dayNightTransforms().json()["rules"];
        out = res;
        return true;
    }

    if (op == "promotion.set") {
        agentRequireRev0(p, op);
        p.loadPromotion();
        auto promo = *p.promotion();
        int createdFamilyId = -1;
        if (o.contains("createFamily")) {
            const auto cf = o["createFamily"].toObject();
            const QString name = agentReqStr(cf, "name");
            const QString ruleStr = cf["rules"].toString("withinFamily");
            Promotion::FamilyRules rules = Promotion::FamilyRules::WithinFamily;
            if (ruleStr == "withLich")
                rules = Promotion::FamilyRules::WithLich;
            else if (ruleStr == "withLichAndVampire")
                rules = Promotion::FamilyRules::WithLichAndVampire;
            else if (ruleStr == "noManualChanges")
                rules = Promotion::FamilyRules::NoManualChanges;
            else if (ruleStr != "withinFamily")
                throw Error("createFamily.rules must be withinFamily, withLich, "
                            "withLichAndVampire or noManualChanges");
            createdFamilyId = promo.createFamily(name, rules);
        }
        if (o.contains("familyLinks")) {
            const auto fl = o["familyLinks"].toObject();
            const int fid = agentBoundedInt(fl["familyId"], "familyId", 1, 65534);
            QSet<int> links;
            for (const auto &lv : fl["links"].toArray())
                links.insert(agentBoundedInt(lv, "linked familyId", 1, 65534));
            promo.setFamilyLinks(fid, links);
        }
        if (!o.contains("classId"))
            for (const auto key : {"familyId", "promotable", "gates", "compatibilityMask", "equipmentSetListed"})
                if (o.contains(key))
                    throw Error(QString("promotion.set requires classId for %1").arg(key));
        int updatedClass = -1;
        if (o.contains("classId")) {
            updatedClass =
                agentBoundedInt(o["classId"], "classId", 1, p.records(Table::Classes).size() - 1);
            if (o.contains("familyId")) {
                promo.assign(updatedClass, agentBoundedInt(o["familyId"], "familyId", 0, 65534));
            } else if (o.contains("promotable")) {
                const int current = promo.families["assignments"].toArray().at(updatedClass).toInt();
                promo.assign(updatedClass, o["promotable"].toBool() ? (current ? current : 1) : 0);
            }
            if (o.contains("gates")) {
                if (!o["gates"].isObject())
                    throw Error("gates must be an object");
                const auto g = o["gates"].toObject();
                static const QList<QPair<const char *, int>> gateFields{
                    {"str", 0}, {"vit", 1}, {"int", 2},          {"men", 3},
                    {"agi", 4}, {"dex", 5}, {"alignmentMin", 6}, {"alignmentMax", 7}};
                for (const auto &pair : gateFields)
                    if (g.contains(pair.first))
                        promo.setGate(updatedClass, pair.second,
                                      agentBoundedInt(g[pair.first], pair.first, 0, 255));
            }
            if (o.contains("compatibilityMask"))
                promo.setMask(updatedClass,
                              agentBoundedInt(o["compatibilityMask"], "compatibilityMask", 0, 255));
            if (o.contains("equipmentSetListed")) {
                if (!o["equipmentSetListed"].isBool())
                    throw Error("equipmentSetListed must be a boolean");
                promo.setEquipmentSetListed(updatedClass, o["equipmentSetListed"].toBool());
            }
        }
        if (o.contains("automatic")) {
            if (!o["automatic"].isObject())
                throw Error("automatic must be an object");
            auto full = promo.json();
            full["automatic"] = o["automatic"];
            promo.apply(full);
        }
        if (o["restoreDayNight"].toBool(false)) {
            DayNightTransforms retail;
            p.setDayNightTransforms(retail);
        }
        if (o.contains("dayNight")) {
            if (o["dayNight"].isArray()) {
                p.setDayNightTransforms(
                    QJsonObject{{"schemaVersion", 1}, {"rules", o["dayNight"].toArray()}});
            } else if (o["dayNight"].isObject()) {
                p.setDayNightTransforms(o["dayNight"].toObject());
            } else {
                throw Error("dayNight must be an array of rules or a dayNightTransforms object");
            }
        }
        if (o["addGenericLycanthrope"].toBool(false)) {
            auto rules = p.dayNightTransforms().rules();
            const auto preset = DayNightTransforms::genericLycanthropePreset();
            if (!p.dayNightTransforms().hasRulePair(preset.dayClass, preset.nightClass)) {
                rules.append(preset);
                DayNightTransforms next;
                next.setRules(rules, int(p.records(Table::Classes).size()));
                p.setDayNightTransforms(next);
            }
        }
        p.setPromotion(promo.json());
        edited = true;
        QJsonObject res{{"updated", true}};
        if (o.contains("dayNight") || o["addGenericLycanthrope"].toBool(false) ||
            o["restoreDayNight"].toBool(false))
            res["dayNight"] = p.dayNightTransforms().json()["rules"];
        if (createdFamilyId >= 0)
            res["createdFamilyId"] = createdFamilyId;
        if (updatedClass >= 0) {
            QMap<int, QString> familyNames;
            for (const auto &fv : p.promotion()->families["families"].toArray()) {
                const auto f = fv.toObject();
                familyNames[f["id"].toInt()] = Promotion::familyName(f);
            }
            res["class"] = serializePromotionClass(p, *p.promotion(), familyNames, updatedClass);
        }
        out = res;
        return true;
    }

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
            out = QJsonObject{{"items", items},
                              {"catalog", ConsumableEffects::catalog()},
                              {"definitions", ConsumableEffects::definitions()}};
        else
            out = items;
        return true;
    }

    if (op == "consumable.effect.set") {
        agentRequireRev0(p, op);
        p.loadConsumableEffects();
        const int id =
            agentBoundedInt(o["id"], "id", 1, p.records(Table::Consumables).size() - 1);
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
        out = consumableRow(p, id);
        return true;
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
        raw["available"] = tools.available();
        if (!tools.unavailableReason().isEmpty())
            raw["unavailableReason"] = tools.unavailableReason();
        out = raw;
        return true;
    }

    if (op == "rules.set") {
        p.loadTools();
        auto current = p.tools()->json();
        for (const char *boolKey : {"chaosFrameCounter", "characterCardLuck",
                                    "squadMenuAlignment", "highAttackStreamSplit"}) {
            if (o.contains(boolKey)) {
                if (!o[boolKey].isBool())
                    throw Error(QString("%1 must be a boolean").arg(boolKey));
                current[boolKey] = o[boolKey];
            }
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
        if (o.contains("leaderAffinity")) {
            if (!o["leaderAffinity"].isObject())
                throw Error("leaderAffinity must be an object");
            const auto la = o["leaderAffinity"].toObject();
            if (la.contains("leader") && la.contains("group") && la.contains("strength")) {
                auto affinity = p.tools()->leaderAffinity();
                affinity.set(agentBoundedInt(la["leader"], "leader", 1, 255),
                             agentBoundedInt(la["group"], "group", 0, 255),
                             agentBoundedInt(la["strength"], "strength", -100, 100));
                current["leaderAffinity"] = affinity.json();
            } else if (!la.contains("version") && (la.contains("rows") || la.contains("values"))) {
                auto affinity = p.tools()->leaderAffinity();
                const auto rowsVal = la.contains("rows") ? la["rows"] : la["values"];
                if (!rowsVal.isObject())
                    throw Error("leaderAffinity.rows (or values) must be an object mapping class IDs to bonus arrays");
                const auto rowsObj = rowsVal.toObject();
                const int groupCount = int(affinity.groups().size());
                for (auto it = rowsObj.begin(); it != rowsObj.end(); ++it) {
                    bool ok = false;
                    const int leader = it.key().toInt(&ok);
                    if (!ok || leader < 1 || leader > 255)
                        throw Error("Invalid leaderAffinity class ID: " + it.key());
                    if (!it.value().isArray())
                        throw Error("leaderAffinity row for class " + it.key() + " must be an array");
                    const auto arr = it.value().toArray();
                    if (arr.size() > groupCount)
                        throw Error(QString("leaderAffinity row for class %1 has %2 entries (max %3 groups)")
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
        out = p.tools()->json();
        return true;
    }

    if (op == "combat.motions") {
        QJsonArray rows;
        for (const auto &m : combatMotionTypes()) {
            rows.append(QJsonObject{{"motion", m.pose},
                                    {"action", m.action},
                                    {"name", m.name},
                                    {"blocked", m.blocked}});
        }
        out = rows;
        return true;
    }

    if (op == "combat.replace") {
        agentRequireRev0(p, op);
        const int classId =
            agentBoundedInt(o["classId"], "classId", 1, p.records(Table::Classes).size() - 1);
        const int flags = parseSideFlags(o);
        const int action = parseMotionOrAttack(o);
        if (!o["files"].isArray() || o["files"].toArray().isEmpty())
            throw Error("combat.replace requires a nonempty files array of PNG or ZIP paths");
        QStringList files;
        for (const auto &v : o["files"].toArray()) {
            if (!v.isString() || v.toString().isEmpty())
                throw Error("Expected file path strings in files");
            files << v.toString();
        }
        const int fps = o.contains("fps") ? agentBoundedInt(o["fps"], "fps", 1, 60) : 15;
        auto asset = importCombatLayerFiles(files, fps);
        if (o.contains("anchor")) {
            const auto xy = o["anchor"].toArray();
            if (xy.size() != 2)
                throw Error("anchor must be a two-integer [x, y] array");
            asset.anchor = {agentBoundedInt(xy[0], "anchor X", -2048, 2048),
                            agentBoundedInt(xy[1], "anchor Y", -2048, 2048)};
        }
        const CombatAnimationTarget target{classId, flags, action, o["blocked"].toBool(false)};
        p = replaceCombatAnimation(p, target, asset, o["loop"].toBool(false),
                                   o["dither"].toBool(false));
        edited = true;
        out = QJsonObject{{"classId", classId},
                          {"pose", combatAnimationPose(p, target)},
                          {"name", combatAnimationName(p, target)}};
        return true;
    }

    if (op == "combat.copy") {
        agentRequireRev0(p, op);
        const int classId =
            agentBoundedInt(o["classId"], "classId", 1, p.records(Table::Classes).size() - 1);
        const int sourceClassId = agentBoundedInt(o["sourceClassId"], "sourceClassId", 1,
                                                  p.records(Table::Classes).size() - 1);
        const int flags = parseSideFlags(o);
        QJsonObject srcSideObj = o;
        if (o.contains("sourceSide"))
            srcSideObj["side"] = o["sourceSide"];
        srcSideObj["alternate"] = o["sourceAlternate"].toBool(o["alternate"].toBool(false));
        const int sourceFlags = parseSideFlags(srcSideObj);

        const int action = parseMotionOrAttack(o);
        int sourceAction = action;
        if (o.contains("sourceMotion") || o.contains("sourceAttack"))
            sourceAction = parseMotionOrAttack(o, "sourceMotion", "sourceAttack");

        const CombatAnimationTarget target{classId, flags, action, o["blocked"].toBool(false)};
        const CombatAnimationTarget source{sourceClassId, sourceFlags, sourceAction,
                                           o["sourceBlocked"].toBool(o["blocked"].toBool(false))};
        p = copyCombatAnimation(p, target, source);
        edited = true;
        out = QJsonObject{{"classId", classId},
                          {"pose", combatAnimationPose(p, target)},
                          {"name", combatAnimationName(p, target)}};
        return true;
    }

    return false;
}

} // namespace lordly
