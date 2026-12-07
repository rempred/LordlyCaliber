#include "app/agent_save_commands.h"
#include "engine/class_data.h"
#include "engine/item_data.h"
#include "engine/name_tables.h"
#include "engine/project.h"
#include "engine/save_document.h"
#include "engine/scenario_seeder.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <cmath>
#include <limits>

namespace lordly {
namespace {

int boundedInt(const QJsonValue &v, const QString &label, int low, int high) {
    bool ok = false;
    qint64 n = 0;
    if (v.isDouble()) {
        const double d = v.toDouble();
        ok = std::isfinite(d) && std::floor(d) == d && d >= low && d <= high;
        if (ok)
            n = qint64(d);
    } else if (v.isString()) {
        const auto s = v.toString().trimmed();
        if (s.startsWith('-'))
            n = s.toLongLong(&ok, 10);
        else {
            const qulonglong u = s.toULongLong(&ok, s.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
            ok = ok && u <= qulonglong(std::numeric_limits<int>::max());
            if (ok)
                n = qint64(u);
        }
        ok = ok && n >= low && n <= high;
    }
    if (!ok)
        throw Error(QString("%1 must be an integer in %2..%3").arg(label).arg(low).arg(high));
    return int(n);
}

QByteArray readRawFile(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Cannot read save file " + path + ": " + f.errorString());
    return f.readAll();
}

QJsonObject binaryJson(const QByteArray &data) {
    return {{"size", data.size()},
            {"sha256", QString::fromLatin1(sha256(data))},
            {"base64", QString::fromLatin1(data.toBase64())}};
}

SaveDocument loadSaveInput(Project &project, const QJsonObject &req) {
    if (project.runtimeRom().revision() != 0)
        throw Error("Save operations require a US Rev 0 ROM");
    const bool hasFile = req.contains("file") && !req["file"].toString().trimmed().isEmpty();
    const bool hasArmy = req.contains("army") && !req["army"].toString().trimmed().isEmpty();
    const bool wantNew = req["newArmy"].toBool(false);
    if (int(hasFile) + int(hasArmy) + int(wantNew) > 1)
        throw Error("Specify at most one of file, army, or newArmy");

    std::optional<SaveDocument> doc;
    const int classCount = int(project.records(Table::Classes).size());
    if (hasFile) {
        const auto raw = readRawFile(QFileInfo(req["file"].toString()).absoluteFilePath());
        doc.emplace(SaveDocument::open(project.runtimeRom(), raw, classCount));
    } else if (hasArmy) {
        const auto raw =
            QByteArray::fromBase64(req["army"].toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
        doc.emplace(SaveDocument::open(project.runtimeRom(), raw, classCount));
    } else {
        doc.emplace(SaveDocument::newArmy(project));
    }
    doc->setMovementRules(project);
    if (req.contains("slot")) {
        doc->selectSlot(boundedInt(req["slot"], "slot", 0, 15));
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
                                 bool includeCharacters, bool includeInventory, bool includeFields) {
    QJsonArray slotRows;
    for (const auto &s : doc.saveSlots()) {
        slotRows.append(QJsonObject{
            {"slot", s.id}, {"name", s.name}, {"valid", s.valid}, {"reason", s.reason}});
    }
    QJsonObject out{{"format", doc.formatName()},
                    {"defaultExtension", doc.defaultExtension()},
                    {"battery", doc.battery()},
                    {"expanded", doc.expanded()},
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
                                     {"memberIds", [&] {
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
    throw Error("Unknown save table: " + name + " (expected characters, equipment, consumables, or game)");
}

} // namespace

bool trySaveCommandOp(Project &project, const QJsonObject &o, QJsonValue &out) {
    const QString op = o["op"].toString();
    if (op == "save.inspect") {
        const auto doc = loadSaveInput(project, o);
        out = serializeSaveSummary(project, doc, o["includeCharacters"].toBool(true),
                                   o["includeInventory"].toBool(false),
                                   o["includeFields"].toBool(false));
        return true;
    }
    if (op == "save.edit") {
        auto doc = loadSaveInput(project, o);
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
                    boundedInt(e["classId"], "classId", 1, int(classes.entries().size()) - 1);
                const int level = e.contains("level") ? boundedInt(e["level"], "level", 1, 99) : 1;
                const quint32 seed = e.contains("seed")
                                         ? quint32(boundedInt(e["seed"], "seed", 0, 0x7fffffff))
                                         : autoSeed++;
                const QString name =
                    e.contains("name") && !e["name"].toString().trimmed().isEmpty()
                        ? e["name"].toString().trimmed()
                        : doc.randomCharacterName(project.runtimeRom(), classes, classId, seed, {},
                                                  nameTables);
                const int id = doc.freeCharacterSlot();
                doc.apply(doc.planCreateCharacter(classId, name, classes, seed, level, &items),
                          true);
                applied.append(QJsonObject{
                    {"action", action}, {"characterId", id}, {"name", name}, {"classId", classId}});
            } else if (action == "removeCharacter") {
                const int id = boundedInt(e["id"], "id", 1, 99);
                doc.apply(doc.planRemoveCharacter(id), true);
                applied.append(QJsonObject{{"action", action}, {"characterId", id}});
            } else if (action == "setCharacter") {
                const int id = boundedInt(e["id"], "id", 1, 99);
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
                const int cell = e.contains("cell") ? boundedInt(e["cell"], "cell", 0, 8) : 4;
                if (e.contains("recruitClassId")) {
                    const int classId = boundedInt(e["recruitClassId"], "recruitClassId", 1,
                                                   int(classes.entries().size()) - 1);
                    const int level =
                        e.contains("level") ? boundedInt(e["level"], "level", 1, 99) : 1;
                    const quint32 seed =
                        e.contains("seed") ? quint32(boundedInt(e["seed"], "seed", 0, 0x7fffffff))
                                           : autoSeed++;
                    const QString name =
                        e.contains("name") && !e["name"].toString().trimmed().isEmpty()
                            ? e["name"].toString().trimmed()
                            : doc.randomCharacterName(project.runtimeRom(), classes, classId, seed,
                                                      {}, nameTables);
                    const int leaderId = doc.freeCharacterSlot();
                    doc.apply(doc.planRecruitUnit(classId, name, cell, classes, seed, level, &items),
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
                    const int leader = boundedInt(e["leader"], "leader", 1, 99);
                    doc.apply(doc.planCreateUnit(leader, cell, classes), true);
                    int squadIndex = -1;
                    for (const auto &u : doc.units())
                        if (!u.members.isEmpty() && u.members[0] == leader)
                            squadIndex = u.index;
                    applied.append(
                        QJsonObject{{"action", action}, {"squad", squadIndex}, {"leader", leader}});
                }
            } else if (action == "disbandSquad") {
                const int sq = boundedInt(e["squad"], "squad", 0, 29);
                doc.apply(doc.planDisbandUnit(sq), true);
                applied.append(QJsonObject{{"action", action}, {"squad", sq}});
            } else if (action == "setReserveSoldiers") {
                const int count = boundedInt(e["count"], "count", 0, 99);
                const int groupMaxHp =
                    e.contains("groupMaxHp") ? boundedInt(e["groupMaxHp"], "groupMaxHp", 3, 999) : 0;
                doc.apply(doc.planSetReserveSoldiers(count, groupMaxHp), true);
                applied.append(QJsonObject{{"action", action}, {"reserveSoldiers", count}});
            } else if (action == "addSoldierGroup") {
                const int sq = boundedInt(e["squad"], "squad", 0, 29);
                const int cell = boundedInt(e["cell"], "cell", 0, 8);
                if (doc.reserveSoldiers() == 0 && e.value("autoSupply").toBool(true))
                    doc.apply(doc.planSetReserveSoldiers(3), true);
                doc.apply(doc.planSoldierGroup(sq, cell, classes), true);
                applied.append(QJsonObject{{"action", action}, {"squad", sq}, {"cell", cell}});
            } else if (action == "fromReserve") {
                const int member = boundedInt(e["member"], "member", 1, 99);
                const int sq = boundedInt(e["squad"], "squad", 0, 29);
                const int cell = boundedInt(e["cell"], "cell", 0, 8);
                doc.apply(doc.planFromReserve(member, sq, cell, classes), true);
                applied.append(QJsonObject{
                    {"action", action}, {"member", member}, {"squad", sq}, {"cell", cell}});
            } else if (action == "toReserve") {
                const int sq = boundedInt(e["squad"], "squad", 0, 29);
                const int member = boundedInt(e["member"], "member", 1, 255);
                doc.apply(doc.planToReserve(sq, member, classes), true);
                applied.append(QJsonObject{{"action", action}, {"squad", sq}, {"member", member}});
            } else if (action == "setSquad") {
                const int sq = boundedInt(e["squad"], "squad", 0, 29);
                if (e.contains("leader")) {
                    const int leader = boundedInt(e["leader"], "leader", 1, 99);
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
                            throw Error("setSquad cells must be an array of 5 grid positions (0..8)");
                        cells.clear();
                        for (const auto &cv : e["cells"].toArray())
                            cells.append(boundedInt(cv, "cell", 0, 8));
                    }
                    const int unity =
                        e.contains("unity") ? boundedInt(e["unity"], "unity", 0, 100) : it->unity;
                    const int tactic =
                        e.contains("tactic") ? boundedInt(e["tactic"], "tactic", 0, 3) : it->tactic;
                    doc.apply(doc.planUnitEdit(sq, cells, unity, tactic, classes), true);
                }
                applied.append(QJsonObject{{"action", action}, {"squad", sq}});
            } else if (action == "setSquadSupplies") {
                const int sq = boundedInt(e["squad"], "squad", 0, 29);
                const QJsonValue arrVal =
                    e.contains("supplies") ? e["supplies"] : e["items"];
                if (!arrVal.isArray() || arrVal.toArray().size() > 10)
                    throw Error("setSquadSupplies requires a supplies (or items) array of 0..10 item IDs");
                QVector<int> sup;
                for (const auto &sv : arrVal.toArray())
                    sup.append(boundedInt(sv, "supply", 0, 510));
                while (sup.size() < 10)
                    sup.append(0);
                doc.apply(doc.planUnitSupplies(sq, sup, project), true);
                applied.append(QJsonObject{{"action", action}, {"squad", sq}});
            } else if (action == "createLegion") {
                if (!e.contains("commanderSquad") && e.contains("squad"))
                    throw Error("createLegion expects commanderSquad (0..29), not squad");
                const int sq = boundedInt(e["commanderSquad"], "commanderSquad", 0, 29);
                doc.apply(doc.planCreateLegion(sq, classes), true);
                int legIdx = -1;
                for (const auto &l : doc.legions())
                    if (!l.units.isEmpty() && l.units[0] == sq)
                        legIdx = l.index;
                applied.append(QJsonObject{
                    {"action", action}, {"legion", legIdx}, {"commanderSquad", sq}});
            } else if (action == "joinLegion") {
                const int leg = boundedInt(e["legion"], "legion", 0, 9);
                const int sq = boundedInt(e["squad"], "squad", 0, 29);
                doc.apply(doc.planJoinLegion(leg, sq, classes), true);
                applied.append(QJsonObject{{"action", action}, {"legion", leg}, {"squad", sq}});
            } else if (action == "detachLegionSquad") {
                const int leg = boundedInt(e["legion"], "legion", 0, 9);
                const int sq = boundedInt(e["squad"], "squad", 0, 29);
                doc.apply(doc.planDetachLegionUnit(leg, sq), true);
                applied.append(QJsonObject{{"action", action}, {"legion", leg}, {"squad", sq}});
            } else if (action == "disbandLegion") {
                const int leg = boundedInt(e["legion"], "legion", 0, 9);
                doc.apply(doc.planDisbandLegion(leg), true);
                applied.append(QJsonObject{{"action", action}, {"legion", leg}});
            } else if (action == "setTableValue") {
                const SaveTable tbl = parseSaveTable(e["table"].toString());
                const int row = tbl == SaveTable::Game ? 0 : boundedInt(e["row"], "row", 0, 510);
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
                           {"save", binaryJson(serialized)},
                           {"summary", serializeSaveSummary(project, doc, false, false, false)}};
        if (o.contains("outputFile") && !o["outputFile"].toString().trimmed().isEmpty()) {
            const QString outPath = QFileInfo(o["outputFile"].toString()).absoluteFilePath();
            atomicWrite(outPath, serialized);
            result["outputFile"] = outPath;
        }
        out = result;
        return true;
    }
    if (op == "playtest.seed") {
        if (project.runtimeRom().revision() != 0)
            throw Error("playtest.seed requires a US Rev 0 ROM");
        const ScenarioSeeder seeder(project.runtimeRom());
        const auto &choices = seeder.choices();
        if (choices.isEmpty())
            throw Error("No mission seed choices available");
        int choiceIdx = -1;
        if (o.contains("choice")) {
            choiceIdx = boundedInt(o["choice"], "choice", 0, int(choices.size()) - 1);
        } else if (o.contains("mission") && !o["mission"].toString().trimmed().isEmpty()) {
            const QString needle = o["mission"].toString().trimmed();
            for (int i = 0; i < choices.size(); ++i) {
                if (choices[i].mission.contains(needle, Qt::CaseInsensitive) ||
                    choices[i].location.contains(needle, Qt::CaseInsensitive)) {
                    choiceIdx = i;
                    break;
                }
            }
            if (choiceIdx < 0)
                throw Error("No mission seed matched: " + needle);
        } else {
            throw Error("playtest.seed requires choice (index from missions) or mission (name query)");
        }

        std::optional<SaveDocument> donor;
        const bool hasSaveFile =
            o.contains("saveFile") && !o["saveFile"].toString().trimmed().isEmpty();
        const bool hasArmy = o.contains("army") && !o["army"].toString().trimmed().isEmpty();
        if (hasSaveFile && hasArmy)
            throw Error("Specify either saveFile or army, not both");
        if (hasSaveFile || hasArmy) {
            const QByteArray raw =
                hasSaveFile ? readRawFile(QFileInfo(o["saveFile"].toString()).absoluteFilePath())
                            : QByteArray::fromBase64(o["army"].toString().toLatin1(),
                                                     QByteArray::AbortOnBase64DecodingErrors);
            donor.emplace(SaveDocument::open(seeder.rom(), raw,
                                             int(project.records(Table::Classes).size())));
            if (!donor->battery())
                throw Error("playtest.seed donor save must be a battery save (.sra / .SaveRAM)");
            if (o.contains("slot"))
                donor->selectSlot(boundedInt(o["slot"], "slot", 0, 15));
        } else if (o.contains("slot")) {
            throw Error("slot requires saveFile or army");
        }

        const auto projectClasses = project.hasClassData()
                                        ? std::optional<ClassData>(project.classData())
                                        : std::nullopt;
        const QByteArray seeded = seeder.seed(choiceIdx, donor ? &*donor : nullptr,
                                              projectClasses ? &*projectClasses : nullptr);
        const auto &picked = choices[choiceIdx];
        QJsonObject result{{"choice", choiceIdx},
                           {"mission", picked.mission},
                           {"location", picked.location},
                           {"event", picked.route.event},
                           {"node", picked.route.node},
                           {"save", binaryJson(seeded)}};

        if (o.contains("outputSave") && !o["outputSave"].toString().trimmed().isEmpty()) {
            const QString outPath = QFileInfo(o["outputSave"].toString()).absoluteFilePath();
            atomicWrite(outPath, seeded);
            result["outputSave"] = outPath;
        }
        if (o.contains("project64Exe") && !o["project64Exe"].toString().trimmed().isEmpty()) {
            if (ScenarioSeeder::project64Running())
                throw Error("Close Project64 before installing a battery save so emulator exit "
                            "does not overwrite SRAM");
            const QString battery =
                ScenarioSeeder::batteryPath(project.runtimeRom(), o["project64Exe"].toString());
            const QString backup = ScenarioSeeder::install(
                project.runtimeRom(), seeded, battery, o["mergeSlot2"].toBool(true));
            result["installedBatteryPath"] = battery;
            if (!backup.isEmpty())
                result["backupPath"] = backup;
        }
        out = result;
        return true;
    }
    return false;
}

} // namespace lordly
