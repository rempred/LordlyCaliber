#include "app/agent_commands.h"
#include "app/agent_disassembly.h"
#include "app/agent_knowledge.h"
#include "app/agent_patch_inspect.h"
#include "app/agent_rom_sources.h"
#include "app/agent_rom_toolbox.h"
#include "app/agent_routine_check.h"
#include "app/agent_save_commands.h"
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
#include "rebuild/tu_patch_compiler.h"
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QTemporaryDir>
#include <functional>
#include <limits>
#include <optional>

namespace lordly {

QStringList agentCommandInputs(const QJsonObject &command) {
    QStringList paths{command["patch"].toObject()["sourceFile"].toString(),
                      command["candidateRom"].toString(), command["saveFile"].toString()};
    const auto *spec = AgentRegistry::instance().find(command["op"].toString());
    if (!spec || spec->effects.outputField != "file")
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

QByteArray fileBytes(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        throw Error("Cannot read " + path);
    return f.readAll();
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

QJsonValue regionQuery(const Project &p, const QDir &root, const QJsonObject &o) {
    if (p.runtimeRom().revision() != 0)
        throw Error("The physical source map covers US Rev 0");
    const auto symbols = AgentSymbolIndex::load(root);
    const auto &index = symbols->romIndexDoc();
    QJsonArray result;
    const auto query = o["query"].toString(), kind = o["kind"].toString();
    const auto addressFilter = o.contains("offset") ? agentInt(o["offset"], "offset") : -1;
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
            r["bytes"] = agentBinaryJson(bytes.mid(start, size));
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
            patch[QLatin1String(key)] = agentInt(patch[QLatin1String(key)], QString::fromLatin1(key));
    }
    if (patch.contains("bindings") && patch.value("bindings").isObject()) {
        auto b = patch.value("bindings").toObject();
        for (const auto &k : b.keys())
            b[k] = agentInt(b[k], "bindings." + k);
        patch["bindings"] = b;
    }
    if (isDataPatch(patch) && !isRomTailPatch(patch) && !patch.contains("size") && sourceRom &&
        patch.contains("offset")) {
        const qint64 off = agentInt(patch.value("offset"), "offset");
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
                rp["offset"] = agentInt(rp["offset"], "repoint.offset");
            if (rp.contains("lowOffset"))
                rp["lowOffset"] = agentInt(rp["lowOffset"], "repoint.lowOffset");
            if (rp.contains("addend"))
                rp["addend"] = agentInt(rp["addend"], "repoint.addend");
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
            const qint64 off = agentInt(patch.value("offset"), "offset");
            const qint64 sz = agentInt(patch.value("size"), "size");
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
        const auto path = QFileInfo(agentReqStr(patch, "sourceFile")).absoluteFilePath();
        auto bytes = fileBytes(path);
        if (bytes.startsWith(QByteArray::fromHex("efbbbf")))
            bytes.remove(0, 3);
        const auto source = QString::fromUtf8(bytes);
        if (source.toUtf8() != bytes || bytes.contains('\0'))
            throw Error("patch.sourceFile must be UTF-8 text: " + path);
        patch["source"] = source;
        patch.remove("sourceFile");
    }
    if (patch.contains("target")) {
        if (patch.contains("owner"))
            throw Error("Specify one named patch target using owner or target");
        patch["owner"] = patch.take("target");
    }
    if (!patch.contains("owner"))
        return normalizePatchIntegers(std::move(patch), sourceRom);
    if (!sourceRom || sourceRom->revision() != 0)
        throw Error("Named matching C owners require a US Rev 0 input");
    const auto requestedName = agentReqStr(patch, "owner");
    const auto index = AgentSymbolIndex::load(root);
    for (const auto &v : index->owners()) {
        const auto owner = v.toObject();
        const auto targets = owner["targets"].toArray();
        const auto canonicalTarget = agent_targets::resolve(owner, requestedName);
        if (canonicalTarget.isEmpty()) continue;
        if (owner.contains("excludedIndex"))
            throw Error("Excluded IDO target " + canonicalTarget +
                        " cannot be rebuilt with KMC. Choose a KMC member or an explicit ASM range.");
        if (patch.contains("module") || patch.contains("dataParts"))
            throw Error("A named patch owns its member allocation. Omit module and dataParts.");
        patch.remove("autoExpectedSha256");
        const bool expansion = isExpansionPakPatch(patch);
        if (patch["language"] == "c" && (targets.size() > 1 || expansion)) {
            const auto member = verifiedTuMember(canonicalTarget);
            if (sha256(sourceRom->bytes().mid(member.start, member.size)) != member.digest)
                throw Error("Source ROM bytes differ from the retail member " + canonicalTarget);
            auto bindings = patch["bindings"].toObject();
            for (auto it = member.bindings.cbegin(); it != member.bindings.cend(); ++it)
                if (it.key() != canonicalTarget && !bindings.contains(it.key()))
                    bindings[it.key()] = qint64(it.value());
            patch["bindings"] = bindings;
            if (!patch.contains("entry"))
                patch["entry"] = canonicalTarget;
            patch["owner"] = canonicalTarget;
            if (!expansion) {
                patch["offset"] = qint64(member.start);
                patch["address"] = qint64(member.address);
                patch["size"] = qint64(member.size);
                patch["expectedSha256"] = QString::fromLatin1(member.digest);
            }
            return normalizePatchIntegers(std::move(patch), sourceRom);
        }
        auto parts = owner["parts"].toArray();
        const bool asmMember = patch["language"] == "asm" && (owner.contains("tuId") || targets.size() > 1);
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
            throw Error("Unsupported named patch layout. Select an explicit function range.");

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

QString commandError(qsizetype index, const QString &op, const std::exception &error) {
    return QString("Command %1 (%2): %3").arg(index + 1).arg(op, QString::fromUtf8(error.what()));
}

[[noreturn]] void unknownOperation(const QString &op) {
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

namespace agent_handlers {
QJsonValue capabilities(AgentExecutionContext &, const QJsonObject &) {
    return agentCapabilityReport();
}

QJsonValue schema(AgentExecutionContext &, const QJsonObject &o) {
    return agentSchema(o["name"].toString());
}

QJsonValue search(AgentExecutionContext &ctx, const QJsonObject &o) {
    return searchAgentKnowledge(ctx.library, o);
}

QJsonValue xrefs(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto &root = ctx.library;
    if (p.runtimeRom().revision() != 0)
        throw Error("xrefs requires a US Rev 0 input ROM");
    return queryAgentXrefs(root, p.runtimeRom().bytes(), o);
}

QJsonValue routine(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto &root = ctx.library;
    const auto &tools = ctx.tools;
    if (agentOptBool(o, "useProjectBuild")) {
        QTemporaryDir buildDir(QDir(QDir::tempPath()).filePath("lordly-routine-XXXXXX"));
        if (!buildDir.isValid())
            throw Error("Cannot create temporary routine.check build directory");
        const auto built = rebuild(p, tools, buildDir.path());
        const auto candidateRom = Rom::fromBytes(built.image, "in-memory project build");
        return agentRoutineCheck(p.rom(), root.absolutePath(), o, &candidateRom);
    }
    return agentRoutineCheck(p.rom(), root.absolutePath(), o);
}

QJsonValue extension(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto request = o;
    if (o.contains("requiredBytes"))
        request["requiredBytes"] = agentBoundedInt(o["requiredBytes"], "requiredBytes", 0, 0x4000000);
    return agentExtensionOptions(ctx.project, ctx.tools, request);
}

QJsonValue checkPatch(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto &root = ctx.library;
    const auto &tools = ctx.tools;
    QJsonObject patch;
    if (o.contains("patch")) {
        if (!o["patch"].isObject() || o.contains("id"))
            throw Error("patch.check requires either a patch object or an existing id");
        patch = preparePatch(root, o["patch"].toObject(), &p.rom());
    } else {
        const auto id = agentReqStr(o, "id");
        for (const auto &value : p.codePatches())
            if (value.toObject()["id"] == id)
                patch = value.toObject();
        if (patch.isEmpty())
            throw Error("No code patch named " + id);
    }
    Compiler compiler(tools);
    if (!isDataPatch(patch))
        compiler.authenticate();
    const bool retain = o.contains("outputDirectory");
    const auto parent = retain ? QFileInfo(agentReqStr(o, "outputDirectory")).absoluteFilePath()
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

QJsonValue edits(AgentExecutionContext &ctx, const QJsonObject &) {
    return agentEditRows(ctx.project);
}

QJsonValue lookup(AgentExecutionContext &ctx, const QJsonObject &o) {
    const auto &root = ctx.library;
    QJsonArray result;
    const auto terms = agentReqStr(o, "query").simplified().split(' ', Qt::SkipEmptyParts);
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

QJsonValue symbol(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto &root = ctx.library;
    return lookupAgentSymbolRequest(
        root, p.runtimeRom().revision() == 0 ? p.runtimeRom().bytes() : QByteArray(), o);
}

QJsonValue mission(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &files = ctx.files;
    const auto op = o["op"].toString();
    QJsonArray result;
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
                        : QByteArray::fromBase64(agentReqStr(o, "army").toLatin1(),
                                                 QByteArray::AbortOnBase64DecodingErrors);
        donor = SaveDocument::open(seeder.rom(), bytes, p.records(Table::Classes).size());
        if (!donor->battery())
            throw Error("Supply a battery save for a donor army");
        if (o.contains("slot"))
            donor->selectSlot(agentBoundedInt(o["slot"], "slot", 0, 15));
    } else if (o.contains("slot"))
        throw Error("slot requires a donor army");
    const auto seeded = seeder.seed(choice, donor ? &*donor : nullptr);
    auto out = agentBinaryJson(seeded);
    if (o.contains("outputSave") && !o["outputSave"].toString().trimmed().isEmpty()) {
        out["outputSave"] = files.stage(o["outputSave"].toString(), seeded);
    }
    return out;
}

QJsonValue region(AgentExecutionContext &ctx, const QJsonObject &o) {
    return regionQuery(ctx.project, ctx.library, o);
}

QJsonValue domainsList(AgentExecutionContext &, const QJsonObject &) {
    return QJsonArray::fromStringList(domains.keys());
}

QJsonValue references(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto op = o["op"].toString();
    QJsonArray result;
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
        const auto normalizedKind = agentReferenceKinds().value(agentReqStr(o, "kind"));
        const int id = agentBoundedInt(o["id"], "id", 0, std::numeric_limits<int>::max());
        for (const auto &ref : findProjectUses(p, normalizedKind, id, o["key"].toString()))
            result.append(QJsonObject{{"area", ref.area},
                                      {"subject", ref.subject},
                                      {"details", QJsonArray::fromStringList(ref.details)},
                                      {"location", location(ref.location)}});
    }
    return result;
}

QJsonValue assignments(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto side = agentReqStr(o, "side");
    if (side != "player" && side != "enemy")
        throw Error("Side must be player or enemy");
    const int flags = (side == "enemy" ? 3 : 0) ^ (o["alternate"].toBool() ? 2 : 0);
    return combatAssignments(
        p, agentBoundedInt(o["classId"], "classId", 1, int(p.records(Table::Classes).size()) - 1),
        flags);
}

QJsonValue loop(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const auto op = o["op"].toString();
    const auto side = agentReqStr(o, "side");
    if (side != "player" && side != "enemy")
        throw Error("Side must be player or enemy");
    const int flags = (side == "enemy" ? 3 : 0) ^ (o["alternate"].toBool() ? 2 : 0);
    const int id =
        agentBoundedInt(o["classId"], "classId", 1, int(p.records(Table::Classes).size()) - 1);
    const int pose = agentBoundedInt(o["sequence"], "sequence", 0, 65535);
    auto current = combatFrameLoop(p, id, flags, pose);
    if (op == "combat.loop.set") {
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

QJsonValue weaponLayers(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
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
    const auto side = agentReqStr(o, "side");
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
        const int fps = track.contains("fps") ? agentBoundedInt(track["fps"], "fps", 1, 60) : 15;
        auto art = importCombatLayerFiles(files, fps);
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

QJsonValue projectDomain(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const auto op = o["op"].toString();
    const auto name = agentReqStr(o, "name");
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

QJsonValue texts(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const auto op = o["op"].toString();
    p.loadTexts();
    const bool hasConvenience =
        o.contains("classId") || o.contains("locationNode") || o.contains("attackId");
    if (op == "text" && !o.contains("bank") && !o.contains("id") && !hasConvenience) {
        QStringList banks = p.textBanks().keys();
        banks.append("classDescriptions");
        banks.sort();
        return QJsonArray::fromStringList(banks);
    }
    if (op == "text" && o.contains("bank") && !o.contains("id") && !hasConvenience) {
        const QString bankName = agentReqStr(o, "bank");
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
        bank = agentReqStr(o, "bank");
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

QJsonValue create(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const auto op = o["op"].toString();
    const QString kind = o.contains("kind") ? agentReqStr(o, "kind") : agentReqStr(o, "table");
    if (kind == "classes" || kind == "items") {
        const Table t = kind == "classes" ? Table::Classes : Table::Items;
        const auto name = agentReqStr(o, "name");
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
        const int id = p.createAttack(agentReqStr(o, "name"), tpl);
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
        const int id = p.createMovementType(agentReqStr(o, "name"), tpl);
        edited = true;
        return id;
    }
    if (kind == "weaponTypes") {
        const int id = p.createWeaponType(agentReqStr(o, "name"));
        edited = true;
        return id;
    }
    if (kind == "personalNames") {
        auto pn = p.personalNames();
        const int id = pn.create(agentReqStr(o, "name"));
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
        const int id = cats.create(agentReqStr(o, "name"), tpl);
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
        const int id = cm.createIcon(agentReqStr(o, "name"), tpl);
        p.setCampaignMap(cm.json());
        edited = true;
        return id;
    }
    if (kind == "storyFlags") {
        agentRequireRev0(p, op);
        p.loadSceneEvents();
        auto ev = *p.sceneEvents();
        const int id = ev.createFlag(agentReqStr(o, "name"));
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
            agentReqStr(o, "name"), SceneId(sp.original().selectors()[srcSel]), blank);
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
        p.createScenarioBattlefield(targetKey, sourceKey, mode, agentReqStr(o, "name"));
        edited = true;
        return targetKey;
    }
    throw Error("Unsupported create kind/table: " + kind);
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
    const auto visual = visuals.contains(key)
                            ? ConsumableVisual::fromJson(visuals[key].toObject())
                            : ConsumableVisual::retail(p.runtimeRom(), id);
    for (int i = 0; i < 4; ++i)
        result.append(agentPngJson(visual.frame(i)));
    return result;
}

QJsonValue table(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    auto &edited = ctx.edited;
    const auto op = o["op"].toString();
    const auto query = o["query"].toString();
    QJsonArray result;
    const auto t = tableOf(o);
    auto weaponStatusChoices = [] {
        return QJsonObject{{"0", "None"},        {"2", "Sleep"},
                           {"4", "Paralysis"},   {"8", "Petrification"},
                           {"32", "Poison"},     {"64", "Power Up"},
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

QJsonValue manifest(AgentExecutionContext &ctx, const QJsonObject &) {
    return ctx.project.manifest();
}

QJsonValue applyManifest(AgentExecutionContext &ctx, const QJsonObject &o) {
    ctx.project.applyManifest(o["manifest"].toObject());
    ctx.edited = true;
    return true;
}

QJsonValue changes(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto query = o["query"].toString();
    QJsonArray result;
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

QJsonValue sources(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto &root = ctx.library;
    const auto op = o["op"].toString();
    const auto query = o["query"].toString();
    QJsonArray result;
    if (op == "find" && (!o.contains("path") || o["path"].toString().trimmed().isEmpty())) {
        const auto term = agentReqStr(o, "query");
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
            path = agentReqStr(o, "path");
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
                return agentBinaryJson(data);
            }
            if (sourceKind.isEmpty())
                sourceKind = path.endsWith(".c") || path.endsWith(".h") ? "c" : "text";
        }
        if (op == "find") {
            const auto term = agentReqStr(o, "query");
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
                         .contains(agentReqStr(o, "content"), Qt::CaseInsensitive))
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
                     .contains(agentReqStr(o, "content"), Qt::CaseInsensitive))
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

QJsonValue owners(AgentExecutionContext &ctx, const QJsonObject &o) {
    const auto index = AgentSymbolIndex::load(ctx.library);
    const auto query = o["query"].toString().trimmed();
    QJsonArray result;
    for (const auto &v : index->owners()) {
        auto owner = v.toObject();
        const auto target = agent_targets::resolve(owner, query);
        if (target.isEmpty() && !agent_targets::searchText(owner).contains(query, Qt::CaseInsensitive))
            continue;
        const auto aliases = QJsonArray::fromStringList(agent_targets::aliases(owner, target));
        owner["aliases"] = aliases;
        owner["excluded"] = owner.contains("excludedIndex");
        owner["compiler"] = owner.value("compilerProfile");
        if (!target.isEmpty()) {
            owner["matchedTarget"] = QJsonObject{
                {"name", target}, {"aliases", aliases},
                {"ranges", owner["targetRanges"].toObject()[target]}};
            result.prepend(owner);
        } else {
            result.append(owner);
        }
    }
    return result;
}

QJsonValue assembly(AgentExecutionContext &ctx, const QJsonObject &o) {
    const auto &rom = ctx.project.runtimeRom();
    const auto symbols = rom.revision() == 0 ? AgentSymbolIndex::load(ctx.library) : nullptr;
    const auto name = o["symbol"].toString().trimmed();
    const auto placement = o["placement"].toString().trimmed();
    const qint64 requested = o.contains("size") ? agentInt(o["size"], "size")
                           : o.contains("count") ? 4LL * agentBoundedInt(o["count"], "count", 1, 4096)
                                                 : 0;
    if ((o.contains("size") || o.contains("count")) && requested <= 0)
        throw Error("Invalid instruction range");
    const qint64 address = o.contains("address") ? agentUInt32(o["address"], "RAM address") : -1LL;
    auto choose = [&](QVector<PlacedCodeRange> candidates) {
        if (!placement.isEmpty())
            candidates.removeIf([&](const auto &r) {
                return r.placement.compare(placement, Qt::CaseInsensitive) != 0;
            });
        if (candidates.size() > 1)
            throw Error("Multiple RAM placements match. Specify placement explicitly.");
        if (candidates.isEmpty())
            throw Error("No matching RAM placement for assembly. Check the symbol, offset or placement.");
        return candidates.first();
    };

    QVector<PlacedCodeRange> ranges;
    if (!name.isEmpty()) {
        if (!symbols)
            throw Error("assembly by symbol requires a US Rev 0 ROM");
        if (const auto *target = symbols->findTarget(name)) {
            for (const auto &r : target->ranges)
                if (r.code && (placement.isEmpty() ||
                               !r.placement.compare(placement, Qt::CaseInsensitive)))
                    ranges.append(r);
            if (ranges.isEmpty())
                throw Error("No matching code placement for " + name);
        } else {
            QVector<PlacedCodeRange> candidates;
            for (int i : symbols->findRegionsByName(name))
                candidates += symbols->regions()[i].placements;
            ranges.append(choose(candidates));
        }
        if (requested) {
            ranges.resize(1);
            ranges.first().size = requested;
        } else if (ranges.size() == 1) {
            ranges.first().size = std::min<qint64>(ranges.first().size, 16384);
        }
    } else {
        const auto start = agentInt(o["offset"], "offset");
        const auto size = requested ? requested : 64;
        if (start < 0 || size > rom.bytes().size() - start)
            throw Error("Requested range outside input ROM");
        if (address >= 0 && placement.isEmpty())
            ranges.append({start, quint32(address), size,
                           symbols ? symbols->placementForRange(start, size, quint32(address)) : QString{}});
        else if (symbols)
            ranges.append(choose(symbols->placementsForRomRange(start, size)));
        else
            throw Error("Specify a RAM address for assembly outside US Rev 0");
    }

    QJsonArray result;
    const qint64 delta = address < 0 ? 0 : address - ranges.first().ramAddress;
    if (delta && !placement.isEmpty())
        throw Error("RAM address disagrees with the requested placement");
    for (const auto &r : ranges) {
        const auto base = r.ramAddress + delta;
        if (r.romOffset < 0 || r.size <= 0 || r.size > rom.bytes().size() - r.romOffset)
            throw Error("Requested range outside input ROM");
        if (base < 0 || base + r.size > 0x100000000LL || (r.romOffset | r.size | base) % 4)
            throw Error("Invalid instruction range");
        const auto decoded = disassembleGameBlock(rom.bytes(), r.romOffset, r.size, quint32(base),
                                                   true, symbols.get(), r.placement);
        for (const auto &ins : decoded)
            result.append(ins.json(false));
    }
    return result;
}

QJsonValue assets(AgentExecutionContext &ctx, const QJsonObject &o) {
    return namedRomAssets(ctx.project.runtimeRom(), o["query"].toString());
}

QJsonValue toolchain(AgentExecutionContext &ctx, const QJsonObject &) {
    Compiler(ctx.tools).authenticate();
    auto out = QJsonDocument::fromJson(fileBytes(":/rebuild/toolchain.json")).object();
    out["directory"] = QDir(ctx.tools).absolutePath();
    return out;
}

QJsonValue patches(AgentExecutionContext &ctx, const QJsonObject &) {
    auto patches = ctx.project.codePatches();
    for (int i = 0; i < patches.size(); ++i) {
        auto patch = patches[i].toObject();
        if (!patch.contains("enabled"))
            patch["enabled"] = true;
        patches[i] = patch;
    }
    return patches;
}

QJsonValue editPatch(AgentExecutionContext &ctx, const QJsonObject &o) {
    auto &p = ctx.project;
    const auto &root = ctx.library;
    auto &edited = ctx.edited;
    const auto op = o["op"].toString();
    auto patches = p.codePatches();
    auto patch = o["patch"].toObject();
    const auto id = op == "patch.put" ? agentReqStr(patch, "id") : agentReqStr(o, "id");
    if (op == "patch.put") {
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
            patch = patches[index].toObject();
            patch["enabled"] = o["enabled"];
            patches[index] = patch;
        }
    }
    p.setCodePatches(patches);
    edited = true;
    return id;
}

QJsonValue save(AgentExecutionContext &ctx, const QJsonObject &o) {
    QJsonValue out;
    if (!trySaveCommandOp(ctx.project, o, out, ctx.files))
        throw Error("No domain handler for " + o["op"].toString());
    return out;
}

QJsonValue simulate(AgentExecutionContext &ctx, const QJsonObject &o) {
    QJsonValue out;
    if (!trySimCommandOp(ctx.project, o, out))
        throw Error("No domain handler for " + o["op"].toString());
    return out;
}

QJsonValue combat(AgentExecutionContext &ctx, const QJsonObject &o) {
    QJsonValue out;
    if (!tryStructuredCombatOp(ctx.project, o, out, ctx.edited))
        throw Error("No domain handler for " + o["op"].toString());
    return out;
}

QJsonValue world(AgentExecutionContext &ctx, const QJsonObject &o) {
    QJsonValue out;
    if (!tryStructuredWorldOp(ctx.project, o, out, ctx.edited))
        throw Error("No domain handler for " + o["op"].toString());
    return out;
}

QJsonValue story(AgentExecutionContext &ctx, const QJsonObject &o) {
    QJsonValue out;
    if (!tryStructuredStoryOp(ctx.project, o, out, ctx.edited, ctx.files))
        throw Error("No domain handler for " + o["op"].toString());
    return out;
}

QJsonValue artwork(AgentExecutionContext &ctx, const QJsonObject &o) {
    QJsonValue out;
    if (!tryStructuredArtworkOp(ctx.project, o, out, ctx.edited, ctx.files))
        throw Error("No domain handler for " + o["op"].toString());
    return out;
}

QJsonValue romToolbox(AgentExecutionContext &ctx, const QJsonObject &o) {
    QJsonValue out;
    if (!tryAgentRomToolboxOp(ctx.project, o, ctx.library, ctx.tools, out))
        throw Error("No domain handler for " + o["op"].toString());
    return out;
}

} // namespace agent_handlers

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

QJsonArray runAgentCommands(Project &project, const QJsonArray &commands, const QString &library,
                            const QString &tools, bool &edited, bool independentReads,
                            const QStringList &protectedPaths, bool allowProjectEdits) {
    const auto &registry = AgentRegistry::instance();
    QStringList inputs = protectedPaths;
    inputs << project.rom().sourcePath();
    QSet<QString> produced;
    QList<const AgentOperationSpec *> specs;
    specs.reserve(commands.size());
    bool writesProject = false;
    QList<qsizetype> batteryInstalls;
    // Preflight the entire batch before executing a handler or creating output files.
    for (qsizetype i = 0; i < commands.size(); ++i) {
        const auto command = commands.at(i).toObject();
        const auto op = command["op"].toString();
        const auto *spec = registry.find(op);
        specs.append(spec);
        if (independentReads && spec && !spec->eligibleForReadBatch(command))
            throw Error(QString("Independent read batch rejected command %1 (%2). Only read "
                                "operations without file outputs are allowed. No commands were executed.")
                            .arg(i + 1).arg(op));
        if (!independentReads) {
            try {
                if (!commands.at(i).isObject() || op.isEmpty())
                    throw Error("Each command must be a JSON object with a nonempty op string");
                if (!spec)
                    unknownOperation(op);
                spec->validate(command);
            } catch (const Error &error) {
                throw Error(commandError(i, op, error));
            }
        }
        if (!spec)
            continue;
        if (spec->effects.kind == AgentEffects::WritesProject)
            writesProject = true;
        // Only a new output from an earlier command can be read without protecting it.
        for (const auto &input : agentCommandInputs(command))
            if (!produced.contains(agentPathKey(input)) || QFileInfo::exists(input))
                inputs << input;
        if (!spec->effects.outputField.isEmpty()) {
            const auto path = command[spec->effects.outputField].toString();
            if (!path.isEmpty())
                produced.insert(agentPathKey(path));
        }
    }
    AgentExecutionContext context{project, QDir(library), tools, edited, AgentStagedWrites(inputs)};
    QJsonArray result;
    std::optional<Project> original;
    const bool previouslyEdited = edited;
    if (writesProject)
        original.emplace(project);
    std::optional<Project> before;
    QStringList actions;
    auto flush = [&] {
        if (!before)
            return;
        recordAgentEdits(*before, project, "CLI commands", actions);
        before.reset();
        actions.clear();
    };
    for (qsizetype i = 0; i < commands.size(); ++i) {
        const auto v = commands.at(i);
        const auto *spec = specs.at(i);
        const auto command = v.toObject();
        const auto op = command["op"].toString();
        try {
            if (!v.isObject())
                throw Error("Each command must be a JSON object with an op string");
            if (!spec) {
                QJsonObject errObj{
                    {"code", "unknown_operation"},
                    {"message", "Unknown editor operation: " + op},
                    {"hint", "Use --capabilities or --schema to discover supported operations."}};
                if (!op.isEmpty())
                    errObj["schema"] = op;
                result.append(
                    QJsonObject{{"index", i + 1}, {"op", op}, {"ok", false}, {"error", errObj}});
                continue;
            }
            if (independentReads)
                spec->validate(command);
            if (spec->effects.batchAction == AgentEffects::FlushEdits)
                flush();
            if (spec->effects.kind == AgentEffects::WritesProject) {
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
            auto value = spec->handler(context, command);
            if (spec->effects.batchAction == AgentEffects::InstallBattery &&
                value.toObject().contains("installedBatteryPath")) {
                const auto battery = value.toObject()["installedBatteryPath"].toString();
                checkAgentDestination(battery, inputs);
                if (produced.contains(agentPathKey(battery)))
                    throw Error("Choose a separate destination for the installed battery save");
                produced.insert(agentPathKey(battery));
                batteryInstalls.append(i);
            }
            if (command.contains("page"))
                value = spec->pagination.apply(command, value);
            if (independentReads)
                result.append(QJsonObject{
                    {"index", i + 1}, {"op", op}, {"ok", true}, {"result", value}});
            else
                result.append(value);
        } catch (const std::exception &e) {
            if (independentReads) {
                QJsonObject errObj{{"code", "command_error"},
                                   {"message", commandError(i, op, e)}};
                if (spec)
                    errObj["schema"] = op;
                result.append(QJsonObject{
                    {"index", i + 1}, {"op", op}, {"ok", false}, {"error", errObj}});
                continue;
            }
            if (original)
                project = *original;
            edited = previouslyEdited;
            throw Error(commandError(i, op, e));
        }
    }
    try {
        if (edited && !allowProjectEdits)
            throw Error("Provide --save-project, --output, or --build-plan to check the requested edits");
        flush();
        for (const auto i : std::as_const(batteryInstalls)) {
            auto row = result.at(i).toObject();
            const auto seeded =
                QByteArray::fromBase64(row["save"].toObject()["base64"].toString().toLatin1());
            const auto backup = ScenarioSeeder::install(
                project.runtimeRom(), seeded, row["installedBatteryPath"].toString(),
                agentOptBool(commands.at(i).toObject(), "mergeSlot2", true));
            if (!backup.isEmpty())
                row["backupPath"] = backup;
            result[i] = row;
        }
        context.files.commit();
    } catch (...) {
        if (original)
            project = *original;
        edited = previouslyEdited;
        throw;
    }
    return result;
}
} // namespace lordly
