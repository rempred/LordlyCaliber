#include "app/agent_commands.h"
#include "app/agent_disassembly.h"
#include "app/agent_knowledge.h"
#include "app/agent_patch_inspect.h"
#include "app/agent_rom_sources.h"
#include "app/agent_rom_toolbox.h"
#include "app/agent_routine_check.h"
#include "app/agent_save_commands.h"
#include "app/agent_schema.h"
#include "app/agent_sim_commands.h"
#include "app/agent_structured.h"
#include "app/agent_xrefs.h"
#include "app/agent_targets.h"
#include "engine/agent_activity.h"
#include "engine/animation_file_import.h"
#include "engine/archive.h"
#include "engine/combat_weapon_layers.h"
#include "engine/consumable_visual.h"
#include "engine/project_references.h"
#include "engine/scenario_seeder.h"
#include "engine/weapon_status.h"
#include "rebuild/agent_extension.h"
#include "rebuild/compiler.h"
#include "rebuild/user_patches.h"
#include <QBuffer>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QTemporaryDir>
#include <QSaveFile>
#include <vector>
#include <cmath>
#include <limits>

namespace lordly {

qint64 agentInt(const QJsonValue &v, const QString &key) {
    if (v.isDouble()) {
        const double d = v.toDouble();
        if (std::isfinite(d) && std::floor(d) == d && d >= -2147483648.0 && d <= 4294967295.0)
            return v.toInteger();
    } else if (v.isString()) {
        const QString s = v.toString().trimmed();
        if (!s.isEmpty()) {
            bool ok = false;
            if (s.startsWith('-')) {
                const qlonglong n = s.toLongLong(&ok, 10);
                if (ok && n >= -2147483648LL && n <= 4294967295LL)
                    return qint64(n);
            } else {
                const qulonglong n =
                    s.toULongLong(&ok, s.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
                if (ok && n <= 4294967295ULL)
                    return qint64(n);
            }
        }
    }
    throw Error("Invalid integer for " + key);
}

int agentBoundedInt(const QJsonValue &v, const QString &key, int low, int high) {
    const qint64 n = agentInt(v, key);
    if (n < qint64(low) || n > qint64(high))
        throw Error(QString("%1 out of range (%2..%3): %4").arg(key).arg(low).arg(high).arg(n));
    return int(n);
}

QString agentReqStr(const QJsonObject &o, const QString &key) {
    if (!o[key].isString() || o[key].toString().isEmpty())
        throw Error("Expected nonempty string for " + key);
    return o[key].toString();
}

QJsonObject agentBinaryJson(const QByteArray &bytes) {
    return {{"size", bytes.size()},
            {"sha256", QString::fromLatin1(sha256(bytes))},
            {"base64", QString::fromLatin1(bytes.toBase64())}};
}

QString agentPathKey(const QString &path) {
    if (path.isEmpty())
        return {};
    const QFileInfo file(path);
    auto key = file.canonicalFilePath();
    if (key.isEmpty()) {
        const auto parent = file.absoluteDir().canonicalPath();
        key = parent.isEmpty() ? file.absoluteFilePath() : QDir(parent).filePath(file.fileName());
    }
    key = QDir::cleanPath(key);
#ifdef Q_OS_WIN
    key = key.toCaseFolded();
#endif
    return key;
}

void checkAgentDestination(const QString &path, const QStringList &inputs) {
    const auto key = agentPathKey(path);
    for (const auto &input : inputs)
        if (!input.isEmpty() && key == agentPathKey(input))
            throw Error("Choose a file destination separate from protected inputs: " + path);
}

static QString outputField(const QString &op) {
    if (op == "mission.seed" || op == "playtest.seed")
        return "outputSave";
    if (op == "save.edit")
        return "outputFile";
    if (op == "artwork.export" || op == "sprite.export")
        return "file";
    return {};
}

QStringList agentCommandInputs(const QJsonObject &command) {
    QStringList paths{command["patch"].toObject()["sourceFile"].toString(),
                      command["candidateRom"].toString(), command["saveFile"].toString()};
    if (outputField(command["op"].toString()) != "file")
        paths << command["file"].toString();
    for (const auto &army : command["armies"].toArray())
        paths << army.toObject()["saveFile"].toString();
    auto tracks = command["weapons"].toArray();
    tracks.append(command["body"]);
    tracks.append(command);
    for (const auto &track : tracks)
        for (const auto &file : track.toObject()["files"].toArray())
            paths << file.toString();
    paths.removeAll(QString());
    return paths;
}

QByteArray AgentCommandFiles::read(const QString &path) const {
    const auto it = pending_.constFind(agentPathKey(path));
    if (it != pending_.cend())
        return it->second;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Cannot read file " + path + ": " + f.errorString());
    return f.readAll();
}

QString AgentCommandFiles::stage(const QString &path, const QByteArray &bytes) {
    checkAgentDestination(path, inputs_);
    const auto key = agentPathKey(path);
    if (pending_.contains(key))
        throw Error("Duplicate command output: " + path);
    const auto absolute = QFileInfo(path).absoluteFilePath();
    pending_.insert(key, {absolute, bytes});
    return absolute;
}

void AgentCommandFiles::commit() {
    // Prepare every temporary file before publishing any destination.
    std::vector<std::unique_ptr<QSaveFile>> writes;
    for (const auto &[path, bytes] : std::as_const(pending_)) {
        checkAgentDestination(path, inputs_);
        if (!QDir().mkpath(QFileInfo(path).absolutePath()))
            throw Error("Cannot create output directory for " + path);
        auto &file = writes.emplace_back(std::make_unique<QSaveFile>(path));
        if (!file->open(QIODevice::WriteOnly) || file->write(bytes) != bytes.size() || !file->flush())
            throw Error("Cannot save " + path + ": " + file->errorString());
    }
    for (auto &file : writes)
        if (!file->commit())
            throw Error("Cannot save " + file->fileName() + ": " + file->errorString());
}

QJsonObject AgentCommandFiles::png(const QImage &image, const QString &savePath) {
    QByteArray bytes;
    QBuffer out(&bytes);
    out.open(QIODevice::WriteOnly);
    if (image.isNull() || !image.save(&out, "PNG"))
        throw Error("Cannot encode PNG image");
    auto obj = agentBinaryJson(bytes);
    obj["mime"] = "image/png";
    obj["width"] = image.width();
    obj["height"] = image.height();
    if (!savePath.isEmpty())
        obj["file"] = stage(savePath, bytes);
    return obj;
}

QJsonObject agentPngJson(const QImage &image) {
    return AgentCommandFiles({}).png(image, {});
}

QImage AgentCommandFiles::loadPng(const QJsonObject &o) const {
    QImage img;
    if (o.contains("file") && !o["file"].toString().isEmpty()) {
        const QString path = o["file"].toString();
        if (!img.loadFromData(read(path)))
            throw Error("Cannot read image file: " + path);
        return img;
    }
    if (o.contains("base64") && !o["base64"].toString().isEmpty()) {
        const auto bytes = QByteArray::fromBase64(o["base64"].toString().toLatin1(),
                                                  QByteArray::AbortOnBase64DecodingErrors);
        if (bytes.isEmpty() || !img.loadFromData(bytes))
            throw Error("Cannot decode base64 image");
        return img;
    }
    throw Error("Supply file (PNG path) or base64 image data");
}

void agentRequireRev0(const Project &p, const QString &op) {
    if (p.runtimeRom().revision() != 0)
        throw Error(op + " requires a US Rev 0 ROM");
}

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
     {[](Project &p) { return p.personalNames().json(); }, &Project::setPersonalNames}},
    {"dayNightTransforms",
     {[](Project &p) { return p.dayNightTransforms().json(); },
      static_cast<void (Project::*)(const QJsonObject &)>(&Project::setDayNightTransforms)}}};

