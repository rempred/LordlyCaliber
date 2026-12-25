#include "app/agent_operations.h"
#include "app/agent_schema.h"
#include "engine/class_data.h"
#include "engine/item_data.h"
#include "engine/name_tables.h"
#include "engine/project.h"
#include "engine/save_document.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>

namespace lordly {
namespace {
SaveDocument loadSaveInput(Project &project, const QJsonObject &req,
                           const AgentStagedWrites &files) {
    if (project.runtimeRom().revision() != 0)
        throw Error("Save operations require a US Rev 0 ROM");
    const bool hasFile = req.contains("file") && !req["file"].toString().trimmed().isEmpty();
    const bool hasArmy = req.contains("army") && !req["army"].toString().trimmed().isEmpty();
    const bool wantNew = agentOptBool(req, "newArmy");
    if (int(hasFile) + int(hasArmy) + int(wantNew) > 1)
        throw Error("Specify at most one of file, army, or newArmy");

    std::optional<SaveDocument> doc;
    const int classCount = int(project.records(Table::Classes).size());
    if (hasFile) {
        const auto raw = files.read(req["file"].toString());
        doc.emplace(SaveDocument::open(project.runtimeRom(), raw, classCount));
    } else if (hasArmy) {
        const auto raw = QByteArray::fromBase64(req["army"].toString().toLatin1(),
                                                QByteArray::AbortOnBase64DecodingErrors);
        doc.emplace(SaveDocument::open(project.runtimeRom(), raw, classCount));
    } else {
        doc.emplace(SaveDocument::newArmy(project));
    }
    doc->setMovementRules(project);
    if (req.contains("slot")) {
        doc->selectSlot(agentBoundedInt(req["slot"], "slot", 0, 15));
    } else if (doc->battery() && doc->selectedSlot() < 0) {
        for (const auto &s : doc->saveSlots()) {
            if (s.valid) {
                doc->selectSlot(s.id);
                break;
            }
        }
    }
    return std::move(*doc);
}

QJsonObject serializeSaveSummary(const Project &project, const SaveDocument &doc,
                                 bool includeCharacters, bool includeInventory,
                                 bool includeFields) {
    QJsonArray slotRows;
    for (const auto &s : doc.saveSlots()) {
        slotRows.append(QJsonObject{
            {"slot", s.id}, {"name", s.name}, {"valid", s.valid}, {"reason", s.reason}});
    }
    QJsonObject out{{"format", doc.formatName()},
                    {"defaultExtension", doc.defaultExtension()},
                    {"battery", doc.battery()},
                    {"expanded", doc.expanded()},
                    {"hasConsumableBag", doc.hasConsumableBag()},
                    {"bagCapacity", doc.bagCapacity()},
                    {"maxConsumableId", doc.maxConsumableId()},
                    {"selectedSlot", doc.selectedSlot()},
                    {"canEditUnits", doc.canEditUnits()},
                    {"slots", slotRows}};
    if (doc.battery() && doc.selectedSlot() < 0)
        return out;

    QJsonObject gameObj;
    for (const auto &f : doc.fields(SaveTable::Game))
        gameObj[f.key] = QJsonValue::fromVariant(doc.value(SaveTable::Game, 0, f.key));
    out["game"] = gameObj;
    out["reserveSoldiers"] = doc.reserveSoldiers();

    QJsonArray reserveArr;
    for (int id : doc.reserveMembers())
        reserveArr.append(id);
    out["reserveMembers"] = reserveArr;

    QJsonArray squadRows;
    for (const auto &u : doc.units()) {
        QJsonArray members, cells, supplies;
        for (int m : u.members) {
            QJsonObject mObj{{"member", m}};
            if (m >= 100)
                mObj["soldiersInGroup"] = doc.soldiersInGroup(m);
            members.append(mObj);
        }
        for (int c : u.cells)
            cells.append(c);
        for (int s : u.supplies)
            supplies.append(s);
        squadRows.append(QJsonObject{{"index", u.index},
                                     {"label", u.label},
                                     {"unity", u.unity},
                                     {"tactic", u.tactic},
                                     {"members", members},
                                     {"memberIds",
                                      [&] {
                                          QJsonArray ids;
                                          for (int m : u.members)
                                              ids.append(m);
                                          return ids;
                                      }()},
                                     {"cells", cells},
                                     {"supplies", supplies}});
    }
    out["squads"] = squadRows;

    QJsonArray legionRows;
    for (const auto &l : doc.legions()) {
        QJsonArray units;
        for (int u : l.units)
            units.append(u);
        legionRows.append(QJsonObject{{"index", l.index},
                                      {"label", l.label},
                                      {"capacity", doc.legionCapacity(l.index)},
                                      {"squads", units}});
    }
    out["legions"] = legionRows;

    if (includeCharacters) {
        QJsonArray chars;
        const auto charFields = doc.fields(SaveTable::Characters);
        for (int row : doc.rows(SaveTable::Characters)) {
            QJsonObject c{{"id", row}};
            for (const auto &f : charFields)
                c[f.key] = QJsonValue::fromVariant(doc.value(SaveTable::Characters, row, f.key));
            const int clsId = c["class"].toInt();
            if (clsId >= 0 && clsId < project.records(Table::Classes).size())
                c["className"] = project.record(Table::Classes, clsId).name;
            chars.append(c);
        }
        out["characters"] = chars;
    }

    if (includeInventory) {
        auto dumpInv = [&](SaveTable tbl) {
            QJsonArray arr;
            const auto flds = doc.fields(tbl);
            for (int row : doc.rows(tbl)) {
                QJsonObject r{{"row", row}};
                for (const auto &f : flds)
                    r[f.key] = QJsonValue::fromVariant(doc.value(tbl, row, f.key));
                if (r["id"].toInt() > 0)
                    arr.append(r);
            }
            return arr;
        };
        out["equipment"] = dumpInv(SaveTable::Equipment);
        out["consumables"] = dumpInv(SaveTable::Consumables);
    }

    if (includeFields) {
        auto dumpDefs = [&](SaveTable tbl) {
            QJsonArray arr;
            for (const auto &f : doc.fields(tbl))
                arr.append(QJsonObject{{"key", f.key},
                                       {"label", f.label},
                                       {"minimum", qint64(f.minimum)},
                                       {"maximum", qint64(f.maximum)}});
            return arr;
        };
        out["fieldDefinitions"] = QJsonObject{{"characters", dumpDefs(SaveTable::Characters)},
                                              {"game", dumpDefs(SaveTable::Game)},
                                              {"equipment", dumpDefs(SaveTable::Equipment)},
                                              {"consumables", dumpDefs(SaveTable::Consumables)}};
    }
    return out;
}

SaveTable parseSaveTable(const QString &name) {
    const QString k = name.trimmed().toLower();
    if (k == "characters" || k == "character")
        return SaveTable::Characters;
    if (k == "equipment" || k == "items")
        return SaveTable::Equipment;
    if (k == "consumables" || k == "consumable")
        return SaveTable::Consumables;
    if (k == "game")
        return SaveTable::Game;
    throw Error("Unknown save table: " + name +
                " (expected characters, equipment, consumables, or game)");
}

QJsonValue save(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &project = ctx.project;
    auto &files = ctx.files;
    const QString op = o["op"].toString();
    if (op == "save.inspect") {
        const auto doc = loadSaveInput(project, o, files);
        return serializeSaveSummary(project, doc, agentOptBool(o, "includeCharacters", true),
                                    agentOptBool(o, "includeInventory"),
                                    agentOptBool(o, "includeFields"));
    }
    if (op == "save.edit") {
        auto doc = loadSaveInput(project, o, files);
        const auto classes = project.classData();
        const auto items = project.itemData();
        project.loadNameTables();
        const NameTables *nameTables = project.nameTables() ? &*project.nameTables() : nullptr;

        if (!o["edits"].isArray())
            throw Error("save.edit requires an edits array");
        QJsonArray applied;
        quint32 autoSeed = 1;
        for (const auto &ev : o["edits"].toArray()) {
            if (!ev.isObject())
                throw Error("Each save.edit entry must be an object");
            const auto e = ev.toObject();
            const QString action = e["action"].toString().trimmed();
            if (action == "createCharacter") {
                if (e.contains("squad") || e.contains("cell"))
                    throw Error(
                        "createCharacter always places the new character in reserve and does not "
                        "accept squad or cell; follow it with fromReserve {member, squad, cell} "
                        "or use createSquad {recruitClassId, cell, level?, name?}");
                const int classId =
                    agentBoundedInt(e["classId"], "classId", 1, int(classes.entries().size()) - 1);
                const int level =
                    e.contains("level") ? agentBoundedInt(e["level"], "level", 1, 99) : 1;
                const quint32 seed =
                    e.contains("seed") ? quint32(agentBoundedInt(e["seed"], "seed", 0, 0x7fffffff))
                                       : autoSeed++;
                const QString name = e.contains("name") && !e["name"].toString().trimmed().isEmpty()
                                         ? e["name"].toString().trimmed()
                                         : doc.randomCharacterName(project.runtimeRom(), classes,
                                                                   classId, seed, {}, nameTables);
                const int id = doc.freeCharacterSlot();
                doc.apply(doc.planCreateCharacter(classId, name, classes, seed, level, &items),
                          true);
                applied.append(QJsonObject{
                    {"action", action}, {"characterId", id}, {"name", name}, {"classId", classId}});
            } else if (action == "removeCharacter") {
                const int id = agentBoundedInt(e["id"], "id", 1, 99);
                doc.apply(doc.planRemoveCharacter(id), true);
                applied.append(QJsonObject{{"action", action}, {"characterId", id}});
            } else if (action == "setCharacter") {
                const int id = agentBoundedInt(e["id"], "id", 1, 99);
                if (!e["values"].isObject())
                    throw Error("setCharacter requires a values object");
                const auto vals = e["values"].toObject();
                for (auto it = vals.begin(); it != vals.end(); ++it) {
                    const QVariant val = it.value().toVariant();
                    if (it.key() == "class" || it.key() == "secondaryClass")
                        doc.apply(doc.planCharacterClassEdit(id, it.key(), val, classes), true);
                    else
                        doc.apply(doc.planEdit(SaveTable::Characters, id, it.key(), val), true);
                }
                applied.append(QJsonObject{{"action", action}, {"characterId", id}});
            } else if (action == "createSquad" || action == "createUnit") {
                const int cell = e.contains("cell") ? agentBoundedInt(e["cell"], "cell", 0, 8) : 4;
                if (e.contains("recruitClassId")) {
                    const int classId = agentBoundedInt(e["recruitClassId"], "recruitClassId", 1,
                                                        int(classes.entries().size()) - 1);
                    const int level =
                        e.contains("level") ? agentBoundedInt(e["level"], "level", 1, 99) : 1;
                    const quint32 seed =
                        e.contains("seed")
                            ? quint32(agentBoundedInt(e["seed"], "seed", 0, 0x7fffffff))
                            : autoSeed++;
                    const QString name =
                        e.contains("name") && !e["name"].toString().trimmed().isEmpty()
                            ? e["name"].toString().trimmed()
                            : doc.randomCharacterName(project.runtimeRom(), classes, classId, seed,
                                                      {}, nameTables);
                    const int leaderId = doc.freeCharacterSlot();
                    doc.apply(
                        doc.planRecruitUnit(classId, name, cell, classes, seed, level, &items),
                        true);
                    int squadIndex = -1;
                    for (const auto &u : doc.units())
                        if (!u.members.isEmpty() && u.members[0] == leaderId)
                            squadIndex = u.index;
                    applied.append(QJsonObject{{"action", action},
                                               {"squad", squadIndex},
                                               {"leader", leaderId},
                                               {"name", name}});
                } else {
                    const int leader = agentBoundedInt(e["leader"], "leader", 1, 99);
                    doc.apply(doc.planCreateUnit(leader, cell, classes), true);
                    int squadIndex = -1;
                    for (const auto &u : doc.units())
                        if (!u.members.isEmpty() && u.members[0] == leader)
                            squadIndex = u.index;
                    applied.append(
                        QJsonObject{{"action", action}, {"squad", squadIndex}, {"leader", leader}});
                }
            } else if (action == "disbandSquad") {
                const int sq = agentBoundedInt(e["squad"], "squad", 0, 29);
                doc.apply(doc.planDisbandUnit(sq), true);
                applied.append(QJsonObject{{"action", action}, {"squad", sq}});
            } else if (action == "setReserveSoldiers") {
                const int count = agentBoundedInt(e["count"], "count", 0, 99);
                const int groupMaxHp = e.contains("groupMaxHp")
                                           ? agentBoundedInt(e["groupMaxHp"], "groupMaxHp", 3, 999)
                                           : 0;
                doc.apply(doc.planSetReserveSoldiers(count, groupMaxHp), true);
                applied.append(QJsonObject{{"action", action}, {"reserveSoldiers", count}});
            } else if (action == "addSoldierGroup") {
                const int sq = agentBoundedInt(e["squad"], "squad", 0, 29);
                const int cell = agentBoundedInt(e["cell"], "cell", 0, 8);
                if (doc.reserveSoldiers() == 0 && e.value("autoSupply").toBool(true))
                    doc.apply(doc.planSetReserveSoldiers(3), true);
                doc.apply(doc.planSoldierGroup(sq, cell, classes), true);
                applied.append(QJsonObject{{"action", action}, {"squad", sq}, {"cell", cell}});
            } else if (action == "fromReserve") {
                const int member = agentBoundedInt(e["member"], "member", 1, 99);
                const int sq = agentBoundedInt(e["squad"], "squad", 0, 29);
                const int cell = agentBoundedInt(e["cell"], "cell", 0, 8);
                doc.apply(doc.planFromReserve(member, sq, cell, classes), true);
                applied.append(QJsonObject{
                    {"action", action}, {"member", member}, {"squad", sq}, {"cell", cell}});
            } else if (action == "toReserve") {
                const int sq = agentBoundedInt(e["squad"], "squad", 0, 29);
                const int member = agentBoundedInt(
                    e["member"], "toReserve.member (squad slot, not a character ID)", 1, 4);
                doc.apply(doc.planToReserve(sq, member, classes), true);
                applied.append(QJsonObject{{"action", action}, {"squad", sq}, {"member", member}});
            } else if (action == "setSquad") {
                const int sq = agentBoundedInt(e["squad"], "squad", 0, 29);
                if (e.contains("leader")) {
                    const int leader = agentBoundedInt(
                        e["leader"], "setSquad.leader (squad slot, not a character ID)", 1, 4);
                    doc.apply(doc.planUnitLeader(sq, leader, classes), true);
                }
                const auto units = doc.units();
                const auto it = std::find_if(units.begin(), units.end(),
                                             [&](const SaveUnit &u) { return u.index == sq; });
                if (it == units.end())
                    throw Error(QString("Squad %1 does not exist").arg(sq));
                if (e.contains("cells") || e.contains("unity") || e.contains("tactic")) {
                    QVector<int> cells = it->cells;
                    if (e.contains("cells")) {
                        if (!e["cells"].isArray() || e["cells"].toArray().size() != 5)
                            throw Error(
                                "setSquad cells must be an array of 5 grid positions (0..8)");
                        cells.clear();
                        for (const auto &cv : e["cells"].toArray())
                            cells.append(agentBoundedInt(cv, "cell", 0, 8));
                    }
                    const int unity = e.contains("unity")
                                          ? agentBoundedInt(e["unity"], "unity", 0, 100)
                                          : it->unity;
                    const int tactic = e.contains("tactic")
                                           ? agentBoundedInt(e["tactic"], "tactic", 0, 3)
                                           : it->tactic;
                    doc.apply(doc.planUnitEdit(sq, cells, unity, tactic, classes), true);
                }
                applied.append(QJsonObject{{"action", action}, {"squad", sq}});
            } else if (action == "setSquadSupplies") {
                const int sq = agentBoundedInt(e["squad"], "squad", 0, 29);
                const QJsonValue arrVal = e.contains("supplies") ? e["supplies"] : e["items"];
                if (!arrVal.isArray() || arrVal.toArray().size() > 10)
                    throw Error(
                        "setSquadSupplies requires a supplies (or items) array of 0..10 item IDs");
                QVector<int> sup;
                for (const auto &sv : arrVal.toArray())
                    sup.append(agentBoundedInt(sv, "supply", 0, 510));
                while (sup.size() < 10)
                    sup.append(0);
                doc.apply(doc.planUnitSupplies(sq, sup, project), true);
                applied.append(QJsonObject{{"action", action}, {"squad", sq}});
            } else if (action == "createLegion") {
                if (!e.contains("commanderSquad") && e.contains("squad"))
                    throw Error("createLegion expects commanderSquad (0..29), not squad");
                const int sq = agentBoundedInt(e["commanderSquad"], "commanderSquad", 0, 29);
                doc.apply(doc.planCreateLegion(sq, classes), true);
                int legIdx = -1;
                for (const auto &l : doc.legions())
                    if (!l.units.isEmpty() && l.units[0] == sq)
                        legIdx = l.index;
                applied.append(
                    QJsonObject{{"action", action}, {"legion", legIdx}, {"commanderSquad", sq}});
            } else if (action == "joinLegion") {
                const int leg = agentBoundedInt(e["legion"], "legion", 0, 9);
                const int sq = agentBoundedInt(e["squad"], "squad", 0, 29);
                doc.apply(doc.planJoinLegion(leg, sq, classes), true);
                applied.append(QJsonObject{{"action", action}, {"legion", leg}, {"squad", sq}});
            } else if (action == "detachLegionSquad") {
                const int leg = agentBoundedInt(e["legion"], "legion", 0, 9);
                const int sq = agentBoundedInt(e["squad"], "squad", 0, 29);
                doc.apply(doc.planDetachLegionUnit(leg, sq), true);
                applied.append(QJsonObject{{"action", action}, {"legion", leg}, {"squad", sq}});
            } else if (action == "disbandLegion") {
                const int leg = agentBoundedInt(e["legion"], "legion", 0, 9);
                doc.apply(doc.planDisbandLegion(leg), true);
                applied.append(QJsonObject{{"action", action}, {"legion", leg}});
            } else if (action == "setTableValue") {
                const SaveTable tbl = parseSaveTable(e["table"].toString());
                const int row =
                    tbl == SaveTable::Game ? 0 : agentBoundedInt(e["row"], "row", 0, 510);
                if (!e["values"].isObject())
                    throw Error("setTableValue requires a values object");
                const auto vals = e["values"].toObject();
                // Apply "id" before "count" so inventory rows can be initialized in one call.
                if (vals.contains("id"))
                    doc.apply(doc.planEdit(tbl, row, "id", vals["id"].toVariant()), true);
                for (auto it = vals.begin(); it != vals.end(); ++it) {
                    if (it.key() == "id")
                        continue;
                    doc.apply(doc.planEdit(tbl, row, it.key(), it.value().toVariant()), true);
                }
                applied.append(QJsonObject{
                    {"action", action}, {"table", e["table"].toString()}, {"row", row}});
            } else {
                throw Error("Unknown save.edit action: " + action);
            }
        }

        doc.validateClassEdits(int(project.records(Table::Classes).size()));
        doc.validateEquipmentEdits(int(project.records(Table::Items).size()));
        doc.validateUnitSupplyEdits(project);

        const QByteArray serialized = doc.serialize();
        QJsonObject result{{"applied", applied},
                           {"save", agentBinaryJson(serialized)},
                           {"summary", serializeSaveSummary(project, doc, false, false, false)}};
        if (o.contains("outputFile") && !o["outputFile"].toString().trimmed().isEmpty()) {
            result["outputFile"] = files.stage(o["outputFile"].toString(), serialized);
        }
        return result;
    }
    throw Error("No domain handler for " + op);
}
} // namespace

void registerSaveOperations(AgentRegistry &registry) {
    using namespace agent_schema;
    const AgentEffects editSave{AgentEffects::WritesSave, "outputFile"};

    registry.add("save.inspect", save, readOnly, noPage,
                 "inspect a .sra/.SaveRAM/.ram/savestate file or fresh newArmy: slots, characters, "
                 "squads, Legions, reserve Soldiers, inventory and game globals",
                 {{"file", text()},
                  {"army", text()},
                  {"newArmy", type("boolean")},
                  {"slot", intOrHex()},
                  {"includeCharacters", type("boolean")},
                  {"includeInventory", type("boolean")},
                  {"includeFields", type("boolean")}},
                 {}, object(), {{"newArmy", true}},
                 "Inspect a .sra/.SaveRAM/.ram/savestate file, base64 army, or fresh newArmy.");
    auto squadSlot = boundedIntOrHex(1, 4);
    squadSlot["description"] = "Supply a squad slot (1..4) instead of a character ID";
    auto createCharacter = strictShape({{"action", QJsonObject{{"const", "createCharacter"}}},
                                        {"classId", intOrHex()},
                                        {"level", intOrHex()},
                                        {"name", text()},
                                        {"seed", intOrHex()}},
                                       {"action", "classId"});
    createCharacter["description"] =
        "Use fromReserve to move the character into a squad or createSquad to recruit a leader";
    const QJsonObject saveEditActionSchema{
        {"oneOf",
         QJsonArray{createCharacter,
                    strictShape(
                        {{"action", QJsonObject{{"const", "removeCharacter"}}}, {"id", intOrHex()}},
                        {"action", "id"}),
                    strictShape({{"action", QJsonObject{{"const", "setCharacter"}}},
                                 {"id", intOrHex()},
                                 {"values", object()}},
                                {"action", "id", "values"}),
                    strictShape({{"action", options({"createSquad", "createUnit"})},
                                 {"recruitClassId", intOrHex()},
                                 {"leader", intOrHex()},
                                 {"cell", intOrHex()},
                                 {"level", intOrHex()},
                                 {"name", text()},
                                 {"seed", intOrHex()}},
                                {"action"}),
                    strictShape(
                        {{"action", QJsonObject{{"const", "disbandSquad"}}}, {"squad", intOrHex()}},
                        {"action", "squad"}),
                    strictShape({{"action", QJsonObject{{"const", "setReserveSoldiers"}}},
                                 {"count", intOrHex()},
                                 {"groupMaxHp", intOrHex()}},
                                {"action", "count"}),
                    strictShape({{"action", QJsonObject{{"const", "addSoldierGroup"}}},
                                 {"squad", intOrHex()},
                                 {"cell", intOrHex()},
                                 {"autoSupply", type("boolean")}},
                                {"action", "squad", "cell"}),
                    strictShape({{"action", QJsonObject{{"const", "fromReserve"}}},
                                 {"member", intOrHex()},
                                 {"squad", intOrHex()},
                                 {"cell", intOrHex()}},
                                {"action", "member", "squad", "cell"}),
                    strictShape({{"action", QJsonObject{{"const", "toReserve"}}},
                                 {"squad", intOrHex()},
                                 {"member", squadSlot}},
                                {"action", "squad", "member"}),
                    strictShape({{"action", QJsonObject{{"const", "setSquad"}}},
                                 {"squad", intOrHex()},
                                 {"leader", squadSlot},
                                 {"cells", list(intOrHex())},
                                 {"unity", intOrHex()},
                                 {"tactic", intOrHex()}},
                                {"action", "squad"}),
                    strictShape({{"action", QJsonObject{{"const", "setSquadSupplies"}}},
                                 {"squad", intOrHex()},
                                 {"supplies", list(intOrHex())},
                                 {"items", list(intOrHex())}},
                                {"action", "squad"}),
                    strictShape({{"action", QJsonObject{{"const", "createLegion"}}},
                                 {"commanderSquad", intOrHex()}},
                                {"action", "commanderSquad"}),
                    strictShape({{"action", QJsonObject{{"const", "joinLegion"}}},
                                 {"legion", intOrHex()},
                                 {"squad", intOrHex()}},
                                {"action", "legion", "squad"}),
                    strictShape({{"action", QJsonObject{{"const", "detachLegionSquad"}}},
                                 {"legion", intOrHex()},
                                 {"squad", intOrHex()}},
                                {"action", "legion", "squad"}),
                    strictShape({{"action", QJsonObject{{"const", "disbandLegion"}}},
                                 {"legion", intOrHex()}},
                                {"action", "legion"}),
                    strictShape({{"action", QJsonObject{{"const", "setTableValue"}}},
                                 {"table", options({"characters", "equipment", "consumables"})},
                                 {"row", intOrHex()},
                                 {"values", object()}},
                                {"action", "table", "row", "values"}),
                    strictShape({{"action", QJsonObject{{"const", "setTableValue"}}},
                                 {"table", QJsonObject{{"const", "game"}}},
                                 {"row", intOrHex()},
                                 {"values", object()}},
                                {"action", "table", "values"})}}};
    registry.add(
        "save.edit", save, editSave, noPage,
        "build or edit an army/save (.sra/.ram): create/edit characters, squads, Soldier "
        "groups, Legions, supplies and game globals",
        {{"file", text()},
         {"army", text()},
         {"newArmy", type("boolean")},
         {"slot", intOrHex()},
         {"edits", list(saveEditActionSchema)},
         {"outputFile", text()}},
        {"edits"}, object(),
        {{"newArmy", true},
         {"edits", QJsonArray{QJsonObject{{"action", "createSquad"},
                                          {"recruitClassId", 34},
                                          {"name", "Marcus"},
                                          {"level", 15},
                                          {"cell", 4}}}}},
        "Apply ordered army/save mutations and serialize .sra/.ram. Actions: "
        "createCharacter {classId, level?, name?, seed?}, removeCharacter {id}, "
        "setCharacter {id, values: {...}}, createSquad/createUnit {cell?, recruitClassId, level?, name?} or {cell?, leader}, "
        "disbandSquad {squad}, setReserveSoldiers {count, groupMaxHp?}, addSoldierGroup {squad, cell, autoSupply?}, "
        "fromReserve {member, squad, cell}, toReserve {squad, member}, "
        "setSquad {squad, leader?, cells?[5], unity?, tactic?}, "
        "setSquadSupplies {squad, supplies (or items): [0..10 item IDs, right-padded to 10]}, "
        "createLegion {commanderSquad}, joinLegion {legion, squad}, detachLegionSquad {legion, squad}, "
        "disbandLegion {legion}, setTableValue {table, row, values: {...}}. Only game may omit row. toReserve.member and setSquad.leader are non-leader squad slots 1..4. Character IDs are invalid here.");
}
} // namespace lordly
