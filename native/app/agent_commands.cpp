#include "app/agent_commands.h"
#include "app/agent_disassembly.h"
#include "app/agent_rom_sources.h"
#include "app/agent_schema.h"
#include "app/agent_knowledge.h"
#include "app/agent_patch_inspect.h"
#include "app/agent_routine_check.h"
#include "engine/agent_activity.h"
#include "engine/animation_file_import.h"
#include "engine/combat_weapon_layers.h"
#include "engine/archive.h"
#include "engine/consumable_visual.h"
#include "engine/project_references.h"
#include "engine/scenario_seeder.h"
#include "rebuild/compiler.h"
#include "rebuild/agent_extension.h"
#include <QBuffer>
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QTemporaryDir>
#include <limits>

namespace lordly {
namespace {
struct Domain {
    std::function<QJsonObject(Project &)> read;
    void (Project::*write)(const QJsonObject &);
};
template <class T>
Domain domain(void (Project::*load)(), const std::optional<T> &(Project::*get)() const,
              void (Project::*set)(const QJsonObject &)) {
    return {[=](Project &p) {
                (p.*load)();
                const auto &value = (p.*get)();
                if (!value)
                    throw Error("This domain is unavailable on this ROM");
                return value->json();
            },
            set};
}
const QMap<QString, Domain> domains = {
    {"attacks", domain(&Project::loadAttacks, &Project::attacks, &Project::setAttacks)},
    {"campaignMap",
     domain(&Project::loadCampaignMap, &Project::campaignMap, &Project::setCampaignMap)},
    {"animationSequences", domain(&Project::loadAnimationSequences, &Project::animationSequences,
                                  &Project::setAnimationSequences)},
    {"animationRoutes", domain(&Project::loadAnimationRoutes, &Project::animationRoutes,
                               &Project::setAnimationRoutes)},
    {"animationOverrides", domain(&Project::loadAnimationOverrides, &Project::animationOverrides,
                                  &Project::setAnimationOverrides)},
    {"combatArtwork",
     domain(&Project::loadCombatArtwork, &Project::combatArtwork, &Project::setCombatArtwork)},
    {"armyArtwork",
     domain(&Project::loadArmyArtwork, &Project::armyArtwork, &Project::setArmyArtwork)},
    {"avatarArtwork",
     domain(&Project::loadAvatarArtwork, &Project::avatarArtwork, &Project::setAvatarArtwork)},
    {"categoryIcons",
     domain(&Project::loadCategoryIcons, &Project::categoryIcons, &Project::setCategoryIcons)},
    {"iconArtwork",
     domain(&Project::loadIconArtwork, &Project::iconArtwork, &Project::setIconArtwork)},
    {"promotion", domain(&Project::loadPromotion, &Project::promotion, &Project::setPromotion)},
    {"shops", domain(&Project::loadShops, &Project::shops, &Project::setShops)},
    {"encounters", domain(&Project::loadEncounters, &Project::encounters, &Project::setEncounters)},
    {"training", domain(&Project::loadTraining, &Project::training, &Project::setTraining)},
    {"scenarios", domain(&Project::loadScenarios, &Project::scenarios, &Project::setScenarios)},
    {"world", domain(&Project::loadWorld, &Project::world, &Project::setWorld)},
    {"mapEdits", domain(&Project::loadMapEdits, &Project::mapEdits, &Project::setMapEdits)},
    {"scenePrograms",
     domain(&Project::loadScenePrograms, &Project::scenePrograms, &Project::setScenePrograms)},
    {"sceneEvents",
     domain(&Project::loadSceneEvents, &Project::sceneEvents, &Project::setSceneEvents)},
    {"dialogues", domain(&Project::loadDialogues, &Project::dialogues, &Project::setDialogues)},
    {"consumableEffects", domain(&Project::loadConsumableEffects, &Project::consumableEffects,
                                 &Project::setConsumableEffects)},
    {"tools", domain(&Project::loadTools, &Project::tools, &Project::setTools)},
    {"nameTables", domain(&Project::loadNameTables, &Project::nameTables, &Project::setNameTables)},
    {"movementTypes",
     {[](Project &p) { return p.movementTypes().json(); }, &Project::setMovementTypes}},
    {"weaponTypes", {[](Project &p) { return p.weaponTypes().names(); }, &Project::setWeaponTypes}},
    {"personalNames",
     {[](Project &p) { return p.personalNames().json(); }, &Project::setPersonalNames}}};
const QMap<QString, QString> operations = {
    {"capabilities", "structured command and workspace discovery, identical to --capabilities"},
    {"schema", "optional name; JSON request/response schemas and examples, without a ROM"},
    {"search", "ranked cross-library discovery by query or address and explicit address space"},
    {"choices", "table and field; fetch only that field's choice catalog"},
    {"patch.check", "patch object or existing id; compile and inspect candidate size, fit, bytes "
                    "and disassembly without changing the project; optional outputDirectory retains artifacts"},
    {"routine.check", "compare original and exported candidate ROM routines on bounded named input cases"},
    {"extension.options", "inspect active managed modules, applicable replacements and residency proof; "
                          "report unsupported generic storage/hook requests"},
    {"agent.edits",
     "project CLI activity, newest first, with status against current project values"},
    {"lookup", "query words; search shipped reference passages and the per-function intake table. "
               "Returns the file, line and matching text."},
    {"symbol", "name; exact matched function, its source, original owned ranges and symbol "
               "bindings, and other accepted sources that reference it."},
    {"missions",
     "list testable mission choices in the input ROM. Export first to test project edits."},
    {"mission.seed", "choice from missions, optional army (base64 battery save) and slot "
                     "(zero-based). Returns a prepared battery save as binary."},
    {"domains", "list editable project domains"},
    {"uses", "kind, id and optional key; find references through the editor and return navigable "
             "locations"},
    {"issues", "review current export issues and their editor locations"},
    {"domain", "name; read the desktop domain model"},
    {"combat.assignments", "read formation attacks, motions, sequences and artwork sources for a class and side"},
    {"combat.loop", "inspect the playback ending of a private frame sequence"},
    {"combat.loop.set", "change the playback ending of a private frame sequence without importing artwork"},
    {"combat.weaponLayers",
     "import separate body and equipped-weapon tracks for one class animation"},
    {"domain.set", "name and value object; apply the desktop domain validator"},
    {"create", "table (classes or items), name, optional template ID"},
    {"text", "bank and id; omit bank to list banks"},
    {"text.set", "bank, id and text"},
    {"catalog", "optional name of a record choice table"},
    {"scene",
     "selector; inspect the current project script, including edited and newly authored scenes"},
    {"icon", "table (items or consumables) and id; render current icon as PNG"},
    {"use.animation", "id; return all four current menu frames as PNG"},
    {"records", "table (classes, items, consumables), optional ids array, query and fields array; "
                "returns current values"},
    {"fields", "table; compact field keys, labels, ranges and choiceCatalog references; optional "
               "query/group filters and includeChoices:true for legacy full maps"},
    {"set",
     "table, ids array, values object keyed by field; change every selected record together"},
    {"manifest", "current native project document, including authored assets"},
    {"apply",
     "manifest object containing a complete native project; uses the desktop project loader"},
    {"changes", "human-readable project changes"},
    {"files", "optional query substring in packaged game sources, metadata and reference docs; "
              "optional content substring"},
    {"read", "path from files or a region assembly path; optional one-based line and count for "
             "text excerpts"},
    {"find", "path and literal query; return matching line numbers and text from packaged source, "
             "documents or reconstructed assembly"},
    {"owners", "optional query for a function name, path or linked symbol; returns code and data "
               "placements, headers and bindings"},
    {"regions", "optional query, kind or containing offset. Lists physical US Rev 0 ranges across "
                "the cartridge."},
    {"region", "name or assembly path from regions. Returns placements and assembled words with "
               "decoded instructions, or raw region bytes."},
    {"assembly", "offset in normalized ROM, size in bytes, RAM address; returns instruction words "
                 "and mnemonics"},
    {"bytes",
     "offset in normalized ROM, size in bytes; returns original input data as base64 and digest"},
    {"assets", "optional query; lists named game archives from the input ROM"},
    {"asset", "offset of an archive header from assets; returns its decoded contents"},
    {"toolchain", "authenticated tools directory, executables and build manifest"},
    {"patches", "list project-owned C and assembly patches"},
    {"patch.put", "patch object with id, language and source. Use owner for a matched single-entry "
                  "function, offset/address/size/expectedSha256 for an explicit range, or "
                  "module/expectedSourceSha256 from --build-plan for a relocated C module."},
    {"patch.enable", "id and enabled boolean"},
    {"patch.remove", "id"}};
QString required(const QJsonObject &o, const QString &key) {
    if (!o[key].isString() || o[key].toString().isEmpty())
        throw Error("Expected text for " + key);
    return o[key].toString();
}
qint64 integer(const QJsonValue &v, const QString &key) {
    if (!v.isDouble() || v.toDouble() != double(v.toInteger(-1)) || v.toDouble() < -2147483648. ||
        v.toDouble() > 4294967295.)
        throw Error("Invalid integer for " + key);
    return v.toInteger();
}
QByteArray fileBytes(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Cannot read " + path);
    return f.readAll();
}
QJsonObject binary(const QByteArray &bytes) {
    return {{"size", bytes.size()},
            {"sha256", QString::fromLatin1(sha256(bytes))},
            {"base64", QString::fromLatin1(bytes.toBase64())}};
}
Table tableOf(const QJsonObject &o) {
    for (auto table : {Table::Classes, Table::Items, Table::Consumables})
        if (o["table"] == tableKey(table))
            return table;
    throw Error("Expected table classes, items or consumables");
}
int column(Table table, const QString &key) {
    const auto &fs = fields(table);
    for (int i = 0; i < fs.size(); ++i)
        if (fs[i].key == key)
            return i;
    if (key == "name" || key == "id")
        throw Error(key + " is top-level record metadata, returned automatically by records; "
                    "it is not a selectable values field. Use query to filter names.");
    QStringList keys;
    for (const auto &f : fs)
        keys.append(f.key);
    throw Error("Unknown " + tableKey(table) + " field: " + key + ". Use fields with table=" +
                tableKey(table) + ". Valid keys: " + keys.join(", "));
}
QVector<int> rows(const Project &p, Table t, const QJsonObject &o, bool explicitIds) {
    QVector<int> result;
    if (!o.contains("ids") && !explicitIds) {
        for (int i = 0; i < p.records(t).size(); ++i)
            result.append(i);
    } else {
        if (!o["ids"].isArray() || o["ids"].toArray().isEmpty())
            throw Error("Expected nonempty ids array");
        for (const auto &v : o["ids"].toArray()) {
            auto id = integer(v, "record ID");
            if (id < 0 || id >= p.records(t).size())
                throw Error("Unknown record ID");
            if (!result.contains(int(id)))
                result.append(int(id));
        }
    }
    return result;
}
QString packageFile(const QDir &root, const QString &name) {
    if (!name.startsWith("game/") && !name.startsWith("reference/"))
        throw Error("Select a path returned by files");
    auto absolute = QFileInfo(root.filePath(name)).canonicalFilePath();
    if (absolute.isEmpty() || !absolute.startsWith(root.canonicalPath() + '/', Qt::CaseInsensitive))
        throw Error("Missing package file: " + name);
    return absolute;
}
QJsonArray catalog(const QDir &root) {
    auto doc =
        QJsonDocument::fromJson(fileBytes(packageFile(root, "game/accepted/rom-owners.json")));
    if (!doc["sources"].isArray())
        throw Error("Invalid matching C catalog");
    return doc["sources"].toArray();
}
QJsonValue regionQuery(const Project &p, const QDir &root, const QJsonObject &o) {
    if (p.runtimeRom().revision() != 0)
        throw Error("The physical source map covers US Rev 0");
    const auto index =
        QJsonDocument::fromJson(fileBytes(packageFile(root, "game/accepted/rom-index.json")))
            .object();
    QJsonArray result;
    const auto query = o["query"].toString(), kind = o["kind"].toString();
    const auto addressFilter = o.contains("offset") ? integer(o["offset"], "offset") : -1;
    const bool single = o["op"] == "region";
    const auto name = single ? required(o, "name") : QString();
    for (const auto &v : index["regions"].toArray()) {
        auto r = v.toObject();
        const auto start = r["offset"].toInteger(), size = r["size"].toInteger();
        if (single && name != r["name"] && name != r["assembly"])
            continue;
        if (!kind.isEmpty() && kind != r["kind"])
            continue;
        if (addressFilter >= 0 && (addressFilter < start || addressFilter >= start + size))
            continue;
        if (!r["name"].toString().contains(query, Qt::CaseInsensitive) &&
            !r["assembly"].toString().contains(query, Qt::CaseInsensitive) &&
            !r["kind"].toString().contains(query, Qt::CaseInsensitive))
            continue;
        if (!single) {
            result.append(r);
            continue;
        }
        const auto mappings = regionPlacements(r, index["placements"].toArray());
        r["placements"] = mappings;
        const auto &bytes = p.runtimeRom().bytes();
        if (start + size > bytes.size())
            throw Error("Source region outside this ROM");
        r["sha256"] = QString::fromLatin1(sha256(bytes.mid(start, size)));
        if (r.contains("assembly"))
            r["source"] = regionAssembly(p.runtimeRom(), r, mappings, false);
        else
            r["bytes"] = binary(bytes.mid(start, size));
        return r;
    }
    if (single)
        throw Error("Unknown physical ROM region: " + name);
    return result;
}
QJsonObject preparePatch(const QDir &root, QJsonObject patch) {
    if (patch.contains("sourceFile")) {
        if (patch.contains("source"))
            throw Error("Choose patch.source or patch.sourceFile, not both");
        const auto path = QFileInfo(required(patch, "sourceFile")).absoluteFilePath();
        auto bytes = fileBytes(path);
        if (bytes.startsWith(QByteArray::fromHex("efbbbf")))
            bytes.remove(0, 3); // Windows PowerShell commonly writes a UTF-8 BOM.
        const auto source = QString::fromUtf8(bytes);
        if (source.toUtf8() != bytes || bytes.contains('\0'))
            throw Error("patch.sourceFile must be UTF-8 text: " + path);
        patch["source"] = source;
        patch.remove("sourceFile");
    }
    if (!patch.contains("owner"))
        return patch;
    const auto name = required(patch, "owner");
    for (const auto &v : catalog(root)) {
        auto owner = v.toObject();
        const auto targets = owner["targets"].toArray();
        if (!targets.contains(name))
            continue;
        const auto parts = owner["parts"].toArray();
        if (targets.size() != 1 || parts.size() != 1 || !parts[0].toObject()["code"].toInt())
            throw Error("This source has shared code or data. Select the exact function range from "
                        "its disassembly.");
        const auto part = parts[0].toObject();
        patch["offset"] = part["start"];
        patch["size"] = part["size"];
        patch["address"] = part["address"];
        patch["expectedSha256"] = part["sha256"];
        auto bindings = owner["bindings"].toObject();
        const auto extra = patch["bindings"].toObject();
        for (const auto &key : extra.keys())
            bindings[key] = extra[key];
        patch["bindings"] = bindings;
        if (patch["language"] == "c") {
            if (!patch.contains("entry"))
                patch["entry"] = name;
            auto headers = patch["headers"].toObject();
            for (const auto &header : owner["headers"].toArray()) {
                const auto h = header.toObject();
                const auto data = fileBytes(packageFile(root, h["file"].toString()));
                if (sha256(data) != h["sha256"].toString().toLower().toLatin1())
                    throw Error("Package header digest mismatch");
                const auto path = h["path"].toString();
                const auto key = path.startsWith("include/") ? path.mid(8) : path;
                if (!headers.contains(key))
                    headers[key] = QString::fromUtf8(data);
            }
            patch["headers"] = headers;
        }
        return patch;
    }
    throw Error("No matched function named " + name);
}
QJsonValue execute(Project &p, const QJsonObject &o, const QDir &root, const QString &tools,
                   bool &edited) {
    const auto op = required(o, "op"), query = o["query"].toString();
    if (op == "capabilities")
        return agentCapabilityReport();
    if (op == "schema")
        return agentSchema(o["name"].toString());
    if (op == "search")
        return searchAgentKnowledge(root, o);
    if (op == "routine.check")
        return agentRoutineCheck(p.rom(), root.absolutePath(), o);
    if (op == "extension.options")
        return agentExtensionOptions(p, tools, o);
    if (op == "patch.check") {
        QJsonObject patch;
        if (o.contains("patch")) {
            if (!o["patch"].isObject() || o.contains("id"))
                throw Error("patch.check requires either a patch object or an existing id");
            patch = o["patch"].toObject();
        } else {
            const auto id = required(o, "id");
            for (const auto &value : p.codePatches())
                if (value.toObject()["id"] == id)
                    patch = value.toObject();
            if (patch.isEmpty())
                throw Error("No code patch named " + id);
        }
        if (patch.contains("owner") && p.runtimeRom().revision() != 0)
            throw Error("Named matching C owners require a US Rev 0 input");
        patch = preparePatch(root, patch);
        Compiler compiler(tools);
        compiler.authenticate();
        const bool retain = o.contains("outputDirectory");
        const auto parent = retain ? QFileInfo(required(o, "outputDirectory")).absoluteFilePath()
                                   : QDir::tempPath();
        if (retain && !QDir().mkpath(parent))
            throw Error("Cannot create patch.check output directory: " + parent);
        QTemporaryDir directory(QDir(parent).filePath("lordly-patch-check-XXXXXX"));
        if (!directory.isValid())
            throw Error("Cannot create patch.check work directory");
        auto result = inspectAgentPatch(patch, compiler, directory.path(), p.rom());
        result["artifactsRetained"] = retain;
        if (retain) {
            directory.setAutoRemove(false);
            result["outputDirectory"] = directory.path();
        } else {
            result["artifacts"] = QJsonArray{};
        }
        return result;
    }
    if (op == "agent.edits")
        return agentEditRows(p);
    QJsonArray result;
    if (op == "lookup") {
        const auto terms = required(o, "query").simplified().split(' ', Qt::SkipEmptyParts);
        if (terms.isEmpty())
            throw Error("Supply a search term");
        const QDir references(root.filePath("reference"));
        if (!references.exists())
            throw Error("Missing portable reference library");
        for (const auto &file : references.entryList({"*.md", "*.tsv"}, QDir::Files, QDir::Name)) {
            const auto path = "reference/" + file;
            auto lines = QString::fromUtf8(fileBytes(packageFile(root, path))).split('\n');
            for (int i = 0; i < lines.size(); ++i) {
                const auto first = i;
                QString passage = lines.at(i).trimmed();
                if (passage.isEmpty())
                    continue;
                if (file.endsWith(".md") && !passage.startsWith('|') && !passage.startsWith('#'))
                    while (i + 1 < lines.size() && !lines.at(i + 1).trimmed().isEmpty() &&
                           !lines.at(i + 1).startsWith('|') && !lines.at(i + 1).startsWith('#'))
                        passage += " " + lines.at(++i).trimmed();
                if (!std::all_of(terms.cbegin(), terms.cend(), [&](const auto &term) {
                        return passage.contains(term, Qt::CaseInsensitive);
                    }))
                    continue;
                QJsonObject hit{{"path", path}, {"line", first + 1}, {"text", passage}};
                if (file.endsWith(".tsv") && first)
                    hit["symbol"] = passage.section('\t', 0, 0);
                result.append(hit);
            }
        }
        return result;
    }
    if (op == "symbol") {
        const auto name = required(o, "name");
        QJsonObject owner;
        QJsonArray references;
        for (const auto &v : catalog(root)) {
            const auto row = v.toObject();
            if (row["targets"].toArray().contains(name))
                owner = row;
            const auto bindings = row["bindings"].toObject();
            if (bindings.contains(name))
                references.append(QJsonObject{{"source", row["source"]},
                                              {"targets", row["targets"]},
                                              {"linkedAddress", bindings[name]}});
        }
        const auto resolved = resolveAgentKnowledge(
            root, name, p.runtimeRom().revision() == 0 ? p.runtimeRom().bytes() : QByteArray());
        if (owner.isEmpty() && references.isEmpty() && resolved["matches"].toArray().isEmpty() &&
            resolved["references"].toArray().isEmpty())
            throw Error("Unknown game symbol: " + name);
        return QJsonObject{{"name", name}, {"owner", owner}, {"referencedBy", references},
                           {"resolved", resolved}};
    }
    if (op == "missions" || op == "mission.seed") {
        if (p.runtimeRom().revision())
            throw Error("Mission seeding requires US Rev 0");
        const ScenarioSeeder seeder(p.runtimeRom());
        if (op == "missions") {
            for (const auto &choice : seeder.choices())
                result.append(QJsonObject{{"choice", result.size()},
                                          {"mission", choice.mission},
                                          {"location", choice.location},
                                          {"event", choice.route.event},
                                          {"node", choice.route.node}});
            return result;
        }
        const auto choice = integer(o["choice"], "choice");
        if (choice < 0 || choice >= seeder.choices().size())
            throw Error("Unknown mission choice");
        std::optional<SaveDocument> donor;
        if (o.contains("army")) {
            const auto bytes = QByteArray::fromBase64(required(o, "army").toLatin1(),
                                                      QByteArray::AbortOnBase64DecodingErrors);
            donor = SaveDocument::open(seeder.rom(), bytes, p.records(Table::Classes).size());
            if (!donor->battery())
                throw Error("Supply a battery save for a donor army");
            if (o.contains("slot"))
                donor->selectSlot(int(integer(o["slot"], "slot")));
        } else if (o.contains("slot"))
            throw Error("slot requires a donor army");
        return binary(seeder.seed(int(choice), donor ? &*donor : nullptr));
    }
    if (op == "region" || op == "regions")
        return regionQuery(p, root, o);
    if (op == "domains")
        return QJsonArray::fromStringList(domains.keys());
    if (op == "uses" || op == "issues") {
        auto location = [](const EditLocation &target) {
            return QJsonObject{{"editor", target.editor},
                               {"id", target.id},
                               {"child", target.child},
                               {"key", target.key}};
        };
        if (op == "issues") {
            for (const auto &issue : exportIssues(p))
                result.append(QJsonObject{{"message", issue.message},
                                          {"blocking", issue.blocking},
                                          {"location", location(issue.location)}});
        } else {
            const auto id = integer(o["id"], "id");
            if (id < 0 || id > std::numeric_limits<int>::max())
                throw Error("Invalid reference ID");
            for (const auto &ref :
                 findProjectUses(p, required(o, "kind"), int(id), o["key"].toString()))
                result.append(QJsonObject{{"area", ref.area},
                                          {"subject", ref.subject},
                                          {"details", QJsonArray::fromStringList(ref.details)},
                                          {"location", location(ref.location)}});
        }
        return result;
    }
    if (op == "combat.assignments") {
        const auto side = required(o, "side");
        if (side != "player" && side != "enemy") throw Error("Side must be player or enemy");
        const int flags = (side == "enemy" ? 3 : 0) ^ (o["alternate"].toBool() ? 2 : 0);
        return combatAssignments(p, integer(o["classId"], "classId"), flags);
    }
    if (op == "combat.loop" || op == "combat.loop.set") {
        const auto side = required(o, "side");
        if (side != "player" && side != "enemy") throw Error("Side must be player or enemy");
        const int flags = (side == "enemy" ? 3 : 0) ^ (o["alternate"].toBool() ? 2 : 0);
        const int id = integer(o["classId"], "classId"), pose = integer(o["sequence"], "sequence");
        auto current = combatFrameLoop(p, id, flags, pose);
        if (op == "combat.loop" && o.contains("loop"))
            throw Error("Use combat.loop.set to change playback");
        if (op == "combat.loop.set") {
            if (!o["loop"].isBool()) throw Error("loop must be true or false");
            const bool next = o["loop"].toBool();
            p = setCombatFrameLoop(p, id, flags, pose, next);
            edited |= current != next;
            current = next;
        }
        QJsonObject ending{{"editable", current.has_value()}};
        if (current) ending["loop"] = *current;
        return ending;
    }
    if (op == "combat.weaponLayers") {
        if (o.contains("motion") == o.contains("attack"))
            throw Error("Choose one motion or attack ID");
        const int id = integer(o["classId"], "classId");
        if (id < 1 || id >= p.records(Table::Classes).size())
            throw Error("Unknown class ID");
        int action = -1;
        if (o.contains("motion")) {
            const int pose = integer(o["motion"], "motion");
            if (!combatMotions().values().contains(pose))
                throw Error("Unknown combat motion selector");
            action = combatMotions().key(pose);
        } else {
            action = integer(o["attack"], "attack");
            if (action < 0 || action > 254)
                throw Error("Invalid attack ID");
        }
        const auto side = required(o, "side");
        if (side != "player" && side != "enemy")
            throw Error("Side must be player or enemy");
        int flags = side == "player" ? 0 : 3;
        if (o["alternate"].toBool())
            flags ^= 2;
        auto loadTrack = [&](const QJsonObject &track) {
            QStringList files;
            for (const auto &v : track["files"].toArray()) {
                if (!v.isString())
                    throw Error("Expected artwork file paths");
                files << v.toString();
            }
            auto art = importCombatLayerFiles(files, track["fps"].toInt(15));
            if (track.contains("anchor")) {
                const auto xy = track["anchor"].toArray();
                if (xy.size() != 2)
                    throw Error("Expected a two-coordinate anchor");
                art.anchor = {int(integer(xy[0], "anchor X")), int(integer(xy[1], "anchor Y"))};
            }
            return art;
        };
        CombatWeaponLayers layers;
        if (o.contains("body"))
            layers.body = loadTrack(o["body"].toObject());
        layers.loop = o["loop"].toBool();
        layers.behind = o["behind"].toBool();
        for (const auto &v : o["weapons"].toArray()) {
            const auto w = v.toObject();
            QVector<int> items;
            for (const auto &item : w["items"].toArray())
                items << integer(item, "item");
            layers.weapons << CombatWeaponTrack{items, loadTrack(w)};
        }
        p = importCombatWeaponLayers(p, {id, flags, action, o["blocked"].toBool()}, layers);
        edited = true;
        return id;
    }
    if (op == "domain" || op == "domain.set") {
        const auto name = required(o, "name");
        const auto it = domains.constFind(name);
        if (it == domains.cend())
            throw Error("Unknown domain: " + name + ". Use domains. Valid names: " + domains.keys().join(", "));
        if (op == "domain")
            return it->read(p);
        if (!o["value"].isObject())
            throw Error("Expected a domain value object");
        (p.*(it->write))(o["value"].toObject());
        edited = true;
        return name;
    }
    if (op == "catalog") {
        const auto catalogs = p.catalog();
        if (o["namesOnly"].toBool())
            return QJsonArray::fromStringList(catalogs.keys());
        if (!o.contains("name"))
            return catalogs;
        const auto name = required(o, "name");
        if (!catalogs.contains(name))
            throw Error("Unknown choice catalog: " + name + ". Use catalog namesOnly:true. "
                        "For records use records table=classes/items/consumables. Valid catalogs: " +
                        catalogs.keys().join(", "));
        return catalogs[name];
    }
    if (op == "scene") {
        p.loadScenePrograms();
        const auto directors = p.scenePrograms()->runtimeDirectors();
        const auto selector = integer(o["selector"], "selector");
        if (selector < 0 || selector >= directors.selectors().size())
            throw Error("Unknown scene selector");
        const auto entry = directors.entries().constFind(directors.selectors().at(selector));
        if (entry == directors.entries().cend())
            throw Error("No scene for selector");
        for (const auto &command : entry->program.commands) {
            QJsonArray operands;
            for (auto value : command.operands)
                operands.append(qint64(value));
            result.append(QJsonObject{{"word", command.word},
                                      {"opcode", qint64(command.opcode)},
                                      {"name", Directors::grammar().value(command.opcode).name},
                                      {"operands", operands}});
        }
        return QJsonObject{{"name", entry->name}, {"selector", selector}, {"commands", result}};
    }
    if (op == "text" || op == "text.set") {
        p.loadTexts();
        if (op == "text" && !o.contains("bank"))
            return QJsonArray::fromStringList(p.textBanks().keys());
        const auto bank = required(o, "bank");
        const auto id = integer(o["id"], "id");
        if (!p.textBanks().contains(bank) || id < 0 || id >= p.textBanks()[bank].entries.size())
            throw Error("Unknown text entry");
        if (op == "text.set") {
            if (!o["text"].isString())
                throw Error("Expected text");
            p.setText(bank, int(id), o["text"].toString());
            edited = true;
        }
        return p.textBanks()[bank].text(int(id));
    }
    if (op == "create") {
        const auto t = tableOf(o);
        const auto name = required(o, "name");
        if (t == Table::Consumables)
            throw Error("Choose classes or items");
        int id;
        if (o.contains("template")) {
            const auto from = integer(o["template"], "template");
            if (from < 0 || from >= p.records(t).size())
                throw Error("Unknown template");
            id = t == Table::Classes ? p.appendClass(int(from), name)
                                     : p.appendItem(int(from), name);
        } else
            id = t == Table::Classes ? p.createClass(name) : p.createItem(name);
        edited = true;
        return id;
    }
    if (op == "icon" || op == "use.animation") {
        const auto id = integer(o["id"], "id");
        const auto t = op == "icon" ? tableOf(o) : Table::Consumables;
        if (t == Table::Classes || id <= 0 || id >= p.records(t).size())
            throw Error("Unknown item");
        auto png = [](const QImage &image) {
            QByteArray bytes;
            QBuffer out(&bytes);
            out.open(QIODevice::WriteOnly);
            if (!image.save(&out, "PNG"))
                throw Error("Cannot encode image");
            auto obj = binary(bytes);
            obj["mime"] = "image/png";
            return obj;
        };
        if (op == "icon") {
            p.loadIconArtwork();
            return png(p.iconArtwork()->image(quint16(id) | (t == Table::Consumables ? 0x200 : 0)));
        }
        p.loadConsumableEffects();
        auto visuals = p.consumableEffects()->visuals();
        auto key = QString::number(id);
        const auto visual = visuals.contains(key)
                                ? ConsumableVisual::fromJson(visuals[key].toObject())
                                : ConsumableVisual::retail(p.runtimeRom(), int(id));
        for (int i = 0; i < 4; ++i)
            result.append(png(visual.frame(i)));
        return result;
    }
    if (op == "fields" || op == "choices" || op == "records" || op == "set") {
        const auto t = tableOf(o);
        if (op == "choices") {
            const auto &f = fields(t).at(column(t, required(o, "field")));
            const auto choices = p.catalog()[f.choices];
            return QJsonObject{{"table", tableKey(t)}, {"field", f.key},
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
                                          {"choiceCount", choices.isArray() ? choices.toArray().size() : choices.toObject().size()}};
                if (o["includeChoices"].toBool())
                    field["choices"] = choices.isUndefined() ? QJsonValue(QJsonValue::Null) : choices;
                result.append(field);
            }
            return result;
        }
        const auto changes = o["values"].toObject();
        if (op == "set" && changes.isEmpty())
            throw Error("set needs values");
        QStringList keys;
        if (op == "set")
            keys = changes.keys();
        else if (o.contains("fields")) {
            if (!o["fields"].isArray())
                throw Error("fields must be an array");
            for (const auto &k : o["fields"].toArray())
                keys << k.toString();
        } else
            for (const auto &f : fields(t))
                keys << f.key;
        for (const auto &key : keys)
            column(t, key); // Invalid fields are errors even when the name filter matches no rows.
        for (const auto id : rows(p, t, o, op == "set")) {
            const auto &r = p.record(t, id);
            if (!r.name.contains(query, Qt::CaseInsensitive))
                continue;
            QJsonObject values;
            for (const auto &key : keys) {
                int col = column(t, key);
                if (op == "set") {
                    const auto n = integer(changes[key], key);
                    if (n > std::numeric_limits<int>::max())
                        throw Error("Out of range: " + key);
                    p.setValue(t, id, col, int(n));
                    edited = true;
                }
                values[key] = p.value(t, id, col);
            }
            result.append(QJsonObject{{"id", id}, {"name", r.name}, {"values", values}});
        }
        return result;
    }
    if (op == "manifest")
        return p.manifest();
    if (op == "apply") {
        p.applyManifest(o["manifest"].toObject());
        edited = true;
        return true;
    }
    if (op == "changes")
        return p.changeReport().text();
    if (op == "files" || op == "read" || op == "find") {
        if (op != "files") {
            const auto path = required(o, "path");
            QString content;
            if (path.startsWith("asm/original/rev0/")) {
                content = regionQuery(p, root, {{"op", "region"}, {"name", path}})
                              .toObject()["source"]
                              .toString();
            } else {
                const auto data = fileBytes(packageFile(root, path));
                content = QString::fromUtf8(data);
                if (data.contains('\0') || content.toUtf8() != data) {
                    if (op == "find" || o.contains("line") || o.contains("count"))
                        throw Error("Text search and line ranges require a text file");
                    return binary(data);
                }
            }
            if (op == "find") {
                const auto term = required(o, "query");
                const auto lines = content.split('\n');
                for (int i = 0; i < lines.size(); ++i)
                    if (lines[i].contains(term, Qt::CaseInsensitive))
                        result.append(QJsonObject{{"line", i + 1}, {"text", lines[i]}});
                return result;
            }
            if (!o.contains("line") && !o.contains("count"))
                return content;
            const auto line = o.contains("line") ? integer(o["line"], "line") : 1;
            const auto count = o.contains("count") ? integer(o["count"], "count") : 40;
            const auto lines = content.split('\n');
            if (line < 1 || line > lines.size() || count < 1 || count > 4096)
                throw Error("Invalid text line range");
            return QJsonObject{{"path", path},
                               {"line", line},
                               {"totalLines", lines.size()},
                               {"text", lines.mid(line - 1, count).join('\n')}};
        }
        for (const auto folder : {QString("game"), QString("reference")}) {
            QDirIterator it(root.filePath(folder), QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const auto name = root.relativeFilePath(it.next());
                if (!name.contains(query, Qt::CaseInsensitive))
                    continue;
                if (o.contains("content") &&
                    !QString::fromUtf8(fileBytes(packageFile(root, name)))
                         .contains(required(o, "content"), Qt::CaseInsensitive))
                    continue;
                result.append(name);
            }
        }
        return result;
    }
    if (op == "owners") {
        for (const auto &v : catalog(root)) {
            const auto owner = v.toObject();
            if (owner["source"].toString().contains(query, Qt::CaseInsensitive) ||
                QString::fromUtf8(
                    QJsonDocument(owner["targets"].toArray()).toJson(QJsonDocument::Compact))
                    .contains(query, Qt::CaseInsensitive) ||
                owner["bindings"].toObject().keys().join(' ').contains(query, Qt::CaseInsensitive))
                result.append(v);
        }
        return result;
    }
    if (op == "bytes" || op == "assembly") {
        const auto start = integer(o["offset"], "offset"), size = integer(o["size"], "size");
        const auto &data = p.runtimeRom().bytes();
        if (start < 0 || size <= 0 || start + size > data.size())
            throw Error("Requested range outside input ROM");
        if (op == "bytes")
            return binary(data.mid(start, size));
        const auto address = integer(o["address"], "RAM address");
        if (address < 0 || address + size > 0x100000000LL || (start | size | address) % 4)
            throw Error("Invalid instruction range");
        for (qint64 i = 0; i < size; i += 4) {
            auto word = u32(data, start + i);
            result.append(
                QJsonObject{{"offset", start + i},
                            {"address", address + i},
                            {"word", qint64(word)},
                            {"instruction", disassembleGameWord(quint32(address + i), word)}});
        }
        return result;
    }
    if (op == "asset") {
        auto member =
            LhaMember::read(p.runtimeRom().bytes(), integer(o["offset"], "archive offset"));
        auto data = binary(member.decode(p.runtimeRom()));
        data["name"] = member.name;
        return data;
    }
    if (op == "assets")
        return namedRomAssets(p.runtimeRom(), query);
    if (op == "toolchain") {
        Compiler(tools).authenticate();
        auto out = QJsonDocument::fromJson(fileBytes(":/rebuild/toolchain.json")).object();
        out["directory"] = QDir(tools).absolutePath();
        return out;
    }
    if (op == "patches")
    {
        auto patches = p.codePatches();
        for (int i = 0; i < patches.size(); ++i) {
            auto patch = patches[i].toObject();
            if (!patch.contains("enabled"))
                patch["enabled"] = true;
            patches[i] = patch;
        }
        return patches;
    }
    if (op == "patch.put" || op == "patch.remove" || op == "patch.enable") {
        auto patches = p.codePatches();
        auto patch = o["patch"].toObject();
        const auto id = op == "patch.put" ? required(patch, "id") : required(o, "id");
        int index = 0;
        while (index < patches.size() && patches[index].toObject()["id"] != id)
            ++index;
        if (op == "patch.put") {
            if (patch.contains("owner") && p.runtimeRom().revision() != 0)
                throw Error("Named matching C owners require a US Rev 0 input");
            patch = preparePatch(root, patch);
            if (index == patches.size())
                patches.append(patch);
            else
                patches[index] = patch;
        } else {
            if (index == patches.size())
                throw Error("No code patch named " + id);
            if (op == "patch.remove")
                patches.removeAt(index);
            else {
                if (!o["enabled"].isBool())
                    throw Error("patch.enable requires a boolean");
                patch = patches[index].toObject();
                patch["enabled"] = o["enabled"];
                patches[index] = patch;
            }
        }
        p.setCodePatches(patches);
        edited = true;
        return id;
    }
    throw Error("Unknown editor operation: " + op + ". Use --capabilities or --schema for available operations.");
}
} // namespace
QJsonObject agentCapabilities() {
    QJsonObject result;
    for (auto it = operations.begin(); it != operations.end(); ++it)
        result[it.key()] = it.value();
    return result;
}
QString agentOnboarding() {
    return QStringLiteral(
        "Read --guide for CLI commands and examples.\n"
        "Find game rules with --systems, then read a chapter with --system TOPIC.\n"
        "To search the assembly and matching C files, run --rom ROM --extract-sources NEW_FOLDER "
        "with a US Rev 0 ROM.\n"
        "Tell the user about any CLI or editor issue, even if you find a workaround. "
        "Draft a report with steps and expected and actual results. The user can post it in Discord. "
        "Get their explicit approval before filing it on GitHub.");
}
QJsonObject agentCapabilityReport() {
    return {{"protocol", 1}, {"onboarding", agentOnboarding()}, {"operations", agentCapabilities()},
            {"page", "Pass page with start and limit to page an array result"},
            {"guide", "--guide"}, {"gameSystems", "--systems or --system TOPIC (no ROM needed)"},
            {"sourceWorkspace", "--rom ROM --extract-sources NEW_FOLDER (assembly, matching C, ROM and asset indexes)"},
            {"schema", "--schema or --schema-op OPERATION"},
            {"independentReads", "--read-batch --commands FILE"},
            {"workspace", "windows, useWindow, pages, openPage, controls, inspect, items, "
                          "menuItems, cell, select, edit, activate, set, expand, focus, key, "
                          "pointer, wheel, drop, transfer, clipboard, file, reject, image, navigate, save"}};
}
bool agentOperationIsReadOnly(const QString &operation) {
    // Explicit allowlist: adding a registered operation does not silently permit
    // it in a batch that promises to leave the project unchanged.
    static const QSet<QString> reads{
        "capabilities", "schema", "search", "choices", "patch.check", "routine.check", "extension.options",
        "agent.edits", "lookup", "symbol", "missions", "mission.seed", "domains", "uses",
        "issues", "domain", "text", "catalog", "scene", "icon", "use.animation", "records", "combat.assignments", "combat.loop",
        "fields", "manifest", "changes", "files", "read", "find", "owners", "regions",
        "region", "assembly", "bytes", "assets", "asset", "toolchain", "patches"};
    return reads.contains(operation);
}
QJsonArray runAgentCommands(Project &project, const QJsonArray &commands, const QString &library,
                            const QString &tools, bool &edited, bool independentReads) {
    if (independentReads)
        for (int i = 0; i < commands.size(); ++i) {
            const auto op = commands.at(i).toObject()["op"].toString();
            if (operations.contains(op) && !agentOperationIsReadOnly(op))
                throw Error(QString("Independent read batch rejected command %1 (%2): only known "
                                    "read operations are allowed; no commands were executed")
                                .arg(i + 1).arg(op));
        }
    QJsonArray result;
    // Mutation batches are transactional even for in-process callers. No partially
    // changed project or activity survives a failed later command.
    std::optional<Project> original;
    const bool previouslyEdited = edited;
    for (const auto &v : commands)
        if (!independentReads && !agentOperationIsReadOnly(v.toObject()["op"].toString())) {
            original.emplace(project);
            break;
        }
    std::optional<Project> before;
    QStringList actions;
    auto flush = [&] {
        if (!before)
            return;
        recordAgentEdits(*before, project, "CLI commands", actions);
        before.reset();
        actions.clear();
    };
    for (const auto &v : commands) {
        try {
            if (!v.isObject())
                throw Error("Each command must be a JSON object with an op string");
            const auto command = v.toObject();
            const auto op = command["op"].toString();
            if (independentReads && !operations.contains(op)) {
                result.append(QJsonObject{{"index", result.size() + 1}, {"op", op}, {"ok", false},
                    {"error", QJsonObject{{"code", "unknown_operation"},
                        {"message", "Unknown editor operation: " + op}, {"schema", op},
                        {"hint", "Use --capabilities or --schema to discover supported operations."}}}});
                continue;
            }
            if (op == "agent.edits" || op == "changes" || op == "manifest")
                flush();
            if (!agentOperationIsReadOnly(op)) {
                if (!before)
                    before.emplace(project);
                const auto label =
                    op + " " + command["table"].toString() + command["name"].toString();
                if (!actions.contains(label.trimmed()))
                    actions.append(label.trimmed());
            }
            auto value = execute(project, command, QDir(library), tools, edited);
            if (command.contains("page")) {
                if (!value.isArray() || !command["page"].isObject())
                    throw Error("Pagination needs a list result and page object");
                const auto page = command["page"].toObject();
                const auto start = integer(page["start"], "page.start"),
                           limit = integer(page["limit"], "page.limit");
                if (start < 0 || limit <= 0)
                    throw Error("Invalid page bounds");
                const auto all = value.toArray();
                QJsonArray items;
                for (auto i = start; i < all.size() && i - start < limit; ++i)
                    items.append(all.at(i));
                value = QJsonObject{{"start", start}, {"total", all.size()}, {"items", items}};
            }
            if (independentReads)
                result.append(QJsonObject{{"index", result.size() + 1}, {"op", op},
                                          {"ok", true}, {"result", value}});
            else
                result.append(value);
        } catch (const std::exception &e) {
            if (independentReads) {
                result.append(QJsonObject{{"index", result.size() + 1},
                                          {"op", v.toObject()["op"]}, {"ok", false},
                                          {"error", QJsonObject{{"code", "command_error"},
                                            {"message", QString::fromUtf8(e.what())},
                                            {"schema", v.toObject()["op"]}}}});
                continue;
            }
            if (original)
                project = *original;
            edited = previouslyEdited;
            throw Error(QString("Command %1 (%2): %3")
                            .arg(result.size() + 1)
                            .arg(v.toObject()["op"].toString(), QString::fromUtf8(e.what())));
        }
    }
    try {
        flush();
    } catch (...) {
        if (original)
            project = *original;
        edited = previouslyEdited;
        throw;
    }
    return result;
}
} // namespace lordly
