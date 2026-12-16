#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/project.h"
#include <QSet>
#include <limits>

namespace lordly {
namespace {
const QStringList kCompatibilityNames{
    "Male",    "Female", "Angels / undead", "Hawkmen / other small creatures",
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
    const int fam = a.data.isEmpty() ? 0 : int(u8(a.data, 0));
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
            {"executionFamily", fam},
            {"executionFamilyName", AttackData::executionFamilies().value(fam, QString("ID %1").arg(fam))},
            {"scaling", a.scaling},
            {"scalingName", AttackData::scalings().value(a.scaling, QString("ID %1").arg(a.scaling))},
            {"element", elem},
            {"elementName", AttackData::elements().value(elem, QString("ID %1").arg(elem))},
            {"effect", eff},
            {"effectName", AttackData::effects().value(eff, QString("ID %1").arg(eff))},
            {"calculation", calc},
            {"calculationName", AttackData::calculations().value(calc, QString("ID %1").arg(calc))},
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
            {"gates", QJsonObject{{"str", gateAt(0)},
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

QJsonValue combat(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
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
            return QJsonObject{
                {"items", rows},
                {"choices",
                 QJsonObject{{"executionFamilies", mapToJsonObject(AttackData::executionFamilies())},
                             {"scalings", mapToJsonObject(AttackData::scalings())},
                             {"elements", mapToJsonObject(AttackData::elements())},
                             {"effects", mapToJsonObject(AttackData::effects())},
                             {"calculations", mapToJsonObject(AttackData::calculations())},
                             {"statuses", mapToJsonObject(AttackData::statuses())}}}};
        }
        return rows;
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
        if (o.contains("executionFamily")) {
            AttackData::setExecutionFamily(entry, agentBoundedInt(o["executionFamily"], "executionFamily", 0, 5));
            entryChanged = true;
        }
        setDByte("element", 1);
        setDByte("effect", 3);
        setDByte("calculation", 4);
        auto setField = [&](const char *key, int &dest, int low, int high) {
            if (!o.contains(key))
                return;
            dest = agentBoundedInt(o[key], key, low, high);
            entryChanged = true;
        };
        setField("scaling", entry.scaling, 0, 3);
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
                throw Error(
                    "spellLinks must be an object mapping original spell IDs to replacements");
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
        return serializeAttack(p, *p.attacks(), id);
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
        return res;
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
            for (const auto key :
                 {"familyId", "promotable", "gates", "compatibilityMask", "equipmentSetListed"})
                if (o.contains(key))
                    throw Error(QString("promotion.set requires classId for %1").arg(key));
        int updatedClass = -1;
        if (o.contains("classId")) {
            updatedClass =
                agentBoundedInt(o["classId"], "classId", 1, p.records(Table::Classes).size() - 1);
            if (o.contains("familyId")) {
                promo.assign(updatedClass, agentBoundedInt(o["familyId"], "familyId", 0, 65534));
            } else if (o.contains("promotable")) {
                const int current =
                    promo.families["assignments"].toArray().at(updatedClass).toInt();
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
        return res;
    }
    throw Error("No domain handler for " + op);
}
} // namespace

void registerCombatOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    registry.add(
        "attacks", combat, readOnly, itemPage,
        "read decoded 1-based attack records, elements, formulas, targeting and status",
        {{"ids", list(intOrHex())},
         {"query", text()},
         {"includeDeleted", type("boolean")},
         {"includeChoices", type("boolean")}},
        {}, either({list(object()), object()}), {{"query", "Slash"}},
        "1-based attack IDs with decoded element, effect, calculation, targeting and status.");
    registry.add("attack.set", combat, writesProject, noPage,
                 "update decoded attack type, stat scaling, fields, targeting, status, strikes, spellLinks or caption",
                 {{"id", intOrHex()},
                  {"name", text()},
                  {"sharedName", type("boolean")},
                  {"restoreCaption", type("boolean")},
                  {"executionFamily", boundedIntOrHex(0, 5)},
                  {"scaling", boundedIntOrHex(0, 3)},
                  {"element", intOrHex()},
                  {"effect", intOrHex()},
                  {"calculation", intOrHex()},
                  {"powerPercent", boundedIntOrHex(0, 1000)},
                  {"targetPattern", intOrHex()},
                  {"targetSide", intOrHex()},
                  {"targetMask", intOrHex()},
                  {"strikeCount", intOrHex()},
                  {"playback", intOrHex()},
                  {"status", intOrHex()},
                  {"condition", boundedIntOrHex(0, 2)},
                  {"chance", intOrHex()},
                  {"afterEffect", boundedIntOrHex(-1, 2)},
                  {"afterBasis", boundedIntOrHex(0, 3)},
                  {"afterPercent", intOrHex()},
                  {"spellLinks", object()}},
                 {"id"}, object(), {{"id", 5}, {"powerPercent", 125}});
    registry.add("promotions", combat, readOnly, noPage,
                 "read decoded per-class promotion families, stat/alignment gates and evolution",
                 {{"ids", list(intOrHex())},
                  {"query", text()},
                  {"includeDeleted", type("boolean")},
                  {"includeFamilies", type("boolean")},
                  {"includeAutomatic", type("boolean")},
                  {"includeDayNight", type("boolean")}},
                 {}, object(), {{"ids", QJsonArray{6}}});
    const auto gatesSchema = strictShape({{"str", intOrHex()},
                                          {"vit", intOrHex()},
                                          {"int", intOrHex()},
                                          {"men", intOrHex()},
                                          {"agi", intOrHex()},
                                          {"dex", intOrHex()},
                                          {"alignmentMin", intOrHex()},
                                          {"alignmentMax", intOrHex()}});
    const auto createFamilySchema = strictShape(
        {{"name", text()},
         {"rules", options({"withinFamily", "withLich", "withLichAndVampire", "noManualChanges"})}},
        {"name"});
    const auto familyLinksSchema =
        strictShape({{"familyId", intOrHex()}, {"links", list(intOrHex())}}, {"familyId", "links"});
    const auto dayNightRuleSchema = strictShape({{"dayClass", intOrHex()},
                                                 {"nightClass", intOrHex()},
                                                 {"daytimeSleep", type("boolean")},
                                                 {"swapPortrait", type("boolean")},
                                                 {"worldMapNightForm", type("boolean")}},
                                                {"dayClass", "nightClass"});
    QJsonObject promotionDependencies;
    for (const auto key :
         {"familyId", "promotable", "gates", "compatibilityMask", "equipmentSetListed"})
        promotionDependencies[key] = QJsonArray{"classId"};
    registry.add(
        "promotion.set", combat, writesProject, noPage,
        "update class promotion family/gates/compatibility, create/link families or edit "
        "evolution",
        {{"classId", intOrHex()},
         {"familyId", intOrHex()},
         {"promotable", type("boolean")},
         {"gates", gatesSchema},
         {"compatibilityMask", intOrHex()},
         {"equipmentSetListed", type("boolean")},
         {"createFamily", createFamilySchema},
         {"familyLinks", familyLinksSchema},
         {"automatic", object()},
         {"dayNight", either({list(dayNightRuleSchema), object()})},
         {"addGenericLycanthrope", type("boolean")},
         {"restoreDayNight", type("boolean")}},
        {}, object(), {{"classId", 6}, {"gates", QJsonObject{{"str", 45}}}},
        "Class edits require classId. promotable:true keeps an assigned family or selects family 1. familyLinks.links takes existing promotion family IDs (1..15 retail, 16+ from createFamily), not class IDs. dayNight accepts up to 16 day/night class pairs (addGenericLycanthrope: true enables retail's unused 3 <-> 42 Lycanthrope/Werewolf pair).",
        {{"dependentRequired", promotionDependencies}});
}
} // namespace lordly
