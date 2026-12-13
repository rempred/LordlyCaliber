#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/project.h"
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

QJsonValue handleWorld(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const QString op = o["op"].toString();
    if (op == "shops") {
        agentRequireRev0(p, op);
        p.loadShops();
        const auto &shops = *p.shops();
        p.loadWorld();
        const auto &world = *p.world();
        QMap<int, QStringList> locations;
        for (int town = 1; town <= ScenarioWorld::townCount; ++town) {
            const auto record = world.town(town);
            const int shop = u8(record, 27);
            if (shop && u8(record, 24) != 255) {
                const auto name = world.townName(town);
                if (!locations[shop].contains(name))
                    locations[shop].append(name);
            }
        }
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
            const auto &locs = locations[id];
            QJsonArray eqArr, conArr;
            bool match = query.isEmpty();
            for (const auto &loc : locs)
                match |= loc.contains(query, Qt::CaseInsensitive);
            for (quint16 itemId : st.equipment) {
                const QString nm = itemId < p.records(Table::Items).size()
                                       ? p.record(Table::Items, itemId).name.simplified()
                                       : QString();
                match |= nm.contains(query, Qt::CaseInsensitive);
                eqArr.append(QJsonObject{{"id", int(itemId)}, {"name", nm}});
            }
            for (quint16 conId : st.consumables) {
                const QString nm = conId < p.records(Table::Consumables).size()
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
        return rows;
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
        if (o.contains("assignTownId")) {
            const auto shopsOut =
                handleWorld(ctx, QJsonObject{{"op", "shops"}, {"ids", QJsonArray{id}}});
            return shopsOut.toArray().first();
        }
        return id;
    }

    if (op == "world.towns") {
        agentRequireRev0(p, op);
        p.loadWorld();
        const auto &world = *p.world();
        const QString query = o["query"].toString().trimmed();
        const bool unusedOnly = o["unusedOnly"].toBool(false);
        const auto unusedList = world.unusedTownIds();
        const QSet<int> unusedSet(unusedList.begin(), unusedList.end());
        QVector<int> ids;
        if (o.contains("ids")) {
            if (!o["ids"].isArray() || o["ids"].toArray().isEmpty())
                throw Error("Expected nonempty ids array");
            for (const auto &v : o["ids"].toArray())
                ids << agentBoundedInt(v, "town id", 1, ScenarioWorld::townCount);
        } else if (unusedOnly) {
            ids = unusedList;
        } else {
            for (int id = 1; id <= ScenarioWorld::townCount; ++id)
                ids << id;
        }
        QJsonArray rows;
        for (int id : ids) {
            if (unusedOnly && !unusedSet.contains(id))
                continue;
            auto row = serializeTown(world, id);
            row["unused"] = unusedSet.contains(id);
            if (!query.isEmpty() && !row["name"].toString().contains(query, Qt::CaseInsensitive))
                continue;
            rows.append(row);
        }
        return rows;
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
                const bool objective =
                    o.contains("objective") ? o["objective"].toBool() : (u8(rec, 24) == 255);
                if (objective) {
                    put8(rec, 24, 255);
                } else {
                    const int cur = u8(rec, 24) == 255 ? 50 : u8(rec, 24);
                    const bool penalty = o.contains("takeoverPenalty")
                                             ? o["takeoverPenalty"].toBool()
                                             : ((cur & 0x80) != 0);
                    const int maxMorale = penalty ? 126 : 127;
                    const int morale = o.contains("morale")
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
                const int shopId = agentBoundedInt(o["shopId"], "shopId", 0, p.shops()->size() - 1);
                if (shopId && u8(rec, 24) == 255)
                    throw Error("Mission objectives cannot open shops; set objective:false first");
                put8(rec, 27, quint8(shopId));
                put8(rec, 25, quint8((u8(rec, 25) & ~(shopId ? 3 : 1)) | (shopId ? 1 : 0)));
            }
            world.setTown(id, rec);
        }
        p.setWorld(world.json());
        edited = true;
        return serializeTown(*p.world(), id);
    }
    throw Error("No domain handler for " + op);
}
} // namespace

void registerWorldOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    registry.add(
        "shops", handleWorld, readOnly, arrayPage,
        "read decoded shop inventories and town locations",
        {{"ids", list(intOrHex())}, {"query", text()}, {"includeDeleted", type("boolean")}}, {},
        list(object()), {{"ids", QJsonArray{1}}});
    registry.add(
        "shop.set", handleWorld, writesProject, noPage,
        "update shop equipment/consumable IDs and optionally assign a town",
        {{"id", intOrHex()},
         {"equipment", list(intOrHex())},
         {"consumables", list(intOrHex())},
         {"assignTownId", intOrHex()}},
        {"id"}, either({number(), object()}), {{"id", 1}, {"consumables", QJsonArray{1, 2, 3}}},
        "Returns the shop ID, or the updated shop with current locations when assigning a town.");

    registry.add(
        "world.towns", handleWorld, readOnly, arrayPage,
        "read decoded stronghold/town records (1..316): name, morale, type, shop, facilities",
        {{"ids", list(intOrHex())}, {"query", text()}, {"unusedOnly", type("boolean")}}, {},
        list(object()), {{"ids", QJsonArray{1}}},
        "Decoded 1-based strongholds (1..316). Pass unusedOnly:true to list free town slots.");
    registry.add("world.town.set", handleWorld, writesProject, noPage,
                 "update a stronghold/town's name, morale, population, type, shop or facilities",
                 {{"id", intOrHex()},
                  {"name", text()},
                  {"population", intOrHex()},
                  {"objective", type("boolean")},
                  {"morale", intOrHex()},
                  {"takeoverPenalty", type("boolean")},
                  {"siteType", options({"town", "fort", "bossFort", "castle"})},
                  {"facilities", intOrHex()},
                  {"shopId", intOrHex()},
                  {"restore", type("boolean")}},
                 {"id"}, object(), {{"id", 1}, {"morale", 60}});
}
} // namespace lordly