const QMap<QString, QString> operations = {
    {"capabilities", "structured command and workspace discovery, identical to --capabilities"},
    {"schema", "optional name; JSON request/response schemas and examples, without a ROM"},
    {"search", "ranked cross-library discovery by query or address and explicit address space"},
    {"choices", "table and field; fetch only that field's choice catalog"},
    {"patch.check",
     "patch object or existing id; compile and inspect candidate size, fit, bytes and annotated "
     "disassembly (including active build modules) without changing the project"},
    {"routine.check",
     "compare original and candidate ROM or in-project build routines on bounded named input cases"},
    {"extension.options",
     "inspect N64 4 MiB/8 MiB memory map, active managed modules, and User Expansion Pak "
     "(0x80500000..0x807dffff) C/ASM allocation capacity"},
    {"agent.edits",
     "project CLI activity, newest first, with status against current project values"},
    {"lookup", "query words; search shipped reference passages and the per-function intake table"},
    {"symbol",
     "name, address, or offset; matched C function, unmatched assembly region or alias, exact "
     "ranges, linker bindings, direct callers and outgoing callees"},
    {"xrefs",
     "name or address (space auto-inferred for 0x80......); incoming JAL/J callers, paired "
     "%hi/%lo global RAM reads/writes, data pointer words, outgoing callees/globals and coexistence"},
    {"missions",
     "list testable mission choices in the input ROM. Export first to test project edits."},
    {"mission.seed",
     "choice from missions, optional army/saveFile and slot, optional outputSave. Returns a "
     "prepared battery save."},
    {"save.inspect",
     "inspect a .sra/.SaveRAM/.ram/savestate file or fresh newArmy: slots, characters, squads, "
     "Legions, reserve Soldiers, inventory and game globals"},
    {"save.edit",
     "build or edit an army/save (.sra/.ram): create/edit characters, squads, Soldier groups, "
     "Legions, supplies and game globals"},
    {"playtest.seed",
     "stage a mission battery save (.sra) with a custom saveFile/army and write outputSave or "
     "install into Project64"},
    {"scene.check",
     "run headless ScenePlayback verification on a cutscene selector or SceneId without UI"},
    {"effect.check",
     "run headless EffectPlayer verification on a battle attack/effect ID without UI"},
    {"route.check",
     "compute effective squad movement type from classes or verify a scenario squad route"},
    {"domains", "list editable project domains"},
    {"uses",
     "kind, id and optional key; find references through the editor and return navigable locations"},
    {"issues", "review current export issues and their editor locations"},
    {"domain", "name; read the desktop domain model"},
    {"domain.set", "name and value object; apply the desktop domain validator"},
    {"combat.motions", "list universal combat motion selectors (0..39) and action IDs"},
    {"combat.assignments",
     "read formation attacks, motions, sequences and artwork sources for a class and side"},
    {"combat.loop", "inspect the playback ending of a private frame sequence"},
    {"combat.loop.set",
     "change the playback ending of a private frame sequence without importing artwork"},
    {"combat.replace",
     "import body-only PNG or timed ZIP animation frames for one class motion or attack"},
    {"combat.copy", "copy a motion or attack animation from one class/side to another"},
    {"combat.weaponLayers",
     "import separate body and equipped-weapon tracks for one class animation"},
    {"create",
     "create custom classes, items, attacks, shops, encounterPools, movementTypes, weaponTypes, "
     "personalNames, categoryIcons, campaignIcons, storyFlags, scenes or scenarios"},
    {"rename",
     "rename classes, items, consumables, attacks, movementTypes, weaponTypes, personalNames, "
     "categoryIcons, campaignIcons, campaignNodes, towns, families, scenes, storyFlags or randomNames"},
    {"delete", "delete or soft-delete unreferenced custom content"},
    {"restore", "restore soft-deleted custom content or reset a record to its retail baseline"},
    {"attacks", "read decoded 1-based attack records, elements, formulas, targeting and status"},
    {"attack.set", "update decoded attack fields, targeting, status, strikes, spellLinks or caption"},
    {"promotions", "read decoded per-class promotion families, stat/alignment gates and evolution"},
    {"promotion.set",
     "update class promotion family/gates/compatibility, create/link families or edit evolution"},
    {"consumables.effects", "read consumable item effect models, trees, visuals and catalog"},
    {"consumable.effect.set",
     "update a consumable's effect model or tree (auto-upgrading schema and syncing descriptions)"},
    {"rules", "read experience scale, optional display tools, gameRules definitions/values and affinity"},
    {"rules.set", "update experience scale, optional display tools, gameRules or leaderAffinity"},
    {"shops", "read decoded shop inventories and town locations"},
    {"shop.set", "update shop equipment/consumable IDs and optionally assign a town"},
    {"world.towns", "read decoded stronghold/town records (1..316): name, morale, type, shop, facilities"},
    {"world.town.set", "update a stronghold/town's name, morale, population, type, shop or facilities"},
    {"world.scenario", "read a scenario's active strongholds/allegiances, coordinates and buried treasures"},
    {"world.scenario.set",
     "update scenario site allegiance, add/edit/remove custom scenario sites/POIs, or manage treasures"},
    {"campaign.map", "read all 40 1-based campaign map nodes, roads, descriptions and location icons"},
    {"campaign.map.set", "update 1-based campaign map nodes, clear/startEmpty, or add/edit/remove roads"},
    {"campaign.setup", "read New Campaign mode settings, starting node/mission/Goth and starting army"},
    {"campaign.setup.set",
     "configure or disable New Campaign mode, starting node/mission/Goth and starting army"},
    {"scenarios", "list scenarios with start time, base level and squad/route counts"},
    {"scenario", "read a scenario's full decoded squads, 3x3 formations, equipment, AI orders and routes"},
    {"scenario.set", "update scenario time/baseLevel or add/edit/remove squads, members and AI commands"},
    {"encounters", "read neutral encounter pools, terrain rates, global rate and custom squads"},
    {"encounter.set", "update encounter pool pairs, terrain rates, global rate or custom squads"},
    {"training", "read the 48 training opponents, price factors and 3x3 squad formations"},
    {"training.set", "update a training opponent's price factor or 3x3 squad members"},
    {"battlefield", "read scenario battlefield boundaries, site coordinates, peaks and city props"},
    {"battlefield.set", "paint battlefield terrain, move sites/boundaries, or edit peaks and cities"},
    {"dialogues", "list or search spoken dialogue archives across retail and edited messages"},
    {"dialogue", "read decoded speaker and spoken text entries in a dialogue archive"},
    {"dialogue.set", "edit, append or restore spoken dialogue messages in an archive"},
    {"scenes", "list retail and authored cutscene scripts, selectors and optional Director grammar"},
    {"scene",
     "selector or authoredId; inspect project cutscene commands with operand roles and descriptions"},
    {"scene.set", "update cutscene command operands, insert/remove commands or restore a scene"},
    {"events", "inspect story/scenario event sites, bindings, custom flags and authoring catalogs"},
    {"event.set", "bind scenes, manage flags/missions/world rules or compile structured event trees"},
    {"event.check", "simulate event handlers/groups/world routes headlessly and run campaign flag/flow diagnostics"},
    {"artwork.export",
     "export PNG for portrait, icon, army, categoryIcon, campaignBackground, campaignIcon, "
     "campaignMapPreview or battlefieldPreview"},
    {"artwork.import",
     "import/quantize PNG (or restore) for portrait, icon, army, categoryIcon, campaignBackground "
     "or campaignIcon"},
    {"sprites", "list project SpriteLibrary assets"},
    {"sprite.import", "import a PNG into the project SpriteLibrary"},
    {"sprite.export", "export a SpriteLibrary asset frame as PNG"},
    {"text",
     "bank and optional id (or classDescriptions / classId / locationNode / attackId); omit bank to list banks"},
    {"text.set", "bank and id (or classDescriptions / classId / locationNode / attackId) and text"},
    {"catalog", "optional name of a record choice table"},
    {"icon", "table (items or consumables) and id; render current icon as PNG"},
    {"use.animation", "id; return all four current menu frames as PNG"},
    {"records",
     "table (classes, items, consumables), optional ids, query, fields, includeDeleted and includeHex"},
    {"fields",
     "table; compact field keys, labels, ranges and choiceCatalog references"},
    {"set",
     "table, ids array, and values object and/or raw record hex / bytePatches"},
    {"manifest", "current native project document, including authored assets"},
    {"apply",
     "manifest object containing a complete native project; uses the desktop project loader"},
    {"changes", "human-readable or structured/pageable project changes"},
    {"files", "optional query substring in packaged game sources, metadata, reference docs and rev0 asm"},
    {"read", "path or symbol; optional line/count or startLine/endLine"},
    {"find", "literal query across path or scope (all, sources, c, asm, reference)"},
    {"owners", "optional query for a function name, path or linked symbol"},
    {"regions", "optional query, kind or containing offset across US Rev 0"},
    {"region", "name, assembly path or containing offset; returns placements and annotated instructions"},
    {"assembly", "symbol, or offset (+ optional size/count and optional RAM address); returns annotated instructions"},
    {"bytes",
     "offset and size in normalized z64 ROM (or staged build); returns hex, base64 and optional typed struct rows"},
    {"lzss",
     "offset of an OB64 Resource LZSS container; returns decoded hex, base64, slot headroom and optional typed struct rows"},
    {"assets", "optional query; lists named LHA game archives from the input ROM"},
    {"asset",
     "offset or name of an LHA archive; returns decoded hex, base64, slot headroom and optional typed struct rows"},
    {"rom.map",
     "inspect ROM ownership claims, LHA archive slots, 4 MiB padding runs and 0x2800000..0x4000000 cart-tail capacity"},
    {"rom.diff",
     "diff input ROM against candidateRom or staged project build, reporting changed z64 spans, owners and CIC-6102 CRC"},
    {"toolchain", "authenticated tools directory, executables and build manifest"},
    {"patches", "list project-owned C, assembly, hex/data, container and romTail patches"},
    {"patch.put",
     "install or update a C, assembly, or byte-aligned hex/data/LHA/LZSS/romTail patch"},
    {"patch.enable", "id and enabled boolean"},
    {"patch.remove", "id"}};

QString required(const QJsonObject &o, const QString &key) {
    return agentReqStr(o, key);
}

qint64 integer(const QJsonValue &v, const QString &key) {
    return agentInt(v, key);
}

QByteArray fileBytes(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Cannot read " + path);
    return f.readAll();
}

QJsonObject binary(const QByteArray &bytes) {
    return agentBinaryJson(bytes);
}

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
    throw Error("Unknown " + tableKey(table) + " field: " + key + ". Use fields with table=" +
                tableKey(table) + ". Valid keys: " + keys.join(", "));
}

