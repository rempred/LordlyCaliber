#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/consumable_visual.h"
#include "engine/project.h"
#include "engine/weapon_status.h"
#include "rebuild/user_patches.h"
#include <limits>

namespace lordly {
namespace {
Table tableOf(const QJsonObject &o) {
    for (auto table : {Table::Classes, Table::Items, Table::Consumables})
        if (o["table"] == tableKey(table))
            return table;
    throw Error("Expected table classes, items or consumables");
}

int column(Table table, const QString &key) {
    if (table == Table::Items && key == "statusOnHit")
        return -2; // Virtual computed/writable weapon status field.
    const auto &fs = fields(table);
    for (int i = 0; i < fs.size(); ++i)
        if (fs[i].key == key)
            return i;
    if (key == "name" || key == "id" || key == "deleted")
        throw Error(key + " is top-level record metadata, returned automatically by records; "
                          "it is not a selectable values field. Use query to filter names.");
    QStringList keys;
    for (const auto &f : fs)
        keys.append(f.key);
    if (table == Table::Items)
        keys.append("statusOnHit");
    throw Error("Unknown " + tableKey(table) + " field: " + key +
                ". Use fields with table=" + tableKey(table) + ". Valid keys: " + keys.join(", "));
}

QVector<int> rows(const Project &p, Table t, const QJsonObject &o, bool explicitIds) {
    QVector<int> result;
    const bool includeDeleted = o["includeDeleted"].toBool(false);
    const QString delKind = tableKey(t);
    if (!o.contains("ids") && !explicitIds) {
        for (int i = 0; i < p.records(t).size(); ++i) {
            if (!includeDeleted &&
                (t == Table::Classes || t == Table::Items || t == Table::Consumables) &&
                p.contentDeleted(delKind, i))
                continue;
            result.append(i);
        }
    } else {
        if (!o["ids"].isArray() || o["ids"].toArray().isEmpty())
            throw Error("Expected nonempty ids array");
        for (const auto &v : o["ids"].toArray()) {
            const auto id = agentBoundedInt(v, "record ID", 0, int(p.records(t).size()) - 1);
            if (!result.contains(id))
                result.append(id);
        }
    }
    return result;
}

QJsonValue choicesCatalog(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto catalogs = p.catalog();
    if (o["namesOnly"].toBool())
        return QJsonArray::fromStringList(catalogs.keys());
    if (!o.contains("name"))
        return catalogs;
    const auto name = agentReqStr(o, "name");
    if (!catalogs.contains(name))
        throw Error("Unknown choice catalog: " + name +
                    ". Use catalog namesOnly:true. For records use records "
                    "table=classes/items/consumables. Valid catalogs: " +
                    catalogs.keys().join(", "));
    const auto catalog = catalogs[name];
    if (o.contains("page") && catalog.isObject()) {
        QJsonArray rows;
        const auto choices = catalog.toObject();
        for (auto it = choices.begin(); it != choices.end(); ++it)
            rows.append(QJsonObject{{"key", it.key()}, {"value", it.value()}});
        return rows;
    }
    return catalog;
}

QJsonValue image(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto op = o["op"].toString();
    QJsonArray result;
    const auto t = op == "icon" ? tableOf(o) : Table::Consumables;
    if (t == Table::Classes)
        throw Error("Choose items or consumables");
    const int id = agentBoundedInt(o["id"], "id", 1, int(p.records(t).size()) - 1);
    if (op == "icon") {
        p.loadIconArtwork();
        return agentPngJson(
            p.iconArtwork()->image(quint16(id) | (t == Table::Consumables ? 0x200 : 0)));
    }
    p.loadConsumableEffects();
    auto visuals = p.consumableEffects()->visuals();
    auto key = QString::number(id);
    const auto visual = visuals.contains(key) ? ConsumableVisual::fromJson(visuals[key].toObject())
                                              : ConsumableVisual::retail(p.runtimeRom(), id);
    for (int i = 0; i < 4; ++i)
        result.append(agentPngJson(visual.frame(i)));
    return result;
}

QJsonValue recordTable(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const auto op = o["op"].toString();
    const auto query = o["query"].toString();
    QJsonArray result;
    const auto t = tableOf(o);
    auto weaponStatusChoices = [] {
        return QJsonObject{{"0", "None"},          {"2", "Sleep"},   {"4", "Paralysis"},
                           {"8", "Petrification"}, {"32", "Poison"}, {"64", "Power Up"},
                           {"128", "Power Down"}};
    };
    if (op == "choices") {
        const QString fldKey = agentReqStr(o, "field");
        if (t == Table::Items && fldKey == "statusOnHit")
            return QJsonObject{{"table", tableKey(t)},
                               {"field", fldKey},
                               {"choiceCatalog", "WEAPON_STATUS_EFFECTS"},
                               {"choices", weaponStatusChoices()}};
        const auto &f = fields(t).at(column(t, fldKey));
        const auto choices = p.catalog()[f.choices];
        return QJsonObject{
            {"table", tableKey(t)},
            {"field", f.key},
            {"choiceCatalog", f.choices},
            {"choices", choices.isUndefined() ? QJsonValue(QJsonValue::Null) : choices}};
    }
    if (op == "fields") {
        for (const auto &f : fields(t)) {
            if (!o["group"].toString().isEmpty() && f.group != o["group"].toString())
                continue;
            if (!query.isEmpty() && !f.key.contains(query, Qt::CaseInsensitive) &&
                !f.label.contains(query, Qt::CaseInsensitive))
                continue;
            const auto choices = p.catalog()[f.choices];
            QJsonObject field{{"key", f.key},
                              {"label", f.label},
                              {"group", f.group},
                              {"minimum", f.minimum()},
                              {"maximum", f.maximum()},
                              {"choiceCatalog", f.choices},
                              {"choiceCount", choices.isArray() ? choices.toArray().size()
                                                                : choices.toObject().size()}};
            if (o["includeChoices"].toBool())
                field["choices"] = choices.isUndefined() ? QJsonValue(QJsonValue::Null) : choices;
            result.append(field);
        }
        if (t == Table::Items &&
            (o["group"].toString().isEmpty() || o["group"].toString() == "Effects") &&
            (query.isEmpty() ||
             QString("statusOnHit Weapon status on hit").contains(query, Qt::CaseInsensitive))) {
            QJsonObject sf{{"key", "statusOnHit"}, {"label", "Weapon status on hit"},
                           {"group", "Effects"},   {"minimum", 0},
                           {"maximum", 128},       {"choiceCatalog", "WEAPON_STATUS_EFFECTS"},
                           {"choiceCount", 7}};
            if (o["includeChoices"].toBool())
                sf["choices"] = weaponStatusChoices();
            result.append(sf);
        }
        return result;
    }
    const auto changes = o["values"].toObject();
    const bool hasRawHex = o.contains("hex") && !o["hex"].toString().trimmed().isEmpty();
    const bool hasBytePatches = o.contains("bytePatches") && o["bytePatches"].isArray() &&
                                !o["bytePatches"].toArray().isEmpty();
    if (op == "set" && changes.isEmpty() && !hasRawHex && !hasBytePatches)
        throw Error("set needs values, hex, or bytePatches");
    QStringList keys;
    if (op == "set")
        keys = changes.keys();
    else if (o.contains("fields")) {
        if (!o["fields"].isArray())
            throw Error("fields must be an array");
        for (const auto &k : o["fields"].toArray())
            keys << k.toString();
    } else {
        for (const auto &f : fields(t))
            keys << f.key;
        if (t == Table::Items)
            keys << "statusOnHit";
    }
    for (const auto &key : keys)
        column(t, key);
    const bool includeHex = o["includeHex"].toBool(op == "set" && (hasRawHex || hasBytePatches));
    const QString delKind = tableKey(t);
    for (const auto id : rows(p, t, o, op == "set")) {
        const auto &r = p.record(t, id);
        if (!r.name.contains(query, Qt::CaseInsensitive))
            continue;
        if (op == "set" && (hasRawHex || hasBytePatches)) {
            auto recBytes = p.record(t, id).bytes;
            const int recSize = int(recBytes.size());
            if (hasRawHex) {
                const auto parsed = parsePatchHexBytes(o["hex"].toString());
                if (parsed.size() == recSize - 4) {
                    recBytes = p.record(t, id).original.first(4) + parsed;
                } else if (parsed.size() == recSize) {
                    recBytes = parsed;
                } else {
                    throw Error(QString("Record hex for %1 must be %2 bytes (full record) or %3 "
                                        "bytes (payload after 4-byte name pointer)")
                                    .arg(delKind)
                                    .arg(recSize)
                                    .arg(recSize - 4));
                }
            }
            if (hasBytePatches) {
                for (const auto &bv : o["bytePatches"].toArray()) {
                    if (!bv.isObject())
                        throw Error(
                            "Each bytePatches entry must be an object with offset and hex/value");
                    const auto bo = bv.toObject();
                    const int bOff =
                        agentBoundedInt(bo["offset"], "bytePatches.offset", 0, recSize - 1);
                    if (bo.contains("hex")) {
                        const auto bh = parsePatchHexBytes(bo["hex"].toString());
                        if (bOff + bh.size() > recSize)
                            throw Error("bytePatches entry extends past record size");
                        recBytes.replace(bOff, bh.size(), bh);
                    } else {
                        const int bVal = agentBoundedInt(bo["value"], "bytePatches.value", 0, 255);
                        put8(recBytes, bOff, quint8(bVal));
                    }
                }
            }
            p.replaceBytes(t, id, recBytes);
            edited = true;
        }
        QJsonObject values;
        for (const auto &key : keys) {
            const int col = column(t, key);
            if (col == -2) {
                if (op == "set") {
                    const int eff = agentBoundedInt(changes[key], key, 0, 255);
                    auto bytes = p.record(t, id).bytes;
                    if (!WeaponStatus::isWeapon(bytes) && eff != 0)
                        throw Error("Only weapons can apply an on-hit status effect");
                    put8(bytes, WeaponStatus::offset,
                         quint8(WeaponStatus::replace(u8(bytes, WeaponStatus::offset), eff)));
                    p.replaceBytes(t, id, bytes);
                    edited = true;
                }
                const auto &curBytes = p.record(t, id).bytes;
                const int flags = curBytes.size() > WeaponStatus::offset
                                      ? (u8(curBytes, WeaponStatus::offset) & WeaponStatus::mask)
                                      : 0;
                values[key] = flags;
                values["statusOnHitName"] = WeaponStatus::name(flags);
                continue;
            }
            if (op == "set") {
                const int n = agentBoundedInt(changes[key], key, std::numeric_limits<int>::min(),
                                              std::numeric_limits<int>::max());
                p.setValue(t, id, col, n);
                edited = true;
            }
            values[key] = p.value(t, id, col);
        }
        QJsonObject rowObj{{"id", id}, {"name", p.record(t, id).name}, {"values", values}};
        if (includeHex) {
            rowObj["hex"] = QString::fromLatin1(p.record(t, id).bytes.toHex());
            rowObj["payloadHex"] = QString::fromLatin1(p.record(t, id).bytes.sliced(4).toHex());
        }
        if ((t == Table::Classes || t == Table::Items) && p.contentDeleted(delKind, id))
            rowObj["deleted"] = true;
        result.append(rowObj);
    }
    return result;
}
} // namespace

void registerRecordOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const auto table = options({"classes", "items", "consumables"});