QVector<int> rows(const Project &p, Table t, const QJsonObject &o, bool explicitIds) {
    QVector<int> result;
    const bool includeDeleted = o["includeDeleted"].toBool(false);
    const QString delKind = tableKey(t);
    if (!o.contains("ids") && !explicitIds) {
        for (int i = 0; i < p.records(t).size(); ++i) {
            if (!includeDeleted && (t == Table::Classes || t == Table::Items) &&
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

QString packageFile(const QDir &root, const QString &name) {
    if (!name.startsWith("game/") && !name.startsWith("reference/"))
        throw Error("Select a path returned by files");
    QString mapped = name;
    if (name.startsWith("reference/") && !QFileInfo::exists(root.filePath("reference")) &&
        QFileInfo::exists(root.filePath("docs")))
        mapped = "docs/" + name.mid(10);
    auto absolute = QFileInfo(root.filePath(mapped)).canonicalFilePath();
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
    const auto symbols = AgentSymbolIndex::load(root);
    const auto &index = symbols->romIndexDoc();
    QJsonArray result;
    const auto query = o["query"].toString(), kind = o["kind"].toString();
    const auto addressFilter = o.contains("offset") ? integer(o["offset"], "offset") : -1;
    const bool single = o["op"] == "region";
    const bool hasName = o.contains("name") && !o["name"].toString().trimmed().isEmpty();
    if (single && !hasName && addressFilter < 0)
        throw Error("region requires name or offset");
    const auto name = hasName ? o["name"].toString().trimmed() : QString();
    for (const auto &v : index["regions"].toArray()) {
        auto r = v.toObject();
        const auto start = r["offset"].toInteger(), size = r["size"].toInteger();
        if (single && hasName && r["name"].toString().compare(name, Qt::CaseInsensitive) != 0 &&
            r["assembly"].toString().compare(name, Qt::CaseInsensitive) != 0)
            continue;
        if (!kind.isEmpty() && kind != r["kind"])
            continue;
        if (addressFilter >= 0 && (addressFilter < start || addressFilter >= start + size))
            continue;
        if (!query.isEmpty() && !r["name"].toString().contains(query, Qt::CaseInsensitive) &&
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
            r["source"] = regionAssembly(p.runtimeRom(), r, mappings, false, symbols.get());
        else
            r["bytes"] = binary(bytes.mid(start, size));
        return r;
    }
    if (single)
        throw Error(hasName ? ("Unknown physical ROM region: " + name)
                            : QString("No physical ROM region covers offset 0x%1")
                                  .arg(addressFilter, 0, 16));
    return result;
}

QJsonObject normalizePatchIntegers(QJsonObject patch, const Rom *sourceRom) {
    if (isDataPatch(patch) && patch.contains("hex") && !patch.contains("source")) {
        patch["source"] = patch["hex"];
        patch.remove("hex");
    }
    for (const char *key : {"offset", "address", "size", "stride", "count", "padByte"}) {
        if (patch.contains(QLatin1String(key)))
            patch[QLatin1String(key)] = integer(patch[QLatin1String(key)], QString::fromLatin1(key));
    }
    if (patch.contains("bindings") && patch.value("bindings").isObject()) {
        auto b = patch.value("bindings").toObject();
        for (const auto &k : b.keys())
            b[k] = integer(b[k], "bindings." + k);
        patch["bindings"] = b;
    }
    if (isDataPatch(patch) && !isRomTailPatch(patch) && !patch.contains("size") && sourceRom &&
        patch.contains("offset")) {
        const qint64 off = integer(patch.value("offset"), "offset");
        const QString container = patch["container"].toString().trimmed().toLower();
        if (container == "lha") {
            const auto m = LhaMember::read(sourceRom->bytes(), qsizetype(off));
            patch["size"] = qint64(m.headerSize + m.storedSize);
        } else if (container == "lzss") {
            if (off >= 0 && off + 8 <= sourceRom->bytes().size())
                patch["size"] = 4 + qint64(u32(sourceRom->bytes(), qsizetype(off)));
        } else {
            const auto materialized = materializeDataPatchBytes(patch, *sourceRom);
            patch["size"] = qint64(materialized.size());
        }
    }
    const bool autoSha = patch.value("autoExpectedSha256").toBool(false);
    if (patch.contains("repoint") && patch.value("repoint").isArray()) {
        auto repArr = patch.value("repoint").toArray();
        for (int i = 0; i < repArr.size(); ++i) {
            if (!repArr[i].isObject())
                continue;
            auto rp = repArr[i].toObject();
            if (rp.contains("offset"))
                rp["offset"] = integer(rp["offset"], "repoint.offset");
            if (rp.contains("lowOffset"))
                rp["lowOffset"] = integer(rp["lowOffset"], "repoint.lowOffset");
            if (rp.contains("addend"))
                rp["addend"] = integer(rp["addend"], "repoint.addend");
            if (autoSha && sourceRom && rp.contains("offset")) {
                const qint64 rOff = rp["offset"].toInteger();
                const QString kind = rp["kind"].toString("rom32");
                const bool adjacentPair =
                    (kind == "luiAddiu" || kind == "luiOri") &&
                    (!rp.contains("lowOffset") || rp["lowOffset"].toInteger() == rOff + 4);
                const qint64 checkLen = adjacentPair ? 8 : 4;
                if (!rp.contains("expectedSha256") && rOff >= 0 &&
                    rOff + checkLen <= sourceRom->bytes().size())
                    rp["expectedSha256"] = QString::fromLatin1(
                        sha256(sourceRom->bytes().mid(qsizetype(rOff), qsizetype(checkLen))));
                if ((kind == "luiAddiu" || kind == "luiOri") && !adjacentPair &&
                    !rp.contains("expectedLowSha256") && rp.contains("lowOffset")) {
                    const qint64 loOff = rp["lowOffset"].toInteger();
                    if (loOff >= 0 && loOff + 4 <= sourceRom->bytes().size())
                        rp["expectedLowSha256"] = QString::fromLatin1(
                            sha256(sourceRom->bytes().mid(qsizetype(loOff), 4)));
                }
            }
            repArr[i] = rp;
        }
        patch["repoint"] = repArr;
    }
    if (autoSha) {
        if (!isExpansionPakPatch(patch) && !isRomTailPatch(patch) && !patch.contains("module")) {
            if (!sourceRom)
                throw Error("autoExpectedSha256 requires a loaded source ROM");
            const qint64 off = integer(patch.value("offset"), "offset");
            const qint64 sz = integer(patch.value("size"), "size");
            if (off < 0 || sz <= 0 || off + sz > sourceRom->bytes().size())
                throw Error("Patch allocation extends outside the source ROM");
            patch["expectedSha256"] =
                QString::fromLatin1(sha256(sourceRom->bytes().mid(qsizetype(off), qsizetype(sz))));
        }
    }
    patch.remove("autoExpectedSha256");
    return patch;
}

QJsonObject preparePatch(const QDir &root, QJsonObject patch, const Rom *sourceRom = nullptr) {
    if (patch.contains("sourceFile")) {
        if (patch.contains("source"))
            throw Error("Choose patch.source or patch.sourceFile, not both");
        const auto path = QFileInfo(required(patch, "sourceFile")).absoluteFilePath();
        auto bytes = fileBytes(path);
        if (bytes.startsWith(QByteArray::fromHex("efbbbf")))
            bytes.remove(0, 3);
        const auto source = QString::fromUtf8(bytes);
        if (source.toUtf8() != bytes || bytes.contains('\0'))
            throw Error("patch.sourceFile must be UTF-8 text: " + path);
        patch["source"] = source;
        patch.remove("sourceFile");
    }
    if (!patch.contains("owner"))
        return normalizePatchIntegers(std::move(patch), sourceRom);
    const auto requestedName = required(patch, "owner");
    for (const auto &v : catalog(root)) {
        auto owner = v.toObject();
        const auto targets = owner["targets"].toArray();
        const auto canonicalTarget = agent_targets::resolve(owner, requestedName);
        if (canonicalTarget.isEmpty()) continue;
        auto parts = owner["parts"].toArray();
        // A named assembly hook replaces only the selected member's text.
        // Shared C producers still require an explicit allocation for edits.
        const bool asmMember = owner.contains("tuId") && patch["language"] == "asm";
        if (asmMember) {
            const auto ranges = owner["targetRanges"].toObject()[canonicalTarget].toArray();
            QJsonArray selected;
            for (const auto &pv : parts) {
                const auto part = pv.toObject();
                if (part["symbol"] != canonicalTarget || !part["code"].toInt()) continue;
                const auto range = ranges.at(selected.size()).toObject();
                if (part["start"] != range["start"] || part["size"] != range["size"] ||
                    part["address"] != range["address"])
                    throw Error("Inconsistent assembly hook target");
                selected.append(part);
            }
            if (selected.size() != ranges.size()) throw Error("Incomplete assembly hook target");
            parts = selected;
        }
        if ((!asmMember && targets.size() != 1) || !owner["projections"].toArray().isEmpty() || parts.isEmpty())
            throw Error("This source has shared code or projections across multiple public targets. "
                        "Select an explicit function range or use allocation:\"expansionPak\".");

        struct SpanAcc {
            QString section;
            qint64 start = 0, address = 0, size = 0;
            QVector<QJsonObject> rawParts;
        };
        QMap<QString, SpanAcc> bySection;
        for (const auto &pv : parts) {
            const auto pt = pv.toObject();
            const QString sec = pt["section"].toString();
            if (sec != ".text" && sec != ".rodata" && sec != ".data")
                throw Error("Unsupported owner section " + sec + " on " + canonicalTarget);
            if (!bySection.contains(sec)) {
                bySection.insert(sec, SpanAcc{sec, pt["start"].toInteger(),
                                              pt["address"].toInteger(), pt["size"].toInteger(),
                                              {pt}});
            } else {
                auto &acc = bySection[sec];
                if (pt["start"].toInteger() != acc.start + acc.size ||
                    pt["address"].toInteger() != acc.address + acc.size)
                    throw Error("Owner " + canonicalTarget + " has non-contiguous " + sec +
                                " sub-parts; select an explicit range.");
                acc.size += pt["size"].toInteger();
                acc.rawParts.append(pt);
            }
        }
        if (!bySection.contains(".text"))
            throw Error("Owner " + canonicalTarget + " has no .text code section");
        if (patch["language"] != "c" && bySection.size() > 1)
            throw Error("Assembly owner patches cannot rebuild C .rodata/.data tables; use "
                        "language:\"c\" or an explicit instruction range.");

        auto spanDigest = [&](const SpanAcc &acc) -> QString {
            if (acc.rawParts.size() == 1)
                return acc.rawParts.first()["sha256"].toString().toLower();
            if (!sourceRom || acc.start + acc.size > sourceRom->bytes().size())
                throw Error("Contiguous multi-part owner " + canonicalTarget +
                            " requires the US Rev 0 source ROM");
            for (const auto &rp : acc.rawParts) {
                const qint64 rs = rp["start"].toInteger(), rsz = rp["size"].toInteger();
                if (sha256(sourceRom->bytes().mid(qsizetype(rs), qsizetype(rsz))) !=
                    rp["sha256"].toString().toLower().toLatin1())
                    throw Error("Source ROM bytes differ from catalog for " + canonicalTarget);
            }
            return QString::fromLatin1(
                sha256(sourceRom->bytes().mid(qsizetype(acc.start), qsizetype(acc.size))));
        };

        const auto &textSpan = bySection[".text"];
        patch["offset"] = textSpan.start;
        patch["size"] = textSpan.size;
        patch["address"] = textSpan.address;
        patch["expectedSha256"] = spanDigest(textSpan);

        if (bySection.size() > 1) {
            QJsonArray dataParts;
            for (auto it = bySection.cbegin(); it != bySection.cend(); ++it) {
                if (it.key() == ".text")
                    continue;
                dataParts.append(QJsonObject{{"section", it.key()},
                                             {"offset", it->start},
                                             {"address", it->address},
                                             {"size", it->size},
                                             {"expectedSha256", spanDigest(*it)}});
            }
            patch["dataParts"] = dataParts;
        }

        auto bindings = owner["bindings"].toObject();
        const auto extra = patch["bindings"].toObject();
        for (const auto &key : extra.keys())
            bindings[key] = extra[key];
        patch["bindings"] = bindings;
        if (patch["language"] == "c") {
            if (!patch.contains("entry"))
                patch["entry"] = canonicalTarget;
            auto headers = patch["headers"].toObject();
            const QString ownerSourceDir = QFileInfo(owner["sourcePath"].toString()).path();
            for (const auto &header : owner["headers"].toArray()) {
                const auto h = header.toObject();
                const auto data = fileBytes(packageFile(root, h["file"].toString()));
                if (sha256(data) != h["sha256"].toString().toLower().toLatin1())
                    throw Error("Package header digest mismatch");
                const auto path = h["path"].toString();
                const QString text = QString::fromUtf8(data);
                const auto key = path.startsWith("include/") ? path.mid(8) : path;
                if (!headers.contains(key))
                    headers[key] = text;
                if (!ownerSourceDir.isEmpty() && ownerSourceDir != "." &&
                    path.startsWith(ownerSourceDir + "/")) {
                    const QString rel = path.mid(ownerSourceDir.size() + 1);
                    if (!rel.isEmpty() && !headers.contains(rel))
                        headers[rel] = text;
                }
            }
            patch["headers"] = headers;
        }
        patch.remove("owner");
        return normalizePatchIntegers(std::move(patch), sourceRom);
    }
    throw Error("No matched function named " + requestedName);
}

void validateObjectSchema(const QJsonObject &schema, const QJsonObject &obj,
                          const QString &contextLabel) {
    if (schema["type"].toString() != "object")
        return;
    const auto props = schema["properties"].toObject();
    if (schema.contains("additionalProperties") && schema["additionalProperties"].isBool() &&
        !schema["additionalProperties"].toBool()) {
        for (const auto &k : obj.keys()) {
            if (!props.contains(k)) {
                QStringList allowed = props.keys();
                allowed.removeAll("op");
                throw Error(QString("Unknown parameter \"%1\" for \"%2\". Valid parameters: %3")
                                .arg(k, contextLabel,
                                     allowed.isEmpty() ? QString("(none)") : allowed.join(", ")));
            }
        }
    }
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        if (!props.contains(it.key()))
            continue;
        const auto propSchema = props[it.key()].toObject();
        const QString childLabel = contextLabel + "." + it.key();
        if (it.value().isObject()) {
            validateObjectSchema(propSchema, it.value().toObject(), childLabel);
        } else if (it.value().isArray() && propSchema["items"].isObject()) {
            const auto itemSchema = propSchema["items"].toObject();
            const auto arr = it.value().toArray();
            for (int i = 0; i < arr.size(); ++i)
                if (arr[i].isObject())
                    validateObjectSchema(itemSchema, arr[i].toObject(),
                                         QString("%1[%2]").arg(childLabel).arg(i));
        }
    }
}

void validateCommandKeys(const QString &op, const QJsonObject &command) {
    static const QJsonObject allOps = agentSchema()["operations"].toObject();
    if (!allOps.contains(op))
        return;
    validateObjectSchema(allOps[op].toObject()["request"].toObject(), command, op);
}

QJsonValue execute(Project &p, const QJsonObject &o, const QDir &root, const QString &tools,
                   bool &edited, AgentCommandFiles &files) {
    const auto op = required(o, "op"), query = o["query"].toString();
    validateCommandKeys(op, o);

    if (op == "capabilities")
        return agentCapabilityReport();
    if (op == "schema")
        return agentSchema(o["name"].toString());
    if (op == "search")
        return searchAgentKnowledge(root, o);
    if (op == "xrefs") {
        if (p.runtimeRom().revision() != 0)
            throw Error("xrefs requires a US Rev 0 input ROM");
        return queryAgentXrefs(root, p.runtimeRom().bytes(), o);
    }
    if (op == "routine.check") {
        if (o["useProjectBuild"].toBool(false)) {
            QTemporaryDir buildDir(QDir(QDir::tempPath()).filePath("lordly-routine-XXXXXX"));
            if (!buildDir.isValid())
                throw Error("Cannot create temporary routine.check build directory");
            const auto built = rebuild(p, tools, buildDir.path());
            const auto candidateRom = Rom::fromBytes(built.image, "in-memory project build");
            return agentRoutineCheck(p.rom(), root.absolutePath(), o, &candidateRom);
        }
        return agentRoutineCheck(p.rom(), root.absolutePath(), o);
    }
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
        patch = preparePatch(root, patch, &p.rom());
        Compiler compiler(tools);
        if (!isDataPatch(patch))
            compiler.authenticate();
        const bool retain = o.contains("outputDirectory");
        const auto parent = retain ? QFileInfo(required(o, "outputDirectory")).absoluteFilePath()
                                   : QDir::tempPath();
        if (retain && !QDir().mkpath(parent))
            throw Error("Cannot create patch.check output directory: " + parent);
        QTemporaryDir directory(QDir(parent).filePath("lordly-patch-check-XXXXXX"));
        if (!directory.isValid())
            throw Error("Cannot create patch.check work directory");
        const auto symbols =
            p.runtimeRom().revision() == 0 ? AgentSymbolIndex::load(root) : nullptr;
        auto result = inspectAgentPatch(patch, compiler, directory.path(), p.rom(), &p, tools,
                                        symbols.get());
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

    // Save/army authoring, playtest seeding, and headless simulators.
    {
        QJsonValue extraOut;
        if (trySaveCommandOp(p, o, extraOut, files) || trySimCommandOp(p, o, extraOut))
            return extraOut;
    }

    // Structured high-level domain operations.
    {
        QJsonValue structuredOut;
        if (tryStructuredCombatOp(p, o, structuredOut, edited) ||
            tryStructuredWorldOp(p, o, structuredOut, edited) ||
            tryStructuredStoryOp(p, o, structuredOut, edited, files) ||
            tryStructuredArtworkOp(p, o, structuredOut, edited, files))
            return structuredOut;
    }

    QJsonArray result;
    if (op == "lookup") {
        const auto terms = required(o, "query").simplified().split(' ', Qt::SkipEmptyParts);
        if (terms.isEmpty())
            throw Error("Supply a search term");
        const QString refFolder =
            QFileInfo::exists(root.filePath("reference")) ? "reference" : "docs";
        const QDir references(root.filePath(refFolder));
        if (!references.exists())
            throw Error("Missing portable reference library");
        for (const auto &file : references.entryList({"*.md", "*.tsv"}, QDir::Files, QDir::Name)) {
            if (refFolder == "docs" && file == "releases.md")
                continue;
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
        return lookupAgentSymbolRequest(
            root, p.runtimeRom().revision() == 0 ? p.runtimeRom().bytes() : QByteArray(), o);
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
        const auto choice = agentBoundedInt(o["choice"], "choice", 0,
                                            int(seeder.choices().size()) - 1);
        std::optional<SaveDocument> donor;
        const bool hasSaveFile =
            o.contains("saveFile") && !o["saveFile"].toString().trimmed().isEmpty();
        const bool hasArmy = o.contains("army") && !o["army"].toString().trimmed().isEmpty();
        if (hasSaveFile && hasArmy)
            throw Error("Specify either saveFile or army, not both");
        if (hasSaveFile || hasArmy) {
            const auto bytes =
                hasSaveFile ? files.read(o["saveFile"].toString())
                            : QByteArray::fromBase64(required(o, "army").toLatin1(),
                                                     QByteArray::AbortOnBase64DecodingErrors);
            donor = SaveDocument::open(seeder.rom(), bytes, p.records(Table::Classes).size());
            if (!donor->battery())
                throw Error("Supply a battery save for a donor army");
            if (o.contains("slot"))
                donor->selectSlot(agentBoundedInt(o["slot"], "slot", 0, 15));
        } else if (o.contains("slot"))
            throw Error("slot requires a donor army");
        const auto seeded = seeder.seed(choice, donor ? &*donor : nullptr);
        auto out = binary(seeded);
        if (o.contains("outputSave") && !o["outputSave"].toString().trimmed().isEmpty()) {
            out["outputSave"] = files.stage(o["outputSave"].toString(), seeded);
        }
        return out;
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
            static const QMap<QString, QString> kindAliases{
                {"class", "classes"},           {"classes", "classes"},
                {"item", "items"},             {"items", "items"},
                {"consumable", "consumables"}, {"consumables", "consumables"},
                {"shop", "shops"},             {"shops", "shops"},
                {"sprite", "sprites"},         {"sprites", "sprites"},
                {"combatSprite", "combatSprite"}, {"town", "town"}};
            const QString rawKind = required(o, "kind");
            if (!kindAliases.contains(rawKind))
                throw Error("Unknown uses kind: " + rawKind +
                            ". Valid kinds: classes, items, consumables, shops, sprites, "
                            "combatSprite, town.");
            const QString normalizedKind = kindAliases.value(rawKind);
            const int id = agentBoundedInt(o["id"], "id", 0, std::numeric_limits<int>::max());
            for (const auto &ref : findProjectUses(p, normalizedKind, id, o["key"].toString()))
                result.append(QJsonObject{{"area", ref.area},
                                          {"subject", ref.subject},
                                          {"details", QJsonArray::fromStringList(ref.details)},
                                          {"location", location(ref.location)}});
        }
        return result;
    }
    if (op == "combat.assignments") {
        const auto side = required(o, "side");
        if (side != "player" && side != "enemy")
            throw Error("Side must be player or enemy");
        const int flags = (side == "enemy" ? 3 : 0) ^ (o["alternate"].toBool() ? 2 : 0);
        return combatAssignments(
            p, agentBoundedInt(o["classId"], "classId", 1, int(p.records(Table::Classes).size()) - 1),
            flags);
    }
    if (op == "combat.loop" || op == "combat.loop.set") {
        const auto side = required(o, "side");
        if (side != "player" && side != "enemy")
            throw Error("Side must be player or enemy");
        const int flags = (side == "enemy" ? 3 : 0) ^ (o["alternate"].toBool() ? 2 : 0);
        const int id =
            agentBoundedInt(o["classId"], "classId", 1, int(p.records(Table::Classes).size()) - 1);
        const int pose = agentBoundedInt(o["sequence"], "sequence", 0, 65535);
        auto current = combatFrameLoop(p, id, flags, pose);
        if (op == "combat.loop" && o.contains("loop"))
            throw Error("Use combat.loop.set to change playback");
        if (op == "combat.loop.set") {
            if (!o["loop"].isBool())
                throw Error("loop must be true or false");
            const bool next = o["loop"].toBool();
            p = setCombatFrameLoop(p, id, flags, pose, next);
            edited |= current != next;
            current = next;
        }
        QJsonObject ending{{"editable", current.has_value()}};
        if (current)
            ending["loop"] = *current;
        return ending;
    }
    if (op == "combat.weaponLayers") {
        if (o.contains("motion") == o.contains("attack"))
            throw Error("Choose one motion or attack ID");
        if (!o.contains("body") && (!o.contains("weapons") || o["weapons"].toArray().isEmpty()))
            throw Error("combat.weaponLayers requires body and/or nonempty weapons tracks");
        const int id =
            agentBoundedInt(o["classId"], "classId", 1, int(p.records(Table::Classes).size()) - 1);
        int action = -1;
        if (o.contains("motion")) {
            const int pose = agentBoundedInt(o["motion"], "motion", 0, 255);
            if (!combatMotions().values().contains(pose))
                throw Error("Unknown combat motion selector");
            action = combatMotions().key(pose);
        } else {
            action = agentBoundedInt(o["attack"], "attack", 0, 254);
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
                art.anchor = {agentBoundedInt(xy[0], "anchor X", -2048, 2048),
                              agentBoundedInt(xy[1], "anchor Y", -2048, 2048)};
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
                items << agentBoundedInt(item, "item", 1, int(p.records(Table::Items).size()) - 1);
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
            throw Error("Unknown domain: " + name + ". Use domains. Valid names: " +
                        domains.keys().join(", "));
        if (op == "domain")
            return it->read(p);
        if (!o["value"].isObject())
            throw Error("Expected a domain value object");
        auto val = o["value"].toObject();
        if (!o["replace"].toBool(false) && (name == "campaignMap" || name == "categoryIcons")) {
            const auto cur = it->read(p);
            const QStringList topKeys =
                name == "campaignMap"
                    ? QStringList{"version", "nodes", "roads", "shapes", "names", "icons", "artwork"}
                    : QStringList{"version", "icons", "custom", "families"};
            for (const auto &k : topKeys) {
                if (!val.contains(k) && cur.contains(k)) {
                    if (name == "campaignMap" && k == "shapes" && val.contains("roads") &&
                        cur["shapes"].isObject()) {
                        const auto nextRoads = val["roads"].toObject();
                        auto filteredShapes = cur["shapes"].toObject();
                        for (const auto &sk : filteredShapes.keys()) {
                            const int rid = sk.toInt();
                            if (rid >= 40 && !nextRoads.contains(sk))
                                filteredShapes.remove(sk);
                        }
                        if (!filteredShapes.isEmpty())
                            val[k] = filteredShapes;
                    } else {
                        val[k] = cur[k];
                    }
                }
            }
            for (const auto &k : topKeys) {
                if (val.contains(k) && val[k].isNull())
                    val.remove(k);
            }
        }
        (p.*(it->write))(val);
        edited = true;
        return name;
    }
    if (op == "catalog") {
        const auto catalogs = p.catalog();
        if (o["namesOnly"].toBool())
            return QJsonArray::fromStringList(catalogs.keys());
        if (!o.contains("name")) {
            if (o.contains("page"))
                throw Error("Paging catalog requires name or namesOnly:true");
            return catalogs;
        }
        const auto name = required(o, "name");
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
    if (op == "text" || op == "text.set") {
        p.loadTexts();
        const bool hasConvenience =
            o.contains("classId") || o.contains("locationNode") || o.contains("attackId");
        if (op == "text" && o.contains("page") && (o.contains("id") || hasConvenience))
            throw Error("A single text entry cannot be paged");
        if (op == "text" && !o.contains("bank") && !o.contains("id") && !hasConvenience) {
            QStringList banks = p.textBanks().keys();
            banks.append("classDescriptions");
            banks.sort();
            return QJsonArray::fromStringList(banks);
        }
        if (op == "text" && o.contains("bank") && !o.contains("id") && !hasConvenience) {
            const QString bankName = required(o, "bank");
            const QString q = o["query"].toString().trimmed();
            QJsonArray rows;
            if (bankName == "classDescriptions") {
                const int nCls = int(p.records(Table::Classes).size());
                const auto &cb = p.textBanks()["classes"];
                for (int cid = 0; cid < nCls; ++cid) {
                    const int idx = Project::classDescriptionIndex(cid);
                    if (idx < 0 || idx >= cb.entries.size())
                        continue;
                    const QString txt = cb.text(idx);
                    const QString nm = p.record(Table::Classes, cid).name.simplified();
                    if (!q.isEmpty() && !txt.contains(q, Qt::CaseInsensitive) &&
                        !nm.contains(q, Qt::CaseInsensitive))
                        continue;
                    rows.append(QJsonObject{
                        {"id", cid}, {"classId", cid}, {"name", nm}, {"text", txt}});
                }
                return rows;
            }
            if (!p.textBanks().contains(bankName))
                throw Error("Unknown text bank: " + bankName + ". Valid banks: " +
                            (p.textBanks().keys() + QStringList{"classDescriptions"}).join(", "));
            if (bankName == "locations" && p.runtimeRom().revision() == 0)
                p.loadCampaignMap();
            if (bankName == "actions" && p.runtimeRom().revision() == 0)
                p.loadAttacks();
            const auto &tb = p.textBanks()[bankName];
            for (int idx = 0; idx < tb.entries.size(); ++idx) {
                const QString txt = tb.text(idx);
                QString label;
                if (bankName == "locations" && p.campaignMap()) {
                    const int loc = idx + 1;
                    label = loc <= CampaignMap::nodeCount ? p.campaignMap()->name(loc)
                                                          : p.campaignMap()->labels().value(loc);
                } else if (bankName == "actions") {
                    label = p.catalog()["ACTION_NAMES"].toObject()[QString::number(idx)].toString();
                } else if (bankName == "items" && idx < p.records(Table::Items).size()) {
                    label = p.record(Table::Items, idx).name.simplified();
                } else if (bankName == "consumables" && idx < p.records(Table::Consumables).size()) {
                    label = p.record(Table::Consumables, idx).name.simplified();
                }
                if (!q.isEmpty() && !txt.contains(q, Qt::CaseInsensitive) &&
                    !label.contains(q, Qt::CaseInsensitive))
                    continue;
                QJsonObject row{{"id", idx}, {"text", txt}};
                if (!label.isEmpty())
                    row["label"] = label;
                if (bankName == "locations" && idx < CampaignMap::nodeCount)
                    row["locationNode"] = idx + 1;
                if (bankName == "actions" && idx >= 1)
                    row["attackId"] = idx;
                rows.append(row);
            }
            return rows;
        }
        QString bank;
        int id = -1;
        if (hasConvenience) {
            const int convCount = int(o.contains("classId")) + int(o.contains("locationNode")) +
                                  int(o.contains("attackId"));
            if (convCount > 1 || o.contains("bank") || o.contains("id"))
                throw Error("Pass exactly one selector: classId, locationNode, attackId, OR bank + id");
            if (o.contains("classId")) {
                const int clsId = agentBoundedInt(o["classId"], "classId", 0,
                                                  int(p.records(Table::Classes).size()) - 1);
                bank = "classes";
                id = Project::classDescriptionIndex(clsId);
            } else if (o.contains("locationNode")) {
                const int loc = agentBoundedInt(o["locationNode"], "locationNode", 1,
                                                CampaignMap::nodeCount);
                bank = "locations";
                id = loc - 1;
            } else {
                if (p.runtimeRom().revision() == 0)
                    p.loadAttacks();
                const int maxAtk = p.attacks() ? int(p.attacks()->entries().size()) - 1
                                               : int(p.textBanks()["actions"].entries.size()) - 1;
                const int atk = agentBoundedInt(o["attackId"], "attackId", 1, qMax(1, maxAtk));
                bank = "actions";
                id = atk;
            }
        } else {
            if (!o.contains("bank") || !o.contains("id"))
                throw Error("text requires bank + id (or classId, locationNode, or attackId)");
            bank = required(o, "bank");
            const int rawId = agentBoundedInt(o["id"], "id", 0, 65535);
            if (bank == "classDescriptions") {
                if (rawId >= p.records(Table::Classes).size())
                    throw Error(QString("Unknown class ID %1 for classDescriptions (valid 0..%2)")
                                    .arg(rawId)
                                    .arg(p.records(Table::Classes).size() - 1));
                bank = "classes";
                id = Project::classDescriptionIndex(rawId);
            } else {
                if (op == "text.set" && bank == "classes" && rawId >= 165 && rawId < 225 &&
                    !o["rawBankIndex"].toBool(false)) {
                    throw Error(
                        "Bank \"classes\" indices 165..224 are retail system UI labels, not custom "
                        "class descriptions! Use \"bank\": \"classDescriptions\" with \"id\": "
                        "<classId> (or pass \"classId\": <classId>), or set \"rawBankIndex\": true "
                        "if you intentionally want to edit a system label.");
                }
                id = rawId;
            }
        }
        if (bank == "actions" && p.runtimeRom().revision() == 0)
            p.loadAttacks();
        if (!p.textBanks().contains(bank))
            throw Error("Unknown text bank: " + bank + ". Valid banks: " +
                        (p.textBanks().keys() + QStringList{"classDescriptions"}).join(", "));
        if (id < 0 || id >= p.textBanks()[bank].entries.size()) {
            throw Error(QString("Unknown text entry %1 in bank \"%2\" (valid 0..%3)")
                            .arg(id)
                            .arg(bank)
                            .arg(p.textBanks()[bank].entries.size() - 1));
        }
        if (op == "text.set") {
            if (!o["text"].isString())
                throw Error("Expected text");
            p.setText(bank, id, o["text"].toString());
            edited = true;
        }
        return p.textBanks()[bank].text(id);
    }
    if (op == "create") {
        const QString kind = o.contains("kind") ? required(o, "kind") : required(o, "table");
        if (kind == "classes" || kind == "items") {
            const Table t = kind == "classes" ? Table::Classes : Table::Items;
            const auto name = required(o, "name");
            int id;
            if (o.contains("template")) {
                const int from =
                    agentBoundedInt(o["template"], "template", t == Table::Classes ? 1 : 0,
                                    int(p.records(t).size()) - 1);
                // Default promotable=false when copying a class to match v0.6 GUI copyClass.
                const bool promotable = o["promotable"].toBool(false);
                id = t == Table::Classes ? p.appendClass(from, name, promotable)
                                         : p.appendItem(from, name);
            } else {
                id = t == Table::Classes ? p.createClass(name) : p.createItem(name);
                if (t == Table::Classes && o["promotable"].toBool(false) &&
                    p.runtimeRom().revision() == 0) {
                    p.loadPromotion();
                    auto promo = *p.promotion();
                    promo.assign(id, 1);
                    p.setPromotion(promo.json());
                }
            }
            edited = true;
            return id;
        }
        if (kind == "attacks") {
            agentRequireRev0(p, op);
            const int tpl = o.contains("template")
                                ? agentBoundedInt(o["template"], "template", 1, 254)
                                : 5;
            const int id = p.createAttack(required(o, "name"), tpl);
            edited = true;
            return id;
        }
        if (kind == "shops") {
            agentRequireRev0(p, op);
            const int id = p.createShop();
            edited = true;
            return id;
        }
        if (kind == "encounterPools") {
            agentRequireRev0(p, op);
            const int id = p.createEncounterPool();
            edited = true;
            return id;
        }
        if (kind == "movementTypes") {
            agentRequireRev0(p, op);
            const int tpl = o.contains("template")
                                ? agentBoundedInt(o["template"], "template", 0, 254)
                                : 2;
            const int id = p.createMovementType(required(o, "name"), tpl);
            edited = true;
            return id;
        }
        if (kind == "weaponTypes") {
            const int id = p.createWeaponType(required(o, "name"));
            edited = true;
            return id;
        }
        if (kind == "personalNames") {
            auto pn = p.personalNames();
            const int id = pn.create(required(o, "name"));
            p.setPersonalNames(pn.json());
            edited = true;
            return id;
        }
        if (kind == "categoryIcons") {
            agentRequireRev0(p, op);
            p.loadCategoryIcons();
            auto cats = *p.categoryIcons();
            const int tpl = o.contains("template")
                                ? agentBoundedInt(o["template"], "template", 0, 255)
                                : 0;
            const int id = cats.create(required(o, "name"), tpl);
            p.setCategoryIcons(cats.json());
            edited = true;
            return id;
        }
        if (kind == "campaignIcons") {
            agentRequireRev0(p, op);
            p.loadCampaignMap();
            auto cm = *p.campaignMap();
            const int tpl = o.contains("template")
                                ? agentBoundedInt(o["template"], "template", 0, 63)
                                : 0;
            const int id = cm.createIcon(required(o, "name"), tpl);
            p.setCampaignMap(cm.json());
            edited = true;
            return id;
        }
        if (kind == "storyFlags") {
            agentRequireRev0(p, op);
            p.loadSceneEvents();
            auto ev = *p.sceneEvents();
            const int id = ev.createFlag(required(o, "name"));
            p.setSceneEvents(ev.json());
            edited = true;
            return id;
        }
        if (kind == "scenes") {
            agentRequireRev0(p, op);
            p.loadScenePrograms();
            auto sp = *p.scenePrograms();
            const int srcSel = o.contains("template")
                                   ? agentBoundedInt(o["template"], "template", 0,
                                                     int(sp.original().selectors().size()) - 1)
                                   : 22;
            const bool blank = o.contains("blank") ? o["blank"].toBool() : !o.contains("template");
            const SceneId created = sp.createScene(
                required(o, "name"), SceneId(sp.original().selectors()[srcSel]), blank);
            p.setScenePrograms(sp.json());
            edited = true;
            return created.authoredId;
        }
        if (kind == "scenarios") {
            agentRequireRev0(p, op);
            const auto avail = p.availableScenarioBattlefields();
            const int targetKey = o.contains("targetKey")
                                      ? agentBoundedInt(o["targetKey"], "targetKey", 1, 255)
                                      : (avail.isEmpty() ? -1 : avail.first());
            if (targetKey < 0)
                throw Error("No free scenario battlefield slots remain");
            const int sourceKey = o.contains("template")
                                      ? agentBoundedInt(o["template"], "template", 1, 255)
                                      : 1;
            QString mode = o.contains("mode") ? o["mode"].toString() : "exact";
            if (mode == "clone")
                mode = "exact";
            p.createScenarioBattlefield(targetKey, sourceKey, mode, required(o, "name"));
            edited = true;
            return targetKey;
        }
        throw Error("Unsupported create kind/table: " + kind);
    }
    if (op == "icon" || op == "use.animation") {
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
        const auto visual = visuals.contains(key)
                                ? ConsumableVisual::fromJson(visuals[key].toObject())
                                : ConsumableVisual::retail(p.runtimeRom(), id);
        for (int i = 0; i < 4; ++i)
            result.append(agentPngJson(visual.frame(i)));
        return result;
    }
    if (op == "fields" || op == "choices" || op == "records" || op == "set") {
        const auto t = tableOf(o);
        auto weaponStatusChoices = [] {
            return QJsonObject{{"0", "None"},        {"2", "Sleep"},
                               {"4", "Paralysis"},   {"8", "Petrification"},
                               {"32", "Poison"},     {"64", "Power Up"},
                               {"128", "Power Down"}};
        };
        if (op == "choices") {
            const QString fldKey = required(o, "field");
            if (t == Table::Items && fldKey == "statusOnHit")
                return QJsonObject{{"table", tableKey(t)},
                                   {"field", fldKey},
                                   {"choiceCatalog", "WEAPON_STATUS_EFFECTS"},
                                   {"choices", weaponStatusChoices()}};
            const auto &f = fields(t).at(column(t, fldKey));
            const auto choices = p.catalog()[f.choices];
            return QJsonObject{{"table", tableKey(t)},
                               {"field", f.key},
                               {"choiceCatalog", f.choices},
                               {"choices", choices.isUndefined() ? QJsonValue(QJsonValue::Null)
                                                                 : choices}};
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
                                  {"choiceCount", choices.isArray()
                                                      ? choices.toArray().size()
                                                      : choices.toObject().size()}};
                if (o["includeChoices"].toBool())
                    field["choices"] =
                        choices.isUndefined() ? QJsonValue(QJsonValue::Null) : choices;
                result.append(field);
            }
            if (t == Table::Items &&
                (o["group"].toString().isEmpty() || o["group"].toString() == "Effects") &&
                (query.isEmpty() || QString("statusOnHit Weapon status on hit")
                                        .contains(query, Qt::CaseInsensitive))) {
                QJsonObject sf{{"key", "statusOnHit"},
                               {"label", "Weapon status on hit"},
                               {"group", "Effects"},
                               {"minimum", 0},
                               {"maximum", 128},
                               {"choiceCatalog", "WEAPON_STATUS_EFFECTS"},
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
                            throw Error("Each bytePatches entry must be an object with offset and hex/value");
                        const auto bo = bv.toObject();
                        const int bOff = agentBoundedInt(bo["offset"], "bytePatches.offset", 0, recSize - 1);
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
                    const int n = agentBoundedInt(changes[key], key,
                                                  std::numeric_limits<int>::min(),
                                                  std::numeric_limits<int>::max());
                    p.setValue(t, id, col, n);
                    edited = true;
                }
                values[key] = p.value(t, id, col);
            }
            QJsonObject rowObj{{"id", id},
                               {"name", p.record(t, id).name},
                               {"values", values}};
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
    if (op == "manifest")
        return p.manifest();
    if (op == "apply") {
        p.applyManifest(o["manifest"].toObject());
        edited = true;
        return true;
    }
    if (op == "changes") {
        const auto rep = p.changeReport();
        const bool structured = o["structured"].toBool(false) || o.contains("page") ||
                                o.contains("area") || !query.isEmpty();
        if (!structured)
            return rep.text();
        const QString areaFilter = o["area"].toString().trimmed();
        for (const auto &entry : rep.entries) {
            if (!areaFilter.isEmpty() && !entry.area.contains(areaFilter, Qt::CaseInsensitive))
                continue;
            const QString detailsJoined = entry.details.join('\n');
            if (!query.isEmpty() && !entry.area.contains(query, Qt::CaseInsensitive) &&
                !entry.subject.contains(query, Qt::CaseInsensitive) &&
                !detailsJoined.contains(query, Qt::CaseInsensitive))
                continue;
            QJsonArray details;
            for (const auto &d : entry.details)
                details.append(d);
            QJsonObject loc{{"editor", entry.location.editor},
                            {"id", entry.location.id},
                            {"child", entry.location.child}};
            if (!entry.location.key.isEmpty())
                loc["key"] = entry.location.key;
            result.append(QJsonObject{{"area", entry.area},
                                      {"subject", entry.subject},
                                      {"details", details},
                                      {"location", loc}});
        }
        return result;
    }
    if (op == "files" || op == "read" || op == "find") {
        if (op == "find" && (!o.contains("path") || o["path"].toString().trimmed().isEmpty())) {
            const auto term = required(o, "query");
            const QString scope = o.value("scope").toString("sources").trimmed().toLower();
            if (!QStringList{"all", "sources", "c", "asm", "reference"}.contains(scope))
                throw Error("find scope must be all, sources, c, asm, or reference");
            const int limit =
                o.contains("limit") ? agentBoundedInt(o["limit"], "limit", 1, 500)
                    : o.contains("page") ? std::numeric_limits<int>::max() : 50;
            auto makeFindHit = [&](const QString &logicalPath, int lineNum, const QString &rawLine) {
                constexpr qsizetype maxExcerpt = 320;
                QString text = rawLine;
                bool truncated = false;
                if (text.size() > maxExcerpt) {
                    const qsizetype hitPos = text.indexOf(term, 0, Qt::CaseInsensitive);
                    qsizetype start = 0;
                    if (hitPos > maxExcerpt / 3)
                        start = std::min(hitPos - maxExcerpt / 3, text.size() - maxExcerpt);
                    const bool leftCut = start > 0;
                    const bool rightCut = start + maxExcerpt < text.size();
                    text = (leftCut ? QString("...") : QString()) +
                           text.mid(start, maxExcerpt) +
                           (rightCut ? QString("...") : QString());
                    truncated = true;
                }
                QJsonObject hit{{"path", logicalPath}, {"line", lineNum}, {"text", text}};
                if (truncated)
                    hit["truncated"] = true;
                return hit;
            };
            auto searchLines = [&](const QString &logicalPath, const QString &text) {
                const auto lines = text.split('\n');
                for (int i = 0; i < lines.size() && result.size() < limit; ++i) {
                    if (lines[i].contains(term, Qt::CaseInsensitive))
                        result.append(makeFindHit(logicalPath, i + 1, lines[i]));
                }
            };
            if (scope == "all" || scope == "sources" || scope == "c") {
                QDirIterator it(root.filePath("game"), QDir::Files, QDirIterator::Subdirectories);
                while (it.hasNext() && result.size() < limit) {
                    const QString abs = it.next();
                    const QString rel = root.relativeFilePath(abs);
                    if (scope == "c" && !rel.endsWith(".c") && !rel.endsWith(".h"))
                        continue;
                    const auto data = fileBytes(abs);
                    if (data.contains('\0'))
                        continue;
                    searchLines(rel, QString::fromUtf8(data));
                }
            }
            if ((scope == "all" || scope == "reference") && result.size() < limit) {
                const QString refFolder =
                    QFileInfo::exists(root.filePath("reference")) ? "reference" : "docs";
                for (const auto &file :
                     QDir(root.filePath(refFolder)).entryList(QDir::Files, QDir::Name)) {
                    if (result.size() >= limit)
                        break;
                    if (file == "search-corpus.json" ||
                        (refFolder == "docs" && file == "releases.md"))
                        continue;
                    const QString logical = "reference/" + file;
                    const auto data = fileBytes(packageFile(root, logical));
                    if (data.contains('\0'))
                        continue;
                    searchLines(logical, QString::fromUtf8(data));
                }
            }
            if ((scope == "all" || scope == "asm") && result.size() < limit &&
                p.runtimeRom().revision() == 0) {
                const auto symIdx = AgentSymbolIndex::load(root);
                const auto &indexDoc = symIdx->romIndexDoc();
                const auto placementsArr = indexDoc["placements"].toArray();
                for (const auto &rv : indexDoc["regions"].toArray()) {
                    if (result.size() >= limit)
                        break;
                    const auto r = rv.toObject();
                    const QString asmPath = r["assembly"].toString();
                    if (asmPath.isEmpty() || r["kind"].toString() != "code" ||
                        !r["processor"].toString().isEmpty())
                        continue;
                    const auto mappings = regionPlacements(r, placementsArr);
                    const QString asmText =
                        regionAssembly(p.runtimeRom(), r, mappings, false, symIdx.get());
                    searchLines(asmPath, asmText);
                }
            }
            return result;
        }
        if (op != "files") {
            QString path;
            QString sourceKind;
            const bool bySymbol =
                o.contains("symbol") && !o["symbol"].toString().trimmed().isEmpty();
            if (bySymbol) {
                if (o.contains("path") && !o["path"].toString().trimmed().isEmpty())
                    throw Error("read accepts either path or symbol, not both");
                const QString sym = o["symbol"].toString().trimmed();
                const auto symIdx = AgentSymbolIndex::load(root);
                if (const auto *target = symIdx->findTarget(sym)) {
                    path = symIdx->owners()[target->ownerIndex].toObject()["source"].toString();
                    sourceKind = "c";
                } else {
                    for (int rIdx : symIdx->findRegionsByName(sym)) {
                        const auto &reg = symIdx->regions()[rIdx];
                        if (!reg.assembly.isEmpty()) {
                            path = reg.assembly;
                            sourceKind = "asm";
                            break;
                        }
                    }
                }
                if (path.isEmpty())
                    throw Error("No readable C source or assembly region for symbol: " + sym);
            } else {
                path = required(o, "path");
            }
            QString content;
            if (path.startsWith("asm/original/rev0/", Qt::CaseInsensitive)) {
                const auto regObj =
                    regionQuery(p, root, {{"op", "region"}, {"name", path}}).toObject();
                path = regObj["assembly"].toString(path);
                content = regObj["source"].toString();
                if (sourceKind.isEmpty())
                    sourceKind = "asm";
            } else {
                const auto data = fileBytes(packageFile(root, path));
                content = QString::fromUtf8(data);
                if (data.contains('\0') || content.toUtf8() != data) {
                    if (op == "find" || o.contains("line") || o.contains("count") ||
                        o.contains("startLine") || o.contains("endLine"))
                        throw Error("Text search and line ranges require a text file");
                    return binary(data);
                }
                if (sourceKind.isEmpty())
                    sourceKind = path.endsWith(".c") || path.endsWith(".h") ? "c" : "text";
            }
            if (op == "find") {
                const auto term = required(o, "query");
                const int limit =
                    o.contains("limit") ? agentBoundedInt(o["limit"], "limit", 1, 500)
                    : o.contains("page") ? std::numeric_limits<int>::max() : 500;
                const auto lines = content.split('\n');
                for (int i = 0; i < lines.size() && result.size() < limit; ++i) {
                    if (!lines[i].contains(term, Qt::CaseInsensitive))
                        continue;
                    constexpr qsizetype maxExcerpt = 320;
                    QString text = lines[i];
                    bool truncated = false;
                    if (text.size() > maxExcerpt) {
                        const qsizetype hitPos = text.indexOf(term, 0, Qt::CaseInsensitive);
                        qsizetype start = 0;
                        if (hitPos > maxExcerpt / 3)
                            start = std::min(hitPos - maxExcerpt / 3, text.size() - maxExcerpt);
                        text = (start > 0 ? QString("...") : QString()) +
                               text.mid(start, maxExcerpt) +
                               (start + maxExcerpt < text.size() ? QString("...") : QString());
                        truncated = true;
                    }
                    QJsonObject hit{{"path", path}, {"line", i + 1}, {"text", text}};
                    if (truncated)
                        hit["truncated"] = true;
                    result.append(hit);
                }
                return result;
            }
            const bool hasRange = o.contains("line") || o.contains("count") ||
                                  o.contains("startLine") || o.contains("endLine");
            if (!hasRange && !bySymbol)
                return content;
            const auto lines = content.split('\n');
            const int maxLine = std::max(1, int(lines.size()));
            const int line = o.contains("line")
                                 ? agentBoundedInt(o["line"], "line", 1, maxLine)
                             : o.contains("startLine")
                                 ? agentBoundedInt(o["startLine"], "startLine", 1, maxLine)
                                 : 1;
            int count = int(lines.size()) - line + 1;
            if (o.contains("count"))
                count = agentBoundedInt(o["count"], "count", 1, 4096);
            else if (o.contains("endLine")) {
                const int endL = std::min(
                    maxLine, agentBoundedInt(o["endLine"], "endLine", line, 10000000));
                count = std::min(4096, endL - line + 1);
            } else if (hasRange) {
                count = 40;
            }
            QJsonObject readOut{{"path", path},
                                {"resolvedPath", path},
                                {"sourceKind", sourceKind},
                                {"line", line},
                                {"totalLines", lines.size()},
                                {"text", lines.mid(line - 1, count).join('\n')}};
            if (bySymbol)
                readOut["symbol"] = o["symbol"].toString().trimmed();
            return readOut;
        }
        for (const auto folder : {QString("game"), QString("reference")}) {
            if (folder == "reference" && !QFileInfo::exists(root.filePath("reference")) &&
                QFileInfo::exists(root.filePath("docs"))) {
                for (const auto &file :
                     QDir(root.filePath("docs")).entryList(QDir::Files, QDir::Name)) {
                    if (file == "releases.md")
                        continue;
                    const QString name = "reference/" + file;
                    if (!name.contains(query, Qt::CaseInsensitive))
                        continue;
                    if (o.contains("content") &&
                        !QString::fromUtf8(fileBytes(packageFile(root, name)))
                             .contains(required(o, "content"), Qt::CaseInsensitive))
                        continue;
                    result.append(name);
                }
                continue;
            }
            QDirIterator it(root.filePath(folder), QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const auto name = root.relativeFilePath(it.next());
                if (name == "reference/search-corpus.json" || name.endsWith("/search-corpus.json"))
                    continue;
                if (!name.contains(query, Qt::CaseInsensitive))
                    continue;
                if (o.contains("content") &&
                    !QString::fromUtf8(fileBytes(packageFile(root, name)))
                         .contains(required(o, "content"), Qt::CaseInsensitive))
                    continue;
                result.append(name);
            }
        }
        if (p.runtimeRom().revision() == 0 && !o.contains("content")) {
            const auto symIdx = AgentSymbolIndex::load(root);
            for (const auto &reg : symIdx->regions()) {
                if (reg.assembly.isEmpty())
                    continue;
                if (!reg.assembly.contains(query, Qt::CaseInsensitive) &&
                    !reg.name.contains(query, Qt::CaseInsensitive))
                    continue;
                result.append(reg.assembly);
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
    {
        QJsonValue toolboxOut;
        if (tryAgentRomToolboxOp(p, o, root, tools, toolboxOut))
            return toolboxOut;
    }
    if (op == "assembly") {
        const auto &data = p.runtimeRom().bytes();
        const auto symbols =
            p.runtimeRom().revision() == 0 ? AgentSymbolIndex::load(root) : nullptr;
        qint64 start = -1, size = -1, address = -1;
        if (o.contains("symbol") && !o["symbol"].toString().trimmed().isEmpty()) {
            if (!symbols)
                throw Error("assembly by symbol requires a US Rev 0 ROM");
            const QString sym = o["symbol"].toString().trimmed();
            if (const auto *target = symbols->findTarget(sym)) {
                for (const auto &r : target->ranges) {
                    if (r.code) {
                        start = r.romOffset;
                        address = qint64(r.ramAddress);
                        size = r.size;
                        break;
                    }
                }
            }
            if (start < 0) {
                for (int rIdx : symbols->findRegionsByName(sym)) {
                    const auto &reg = symbols->regions()[rIdx];
                    if (!reg.placements.isEmpty()) {
                        start = reg.romOffset;
                        size = reg.size;
                        address = qint64(reg.placements.first().ramAddress);
                        break;
                    }
                }
            }
            if (start < 0)
                throw Error("Unknown placed code symbol for assembly: " + sym);
            if (o.contains("size"))
                size = integer(o["size"], "size");
            else if (o.contains("count"))
                size = qint64(agentBoundedInt(o["count"], "count", 1, 4096)) * 4;
            else
                size = std::min<qint64>(size, 16384);
            if (o.contains("address"))
                address = integer(o["address"], "RAM address");
        } else {
            start = integer(o["offset"], "offset");
            if (o.contains("size"))
                size = integer(o["size"], "size");
            else if (o.contains("count"))
                size = qint64(agentBoundedInt(o["count"], "count", 1, 4096)) * 4;
            else
                size = 64;
            if (o.contains("address")) {
                address = integer(o["address"], "RAM address");
            } else if (symbols) {
                const auto cands = symbols->placementsForRomRange(start, size, true);
                if (cands.size() == 1)
                    address = qint64(cands.first().ramAddress);
                else if (cands.size() > 1) {
                    QStringList opts;
                    for (const auto &c : cands)
                        opts << QString("0x%1 (%2)").arg(c.ramAddress, 8, 16, QChar('0')).arg(c.placement);
                    throw Error("ROM offset maps to multiple overlay RAM addresses; pass address "
                                "explicitly: " +
                                opts.join(", "));
                } else {
                    throw Error("No known RAM placement for ROM offset; pass address explicitly");
                }
            } else {
                address = integer(o["address"], "RAM address");
            }
        }
        if (start < 0 || size <= 0 || start + size > data.size())
            throw Error("Requested range outside input ROM");
        if (address < 0 || address + size > 0x100000000LL || (start | size | address) % 4)
            throw Error("Invalid instruction range");
        const QString placement =
            symbols ? symbols->placementForRange(start, size, quint32(address)) : QString{};
        const auto decoded = disassembleGameBlock(
            data, qsizetype(start), qsizetype(size), quint32(address), true, symbols.get(),
            placement);
        for (const auto &ins : decoded)
            result.append(ins.json(false));
        return result;
    }
    if (op == "assets")
        return namedRomAssets(p.runtimeRom(), query);
    if (op == "toolchain") {
        Compiler(tools).authenticate();
        auto out = QJsonDocument::fromJson(fileBytes(":/rebuild/toolchain.json")).object();
        out["directory"] = QDir(tools).absolutePath();
        return out;
    }
    if (op == "patches") {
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
        if (op == "patch.put") {
            if (patch.contains("owner") && p.runtimeRom().revision() != 0)
                throw Error("Named matching C owners require a US Rev 0 input");
            patch = preparePatch(root, patch, &p.rom());
            putUserPatch(patches, patch);
        } else {
            int index = 0;
            while (index < patches.size() && patches[index].toObject()["id"] != id)
                ++index;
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
    static const QMap<QString, QString> opHints{
        {"source", "read"},
        {"sources", "files"},
        {"disassemble", "assembly"},
        {"disasm", "assembly"},
        {"hex", "bytes (read) or patch.put with language:\"hex\" (write)"},
        {"bytes.put", "patch.put with language:\"hex\""},
        {"rom.write", "patch.put with language:\"hex\""},
        {"world.map", "campaign.map"},
        {"world.map.set", "campaign.map.set"},
        {"newCampaign", "campaign.setup.set"},
        {"campaign", "campaign.map or campaign.setup"}};
    QString hint = ". Use --capabilities or --schema for available operations.";
    if (opHints.contains(op))
        hint = ". Did you mean \"" + opHints.value(op) + "\"? Use --capabilities or --schema for available operations.";
    throw Error("Unknown editor operation: " + op + hint);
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
        "Read --guide for CLI rules and routing, or --system workflows for step-by-step recipes.\n"
        "Find game rules and domain guides with --systems, then read with --system TOPIC [--toc | --section HEADING].\n"
        "Trace functions and globals with search, symbol, and xrefs, or extract annotated "
        "assembly and matching C with --rom ROM --extract-sources NEW_FOLDER (US Rev 0).\n"
        "Mutations require --save-project, --output, or --build-plan.\n"
        "Tell the user about any CLI or editor issue, even if you find a workaround. "
        "Draft a report with steps and expected and actual results. The user can post it in Discord. "
        "Get their explicit approval before filing it on GitHub.");
}

QJsonObject agentCapabilityReport() {
    return {{"protocol", 1},
            {"version", QStringLiteral(LORDLY_VERSION)},
            {"onboarding", agentOnboarding()},
            {"operations", agentCapabilities()},
            {"page", "Pass page with start and limit to page an array result"},
            {"guide", "--guide [--toc | --section HEADING]"},
            {"gameSystems", "--systems or --system TOPIC [--toc | --section HEADING] (no ROM needed)"},
            {"sourceWorkspace",
             "--rom ROM --extract-sources NEW_FOLDER (annotated assembly, callees.tsv, matching C, "
             "ROM and asset indexes)"},
            {"schema", "--schema or --schema-op OPERATION"},
            {"independentReads", "--read-batch --commands FILE"},
            {"workspace",
             "windows, useWindow, pages, openPage, controls, inspect, items, menuItems, cell, "
             "select, edit, activate, set, expand, focus, key, pointer, wheel, drop, transfer, "
             "clipboard, file, reject, image, navigate, save, export"}};
}

bool agentOperationIsReadOnly(const QString &operation) {
    static const QSet<QString> reads{
        "capabilities",      "schema",           "search",         "choices",
        "patch.check",       "routine.check",    "extension.options", "agent.edits",
        "lookup",            "symbol",           "xrefs",          "missions",
        "mission.seed",      "domains",          "uses",           "issues",
        "domain",            "text",             "catalog",        "scenes",
        "scene",             "icon",             "use.animation",  "records",
        "combat.motions",    "combat.assignments", "combat.loop",  "fields",
        "manifest",          "changes",          "files",          "read",
        "find",              "owners",           "regions",        "region",
        "assembly",          "bytes",            "lzss",           "assets",
        "asset",             "rom.map",          "rom.diff",       "toolchain",
        "patches",           "attacks",          "promotions",     "consumables.effects",
        "rules",             "shops",            "world.towns",    "world.scenario",
        "campaign.map",      "campaign.setup",   "scenarios",      "scenario",
        "encounters",        "training",         "battlefield",    "dialogues",
        "dialogue",          "events",           "artwork.export", "sprites",
        "sprite.export",     "save.inspect",     "scene.check",    "effect.check",
        "route.check",       "event.check"};
    return reads.contains(operation);
}

QJsonArray runAgentCommands(Project &project, const QJsonArray &commands, const QString &library,
                            const QString &tools, bool &edited, bool independentReads,
                            const QStringList &protectedPaths, bool allowProjectEdits) {
    QStringList inputs = protectedPaths;
    inputs << project.rom().sourcePath();
    // A new file from an earlier command can be read from this batch. Existing
    // input files stay protected even when the reader follows the writer.
    QSet<QString> produced;
    for (int i = 0; i < commands.size(); ++i) {
        const auto command = commands.at(i).toObject();
        const auto op = command["op"].toString();
        const auto field = outputField(op);
        const auto path = field.isEmpty() ? QString() : command[field].toString();
        if (independentReads && ((operations.contains(op) && !agentOperationIsReadOnly(op)) ||
                                 !path.isEmpty() || (op == "patch.check" && command.contains("outputDirectory"))))
            throw Error(QString("Independent read batch rejected command %1 (%2). Only read "
                                "operations without file outputs are allowed. No commands were executed.")
                            .arg(i + 1).arg(op));
        for (const auto &input : agentCommandInputs(command))
            if (!produced.contains(agentPathKey(input)) || QFileInfo::exists(input))
                inputs << input;
        if (!path.isEmpty())
            produced.insert(agentPathKey(path));
    }
    AgentCommandFiles files(inputs);
    QJsonArray result;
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
                QJsonObject errObj{
                    {"code", "unknown_operation"},
                    {"message", "Unknown editor operation: " + op},
                    {"hint", "Use --capabilities or --schema to discover supported operations."}};
                if (!op.isEmpty())
                    errObj["schema"] = op;
                result.append(
                    QJsonObject{{"index", result.size() + 1}, {"op", op}, {"ok", false}, {"error", errObj}});
                continue;
            }
            if (op == "agent.edits" || op == "changes" || op == "manifest")
                flush();
            if (!agentOperationIsReadOnly(op)) {
                if (!before)
                    before.emplace(project);
                QStringList parts{op};
                const QString subject = command.contains("table") ? command["table"].toString()
                                                                  : command["kind"].toString();
                if (!subject.isEmpty())
                    parts << subject;
                if (!command["name"].toString().isEmpty())
                    parts << command["name"].toString();
                const QString label = parts.join(' ').trimmed();
                if (!actions.contains(label))
                    actions.append(label);
            }
            if (command.contains("page")) {
                const auto page = command["page"].toObject();
                if (!command["page"].isObject() || integer(page["start"], "page.start") < 0 ||
                    integer(page["limit"], "page.limit") <= 0)
                    throw Error("Invalid page bounds");
            }
            auto value = execute(project, command, QDir(library), tools, edited, files);
            if (op == "playtest.seed" && value.toObject().contains("installedBatteryPath")) {
                const auto battery = value.toObject()["installedBatteryPath"].toString();
                checkAgentDestination(battery, inputs);
                if (produced.contains(agentPathKey(battery)))
                    throw Error("Choose a separate destination for the installed battery save");
                produced.insert(agentPathKey(battery));
            }
            if (command.contains("page")) {
                auto obj = value.toObject();
                QString key = "items";
                if (op == "rom.map") {
                    const auto filter = command["filter"].toString("all").trimmed().toLower();
                    if (filter == "owned")
                        key = "ownedSpans";
                    else if (filter == "lha")
                        key = "lhaArchives";
                    else if (filter == "free")
                        key = "freePaddingRuns";
                    else {
                        QJsonArray spans;
                        for (const auto collection : {"ownedSpans", "lhaArchives", "freePaddingRuns"})
                            for (const auto &span : obj.take(collection).toArray()) {
                                auto row = span.toObject();
                                row["collection"] = collection;
                                spans.append(row);
                            }
                        obj[key] = spans;
                    }
                } else if (op == "rom.diff")
                    key = "spans";
                else if (op == "bytes" || op == "lzss" || op == "asset")
                    key = "rows";
                else if (op == "scenes")
                    key = "scenes";
                else if (op == "promotions")
                    key = "classes";
                else if (op == "dialogue")
                    key = "entries";
                else if (op == "scene")
                    key = "commands";
                else if (op == "events")
                    key = "sites";
                else if (op == "encounters")
                    key = "pools";
                if (!value.isArray() && !obj.value(key).isArray())
                    throw Error("Pagination needs a list result");
                const auto all = value.isArray() ? value.toArray() : obj.value(key).toArray();
                const auto page = command["page"].toObject();
                const auto start = integer(page["start"], "page.start");
                const auto limit = integer(page["limit"], "page.limit");
                QJsonArray items;
                if (key == "rows" || key == "spans") {
                    // Large ROM reads materialize only the requested window.
                    items = all;
                } else {
                    for (auto i = start; i < all.size() && i - start < limit; ++i)
                        items.append(all.at(i));
                    obj["total"] = all.size();
                }
                if (value.isObject())
                    obj[key] = items;
                obj["items"] = items;
                obj["start"] = start;
                value = obj;
            }
            if (independentReads)
                result.append(QJsonObject{
                    {"index", result.size() + 1}, {"op", op}, {"ok", true}, {"result", value}});
            else
                result.append(value);
        } catch (const std::exception &e) {
            if (independentReads) {
                const QString opStr = v.isObject() ? v.toObject()["op"].toString() : QString();
                QJsonObject errObj{{"code", "command_error"},
                                   {"message", QString::fromUtf8(e.what())}};
                if (operations.contains(opStr))
                    errObj["schema"] = opStr;
                result.append(QJsonObject{
                    {"index", result.size() + 1}, {"op", opStr}, {"ok", false}, {"error", errObj}});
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
        if (edited && !allowProjectEdits)
            throw Error("Provide --save-project, --output, or --build-plan to check the requested edits");
        flush();
        for (qsizetype i = 0; i < result.size(); ++i) {
            if (commands.at(i).toObject()["op"] != "playtest.seed")
                continue;
            auto row = result.at(i).toObject();
            if (!row.contains("installedBatteryPath"))
                continue;
            const auto seeded = QByteArray::fromBase64(row["save"].toObject()["base64"].toString().toLatin1());
            const auto backup = ScenarioSeeder::install(project.runtimeRom(), seeded,
                row["installedBatteryPath"].toString(), commands.at(i).toObject()["mergeSlot2"].toBool(true));
            if (!backup.isEmpty())
                row["backupPath"] = backup;
            result[i] = row;
        }
        files.commit();
    } catch (...) {
        if (original)
            project = *original;
        edited = previouslyEdited;
        throw;
    }
    return result;
}
} // namespace lordly