    const auto namesOnly = shape({{"namesOnly", QJsonObject{{"const", true}}}}, {"namesOnly"});
    const auto catalogPage = either({namesOnly, shape({{"name", text()}}, {"name"})});
    registry.add(
        "catalog", choicesCatalog, readOnly, arrayPage, "optional name of a record choice table",
        {{"name", text()}, {"namesOnly", QJsonObject{{"type", "boolean"}, {"default", false}}}}, {},
        either({object(), list(text()), list(object())}), {{"namesOnly", true}},
        "Page namesOnly for catalog keys or a named choice map for key and value rows.",
        {{"dependentSchemas", QJsonObject{{"page", catalogPage}}}});
    const auto field =
        shape({{"key", text()},
               {"label", text()},
               {"group", text()},
               {"minimum", number()},
               {"maximum", number()},
               {"choiceCatalog", text()},
               {"choiceCount", number()},
               {"choices", QJsonObject{}}},
              {"key", "label", "group", "minimum", "maximum", "choiceCatalog", "choiceCount"});
    registry.add("fields", recordTable, readOnly, arrayPage,
                 "table; compact field keys, labels, ranges and choiceCatalog references",
                 {{"table", table},
                  {"query", text()},
                  {"group", text()},
                  {"includeChoices", QJsonObject{{"type", "boolean"}, {"default", false}}}},
                 {"table"}, list(field), {{"table", "classes"}},
                 "Compact field metadata. Items include computed/writable statusOnHit.");
    registry.add("choices", recordTable, readOnly, noPage,
                 "table and field; fetch only that field's choice catalog",
                 {{"table", table}, {"field", text()}}, {"table", "field"},
                 shape({{"table", table},
                        {"field", text()},
                        {"choiceCatalog", text()},
                        {"choices", QJsonObject{}}},
                       {"table", "field", "choiceCatalog", "choices"}),
                 {{"table", "items"}, {"field", "statusOnHit"}});
    const auto records = list(shape({{"id", number()},
                                     {"name", text()},
                                     {"values", object()},
                                     {"hex", text()},
                                     {"payloadHex", text()},
                                     {"deleted", type("boolean")}},
                                    {"id", "name", "values"}));
    registry.add(
        "records", recordTable, readOnly, arrayPage,
        "table (classes, items, consumables), optional ids, query, fields, includeDeleted and "
        "includeHex",
        {{"table", table},
         {"ids", list(intOrHex())},
         {"query", text()},
         {"fields", list(text())},
         {"includeDeleted", QJsonObject{{"type", "boolean"}, {"default", false}}},
         {"includeHex", QJsonObject{{"type", "boolean"}, {"default", false}}}},
        {"table"}, records,
        {{"table", "classes"}, {"ids", QJsonArray{1}}, {"fields", QJsonArray{"strBase"}}},
        "Soft-deleted custom classes/items are omitted from unfiltered scans unless "
        "includeDeleted:true or explicit ids are passed. Set includeHex:true for raw record bytes.");
    registry.add(
        "set", recordTable, writesProject, arrayPage,
        "table, ids array, and values object and/or raw record hex / bytePatches",
        {{"table", table},
         {"ids", list(intOrHex())},
         {"values", QJsonObject{{"type", "object"}, {"additionalProperties", intOrHex()}}},
         {"hex", text()},
         {"bytePatches", list(bytePatch(false))},
         {"includeHex", type("boolean")},
         {"query", text()}},
        {"table", "ids"}, records,
        {{"table", "classes"}, {"ids", QJsonArray{1}}, {"values", QJsonObject{{"strBase", 20}}}},
        "Batch-edit record fields and/or raw record bytes (hex or bytePatches). Items also accept "
        "statusOnHit (0, 2, 4, 8, 32, 64, 128).");

    registry.add("icon", image, readOnly, noPage,
                 "table (items or consumables) and id; render current icon as PNG",
                 {{"table", options({"items", "consumables"})}, {"id", intOrHex()}},
                 {"table", "id"}, pngBinary(), {{"table", "items"}, {"id", 1}});
    registry.add("use.animation", image, readOnly, arrayPage,
                 "id; return all four current menu frames as PNG", {{"id", intOrHex()}}, {"id"},
                 list(pngBinary()), {{"id", 1}});
}
} // namespace lordly
