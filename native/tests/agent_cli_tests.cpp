#include "app/agent_commands.h"
#include "app/code_patch_dialog.h"
#include <QApplication>
#include <QDialog>
#include <QLabel>
#include <QListWidget>
#include <QTimer>
#include <QUndoStack>
#include "app/agent_disassembly.h"
#include "app/agent_knowledge.h"
#include "app/agent_registry.h"
#include "app/agent_schema.h"
#include "app/agent_workspace.h"
#include "app/agent_xrefs.h"
#include "app/project_save_target.h"
#include "engine/consumable_effects.h"
#include "engine/new_campaign.h"
#include "engine/project.h"
#include "engine/project_references.h"
#include "engine/save_document.h"
#include "engine/scene_actions.h"
#include "engine/user_extension.h"
#include "game/classes/save_format.h"
#include "rebuild/compiler.h"
#include "rebuild/shiftable_linker.h"
#include "rebuild/tu_patch_compiler.h"
#include "rebuild/user_patches.h"
#include <QBuffer>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QScopeGuard>
#include <QSet>
#include <QTemporaryDir>
#include <QtTest>

using namespace lordly;

namespace {
QJsonObject loadCatalog() {
    QFile file(":/catalog.json");
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing embedded catalog.json");
    return QJsonDocument::fromJson(file.readAll()).object();
}

QString testRomPath() {
    return qEnvironmentVariable("LORDLY_TEST_ROM");
}

QString testToolsPath() {
    const QString env = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
    if (!env.isEmpty() && QFileInfo::exists(env))
        return env;
    const QString local = QDir(QStringLiteral(LORDLY_SOURCE_DIR)).filePath(".local/n64-toolchain");
    return QFileInfo::exists(local) ? local : QString();
}
struct CommandFixture {
    Project project = Project::fromRom(Rom::open(testRomPath()), loadCatalog());
    bool edited = false;

    QJsonArray run(const QJsonArray &batch, bool reads = false, const QStringList &inputs = {}) {
        return runAgentCommands(project, batch, QStringLiteral(LORDLY_SOURCE_DIR), testToolsPath(),
                                edited, reads, inputs);
    }
    QJsonValue call(const QJsonObject &command) { return run({command}).first(); }
    QString rejection(const QJsonObject &command) {
        try {
            call(command);
        } catch (const Error &e) {
            return QString::fromUtf8(e.what());
        }
        return {};
    }
};

QString cliPath() {
    return QDir(QCoreApplication::applicationDirPath()).filePath("LordlyCaliber-cli.exe");
}

QString exportTestTemplate() {
    const auto parent = QFileInfo(testRomPath()).dir();
    if (!parent.mkpath("Test ROMs"))
        throw Error("Cannot create the test export folder");
    return parent.filePath("Test ROMs/agent-cli-XXXXXX");
}

QByteArray readFixture(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw Error("Missing test output " + path);
    return file.readAll();
}
QJsonObject publishedExample(const QString &name) {
    const auto *spec = AgentRegistry::instance().find(name);
    if (!spec)
        throw Error("Missing example: " + name);
    return spec->example;
}

void checkExampleResult(CommandFixture &fixture, const QString &name, const QJsonValue &value) {
    const auto result = value.toObject();
    const auto rows = value.toArray();
    const auto first = rows.isEmpty() ? QJsonObject{} : rows.first().toObject();
    if (name == "lookup") {
        QVERIFY(!rows.isEmpty());
        for (const auto &hit : rows) {
            const auto passage = hit.toObject()["text"].toString().toLower();
            QVERIFY(passage.contains("promotion") && passage.contains("requirements"));
        }
    } else if (name == "missions") {
        QCOMPARE(first["choice"].toInt(-1), 0);
        QCOMPARE(first["location"].toString(), "Tenne Plains");
        QCOMPARE(first["event"].toInt(), 4);
    } else if (name == "scopes") {
        QCOMPARE(rows.size(), 1);
        QCOMPARE(first["id"].toString(), "ovl_00");
        QCOMPARE(first["producerCount"].toInt(), 3);
        QCOMPARE(first["producers"].toArray().size(), 3);
        QCOMPARE(first["heapCeiling"].toInteger(), 0x80243db0LL);
    } else if (name == "toolchain") {
        const auto tools = result["tools"].toObject();
        for (const auto exe : {"cc1.exe", "mips-kmc-elf-as.exe", "mips-kmc-elf-ld.exe"})
            QCOMPARE(tools[exe].toString().toLatin1(),
                     sha256(readFixture(QDir(testToolsPath()).filePath(exe))));
    } else if (name == "asset" || name == "lzss") {
        const auto bytes = QByteArray::fromBase64(result["base64"].toString().toLatin1());
        QCOMPARE(sha256(bytes), result["sha256"].toString().toLatin1());
        QCOMPARE(bytes.toHex(), result["hex"].toString().toLatin1());
        if (name == "asset") {
            QCOMPARE(result["name"].toString(), "shopcsv.bin");
            QCOMPARE(bytes.size(), 1098);
        } else {
            QCOMPARE(result["offset"].toInt(), 0x2378854);
            QCOMPARE(result["slotSize"].toInt(), 6408);
            QCOMPARE(bytes.size(), 15317);
            QVERIFY(bytes.contains("Inexperienced foot soldiers"));
        }
    } else if (name == "owners") {
        QCOMPARE(value.toArray().size(), 1);
        const auto target = first["matchedTarget"].toObject();
        QCOMPARE(target["name"].toString(), "calendar_increment_day");
        QVERIFY(target["aliases"].toArray().contains("func_000424bc"));
        QCOMPARE(target["ranges"].toArray().first().toObject()["start"].toInt(), 0x424bc);
    } else if (name == "routine.check") {
        QVERIFY2(result["passed"].toBool() && result["conclusive"].toBool(),
                 qPrintable(QJsonDocument(result).toJson()));
        const auto test = result["cases"].toArray().first().toObject();
        for (const auto side : {"original", "candidate"}) {
            const auto observed = test[side].toObject()["observations"].toObject();
            QCOMPARE(observed["phase"].toInt(), 4);
            QCOMPARE(observed["timer"].toInt(-1), 0);
        }
        auto broken = test;
        broken["candidate"] = QJsonObject{{"completed", true}};
        auto invalid = result;
        invalid["cases"] = QJsonArray{broken};
        QVERIFY_THROWS_EXCEPTION(
            Error, validateAgentValue(invalid, AgentRegistry::instance().find(name)->responseSchema,
                                      name));
    } else if (name == "patch.put" || name == "patch.enable" || name == "patch.remove") {
        const auto patches = fixture.call(publishedExample("patches")).toArray();
        QCOMPARE(value.toString(), "my_patch");
        if (name == "patch.remove") {
            QVERIFY(patches.isEmpty());
        } else {
            QCOMPARE(patches.size(), 1);
            const auto patch = patches.first().toObject();
            QCOMPARE(patch["id"], value);
            QCOMPARE(patch["enabled"].toBool(true), name == "patch.put");
            QCOMPARE(patch["source"], publishedExample("patch.put")["patch"].toObject()["source"]);
        }
    } else if (name == "patch.check") {
        QVERIFY(result["preflightPassed"].toBool());
    } else if (name == "event.set") {
        const auto events = fixture.call({{"op", "events"}, {"row", 4}}).toObject();
        const auto flags = events["flagEdits"].toObject()["4"].toObject();
        QVERIFY(flags["unlockNodes"].toObject()["2"].toBool());
    } else if (name == "event.check") {
        const auto sim = result["simulation"].toObject();
        QCOMPARE(sim["status"].toString(), "transitioned");
        QCOMPARE(sim["scenesPlayed"].toArray().first().toObject()["selector"].toInt(), 1493);
        QVERIFY(sim["handlers"].toArray().first().toObject()["matched"].toBool());
    } else if (name == "scene.check") {
        QVERIFY(result["completed"].toBool());
        QCOMPARE(result["status"].toString(), "released");
    } else if (name == "dialogues") {
        QCOMPARE(first["archive"].toInt(), 5);
        QVERIFY(!first["matches"].toArray().isEmpty());
    } else if (name == "consumables.effects") {
        QCOMPARE(first["modelKey"].toString(), "healLeaf");
        QCOMPARE(first["model"].toObject()["magnitude"].toInt(), 100);
    } else if (name == "use.animation") {
        QSet<QByteArray> frames;
        for (const auto &frame : rows) {
            const auto bytes =
                QByteArray::fromBase64(frame.toObject()["base64"].toString().toLatin1());
            QCOMPARE(QImage::fromData(bytes, "PNG").size(), QSize(32, 32));
            frames.insert(sha256(bytes));
        }
        QCOMPARE(frames.size(), 4);
    } else if (name == "combat.motions") {
        QCOMPARE(value.toArray().size(), 40);
        QCOMPARE(value.toArray().at(17).toObject()["name"].toString(), "Hit / recoil");
    } else if (name == "combat.copy" || name == "combat.replace" || name == "combat.weaponLayers") {
        const int motion = publishedExample(name)["motion"].toInt();
        const auto assignments = fixture.call(publishedExample("combat.assignments")).toArray();
        for (const auto &entry : assignments) {
            const auto row = entry.toObject();
            if (row["motion"].toInt(-1) != motion)
                continue;
            QCOMPARE(row["sequence"].toInt(-1), motion);
            if (name == "combat.weaponLayers") {
                QCOMPARE(value.toInt(), 8);
                QCOMPARE(row["artwork"].toString(), "ROM + project sprites");
            } else {
                QCOMPARE(result["pose"].toInt(), 17);
                QCOMPARE(row["importedFrom"].toString(),
                         name == "combat.copy" ? "Berserker / sequence 17" : "hit_0");
            }
            return;
        }
        QFAIL("Missing edited motion in combat.assignments");
    } else if (name == "artwork.import") {
        const auto portrait = fixture.call(publishedExample("artwork.export")).toObject();
        const auto png = QByteArray::fromBase64(portrait["base64"].toString().toLatin1());
        QCOMPARE(QImage::fromData(png, "PNG").pixelColor(20, 24), QColor(Qt::red));
    } else if (name == "sprite.import") {
        const auto row = fixture.call(publishedExample("sprites")).toArray().first().toObject();
        QCOMPARE(row["id"], result["id"]);
        QCOMPARE(row["frameCount"].toInt(), 1);
    } else if (name == "sprite.export") {
        const auto bytes = QByteArray::fromBase64(result["base64"].toString().toLatin1());
        const auto png = QImage::fromData(bytes, "PNG");
        QCOMPARE(png.size(), QSize(16, 16));
        QCOMPARE(png.pixelColor(8, 8), QColor(Qt::blue));
        QCOMPARE(result["id"].toString(), "hero");
    } else if (name == "encounter.set") {
        const auto pools =
            fixture.call(publishedExample("encounters")).toObject()["pools"].toArray();
        const auto slot = pools.first().toObject()["slots"].toArray().first().toObject();
        QCOMPARE(slot["firstClassId"].toInt(), 5);
        QCOMPARE(slot["secondClassId"].toInt(), 5);
    } else if (name == "world.scenario.set") {
        const auto sites =
            fixture.call(publishedExample("world.scenario")).toObject()["sites"].toArray();
        QCOMPARE(sites, result["sites"].toArray());
        QCOMPARE(sites.at(1).toObject()["allegiance"].toString(), "allied");
        QCOMPARE(sites.first().toObject()["allegianceRole"].toString(), "alliedHq");
    } else if (name == "training.set") {
        const auto opponent =
            fixture.call(publishedExample("training")).toArray().first().toObject();
        QCOMPARE(opponent["price"].toInt(), 20);
        QCOMPARE(opponent["feeAtLevel10"].toInt(), 400);
        QCOMPARE(opponent["members"], result["members"]);
    } else if (name == "domain.set") {
        const auto map = fixture.call(publishedExample("campaign.map")).toObject();
        QCOMPARE(map["nodes"].toArray().first().toObject()["name"].toString(), "North Canyon");
    } else if (name == "campaign.setup.set") {
        QVERIFY(result["initialized"].toBool());
        QCOMPARE(result["goth"].toInt(), 5000);
    } else if (name == "playtest.seed") {
        QCOMPARE(readFixture("playtest.sra"),
                 QByteArray::fromBase64(result["save"].toObject()["base64"].toString().toLatin1()));
    }
}

void checkExamplePage(CommandFixture fixture, const AgentOperationSpec &spec,
                      const QJsonValue &full) {
    auto request = spec.example;
    request["page"] = QJsonObject{{"start", 0}, {"limit", 2}};
    const auto page = fixture.call(request);
    // Validate the page branch explicitly, even when a broad object branch also matches.
    const auto variants = spec.responseSchema["anyOf"].toArray();
    QCOMPARE(variants.size(), 2);
    validateAgentValue(page, variants.last().toObject(), spec.name + ".page");
    const auto items = page.toObject()["items"].toArray();
    const int total = page.toObject()["total"].toInt();
    QCOMPARE(page.toObject()["start"].toInt(-1), 0);
    QCOMPARE(items.size(), qMin(2, total));
    if (full.isArray()) {
        QCOMPARE(total, full.toArray().size());
        for (int i = 0; i < items.size(); ++i)
            QCOMPARE(items.at(i), full.toArray().at(i));
    }
}
} // namespace

class AgentCliTests : public QObject {
    Q_OBJECT

  private slots:
    void schemaAndCapabilityParity() {
        const auto caps = agentCapabilities();
        const auto schema = agentSchema()["operations"].toObject();
        const auto &registry = AgentRegistry::instance();
        QProcess cli;
        cli.start(cliPath(), {"--schema"});
        QVERIFY(cli.waitForFinished(30000));
        QCOMPARE(cli.exitCode(), 0);
        const auto published = QJsonDocument::fromJson(cli.readAllStandardOutput()).object();
        QCOMPARE(published["operations"].toObject(), schema);
        QCOMPARE(published["workspaceOperations"].toObject(),
                 agentSchema("workspace")["workspaceOperations"].toObject());
        QCOMPARE(registry.operations().size(), 113);
        QCOMPARE(caps.size(), 113);
        QCOMPARE(caps.keys(), schema.keys());
        QCOMPARE(caps.keys(), registry.operations().keys());
        QVERIFY(!registry.find("unknown.operation"));

        for (const auto &op : caps.keys()) {
            const auto def = schema[op].toObject();
            const auto *spec = registry.find(op);
            QVERIFY(spec && spec->handler);
            QCOMPARE(spec->name, op);
            QCOMPARE(spec->responseSchema, def["response"].toObject());
            QCOMPARE(spec->requestSchema, def["request"].toObject());
            QCOMPARE(spec->description, caps[op].toString());
            QCOMPARE(agentSchema(op)["definition"].toObject(), def);
            QCOMPARE(def["supportsPage"].toBool(),
                     def["request"].toObject()["properties"].toObject().contains("page"));
            try {
                spec->validate(def["example"].toObject());
            } catch (const Error &e) {
                QFAIL(e.what());
            }
            QCOMPARE(def["readOnly"].toBool(), agentOperationIsReadOnly(op));
            QVERIFY(def["request"].isObject());
            QVERIFY(def["response"].isObject());
            QVERIFY(def["example"].isObject());
            QCOMPARE(def["example"].toObject()["op"].toString(), op);
        }

        // Regression checks on previously broken examples.
        const auto createEx = schema["create"].toObject()["example"].toObject();
        QVERIFY(createEx["template"].toInt() >= 1);
        const auto usesEx = schema["uses"].toObject()["example"].toObject();
        QCOMPARE(usesEx["kind"].toString(), QString("classes"));
        QVERIFY(usesEx["id"].toInt() >= 1);
    }

    void registryDispatchAndReadBatch() {
        if (testRomPath().isEmpty() || testToolsPath().isEmpty())
            QSKIP("Private ROM and N64 tools required");
        try {
            CommandFixture f;
            const auto caps = f.call({{"op", "capabilities"}}).toObject()["operations"].toObject();
            const auto schema = f.call({{"op", "schema"}}).toObject()["operations"].toObject();
            QCOMPARE(caps, agentCapabilities());
            QCOMPARE(schema.keys(), caps.keys());
            QTemporaryDir temp;
            QVERIFY(temp.isValid());
            QVERIFY(f.project.rom().isVanillaRetail());
            QCOMPARE(f.project.rom().revision(), 0);
            // Keep the exact published relative paths, including the standalone save destination.
            const auto previous = QDir::currentPath();
            QVERIFY(QDir::setCurrent(temp.path()));
            const auto restoreDirectory = qScopeGuard([&] { QDir::setCurrent(previous); });
            QImage portrait(40, 48, QImage::Format_RGBA8888);
            portrait.fill(Qt::red);
            QVERIFY(portrait.save("portrait.png"));
            QImage frame(16, 16, QImage::Format_RGBA8888);
            frame.fill(Qt::blue);
            for (const auto file : {"hero.png", "hit_0.png", "partisan.png"})
                QVERIFY(frame.save(file));
            frame.fill(Qt::green);
            QVERIFY(frame.save("hit_1.png"));
            {
                QByteArray trk;
                trk.append("\x00\xFF\x51\x03\x07\xA1\x20", 7);
                trk.append("\x00\xC0\x30", 3); // GM 48 String Ensemble 1
                trk.append("\x00\x90\x3C\x64\x30\x80\x3C\x00", 8);
                trk.append("\x00\xFF\x2F\x00", 4);
                QByteArray mid("MThd", 4);
                const char hdr[] = {0, 0, 0, 6, 0, 0, 0, 1, 0, char(48)};
                mid.append(hdr, sizeof(hdr));
                mid.append("MTrk", 4);
                const quint32 len = quint32(trk.size());
                const char lbe[4] = {char((len >> 24) & 0xFF), char((len >> 16) & 0xFF),
                                     char((len >> 8) & 0xFF), char(len & 0xFF)};
                mid.append(lbe, 4);
                mid.append(trk);
                QFile mf("song.mid");
                QVERIFY(mf.open(QIODevice::WriteOnly));
                QCOMPARE(mf.write(mid), mid.size());
            }

            QSet<QString> executed;
            int readCount = 0, paged = 0;
            for (const auto &spec : AgentRegistry::instance().operations()) {
                const auto &name = spec.name;
                const auto request = schema[name].toObject()["example"].toObject();
                auto fixture = f;
                // Only these commands need a record created by an earlier command.
                if (name == "sprite.export")
                    fixture.call(publishedExample("sprite.import"));
                if (name == "delete")
                    QCOMPARE(fixture.call(publishedExample("create")), request["id"]);
                if (name == "patch.enable" || name == "patch.remove" || name == "patch.check")
                    QCOMPARE(fixture.call(publishedExample("patch.put")), request["id"]);
                if (name == "music.track.remove")
                    fixture.call(publishedExample("music.midi.set"));

                QCOMPARE(spec.eligibleForReadBatch(request), spec.readOnly());
                QJsonValue result;
                if (spec.readOnly()) {
                    ++readCount;
                    const auto row = fixture.run({request}, true).first().toObject();
                    QCOMPARE(row["op"].toString(), name);
                    QVERIFY2(row["ok"].toBool(), qPrintable(QJsonDocument(row).toJson()));
                    result = row.value("result");
                } else {
                    QVERIFY_THROWS_EXCEPTION(Error, fixture.run({request}, true));
                    result = fixture.call(request);
                }
                QVERIFY2(!result.isUndefined(), qPrintable(name));
                validateAgentValue(result, spec.responseSchema, name + ".response");
                if (spec.pagination.supportsPage()) {
                    validateAgentValue(result, spec.unpagedResponse, name + ".unpaged");
                    checkExamplePage(f, spec, result);
                    ++paged;
                }
                checkExampleResult(fixture, name, result);
                QVERIFY(!executed.contains(name));
                executed.insert(name);
            }
            QCOMPARE(executed.size(), 113);
            QCOMPARE(readCount, 75);
            QCOMPARE(paged, 37);
            qInfo() << executed.size() << "of 113 examples executed and validated," << paged
                    << "paged responses validated";
            for (const auto &[op, field] :
                 QList<QPair<QString, QString>>{{"artwork.export", "file"},
                                                {"sprite.export", "file"},
                                                {"mission.seed", "outputSave"},
                                                {"patch.check", "outputDirectory"},
                                                {"save.edit", "outputFile"},
                                                {"playtest.seed", "outputSave"},
                                                {"playtest.seed", "project64Exe"}}) {
                auto request = schema[op].toObject()["example"].toObject();
                request[field] = "blocked";
                QVERIFY(!AgentRegistry::instance().find(op)->eligibleForReadBatch(request));
                QVERIFY_THROWS_EXCEPTION(Error, f.run({request}, true));
            }
            QVERIFY(!f.edited);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void retailExampleRoundTrip() {
        if (testRomPath().isEmpty())
            QSKIP("Private test ROM required");
        try {
            CommandFixture f;
            const auto baseline = f.project.manifest();
            const auto loop = publishedExample("combat.loop");
            const auto initial = f.call(loop).toObject();
            QVERIFY(initial["editable"].toBool());
            QCOMPARE(initial["loop"], QJsonValue(false));
            auto change = publishedExample("combat.loop.set");
            change["loop"] = false;
            QCOMPARE(f.call(change).toObject(), initial);
            change["sequence"] = 5;
            QVERIFY(f.rejection(change).contains("Scripted"));
            QCOMPARE(f.project.manifest(), baseline);
            QVERIFY(!f.edited);

            auto conflict = publishedExample("combat.copy");
            conflict["attack"] = 2;
            QVERIFY(f.rejection(conflict).contains("exactly one"));
            const auto battlefield = publishedExample("battlefield");
            const auto original = f.call(battlefield).toObject();
            const auto edits =
                f.run({publishedExample("combat.loop.set"),
                       publishedExample("consumable.effect.set"), publishedExample("rules.set"),
                       publishedExample("campaign.map.set"), publishedExample("battlefield.set")});
            QVERIFY(f.edited);
            const QJsonArray reads{loop, publishedExample("consumables.effects"),
                                   publishedExample("rules"), publishedExample("campaign.map"),
                                   battlefield};
            const auto changed = f.run(reads);
            QCOMPARE(changed.at(0), edits.at(0));
            QCOMPARE(changed.at(0).toObject()["loop"], QJsonValue(true));
            QCOMPARE(
                changed.at(1).toArray().first().toObject()["model"].toObject()["magnitude"].toInt(),
                150);
            QCOMPARE(changed.at(2).toObject()["experienceScalePercent"].toInt(), 150);
            QCOMPARE(
                changed.at(3).toObject()["nodes"].toArray().first().toObject()["name"].toString(),
                "Winnea");
            QCOMPARE(changed.at(4), edits.at(4));
            QVERIFY(changed.at(4).toObject()["modelBytes"] != original["modelBytes"]);
            QTemporaryDir temp;
            QVERIFY(temp.isValid());
            const auto path = temp.filePath("examples.lcproject");
            f.project.saveArchive(path);
            CommandFixture reopened;
            reopened.project.applyManifest(Project::readProject(path));
            QCOMPARE(reopened.run(reads), changed);
            reopened.call({{"op", "battlefield.set"}, {"key", 1}, {"restore", true}});
            QCOMPARE(reopened.call(battlefield).toObject(), original);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void schemaValidationPrecedesExecution() {
        if (testRomPath().isEmpty())
            QSKIP("Private test ROM required");
        try {
            CommandFixture f;
            const auto baseline = f.project.manifest();
            auto reject = [&](const QJsonObject &request, const QString &field,
                              const QString &reason) {
                // The first request is schema-valid but cannot run. An error at index 2 proves
                // preflight.
                const QJsonObject first{{"op", "patch.remove"}, {"id", "missing_patch"}};
                try {
                    f.run({first, request});
                    QFAIL("Expected a schema error");
                } catch (const Error &e) {
                    const auto message = QString::fromUtf8(e.what());
                    QVERIFY2(message.contains("Command 2 (" + request["op"].toString() + ")") &&
                                 message.contains(field) && message.contains(reason),
                             qPrintable(message));
                }
                QCOMPARE(f.project.manifest(), baseline);
                QVERIFY(!f.edited);
            };
            reject({{"op", "set"}, {"table", "classes"}}, "set.ids", "missing");
            reject({{"op", "consumable.effect.set"},
                    {"id", 1},
                    {"model", QJsonObject{{"magnitude", 150}, {"amount", 2}}}},
                   "model.amount", "Unknown parameter");
            reject({{"op", "combat.loop.set"},
                    {"classId", 8},
                    {"side", "player"},
                    {"sequence", 22},
                    {"loop", "true"}},
                   "loop", "boolean");
            reject({{"op", "event.set"}, {"unlockNodeAfter", QJsonObject{{"row", 1}, {"node", 2}}}},
                   "unlockNodeAfter.row", "out of range");
            auto encounter = publishedExample("encounter.set");
            auto slot = encounter["poolSlot"].toObject();
            slot["pool"] = 0;
            encounter["poolSlot"] = slot;
            reject(encounter, "poolSlot.pool", "out of range");
            reject({{"op", "rename"}, {"kind", "classes"}, {"id", 1}, {"name", 42}}, "rename.name",
                   "string");
            reject({{"op", "attack.set"}, {"id", 1}, {"sharedName", 0}}, "sharedName", "boolean");
            reject({{"op", "records"}, {"table", "heroes"}}, "records.table", "one of");
            reject({{"op", "records"}, {"table", "items"}, {"ids", 1}}, "records.ids", "array");
            reject({{"op", "records"}, {"table", "items"}, {"ids", QJsonArray{1, "0xG"}}},
                   "records.ids[1]", "pattern");
            reject({{"op", "domain.set"}, {"name", "shops"}, {"value", false}}, "domain.set.value",
                   "object");
            reject({{"op", "attack.set"}, {"id", 1}, {"powerPercent", "0x3e9"}}, "powerPercent",
                   "0..1000");
            reject({{"op", "assembly"}, {"count", 1.25}}, "assembly.count", "integer");
            reject({{"op", "assembly"}, {"count", 0}}, "assembly.count", "1..4096");
            reject({{"op", "battlefield.set"}, {"addPeak", QJsonObject{{"x", "north"}, {"y", 0}}}},
                   "addPeak.x", "number");
            reject({{"op", "save.edit"}, {"edits", QJsonArray{QJsonObject{{"action", "unknown"}}}}},
                   "edits[0].action", "must be one of");
            reject({{"op", "routine.check"},
                    {"useProjectBuild", false},
                    {"entry", QJsonObject{{"symbol", "test"}}},
                    {"cases", QJsonArray{QJsonObject{{"name", "bad"}}}}},
                   "useProjectBuild", "must equal true");
            reject({{"op", "routine.check"},
                    {"candidateRom", "unused"},
                    {"entry", QJsonObject{{"symbol", "test"}}},
                    {"cases", QJsonArray{QJsonObject{{"name", "bad"}, {"bogus", false}}}}},
                   "cases[0].bogus", "Unknown parameter");
            reject(
                {{"op", "scene.set"}, {"setOperand", QJsonObject{{"command", 0}, {"operand", 0}}}},
                "setOperand.value", "missing");
            reject({{"op", "scenario.set"},
                    {"squads", QJsonArray{QJsonObject{{"row", 0}, {"typo", 1}}}}},
                   "squads[0].typo", "Unknown parameter");
            reject({{"op", "world.scenario.set"}, {"addTreasure", QJsonObject{{"unknown", true}}}},
                   "addTreasure.unknown", "anyOf");
            reject({{"op", "save.edit"},
                    {"edits", QJsonArray{QJsonObject{
                                  {"action", "createCharacter"}, {"classId", 1}, {"typo", 0}}}}},
                   "edits[0].typo", "oneOf");
            reject({{"op", "patch.check"},
                    {"id", "test"},
                    {"patch", QJsonObject{{"id", "test"}, {"language", "c"}}}},
                   "patch.check", "exactly one");
            reject({{"op", "routine.check"},
                    {"candidateRom", "unused"},
                    {"entry", QJsonObject{{"symbol", "test"}}},
                    {"cases", QJsonArray{QJsonObject{{"name", "bad"},
                                                     {"registers", QJsonObject{{"a0", false}}}}}}},
                   "cases[0].registers.a0", "oneOf");
            const auto reads = f.run({QJsonObject{{"op", "domains"}},
                                      QJsonObject{{"op", "records"}, {"table", false}},
                                      QJsonObject{{"op", "domains"}}},
                                     true);
            QCOMPARE(reads.at(0).toObject()["result"], reads.at(2).toObject()["result"]);
            const auto error = reads.at(1).toObject()["error"].toObject();
            QCOMPARE(error["schema"].toString(), QString("records"));
            QVERIFY(error["message"].toString().contains("Command 2 (records): records.table"));
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void extensionOptionsHexCapacity() {
        if (testRomPath().isEmpty() || testToolsPath().isEmpty())
            QSKIP("Private ROM and N64 tools required");
        try {
            CommandFixture f;
            const auto hex =
                f.call({{"op", "extension.options"}, {"requiredBytes", "0x1000"}}).toObject();
            const auto decimal =
                f.call({{"op", "extension.options"}, {"requiredBytes", 4096}}).toObject();
            QCOMPARE(hex["requiredBytes"].toInteger(), 4096);
            QVERIFY(hex["fitsExpansionPak"].isBool());
            QCOMPARE(hex["fitsExpansionPak"], decimal["fitsExpansionPak"]);
            QCOMPARE(hex["capacityCheck"], decimal["capacityCheck"]);
            QVERIFY(!f.edited);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void stagedOutputsAndProtectedInputs() {
        try {
            if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            CommandFixture f;
            const auto donor = dir.filePath("donor.sra");
            const auto projectPath = dir.filePath("input.json");
            const auto donorBytes = SaveDocument::newArmy(f.project).serialize();
            atomicWrite(donor, donorBytes);
            f.project.saveJsonFile(projectPath);
            const auto projectBytes = readFixture(projectPath);
            const QJsonObject icon{{"op", "artwork.export"}, {"kind", "icon"}, {"id", 1}};
            const auto png = f.call(icon).toObject()["base64"].toString();
            const auto sprite = f.call({{"op", "sprite.import"}, {"name", "Wave"}, {"base64", png}}).toObject();
            const QJsonObject frame{{"op", "sprite.export"}, {"id", sprite["id"]}};
            const QJsonObject seed{{"op", "mission.seed"}, {"choice", 0}};
            const QJsonObject save{{"op", "save.edit"}, {"file", donor}, {"edits", QJsonArray{}}};
            const QJsonObject play{{"op", "playtest.seed"}, {"choice", 0}, {"saveFile", donor}};
            const auto reads = f.run({icon, frame, seed, QJsonObject{{"op", "event.check"}, {"row", 4},
                                                                     {"diagnostics", false}}}, true);
            for (int i = 0; i < reads.size(); ++i) {
                const auto row = reads[i].toObject();
                QVERIFY2(row["ok"].toBool(), qPrintable(QJsonDocument(row).toJson()));
                if (i < 3)
                    QVERIFY(!row["result"].toObject()["base64"].toString().isEmpty());
            }
            QJsonArray writes;
            QStringList paths;
            for (auto command : {icon, frame, seed, save, play}) {
                const auto op = command["op"].toString();
                const QString field = op.endsWith(".export") ? "file" : op == "save.edit" ? "outputFile" : "outputSave";
                const auto path = dir.filePath(op + ".out");
                command[field] = path;
                paths << path;
                writes.append(command);
                QVERIFY_THROWS_EXCEPTION(Error, f.run({icon, command}, true));
                QVERIFY(!QFileInfo::exists(path));
                command[field] = projectPath;
                QVERIFY_THROWS_EXCEPTION(Error, f.run({command}, false, {projectPath}));
                command[field] = donor;
                QVERIFY_THROWS_EXCEPTION(Error, f.run({command, QJsonObject{{"op", "save.inspect"}, {"file", donor}}}));
                command[field] = testRomPath();
                QVERIFY(f.rejection(command).contains("protected"));
            }
            QCOMPARE(readFixture(projectPath), projectBytes);
            QCOMPARE(readFixture(donor), donorBytes);
    #ifdef Q_OS_WIN
            QCOMPARE(agentPathKey(donor.toUpper()), agentPathKey(donor));
    #endif
            auto overwrite = seed;
            overwrite["outputSave"] = donor;
            const QJsonObject setup{{"op", "campaign.setup.set"}, {"initialize", true},
                {"armies", QJsonArray{QJsonObject{{"id", 0}, {"name", "Army"}, {"saveFile", donor}}}}};
            QVERIFY_THROWS_EXCEPTION(Error, f.run({overwrite, setup}));
            auto failing = writes;
            failing.prepend(QJsonObject{{"op", "rules.set"}, {"experienceScalePercent", 140}});
            failing.append(QJsonObject{{"op", "changes"}});
            failing.append(QJsonObject{{"op", "bad.final.command"}});
            const auto before = f.project.manifest();
            f.edited = false;
            atomicWrite(paths.first(), "preserve");
            QVERIFY_THROWS_EXCEPTION(Error, f.run(failing));
            QVERIFY(!f.edited);
            QCOMPARE(f.project.manifest(), before);
            QCOMPARE(readFixture(paths.first()), QByteArray("preserve"));
            for (const auto &path : paths.mid(1))
                QVERIFY(!QFileInfo::exists(path));
            const auto newPng = dir.filePath("staged.png");
            auto staged = writes.at(0).toObject();
            staged["file"] = newPng;
            const auto imported = f.run({staged, QJsonObject{{"op", "sprite.import"}, {"name", "Staged"}, {"file", newPng}}});
            QVERIFY(!imported.last().toObject()["id"].toString().isEmpty());
            QJsonObject cannotWrite = seed;
            cannotWrite["outputSave"] = dir.filePath("missing-parent/file.sra");
            atomicWrite(dir.filePath("missing-parent"), "regular file");
            QVERIFY_THROWS_EXCEPTION(Error, f.run({writes.at(0), cannotWrite}));
            QCOMPARE(readFixture(paths.first()), QByteArray("preserve"));
            const auto results = f.run(writes);
            for (int i = 0; i < paths.size(); ++i) {
                const auto row = results.at(i).toObject();
                const auto binary = row.contains("save") ? row["save"].toObject() : row;
                const auto expected = QByteArray::fromBase64(binary["base64"].toString().toLatin1());
                QVERIFY(!expected.isEmpty());
                QCOMPARE(readFixture(paths.at(i)), expected);
            }
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }

    void workspaceOperationContracts() {
        const auto schemas = agentSchema("workspace")["workspaceOperations"].toObject();
        const auto &registry = workspaceOperations();
        QCOMPARE(schemas.size(), 27);
        QCOMPARE(schemas.keys(), registry.keys());
        QVERIFY(!schemas.contains("setValue"));
        QSet<WorkspaceOp> actions;
        for (const auto &name : schemas.keys()) {
            const auto schema = schemas[name].toObject();
            QCOMPARE(schema, agentSchema("workspace." + name)["definition"].toObject());
            QCOMPARE(schema["properties"].toObject()["op"].toObject()["const"].toString(), name);
            actions.insert(registry.value(name).op);
            QVERIFY_THROWS_EXCEPTION(Error, validateAgentRequest(
                {{"op", name}, {"unsupported", true}}, schema, name));
        }
        QCOMPARE(actions.size(), 27);
        for (const auto op : {"set", "menuItems", "focus", "key", "pointer", "wheel", "drop",
                              "transfer", "clipboard", "file", "reject"})
            QVERIFY(schemas.contains(op));
        auto validate = [&](const QJsonObject &request) {
            const auto name = request["op"].toString();
            validateAgentRequest(request, schemas[name].toObject(), name);
        };
        validate({{"op", "set"}, {"value", 42}, {"autoAdvance", false}, {"commit", false}, {"readBack", true}});
        validate({{"op", "image"}, {"path", "example.png"}});
        validate({{"op", "activate"}, {"count", 3}});
        QVERIFY_THROWS_EXCEPTION(Error, validate({{"op", "activate"}, {"count", 0}}));
        QVERIFY_THROWS_EXCEPTION(Error, validate({{"op", "inspect"}, {"count", 3}}));
    }

    void workspaceDraftExportAndSelection() {
        if (testRomPath().isEmpty() || testToolsPath().isEmpty()) QSKIP("Private ROM and tools required");
        QTemporaryDir dir(exportTestTemplate());
        QVERIFY(dir.isValid());
        CommandFixture f;
        f.project.loadScenePrograms();
        auto scenes = *f.project.scenePrograms();
        const auto id = scenes.createScene("Guarded selection", 0x1fa8bf4 - 0x594284, true);
        auto program = scenes.program(id);
        const int at = SceneActions::positions(program).last().command;
        program = SceneActions::insert(program, at, 7);
        program = SceneActions::insert(program, at, 0xe);
        scenes.replace(id, program.source);
        f.project.setScenePrograms(scenes.json());
        const auto path = dir.filePath("draft.lcproject");
        f.project.saveArchive(path);
        const auto output = dir.filePath(QFileInfo(testRomPath()).fileName());
        const auto blocked = dir.filePath("blocked.v64");
        const auto navigate = [](QString editor, int id, QString key = {}, int child = -1) {
            return QJsonObject{{"op", "navigate"}, {"location", QJsonObject{
                {"editor", editor}, {"id", id}, {"key", key}, {"child", child}}}};
        };
        const QJsonObject inspect{{"op", "inspect"}};
        const QJsonArray commands{
            navigate("consumableEffects", 2), inspect,
            QJsonObject{{"op", "set"}, {"name", "consumablesAdvanced"}, {"value", true}},
            QJsonObject{{"op", "set"}, {"name", "effectMinimum"}, {"value", 142}, {"commit", false}},
            QJsonObject{{"op", "export"}, {"path", output}},
            navigate("effectLibrary", 2), inspect,
            navigate("story-event", 4), inspect,
            navigate("story-event", 4, "missing_rule"),
            navigate("scene", -1, id.authoredId, int(program.commands[at].word)), inspect,
            QJsonObject{{"op", "set"}, {"name", "sceneActionField0"}, {"value", "-"}, {"commit", false}},
            inspect, navigate("scene", 22),
            QJsonObject{{"op", "select"}, {"name", "sceneActionList"}, {"row", 0}},
            QJsonObject{{"op", "set"}, {"name", "scenePosition"}, {"value", 25}},
            QJsonObject{{"op", "export"}, {"path", blocked}}, inspect};
        QProcess cli;
        cli.start(cliPath(), {"--rom", testRomPath(), "--project", path, "--tools", testToolsPath(),
                              "--library", QStringLiteral(LORDLY_SOURCE_DIR),
                              "--settings-dir", dir.filePath("settings"), "--workspace", "-"});
        for (const auto &command : commands)
            cli.write(QJsonDocument(command.toObject()).toJson(QJsonDocument::Compact) + '\n');
        cli.closeWriteChannel();
        QVERIFY(cli.waitForFinished(180000));
        const auto lines = cli.readAllStandardOutput().trimmed().split('\n');
        QCOMPARE(lines.size(), commands.size() + 1);
        auto reply = [&](int index) { return QJsonDocument::fromJson(lines.at(index + 1)).object(); };
        auto selection = [&](int index) { return reply(index)["result"].toObject()["selection"].toObject(); };
        for (int i = 0; i < commands.size(); ++i) {
            const bool rejected = i == 9 || (i >= 14 && i <= 17);
            QVERIFY2(reply(i)["ok"].toBool() != rejected, lines.at(i + 1).constData());
            if (rejected)
                QVERIFY(!reply(i)["error"].toString().isEmpty());
        }
        QCOMPARE(selection(1)["editor"].toString(), QString("consumableEffects"));
        QCOMPARE(selection(1)["id"].toInt(), 2);
        QCOMPARE(selection(6)["editor"].toString(), QString("effectLibrary"));
        QCOMPARE(selection(6)["id"].toInt(), 2);
        QCOMPARE(selection(8)["row"].toInt(), 4);
        QVERIFY(selection(8)["triggerIndex"].toInt(-1) >= 0);
        QVERIFY(selection(8)["rulePath"].isArray());
        QCOMPARE(selection(11)["authoredId"].toString(), id.authoredId);
        QCOMPARE(selection(11)["command"].toInt(), at);
        QVERIFY(selection(11)["action"].toInt(-1) >= 0);
        QVERIFY(selection(11)["position"].isDouble());
        QVERIFY(!selection(13)["canChange"].toBool(true));
        QCOMPARE(selection(18), selection(13));
        QVERIFY(!QFileInfo::exists(blocked));
        const auto effects = ConsumableEffects::load(Rom::open(output));
        QCOMPARE(effects.models()["healSeed"].toObject()["magnitude"].toInt(), 142);
    }

    void workspaceAndCommandInputGuards() {
        if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        CommandFixture f;
        const auto project = dir.filePath("project.json");
        f.project.saveJsonFile(project);
        const auto original = readFixture(project);
        const auto cli = QDir(QCoreApplication::applicationDirPath()).filePath("LordlyCaliber-cli.exe");
        const QStringList args{"--rom", testRomPath(), "--project", dir.path(),
                               "--library", QStringLiteral(LORDLY_SOURCE_DIR),
                               "--settings-dir", dir.filePath("settings")};
        QProcess workspace;
        workspace.start(cli, args + QStringList{"--workspace", "-"});
        for (const auto field : {"file", "path"}) {
            const auto cmd = QJsonObject{{"op", "image"}, {field, project}};
            workspace.write(QJsonDocument(cmd).toJson(QJsonDocument::Compact) + '\n');
        }
        workspace.closeWriteChannel();
        QVERIFY(workspace.waitForFinished(90000));
        const auto rows = workspace.readAllStandardOutput().trimmed().split('\n');
        QCOMPARE(rows.size(), 3);
        for (int i = 1; i < 3; ++i)
            QVERIFY2(QJsonDocument::fromJson(rows.at(i)).object()["error"].toString().contains("protected"),
                     rows.at(i).constData());
        QCOMPARE(readFixture(project), original);
        for (const bool edit : {false, true}) {
            const auto target = edit ? dir.filePath("pending.sra") : project;
            QJsonArray batch{QJsonObject{{"op", "mission.seed"}, {"choice", 0}, {"outputSave", target}}};
            if (edit)
                batch.append(QJsonObject{{"op", "rules.set"}, {"experienceScalePercent", 155}});
            QProcess process;
            process.start(cli, args + QStringList{"--commands", "-"});
            process.write(QJsonDocument(batch).toJson());
            process.closeWriteChannel();
            QVERIFY(process.waitForFinished(90000));
            QCOMPARE(process.exitCode(), 1);
            QCOMPARE(readFixture(project), original);
            if (edit)
                QVERIFY(!QFileInfo::exists(target));
        }
    }

    void campaignInitializationAndSlotSelection() {
        try {
            if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
            CommandFixture f;
            auto &p = f.project;
            p.loadScenarios();
            p.loadSceneEvents();
            const auto before = p.manifest();
            QVERIFY(f.rejection({{"op", "campaign.setup.set"}, {"goth", 5000}}).contains("initialize: true"));
            QCOMPARE(p.manifest(), before);
            const auto defaults = f.call({{"op", "campaign.setup"}, {"includeSaveBytes", false}})
                                      .toObject()["defaults"].toObject();
            QVERIFY(!defaults["armies"].toArray().first().toObject().contains("save"));
            auto save = SaveDocument::newArmy(p);
            auto bytes = save.serialize();
            save.apply(save.planEdit(SaveTable::Characters, 1, "name", "Second"), true);
            const int second = lc_save_record_offset(1, 0);
            bytes.replace(second, LC_SAVE_NORMAL_BYTES,
                          save.serialize().mid(lc_save_record_offset(0, 0), LC_SAVE_NORMAL_BYTES));
            QVERIFY(lc_save_record_seal(reinterpret_cast<unsigned char *>(bytes.data() + second),
                                        LC_SAVE_NORMAL_BYTES, 1, 0));
            QTemporaryDir dir;
            const auto file = dir.filePath("armies.sra");
            atomicWrite(file, bytes);
            QJsonObject army{{"id", 0}, {"name", "Selected"}, {"slot", 1}, {"saveFile", file}};
            const auto init = f.call({{"op", "campaign.setup.set"}, {"initialize", true},
                                      {"armies", QJsonArray{army}}, {"excludedBattlefields", QJsonArray{1, 2}}}).toObject();
            QCOMPARE(init["excludedBattlefields"].toArray(), (QJsonArray{1, 2}));
            QVERIFY(!init["armies"].toArray().first().toObject().contains("save"));
            const auto settings = NewCampaign::settings(*p.sceneEvents());
            const auto selected = NewCampaign::armyBytes(settings, 0);
            QCOMPARE(NewCampaign::armyMemory(p, selected), NewCampaign::armyMemory(p, save.serialize()));
            QCOMPARE(readFixture(file), bytes);
            const auto configured = f.call({{"op", "campaign.setup.set"}, {"clearWorldMap", true}}).toObject();
            QCOMPARE(p.campaignMap()->position(2).x(), 0);
            QCOMPARE(configured["excludedBattlefields"].toArray(), (QJsonArray{1, 2}));
            f.call({{"op", "campaign.setup.set"}, {"keepScenarioMaps", false}});
            QVERIFY(!NewCampaign::includesBattlefield(*p.sceneEvents(), 3));
            f.call({{"op", "campaign.setup.set"}, {"keepScenarioMaps", true}});
            QVERIFY(NewCampaign::includesBattlefield(*p.sceneEvents(), 3));
            f.call({{"op", "campaign.map.set"}, {"node", QJsonObject{{"id", 2}, {"x", 100}, {"y", 90}}}});
            f.call({{"op", "campaign.setup.set"}, {"goth", 5000}});
            QCOMPARE(p.campaignMap()->position(2), QPoint(100, 90));
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }

    void consumableModelsAndStructuredBounds() {
        try {
            if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
            CommandFixture f;
            const auto schema = agentSchema()["operations"].toObject();
            const auto leaf = f.call(schema["consumable.effect.set"].toObject()["example"].toObject()).toObject();
            QCOMPARE(leaf["modelKey"].toString(), "healLeaf");
            QCOMPARE(leaf["model"].toObject()["magnitude"].toInt(), 150);
            const QJsonObject range{{"minimum", 3}, {"maximum", 7}};
            const auto boost = f.call({{"op", "consumable.effect.set"}, {"id", 16}, {"model", range}}).toObject();
            QCOMPARE(boost["modelKey"].toString(), "sharedStatBoosters11To16");
            QCOMPARE(boost["sharedItemIds"].toArray(), (QJsonArray{11, 12, 13, 14, 15, 16}));
            const auto read = f.call({{"op", "consumables.effects"}, {"ids", QJsonArray{1, 11, 16}}}).toArray();
            QCOMPARE(read.at(0).toObject(), leaf);
            QCOMPARE(read.at(1).toObject()["model"].toObject(), range);
            QCOMPARE(read.at(2).toObject(), boost);
            QVERIFY(!f.rejection({{"op", "consumable.effect.set"}, {"id", 1}, {"model", range}}).isEmpty());
            const auto attackId = f.call({{"op", "create"}, {"kind", "attacks"}, {"name", "Edge"}}).toInt();
            QCOMPARE(attackId, AttackData::retailCount);
            const auto attacks = f.call({{"op", "attacks"}, {"ids", QJsonArray{attackId - 1, attackId}}}).toArray();
            QVERIFY(!attacks.at(0).toObject()["custom"].toBool() && attacks.at(1).toObject()["custom"].toBool());
            for (auto bound : QList<QPair<QString, int>>{{"powerPercent", 1000}, {"condition", 2},
                                                           {"afterEffect", 2}, {"afterBasis", 3}}) {
                QJsonObject edit{{"op", "attack.set"}, {"id", attackId}, {bound.first, bound.second}};
                QCOMPARE(f.call(edit).toObject()[bound.first].toInt(), bound.second);
                edit[bound.first] = bound.second + 1;
                QVERIFY(f.rejection(edit).contains(bound.first + " out of range"));
            }
            f.call({{"op", "rules.set"}, {"experienceScalePercent", 300},
                    {"leaderAffinity", QJsonObject{{"leader", 1}, {"group", 0}, {"strength", -100}}}});
            QVERIFY(f.rejection({{"op", "rules.set"}, {"experienceScalePercent", 301}}).contains("0..300"));
            for (int strength : {-101, 101}) {
                const QJsonObject cell{{"leader", 1}, {"group", 0}, {"strength", strength}};
                QVERIFY(f.rejection({{"op", "rules.set"}, {"leaderAffinity", cell}}).contains("-100..100"));
            }
            QVERIFY(f.rejection({{"op", "create"}, {"kind", "classes"}, {"template", 0},
                                 {"name", "Invalid"}}).contains("template out of range"));
            for (int location : {0, 41})
                QVERIFY(f.rejection({{"op", "event.set"}, {"createMission", QJsonObject{
                        {"location", location}, {"scenarioKey", 1}, {"name", "Mission"},
                        {"openingScene", 12}, {"victoryScene", 12}}}})
                            .contains("1..40"));
            for (const auto key : {"promotable", "familyId", "gates", "compatibilityMask", "equipmentSetListed"})
                QVERIFY(f.rejection({{"op", "promotion.set"}, {key, true}}).contains("classId"));
            f.call({{"op", "promotion.set"}, {"classId", 6}, {"promotable", false}});
            const auto enabled = f.call({{"op", "promotion.set"}, {"classId", 6}, {"promotable", true}});
            QVERIFY(enabled.toObject()["class"].toObject()["promotable"].toBool());
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }

    void campaignWorldAndDeploymentReadback() {
        try {
            if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
            CommandFixture f;
            auto &p = f.project;
            const auto bounds = f.call({{"op", "battlefield"}, {"key", 1}}).toObject()["worldBounds"].toObject();
            const auto x = bounds["x"].toDouble() + bounds["width"].toDouble() * 0.5;
            const auto z = bounds["y"].toDouble() + bounds["height"].toDouble() * 0.5;
            for (const auto &stroke : {QJsonArray{x, z}, QJsonArray{QJsonObject{{"x", x}, {"y", z}}},
                                       QJsonArray{QJsonObject{{"x", x}, {"z", z}}}}) {
                const QJsonObject paint{{"terrain", 2}, {"stroke", stroke}};
                QVERIFY(f.call({{"op", "battlefield.set"}, {"key", 1}, {"paint", paint}}).isObject());
            }
            QVERIFY(f.rejection({{"op", "battlefield.set"}, {"key", 1},
                                 {"addPeak", QJsonObject{{"x", x}}}}).contains("requires y"));
            const auto scenario = f.call({{"op", "scenario.set"}, {"key", 1},
                {"squad", QJsonObject{{"row", 0}, {"allied", true}, {"x", 93}, {"z", 127}}}}).toObject();
            const auto squad = scenario["squads"].toArray().first().toObject();
            QVERIFY(squad["allied"].toBool());
            QCOMPARE(squad["x"].toInt(), 93);
            QCOMPARE(squad["z"].toInt(), 127);
            const auto initial = f.call({{"op", "world.scenario"}, {"key", 1}}).toObject();
            for (int raw : {0x2002, 2, 0x2012}) {
                QJsonObject command{{"op", "world.scenario.set"}, {"key", 1}, {"addTreasure", false},
                    {"siteAllegiance", QJsonObject{{"row", 0}, {"allegianceRaw", raw}}}};
                auto state = f.call(command).toObject();
                QCOMPARE(state["treasures"], initial["treasures"]);
                const auto site = state["sites"].toArray().first().toObject();
                QCOMPARE(site["allegianceRaw"].toInt(), raw);
                command["siteAllegiance"] = QJsonObject{{"row", 0}, {"allegiance", site["allegiance"]}};
                state = f.call(command).toObject();
                QCOMPARE(state["sites"].toArray().first().toObject()["allegianceRaw"].toInt(), raw);
            }
            f.call({{"op", "world.town.set"}, {"id", 1}, {"name", "Waveport"}, {"objective", false}, {"shopId", 0}});
            const int shop = f.call({{"op", "create"}, {"kind", "shops"}}).toInt();
            const auto assigned = f.call({{"op", "shop.set"}, {"id", shop}, {"assignTownId", 1}}).toObject();
            QVERIFY(assigned["locations"].toArray().contains("Waveport"));
            QVERIFY(f.rejection({{"op", "world.town.set"}, {"id", 1}, {"shopId", p.shops()->size()}})
                        .contains("shopId out of range"));
            f.call({{"op", "world.town.set"}, {"id", 1}, {"shopId", 0}});
            QVERIFY(f.call({{"op", "shops"}, {"ids", QJsonArray{shop}}}).toArray().first()
                        .toObject()["locations"].toArray().isEmpty());
            f.call({{"op", "campaign.map.set"}, {"clear", true},
                    {"node", QJsonObject{{"id", 2}, {"x", 120}, {"y", 100}, {"description", "New harbor"}}}});
            QCOMPARE(p.campaignMap()->position(3).x(), 0);
            QCOMPARE(p.campaignMap()->position(2), QPoint(120, 100));
            QCOMPARE(f.call({{"op", "text"}, {"locationNode", 2}}).toString(), "New harbor");
            f.call({{"op", "campaign.map.set"}, {"node", QJsonObject{{"id", 2}, {"clear", true}}}});
            QCOMPARE(p.campaignMap()->position(2).x(), 0);
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }

    void lifecycleAndEditConflicts() {
        try {
            if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
            CommandFixture f;
            for (const QString kind : {"encounterPools", "categoryIcons", "shops", "attacks"}) {
                const int id = f.call({{"op", "create"}, {"kind", kind}, {"name", "Wave"}}).toInt(-1);
                QVERIFY(id > 0);
                QVERIFY(f.call({{"op", "delete"}, {"kind", kind}, {"id", id}}).toBool());
                if (kind == "categoryIcons")
                    QVERIFY(!f.project.categoryIcons()->iconIds().contains(id));
                else
                    QVERIFY(f.project.contentDeleted(kind == "encounterPools" ? QString("pools") : kind, id));
                QVERIFY(f.rejection({{"op", "restore"}, {"kind", kind}, {"id", id}}).contains("cannot be recovered"));
            }
            const auto before = f.project.manifest();
            QVERIFY(f.rejection({{"op", "dialogue.set"}, {"archive", 5}, {"restoreEntry", 0},
                                 {"append", QJsonObject{{"source", "Text"}}}}).contains("exactly one"));
            QVERIFY(f.rejection({{"op", "dialogue.set"}, {"archive", 5}, {"restoreEntry", 0},
                                 {"entry", 0}, {"source", "Text"}}).contains("exactly one"));
            QVERIFY(f.rejection({{"op", "scene.set"}, {"selector", 22}, {"restore", true},
                                 {"removeCommand", 0}}).contains("restore"));
            QVERIFY(f.rejection({{"op", "scene.set"}, {"selector", 22}, {"insertAction",
                    QJsonObject{{"before", 0}, {"kind", "dialogue"}, {"entry", 1}, {"text", "Hello"}}}})
                        .contains("inline"));
            QCOMPARE(f.project.manifest(), before);
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }

    void saveSlotAndTableContracts() {
        try {
            if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
            CommandFixture f;
            auto edit = [](const QJsonObject &action) {
                return QJsonObject{{"op", "save.edit"}, {"newArmy", true}, {"edits", QJsonArray{action}}};
            };
            for (const QString action : {"setSquad", "toReserve"}) {
                const QString field = action == "setSquad" ? "leader" : "member";
                for (int id : {0, 5, 42}) {
                    const auto error = f.rejection(edit({{"action", action}, {"squad", 0}, {field, id}}));
                    QVERIFY(error.contains("1..4") && error.contains("squad slot") && error.contains("character ID"));
                }
            }
            for (const QString table : {"characters", "consumables", "equipment", "units", "squads", "legions"}) {
                const auto error = f.rejection(edit({{"action", "setTableValue"}, {"table", table},
                                                     {"values", QJsonObject{}}}));
                QVERIFY(error.contains("row") || error.contains("Unknown save table"));
            }
            QVERIFY(f.call(edit({{"action", "setTableValue"}, {"table", "game"},
                                {"values", QJsonObject{{"goth", 100}}}})).isObject());
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }

    void simulationInputsAndReadback() {
        try {
            if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
            CommandFixture f;
            const auto route = f.call({{"op", "route.check"}, {"classes", QJsonArray{6}}}).toObject();
            QCOMPARE(route["movementType"].toInt(), 2);
            QCOMPARE(route["behaviorName"].toString(), "Plain");
            for (const QString key : {"bad", "-1", "768"})
                QVERIFY(f.rejection({{"op", "scene.check"}, {"selector", 12}, {"storyFlags", QJsonObject{{key, true}}}})
                            .contains("storyFlags"));
            f.project.loadAttacks();
            auto attacks = *f.project.attacks();
            auto attack = attacks.entry(55);
            const auto inherited = f.call({{"op", "effect.check"}, {"attack", 55}, {"maxFrames", 1}}).toObject();
            const int overrideId = inherited["effect"].toInt() == 1 ? 2 : 1;
            attack.visual.nativeEffect = overrideId;
            attacks.set(55, attack);
            f.project.setAttacks(attacks.json());
            QCOMPARE(f.call({{"op", "effect.check"}, {"attack", 55}, {"maxFrames", 1}})
                         .toObject()["effect"].toInt(), overrideId);
            QCOMPARE(f.call({{"op", "effect.check"}, {"attack", 55}, {"effect", 3}, {"maxFrames", 1}})
                         .toObject()["effect"].toInt(), 3);
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }

    void pagingAndShorterRom() {
        try {
            if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
            CommandFixture f;
            const auto schema = agentSchema()["operations"].toObject();
            for (const auto key : {"bytes", "asset", "lzss", "rom.map", "rom.diff", "catalog", "text", "find"})
                QVERIFY(schema[key].toObject()["supportsPage"].toBool());
            const QJsonObject page{{"start", 1}, {"limit", 2}};
            const auto &rom = f.project.runtimeRom().bytes();
            QJsonObject bytes{{"op", "bytes"}, {"offset", 0}, {"size", 2048}, {"rowOffset", 8}, {"count", 3}};
            const auto slice = f.call(bytes).toObject()["rows"].toArray();
            QCOMPARE(slice.size(), 3);
            QCOMPARE(slice.first().toObject()["offset"].toInt(), 8);
            QCOMPARE(slice.last().toObject()["hex"].toString().toLatin1(), rom.mid(10, 1).toHex());
            bytes.remove("count");
            bytes["page"] = QJsonObject{{"start", 1500}, {"limit", 1}};
            const auto late = f.call(bytes).toObject();
            QCOMPARE(late["total"].toInt(), 2040);
            QCOMPARE(late["items"].toArray().first().toObject()["offset"].toInt(), 1508);
            for (auto pair : QList<QPair<QString, QString>>{{"owned", "ownedSpans"}, {"lha", "lhaArchives"},
                                                              {"free", "freePaddingRuns"}}) {
                QJsonObject command{{"op", "rom.map"}, {"filter", pair.first}};
                const auto all = f.call(command).toObject()[pair.second].toArray();
                QVERIFY(!all.isEmpty());
                command["page"] = page;
                const auto window = f.call(command).toObject();
                QCOMPARE(window["total"].toInt(), all.size());
                QCOMPARE(window["items"], window[pair.second]);
                if (all.size() > 1)
                    QCOMPARE(window["items"].toArray().first(), all.at(1));
            }
            const auto asset = f.call({{"op", "assets"}}).toArray().first().toObject();
            const auto header = asset["headerSize"].toInteger();
            QVERIFY(header > 0);
            const auto offset = asset["offset"].toInteger();
            const auto last = offset + header + asset["storedSize"].toInteger() - 1;
            const auto coverage = f.call({{"op", "rom.map"}, {"filter", "lha"}, {"offset", last}, {"size", 1}}).toObject();
            QCOMPARE(coverage["lhaArchives"].toArray().first().toObject()["offset"].toInteger(), offset);
            for (const QJsonObject &cmd : {
                     QJsonObject{{"op", "asset"}, {"offset", offset}, {"page", page}},
                     QJsonObject{{"op", "lzss"}, {"offset", 0x23cdece}, {"page", page}},
                     QJsonObject{{"op", "catalog"}, {"namesOnly", true}, {"page", page}},
                     QJsonObject{{"op", "catalog"}, {"name", "CLASS_NAMES"}, {"page", page}},
                     QJsonObject{{"op", "text"}, {"bank", "locations"}, {"page", page}},
                     QJsonObject{{"op", "find"}, {"path", "game/accepted/rom-owners.json"},
                                 {"query", "name"}, {"page", QJsonObject{{"start", 501}, {"limit", 2}}}}}) {
                const auto window = f.call(cmd).toObject();
                QVERIFY2(window["items"].toArray().size() == 2, qPrintable(QJsonDocument(cmd).toJson()));
                QVERIFY(window["total"].toInt() > window["start"].toInt());
            }
            QTemporaryDir dir;
            const auto path = dir.filePath("short.z64");
            auto shortened = rom.chopped(16);
            for (int i = 0; i < 300; ++i)
                shortened[0x2000 + 2 * i] ^= 1;
            atomicWrite(path, shortened);
            const auto diff = f.call({{"op", "rom.diff"}, {"candidateRom", path},
                                      {"page", QJsonObject{{"start", 300}, {"limit", 1}}}}).toObject();
            QCOMPARE(diff["total"].toInt(), 301);
            QCOMPARE(diff["changedBytes"].toInt(), 316);
            const auto tail = diff["items"].toArray().first().toObject();
            QVERIFY(tail["removedTail"].toBool());
            QCOMPARE(tail["beforeHex"].toString().toLatin1(), rom.right(16).toHex());
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }

    void sharedMemberRetailProofs() {
        if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
        const auto rom = Rom::open(testRomPath());
        const auto owners = agent_knowledge::json(QDir(QStringLiteral(LORDLY_SOURCE_DIR)),
                                                  "game/accepted/rom-owners.json");
        int checked = 0;
        for (const auto &v : owners["sources"].toArray()) {
            const auto tu = v.toObject();
            const auto targets = tu["targets"].toArray();
            if (targets.size() < 2)
                continue;
            for (const auto &name : targets) {
                const auto member = verifiedTuMember(name.toString());
                const auto ranges = tu["targetRanges"].toObject()[name.toString()].toArray();
                QCOMPARE(member.start, ranges.first().toObject()["start"].toInteger());
                QCOMPARE(member.address, ranges.first().toObject()["address"].toInteger());
                qint64 size = 0;
                for (const auto &r : ranges)
                    size += r.toObject()["size"].toInteger();
                for (const auto &m : tu["members"].toArray()) {
                    const auto functions = m.toObject()["functions"].toArray();
                    if (m.toObject()["symbol"] == name && functions.size() > 1)
                        size = functions.first().toObject()["bytes"].toInteger();
                }
                QCOMPARE(member.size, size);
                QCOMPARE(member.digest, sha256(rom.bytes().mid(member.start, member.size)));
                ++checked;
            }
        }
        QCOMPARE(checked, 4319);
        const auto local = verifiedTuMember("func_0003f758");
        QCOMPARE(local.bindings.value("func_0003F94C"), local.address + 500);
        QCOMPARE(verifiedTuMember("battle_effect_draw_all").bindings.value("D_801E659C"), 0x801e659cu);
    }

    void shiftableProjectExports() {
        if (testRomPath().isEmpty() || testToolsPath().isEmpty()) QSKIP("Private ROM and tools required");
        const QString unit = "src/overlays/descriptor_00/battle_background_selection_and_loading.c";
        const auto source = readFixture(":/game/accepted/library/" + unit);
        const auto digest = QString::fromLatin1(sha256(source));
        const auto body = QString("{ volatile int x = 1; ") + QString("x += 3; ").repeated(94) + "return source; }";
        const QJsonObject routine{{"op", "routine.check"}, {"entry", QJsonObject{{"symbol", "func_00067570"}}},
            {"placements", QJsonArray{"descriptor 0"}},
            {"watchpoints", QJsonArray{QJsonObject{{"address", "0x801982d0"}}}},
            {"cases", QJsonArray{QJsonObject{{"name", "two groups of four by three rows"},
                {"registers", QJsonObject{{"a0", 1}, {"a1", "0x80024000"}}},
                {"memory", QJsonArray{QJsonObject{{"address", "0x80024000"}, {"hex", "0000000000050003"}}}},
                {"expectOriginal", QJsonObject{{"v0", 48}}}, {"expectCandidate", QJsonObject{{"v0", 48}}}}}}};
        for (bool whole : {true, false}) {
            CommandFixture f;
            QTemporaryDir dir(exportTestTemplate());
            QVERIFY(dir.isValid());
            const auto output = dir.filePath(QFileInfo(testRomPath()).fileName());
            const auto project = dir.filePath("growth.lcproject");
            QJsonObject patch{{"id", "grow"}, {"language", "c"}, {"expectedSourceSha256", digest}};
            if (whole) {
                patch["unit"] = unit;
                patch["sourceFile"] = dir.filePath("grow.c");
                atomicWrite(patch["sourceFile"].toString(), source +
                    "\nconst unsigned int test_rows[128] = {1,2,3};\nunsigned int read_row(unsigned int n) { return test_rows[n & 127]; }\n");
                f.call(publishedExample("set"));
            } else {
                patch["target"] = "func_00066e10";
                patch["shiftable"] = true;
                patch["source"] = body;
            }
            QCOMPARE(f.call({{"op", "patch.put"}, {"patch", patch}}).toString(), "grow");
            const auto stored = f.call({{"op", "patches"}}).toArray().first().toObject();
            QVERIFY(!stored.contains("bindings") && !stored.contains("offset") && !stored.contains("sourceFile"));
            const auto check = f.call({{"op", "patch.check"}, {"id", "grow"}}).toObject();
            QVERIFY2(check["preflightPassed"].toBool(), QJsonDocument(check).toJson().constData());
            validateAgentValue(check, AgentRegistry::instance().find("patch.check")->responseSchema, "check");
            QCOMPARE(check["scope"].toString(), "ovl_00");
            QCOMPARE(check["linkMode"].toString(), "full-relink");
            QVERIFY(check["relocatedToTail"].toBool());
            QVERIFY(!check["requiresExpansionPak"].toBool());
            QCOMPARE(check["overlayDescriptor"].toString().size(), 80);
            f.project.saveArchive(project);
            QProcess cli;
            cli.start(cliPath(), {"--rom", testRomPath(), "--project", project, "--tools", testToolsPath(),
                                  "--library", QStringLiteral(LORDLY_SOURCE_DIR), "--output", output, "--build-plan"});
            QVERIFY(cli.waitForFinished(180000));
            QVERIFY2(cli.exitCode() == 0, cli.readAllStandardError().constData());
            const auto report = QJsonDocument::fromJson(cli.readAllStandardOutput()).object();
            QCOMPARE(report["layoutFile"].toString(), output + ".layout.json");
            QVERIFY(!report["requiresExpansionPak"].toBool());
            QVERIFY(!report["shiftedScopes"].toArray().isEmpty());
            const auto telemetry = report["buildTelemetry"].toObject();
            QVERIFY(telemetry["shiftedScopeCount"].toInt() >= 1);
            QVERIFY(telemetry["free4mbHeapKiB"].toInt() > 0);
            QVERIFY(telemetry["skippedSymbols"].toArray().isEmpty());
            const auto rom = Rom::open(output);
            auto json = QJsonDocument::fromJson(readFixture(output + ".layout.json")).object();
            const auto layout = LinkedLayout::fromJson(json);
            validateShiftedRomImage(rom.bytes(), layout);
            QCOMPARE(layout.candidateSha256, check["candidateSha256"].toString().toLatin1());
            QCOMPARE(rom.bytes().mid(0x387c0, 40), layout.scopes.value("ovl_00").descriptor());
            QVERIFY(!UserExtensionPlacement::read(rom));
            const auto reopened = Project::fromRom(rom, loadCatalog());
            QCOMPARE(reopened.record(Table::Classes, 1).bytes, f.project.record(Table::Classes, 1).bytes);
            if (whole) {
                QVERIFY(reopened.record(Table::Classes, 1).bytes != f.project.record(Table::Classes, 1).original);
                continue;
            }
            QVERIFY(check["movedSymbolCount"].toInt() > 0);
            quint32 moved = 0;
            for (const auto &s : layout.symbols)
                if (s.name == "func_00067570") {
                    QCOMPARE(s.retailVram, 0x801982d0U);
                    QVERIFY(s.romOffset >= 0x2800000U);
                    moved = s.vram;
                }
            QVERIFY(moved && moved != 0x801982d0U);
            for (bool inMemory : {true, false}) {
                auto query = routine;
                if (inMemory) query["useProjectBuild"] = true;
                else query["candidateRom"] = output;
                const auto result = f.call(query).toObject();
                QVERIFY2(result["passed"].toBool(), QJsonDocument(result).toJson().constData());
                QCOMPARE(result["entryAddress"].toString(), "0x801982d0");
                QCOMPARE(result["candidateEntryAddress"].toString(), "0x" + QString::number(moved, 16));
                const auto run = result["cases"].toArray().first().toObject()["candidate"].toObject();
                QCOMPARE(run["watchpointHits"].toArray().first().toObject()["address"], result["candidateEntryAddress"]);
                QCOMPARE(run["observations"].toObject()["v0"].toInt(), 48);
                qInfo() << (inMemory ? "project" : "sidecar") << "moved function" << result["entryAddress"]
                        << result["candidateEntryAddress"] << "returned 48";
            }
            auto external = routine;
            external["candidateRom"] = output;
            for (const auto key : {"candidateSha256", "fingerprint"}) {
                auto bad = json;
                bad[key] = QString(64, '0');
                atomicWrite(output + ".layout.json", QJsonDocument(bad).toJson());
                QVERIFY(!f.rejection(external).isEmpty());
            }
            QVERIFY(QFile::remove(output + ".layout.json"));
            QVERIFY(f.rejection(external).contains("candidateLayout"));
            external["candidateLayout"] = dir.filePath("override.json");
            atomicWrite(external["candidateLayout"].toString(), QJsonDocument(json).toJson());
            QVERIFY(f.call(external).toObject()["passed"].toBool());
            // Composition can change descriptor bytes after the linker has validated its own image.
            const QJsonObject tamper{{"id", "descriptor"}, {"language", "hex"}, {"offset", 0x387c8},
                                     {"source", "00000000"}, {"after", "shiftable-scopes"},
                                     {"autoExpectedSha256", true}};
            const auto damaged = f.call({{"op", "patch.check"}, {"patch", tamper}}).toObject();
            QVERIFY(!damaged["preflightPassed"].toBool());
            QVERIFY2(QJsonDocument(damaged).toJson().contains("descriptor readback failed"),
                     QJsonDocument(damaged).toJson().constData());
            for (bool compose : {false, true}) {
                QJsonObject fixed{{"id", "old"}, {"language", "hex"}, {"offset", 0x66e10},
                                  {"source", "12345678"}, {"autoExpectedSha256", true}};
                if (compose) fixed["after"] = "shiftable-scopes";
                const auto blocked = f.call({{"op", "patch.check"}, {"patch", fixed}}).toObject();
                QVERIFY(!blocked["preflightPassed"].toBool());
                QVERIFY2(QJsonDocument(blocked).toJson().contains("abandoned"), QJsonDocument(blocked).toJson().constData());
            }
            f.call(publishedExample("patch.put"));
            const QJsonObject tail{{"id", "last"}, {"language", "hex"}, {"allocation", "romTail"},
                                   {"source", "aabbccdd"}};
            f.call({{"op", "patch.put"}, {"patch", tail}});
            QTemporaryDir mixed;
            QVERIFY(mixed.isValid());
            QJsonArray steps;
            const auto built = rebuild(f.project, testToolsPath(), mixed.path(), {}, nullptr, &steps);
            QVERIFY(built.linkedLayout && built.linkedLayout->expandedArenaDirectory);
            const auto extension = UserExtensionPlacement::read(Rom::fromBytes(built.image));
            QVERIFY(extension.has_value());
            const auto scope = built.linkedLayout->scopes.value("ovl_00");
            const quint32 shiftedTailStart =
                scope.mode == "full-relink" ? scope.romStart : built.linkedLayout->overflow.romStart;
            QVERIFY(shiftedTailStart >= extension->romOffset + extension->loadBytes);
            QCOMPARE(built.image.right(4), QByteArray::fromHex("aabbccdd"));
            validateShiftedRomImage(built.image, *built.linkedLayout);
            QStringList order;
            for (const auto &v : steps) order << v.toObject()["name"].toString();
            const int extIdx = order.indexOf("user-extension");
            const int shiftIdx = order.indexOf("shiftable-scopes");
            const int lastIdx = order.indexOf("user-last");
            QVERIFY(extIdx >= 0 && shiftIdx > extIdx && lastIdx == order.size() - 1);
        }
    }

    void shiftableClassPlacementComposition() {
        try {
        if (testRomPath().isEmpty() || testToolsPath().isEmpty()) QSKIP("Private ROM and tools required");
        CommandFixture f;
        const int customClass = f.call({{"op", "create"}, {"kind", "classes"}, {"template", 1}, {"name", "Vanguard"}}).toInt();
        QVERIFY(customClass >= 122);
        auto scopeRow = [&](const QString &id) {
            return f.call({{"op", "scopes"}, {"scope", id}}).toArray().first().toObject();
        };
        QVERIFY(scopeRow("ovl_00")["activeFeatureConflicts"].toArray().isEmpty());
        // Under 100% Wave A, ClassPlacement rebinds class/promotion references natively with
        // zero legacy Wave C feature conflicts in ovl_17, ovl_01, and loader-dma-00087200;
        // cold-boot-loader-00040e80 still reserves the reclaimed class-init RAM range at 0x80187c14.
        QVERIFY(scopeRow("ovl_17")["activeFeatureConflicts"].toArray().isEmpty());
        QVERIFY(scopeRow("ovl_01")["activeFeatureConflicts"].toArray().isEmpty());
        QVERIFY(scopeRow("slab:loader-dma-00087200")["activeFeatureConflicts"].toArray().isEmpty());
        QVERIFY(!scopeRow("slab:cold-boot-loader-00040e80")["activeFeatureConflicts"].toArray().isEmpty());

        const QString unit00 = "src/overlays/descriptor_00/battle_background_selection_and_loading.c";
        const auto src00 = readFixture(":/game/accepted/library/" + unit00);
        f.call({{"op", "patch.put"}, {"patch", QJsonObject{
            {"id", "grow_ovl00"}, {"language", "c"}, {"unit", unit00},
            {"expectedSourceSha256", QString::fromLatin1(sha256(src00))},
            {"source", QString::fromUtf8(src00) + "\nconst unsigned int g_disjoint_pad[128] = {0x4F564C30u, 1u, 2u, 3u};\n"}
        }}});
        QTemporaryDir buildDir(exportTestTemplate());
        QVERIFY(buildDir.isValid());
        const auto built = rebuild(f.project, testToolsPath(), buildDir.path());
        QVERIFY(built.linkedLayout && built.linkedLayout->expandedArenaDirectory);
        const auto rom = Rom::fromBytes(built.image);
        QVERIFY(ClassPlacement::read(rom).has_value());
        QVERIFY(!UserExtensionPlacement::read(rom).has_value());
        const auto ovl00 = built.linkedLayout->scopes.value("ovl_00");
        QVERIFY((ovl00.mode == "full-relink" && ovl00.romStart >= 0x2800000U) ||
                (ovl00.mode == "in-place" && built.linkedLayout->overflow.romStart >= 0x2800000U &&
                 built.linkedLayout->overflow.ramBase < 0x80400000U));
        validateShiftedRomImage(built.image, *built.linkedLayout);

        // With overflow arena enabled, binding an unmoved entry point in ovl_00 safely composes
        // via in-place + overflow (keeping func_00067320 at 0x80198080).
        const auto safeEntry = f.call({{"op", "patch.check"}, {"patch", QJsonObject{
            {"id", "ext_ref_ovl00"}, {"language", "c"}, {"allocation", "expansionPak"},
            {"bindings", QJsonObject{{"func_00067320", qint64(0x80198080U)}}},
            {"source", "extern void func_00067320(void); void call_ovl00(void) { func_00067320(); }\n"}
        }}}).toObject();
        QVERIFY(safeEntry["preflightPassed"].toBool());

        // Growing func_00067320 into overflow while a user-extension binds a stale interior
        // address (0x80198088, past the 8-byte entry trampoline) must still fail closed.
        QString grownSrc = QString::fromUtf8(src00);
        grownSrc.replace("    if (selection < 0) {",
                         "    { volatile int _p = selection; " + QString("_p += 1; ").repeated(180) +
                         "selection = _p; }\n    if (selection < 0) {");
        f.call({{"op", "patch.put"}, {"patch", QJsonObject{
            {"id", "grow_ovl00"}, {"language", "c"}, {"unit", unit00},
            {"expectedSourceSha256", QString::fromLatin1(sha256(src00))},
            {"source", grownSrc}
        }}});
        const auto rejected = f.call({{"op", "patch.check"}, {"patch", QJsonObject{
            {"id", "ext_ref_ovl00"}, {"language", "c"}, {"allocation", "expansionPak"},
            {"bindings", QJsonObject{{"func_00067320_mid", qint64(0x80198088U)}}},
            {"source", "extern void func_00067320_mid(void); void call_ovl00(void) { func_00067320_mid(); }\n"}
        }}}).toObject();
        QVERIFY(!rejected["preflightPassed"].toBool());
        QVERIFY2(QJsonDocument(rejected).toJson().contains("Stale fixed RAM reference into ovl_00"),
                 QJsonDocument(rejected).toJson().constData());
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }

    void shiftableBodyCompositionAndLabels() {
        if (testRomPath().isEmpty() || testToolsPath().isEmpty()) QSKIP("Private ROM and tools required");
        CommandFixture f;
        const auto scopes = f.call({{"op", "scopes"}, {"shiftableOnly", true}}).toArray();
        QCOMPARE(scopes.size(), 48);
        int producers = 0;
        for (const auto &row : scopes) producers += row.toObject()["producerCount"].toInt();
        QCOMPARE(producers, 595);
        const auto alias = shiftableTarget({{"owner", "func_00043ad8"}, {"shiftable", true}});
        QCOMPARE(alias.symbol, "class_get_movement_type");
        QCOMPARE(alias.unit, "src/engine/class_table_queries.c");
        const QJsonObject big{{"id", "fixed"}, {"language", "c"}, {"owner", "class_get_movement_type"},
                              {"source", "int class_get_movement_type(int x, int y) { volatile int n=x; " +
                                             QString("n += y; ").repeated(30) + "return n; }"}};
        const auto over = f.call({{"op", "patch.check"}, {"patch", big}}).toObject();
        QVERIFY(over["overageBytes"].toInt() > 0);
        const auto hint = QJsonDocument(over["diagnostics"].toArray()).toJson();
        QVERIFY2(hint.contains("shiftable") && hint.contains("unit") && hint.contains("4 MiB"), hint.constData());
        const QString unit = "src/overlays/descriptor_00/battle_background_selection_and_loading.c";
        const auto source = readFixture(":/game/accepted/library/" + unit);
        QJsonObject first{{"id", "first"}, {"language", "c"}, {"owner", "func_00066e10"},
                          {"shiftable", true}, {"source", "{ return source; }"}};
        auto rejected = [&](const QJsonObject &patch) { return f.rejection({{"op", "patch.put"}, {"patch", patch}}); };
        QVERIFY(rejected(first).contains("expectedSourceSha256"));
        first["expectedSourceSha256"] = QString(64, '0');
        QVERIFY(rejected(first).contains("expectedSourceSha256"));
        first["expectedSourceSha256"] = QString::fromLatin1(sha256(source));
        auto invalid = first;
        invalid["owner"] = "missing_function";
        QVERIFY(rejected(invalid).contains("authenticated"));
        invalid = first;
        invalid["source"] = "{ return source; } int injected(void) { return 3; }";
        QVERIFY(rejected(invalid).contains("body"));
        f.call({{"op", "patch.put"}, {"patch", first}});
        auto next = first;
        next["id"] = "next";
        QVERIFY(rejected(next).contains("Duplicate"));
        auto whole = next;
        whole.remove("owner");
        whole.remove("shiftable");
        whole["unit"] = unit;
        whole["source"] = QString::fromUtf8(source);
        QVERIFY(rejected(whole).contains("Mixed"));
        next["owner"] = "func_000670dc";
        next["source"] = "{ return 3; }";
        f.call({{"op", "patch.put"}, {"patch", next}});
        const auto lowered = shiftableOverrides(f.project.codePatches());
        QCOMPARE(lowered.size(), 1);
        QCOMPARE(lowered.first().source, shiftableOverrides({next, first}).first().source);
        QVERIFY(lowered.first().source.contains("void *func_00066e10(void *source)\n{ return source; }"));
        const auto check = f.call({{"op", "patch.check"}, {"id", "first"}}).toObject();
        QVERIFY2(check["preflightPassed"].toBool(), QJsonDocument(check).toJson().constData());
        whole["enabled"] = false;
        whole["id"] = "whole";
        f.call({{"op", "patch.put"}, {"patch", whole}});
        QUndoStack undo;
        QStringList labels;
        QTimer::singleShot(0, [&] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            auto list = dialog->findChild<QListWidget *>("projectCodePatches");
            if (list) for (int row : {0, 2}) {
                list->setCurrentRow(row);
                for (auto label : dialog->findChildren<QLabel *>())
                    if (label->text().contains("Shiftable")) labels << label->text();
            }
            dialog->reject();
        });
        showCodePatches(nullptr, f.project, undo);
        QCOMPARE(labels, QStringList({"c · Shiftable owner func_00066e10 (4 MiB compatible)",
                                      "c · Shiftable TU " + unit + " (ovl_00)"}));
    }

    void namedMemberExport() {
        if (testRomPath().isEmpty() || testToolsPath().isEmpty()) QSKIP("Private ROM and tools required");
        CommandFixture f;
        QTemporaryDir dir(exportTestTemplate());
        QVERIFY(dir.isValid());
        const auto output = dir.filePath(QFileInfo(testRomPath()).fileName());
        const auto project = dir.filePath("calendar.lcproject");
        const auto &source = f.project.rom().bytes();
        QJsonObject day{{"id", "increment"}, {"language", "c"}, {"owner", "func_000424bc"},
                        {"source", "extern int calendar_is_leap_year(int);\n"
                                   "int calendar_increment_day(int y) { return calendar_is_leap_year(y) + 3; }\n"}};
        auto excluded = day;
        excluded["owner"] = "cos";
        QVERIFY(f.rejection({{"op", "patch.put"}, {"patch", excluded}}).contains("IDO"));
        const auto check = f.call({{"op", "patch.check"}, {"patch", day}}).toObject();
        QVERIFY2(check["preflightPassed"].toBool(), QJsonDocument(check).toJson().constData());
        QVERIFY(check["exportContextVerified"].toBool());
        QCOMPARE(check["capacityBytes"].toInt(), 336);
        QCOMPARE(check["baselineSha256"].toString(), QString::fromLatin1(sha256(source.mid(0x424bc, 336))));
        f.call({{"op", "patch.put"}, {"patch", day}});
        const auto stored = f.project.codePatches().first().toObject();
        QCOMPARE(stored["offset"].toInt(), 0x424bc);
        QCOMPARE(stored["bindings"].toObject()["calendar_is_leap_year"].toInteger(), 0x8016c1d0LL);
        QVERIFY(!stored.contains("dataParts"));
        auto collision = day;
        collision["id"] = "overlap";
        const auto overlap = f.call({{"op", "patch.check"}, {"patch", collision}}).toObject();
        QVERIFY(!overlap["preflightPassed"].toBool());
        QVERIFY(QJsonDocument(overlap["diagnostics"].toArray()).toJson().contains("overlap"));

        const QJsonObject relocated{{"id", "reset"}, {"language", "c"}, {"allocation", "expansionPak"},
                                    {"target", "calendar_reset_play_time"},
                                    {"source", "int calendar_reset_play_time(void) { return 123; }\n"}};
        f.call({{"op", "patch.put"}, {"patch", relocated}});
        const auto ext = f.call({{"op", "patch.check"}, {"id", "reset"}}).toObject();
        QVERIFY2(ext["preflightPassed"].toBool(), QJsonDocument(ext).toJson().constData());
        f.project.saveArchive(project);
        QProcess cli;
        cli.start(cliPath(), {"--rom", testRomPath(), "--project", project, "--tools", testToolsPath(),
                              "--library", QStringLiteral(LORDLY_SOURCE_DIR), "--output", output});
        QVERIFY(cli.waitForFinished(180000));
        QVERIFY2(cli.exitCode() == 0, cli.readAllStandardError().constData());
        const auto reopened = Rom::open(output);
        reopened.requireSupported();
        const auto &image = reopened.bytes();
        QCOMPARE(sha256(image.mid(0x424bc, check["emittedBytes"].toInt())),
                 check["candidateSha256"].toString().toLatin1());
        QVERIFY(image.mid(0x424bc, 336) != source.mid(0x424bc, 336));
        const auto placement = UserExtensionPlacement::read(reopened);
        QVERIFY(placement.has_value());
        QCOMPARE(sha256(placement->payload), ext["candidateSha256"].toString().toLatin1());
        QCOMPARE(u32(image, 0x42a08), 0x08000000u | ((placement->ramAddress >> 2) & 0x03ffffffu));
        QCOMPARE(u32(image, 0x42a0c), 0u);
        const auto symbols = AgentSymbolIndex::load(QDir(QStringLiteral(LORDLY_SOURCE_DIR)));
        const auto *member = symbols->findTarget("calendar_increment_day");
        QVERIFY(member);
        for (const auto &row : symbols->owners()[member->ownerIndex].toObject()["parts"].toArray()) {
            const auto part = row.toObject();
            if (part["symbol"] == "calendar_increment_day" || part["symbol"] == "calendar_reset_play_time")
                continue;
            const auto start = part["start"].toInt(), size = part["size"].toInt();
            QCOMPARE(image.mid(start, size), source.mid(start, size));
        }
        QCOMPARE(Rom::open(testRomPath()).sha256Hex(), f.project.rom().sha256Hex());
    }

    void patchBaselineAndPlacementParity() {
        try {
            if (testRomPath().isEmpty() || testToolsPath().isEmpty()) QSKIP("Private ROM and N64 tools required");
            CommandFixture f;
            auto inspect = [&](const QJsonObject &patch) {
                return f.call({{"op", "patch.check"}, {"patch", patch}}).toObject();
            };
            const QString wrong(64, '0');
            const auto &image = f.project.rom().bytes();
            const int offset = 0x645d4;
            const QString good = QString::fromLatin1(sha256(image.mid(offset, 4)));
            QJsonObject repoint{{"offset", offset}, {"expectedSha256", wrong}};
            QJsonObject tail{{"id", "bad_tail"}, {"allocation", "romTail"}, {"language", "hex"},
                             {"hex", "deadbeef"}, {"repoint", QJsonArray{repoint}}};
            auto report = inspect(tail);
            QVERIFY(!report["preflightPassed"].toBool());
            QVERIFY(QJsonDocument(report["diagnostics"].toArray()).toJson().contains("repoint"));
            repoint["expectedSha256"] = good;
            repoint["kind"] = "luiOri";
            repoint["lowOffset"] = offset + 8;
            repoint["expectedLowSha256"] = wrong;
            tail["repoint"] = QJsonArray{repoint};
            report = inspect(tail);
            QVERIFY(!report["preflightPassed"].toBool());
            QVERIFY(QJsonDocument(report["diagnostics"].toArray()).toJson().contains("lowOffset"));
            const QJsonObject data{{"id", "bad_after"}, {"language", "hex"}, {"offset", offset},
                                   {"hex", "00112233"}, {"after", "scene-logic"}, {"expectedSha256", wrong}};
            report = inspect(data);
            QVERIFY(!report["preflightPassed"].toBool() && !report["baselineBytesMatch"].toBool());
            const auto source = f.call({{"op", "read"}, {"symbol", "func_000161a0"}}).toObject()["text"].toString();
            f.call({{"op", "patch.put"}, {"patch", QJsonObject{{"id", "switch_table"}, {"owner", "func_000161a0"},
                                                                {"language", "c"}, {"source", source}}}});
            auto candidate = f.project.codePatches().first().toObject();
            auto parts = candidate["dataParts"].toArray();
            QVERIFY(!parts.isEmpty());
            auto part = parts.first().toObject();
            part["expectedSha256"] = wrong;
            candidate["dataParts"] = QJsonArray{part};
            report = inspect(candidate);
            QVERIFY(report["compiled"].toBool() && !report["preflightPassed"].toBool());
            QVERIFY(!report["dataSectionBaselineMatches"].toObject()[".rodata"].toBool(true));
            f.call({{"op", "patch.remove"}, {"id", "switch_table"}});
            QJsonObject first{{"id", "z_first"}, {"language", "c"}, {"allocation", "expansionPak"},
                              {"source", "int wave_first(int x) { return x + 1; }\n"}};
            QJsonObject second{{"id", "a_second"}, {"language", "c"}, {"allocation", "expansionPak"},
                               {"source", "int wave_second(int x) { return x + 2; }\n"}};
            f.call({{"op", "patch.put"}, {"patch", first}});
            f.call({{"op", "patch.put"}, {"patch", second}});
            first["source"] = "int wave_first(int x) { return x + 3; }\n";
            report = inspect(first);
            QVERIFY2(report["preflightPassed"].toBool(), qPrintable(QJsonDocument(report).toJson()));
            QCOMPARE(report["address"].toInteger(), qint64(UserExtensionPlacement::ramBase));
            QCOMPARE(f.project.codePatches().first().toObject()["id"].toString(), "z_first");
            QVERIFY(f.project.codePatches().first().toObject()["source"] != first["source"]);
        } catch (const std::exception &e) { QFAIL(e.what()); }
    }

    void extractAuthenticatedSources() {
        if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QDir out(temp.filePath("sources"));
        QProcess cli;
        cli.start(cliPath(), {"--rom", testRomPath(), "--library", QStringLiteral(LORDLY_SOURCE_DIR),
                              "--extract-sources", out.path()});
        QVERIFY(cli.waitForFinished(180000));
        QVERIFY2(cli.exitCode() == 0, cli.readAllStandardError().constData());
        const auto summary = agent_knowledge::json(out, "source-workspace.json");
        QCOMPARE(summary["matchingCUnits"].toInt(), 868);
        QCOMPARE(summary["matchingIncludedFiles"].toInt(), 373);
        QCOMPARE(summary["acceptedCatalogCounts"].toObject()["sourceAndHeaderFiles"].toInt(), 1241);
        QCOMPARE(summary["placedCParts"].toInt(), 5593 + 24 + 9);
        QCOMPARE(summary["changedCParts"].toInt(), 0);
        const auto rows = readFixture(out.filePath("matching-c.tsv"));
        QVERIFY(rows.contains("calendar_and_play_time.c\tcalendar_increment_day\t.text\t0x000424bc\t"));
        QVERIFY(rows.contains("calendar_and_play_time.c\tcalendar_decrement_day\t.text\t0x0004260c\t"));
        QVERIFY(rows.contains("/cos.c\tcos\t.text\t"));
        QVERIFY(!rows.contains("calendar_increment_day,"));

        // Alter only the disposable copy, then authenticate it as the input package.
        QFile ido(out.filePath("game/accepted/library/src/lib/cos.c"));
        QVERIFY(ido.open(QIODevice::Append));
        QCOMPARE(ido.write(" "), 1);
        ido.close();
        const auto rejected = temp.filePath("rejected");
        cli.start(cliPath(), {"--rom", testRomPath(), "--library", out.path(),
                              "--extract-sources", rejected});
        QVERIFY(cli.waitForFinished(90000));
        QVERIFY(cli.exitCode() != 0);
        QVERIFY(cli.readAllStandardError().contains("cos.c"));
        QVERIFY(!QFileInfo::exists(rejected));
    }

    void memberInspectionAndReferences() {
        if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
        CommandFixture f;
        auto owner = [&](const QString &query) {
            return f.call({{"op", "owners"}, {"query", query}}).toArray().first().toObject();
        };
        const auto day = owner("calendar_increment_day");
        QCOMPARE(day["matchedTarget"].toObject()["name"].toString(), QString("calendar_increment_day"));
        QCOMPARE(owner("func_000424bc"), day);
        QVERIFY(day["aliases"].toArray().contains("func_000424bc"));
        QCOMPARE(owner("calendar_decrement_day")["source"], day["source"]);
        const auto ido = owner("cos");
        QVERIFY(ido["excluded"].toBool());
        QVERIFY(ido["compiler"].toString().startsWith("ido"));
        const auto hits = f.call({{"op", "search"}, {"kind", "owner"}, {"query", "func_000424bc"}})
                              .toObject()["items"].toArray();
        QCOMPARE(hits.first().toObject()["name"].toString(), QString("calendar_increment_day"));

        const QString name = "func_0021EBBC";
        const auto lines = f.call({{"op", "assembly"}, {"symbol", name}}).toArray();
        QCOMPARE(lines.size(), (9284 + 988) / 4);
        QCOMPARE(lines[9284 / 4].toObject()["offset"].toInt(), 0x221000);
        QCOMPARE(lines.last().toObject()["offset"].toInt(), 0x221000 + 988 - 4);
        QJsonObject refs{{"op", "xrefs"}, {"name", name}, {"direction", "outgoing"}};
        for (const auto kind : {QString("calls"), QString("data"), QString("pointers")}) {
            refs["kind"] = kind;
            const auto result = f.call(refs).toObject();
            QCOMPARE(!result["outgoingCalls"].toArray().isEmpty(), kind == "calls");
            QCOMPARE(!result["outgoingDataAccesses"].toArray().isEmpty(), kind == "data");
        }
        refs["kind"] = "all";
        refs["size"] = 4;
        const auto first = f.call(refs).toObject();
        QCOMPARE(first["ranges"].toArray().size(), 1);
        QCOMPARE(first["ranges"].toArray().first().toObject()["size"].toInt(), 4);
        QVERIFY(first["outgoingCalls"].toArray().isEmpty());
        QVERIFY(first["outgoingDataAccesses"].toArray().isEmpty());

        f.project.loadScenePrograms();
        const int scene = int(f.project.scenePrograms()->original().selectors().value(22));
        for (const auto kind : {"attacks", "story-event", "story-flag", "scene", "map",
                                "routeStep", "encounterPool", "armySprite"}) {
            const QString k(kind);
            const int id = k == "scene" ? scene : k == "story-event" ? 4 : k == "armySprite" ? 0 : 1;
            const auto rows = f.call({{"op", "uses"}, {"kind", k}, {"id", id}, {"key", k == "scene" ? "" : "0"}});
            QCOMPARE(rows.toArray().size(), findProjectUses(f.project, k, id, k == "scene" ? "" : "0").size());
        }
    }

    void ambiguousPhysicalPlacement() {
        if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
        CommandFixture f;
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto root = temp.filePath("game/accepted");
        QVERIFY(QDir().mkpath(root));
        atomicWrite(root + "/rom-owners.json", R"({"sources":[{"name":"other"}]})");
        atomicWrite(root + "/rom-index.json", R"({
            "regions":[{"name":"shared","kind":"code","offset":4096,"size":16}],
            "placements":[{"name":"one","start":4096,"end":4112,"address":2147483648},
                          {"name":"two","start":4096,"end":4112,"address":2147487744}]})");
        auto query = [&](QJsonObject o) -> QJsonValue {
            return runAgentCommands(f.project, {o}, temp.path(), {}, f.edited).first();
        };
        QJsonObject assembly{{"op", "assembly"}, {"symbol", "shared"}};
        QVERIFY_THROWS_EXCEPTION(Error, query(assembly));
        assembly["placement"] = "two";
        QCOMPARE(query(assembly).toArray().first().toObject()["address"].toInteger(), 0x80001000LL);
        QJsonObject symbol{{"op", "symbol"}, {"offset", 4096}, {"placement", "one"}};
        const auto placements = query(symbol).toObject()["region"].toObject()["placements"].toArray();
        QCOMPARE(placements.size(), 1);
        QCOMPARE(placements.first().toObject()["name"].toString(), QString("one"));
        symbol["placement"] = "absent";
        QVERIFY_THROWS_EXCEPTION(Error, query(symbol));
    }

    void conditionalStoresClearAddress() {
        for (const quint32 op : {56u, 60u}) {
            QByteArray code(12, 0);
            put32(code, 0, 0x3c088019u); // lui t0,0x8019
            put32(code, 4, (op << 26) | (8u << 21) | (8u << 16)); // sc/scd t0,0(t0)
            put32(code, 8, 0x8d090004u); // lw t1,4(t0)
            const auto decoded = disassembleGameBlock(code, 0, code.size(), 0x80040000u, true);
            QVERIFY(decoded[1].hasEffectiveAddress);
            QCOMPARE(decoded[1].access, QString("write"));
            QVERIFY(!decoded[2].hasEffectiveAddress);
        }
    }

    void statefulDisassemblerAndHiLoPairing() {
        QByteArray code;
        auto push = [&](quint32 w) {
            const int at = code.size();
            code.resize(at + 4);
            put32(code, at, w);
        };
        // 0: lui $v0, 0x8019       (0x3c028019)
        // 1: lw  $v0, 0x3bc0($v0)  (0x8c423bc0) -> read 0x80193bc0
        // 2: lui $s0, 0x801a       (0x3c10801a)
        // 3: jal 0x800424bc        (0x0c01092f) -> call; delay slot still sees $s0 and $s0 survives call
        // 4: sw  $a0, -0x8000($s0) (0xae048000) -> write 0x80198000 in delay slot
        // 5: addiu $a1, $s0, 0x10  (0x26050010) -> address 0x801a0010 after call using preserved $s0
        // 6: lui $t0, 0x0001       (0x3c080001)
        // 7: ori $t0, $t0, 0x86a0  (0x350886a0) -> integer constant 100000, NOT RDRAM
        push(0x3c028019u);
        push(0x8c423bc0u);
        push(0x3c10801au);
        push(0x0c01092fu);
        push(0xae048000u);
        push(0x26050010u);
        push(0x3c080001u);
        push(0x350886a0u);

        const QDir root(QStringLiteral(LORDLY_SOURCE_DIR));
        const auto symbols = AgentSymbolIndex::load(root);
        const auto decoded = disassembleGameBlock(code, 0, code.size(), 0x80040000u, true,
                                                  symbols.get(), "early boot");
        QCOMPARE(decoded.size(), 8);

        QVERIFY(decoded[1].hasEffectiveAddress);
        QCOMPARE(decoded[1].effectiveAddress, 0x80193bc0u);
        QCOMPARE(decoded[1].access, QString("read"));
        QVERIFY(decoded[1].comment.contains("0x80193bc0"));

        QVERIFY(decoded[3].hasTargetAddress);
        QCOMPARE(decoded[3].targetAddress, 0x800424bcu);
        QCOMPARE(decoded[3].access, QString("call"));

        QVERIFY(decoded[4].hasEffectiveAddress);
        QCOMPARE(decoded[4].effectiveAddress, 0x80198000u);
        QCOMPARE(decoded[4].access, QString("write"));

        QVERIFY(decoded[5].hasEffectiveAddress);
        QCOMPARE(decoded[5].effectiveAddress, 0x801a0010u);
        QCOMPARE(decoded[5].access, QString("address"));

        QVERIFY(!decoded[7].hasEffectiveAddress);
    }

    void symbolResolutionMultiTargetAndXrefs() {
        try {
        const QDir root(QStringLiteral(LORDLY_SOURCE_DIR));
        const auto symbols = AgentSymbolIndex::load(root);

        // 1. Hex-string bindings in weapon-hit.json are indexed.
        const auto weaponAliases = symbols->findAliasesByName("battle_actor_is_absent_or_has_flag_0");
        bool foundWeaponHit = false;
        for (int idx : weaponAliases)
            foundWeaponHit |= symbols->aliases()[idx].path == "game/items/weapon-hit.json";
        QVERIFY(foundWeaponHit);

        // 2. Case-insensitive C target lookup.
        const auto lower = lookupAgentSymbol(root, {}, "func_0019bd14");
        const auto upper = lookupAgentSymbol(root, {}, "FUNC_0019BD14");
        QCOMPARE(lower["canonicalName"].toString(), upper["canonicalName"].toString());
        QVERIFY(!lower["owner"].toObject().isEmpty());

        // The physical name remains an alias after promotion to accepted C.
        const auto *rewards = symbols->findTarget("func_00219470");
        QVERIFY(rewards && !rewards->ranges.isEmpty());
        QCOMPARE(rewards->canonicalName, QString("battle_update_post_battle_rewards"));
        QCOMPARE(rewards->ranges.first().romOffset, 0x219470);
        const auto *boot = symbols->findTarget("func_0000BF90");
        QVERIFY(boot && !boot->ranges.isEmpty());
        QCOMPARE(boot->ranges.first().romOffset, 0xbf90);

        // 4. Every symbol in game/decomp-interest.json resolves cleanly.
        QFile interestFile(root.filePath("game/decomp-interest.json"));
        QVERIFY(interestFile.open(QIODevice::ReadOnly));
        const auto groups =
            QJsonDocument::fromJson(interestFile.readAll()).object()["groups"].toArray();
        QVERIFY(!groups.isEmpty());
        for (const auto &gv : groups) {
            for (const auto &sv : gv.toObject()["symbols"].toArray()) {
                const QString sym = sv.toString();
                const auto res = lookupAgentSymbol(root, {}, sym);
                QVERIFY2(!res["canonicalName"].toString().isEmpty(), qPrintable(sym));
            }
        }

        // 5. Multi-target C owners resolve distinct addresses per target when separately placed.
        int verifiedMulti = 0;
        for (const auto &ov : symbols->owners()) {
            const auto owner = ov.toObject();
            const auto targets = owner["targets"].toArray();
            if (targets.size() < 2)
                continue;
            const auto *t0 = symbols->findTarget(targets[0].toString());
            const auto *t1 = symbols->findTarget(targets[1].toString());
            QVERIFY(t0 && t1);
            if (t0->entryScope == "exact" && t1->entryScope == "exact" && !t0->ranges.isEmpty() &&
                !t1->ranges.isEmpty()) {
                QVERIFY2(t0->ranges[0].ramAddress != t1->ranges[0].ramAddress ||
                             t0->ranges[0].romOffset != t1->ranges[0].romOffset,
                         qPrintable(owner["source"].toString()));
                ++verifiedMulti;
            }
        }
        QVERIFY(verifiedMulti > 20);

        // 6. Mechanics search ranks dedicated mechanics chapter at the top without layer filter.
        const auto dmgSearch =
            searchAgentKnowledge(root, QJsonObject{{"query", "damage"}, {"limit", 5}});
        const auto items = dmgSearch["items"].toArray();
        QVERIFY(!items.isEmpty());
        bool hasDamageChapter = false;
        for (const auto &it : items)
            hasDamageChapter |= it.toObject()["path"].toString() == "reference/mechanics-damage.md";
        QVERIFY(hasDamageChapter);

        // 7. Live ROM xref scan if test ROM is supplied.
        const QString romFile = testRomPath();
        if (!romFile.isEmpty() && QFileInfo::exists(romFile)) {
            const auto rom = Rom::open(romFile);
            const auto xrefs = queryAgentXrefs(
                root, rom.bytes(), QJsonObject{{"name", "g_player_character_records"}, {"limit", 20}});
            QVERIFY(xrefs["incomingDataAccesses"].toObject()["total"].toInt() > 0);
            const auto asmSym = lookupAgentSymbol(root, rom.bytes(), "func_00219470");
            QVERIFY(asmSym["resolved"].toObject()["directCalls"].toObject()["available"].toBool());
        }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void importedTargetRanges() {
        const QDir root(qEnvironmentVariable("LORDLY_STAGE_NATIVE", QStringLiteral(LORDLY_SOURCE_DIR)));
        const auto symbols = AgentSymbolIndex::load(root);
        const auto imports = agent_knowledge::json(root, "game/accepted/library-imports.json");
        int checked = 0;
        QVERIFY(!imports["imports"].toArray().isEmpty());
        for (const auto &v : imports["imports"].toArray()) {
            const auto source = v.toObject();
            for (const auto &m : source["owners"].toArray()) {
                const auto owner = m.toObject();
                const auto name = owner["symbol"].toString();
                const auto *target = symbols->findTarget(name);
                QVERIFY2(target && !target->ranges.isEmpty(), qPrintable(name));
                QCOMPARE(symbols->owners()[target->ownerIndex].toObject()["source"], source["file"]);
                const auto alias = owner["ownerSymbol"].toString(name);
                const auto *physical = symbols->findTarget(alias);
                QVERIFY2(physical && physical->canonicalName == name, qPrintable(alias));
                const auto parts = owner["physicalOwners"].toArray();
                QCOMPARE(target->ranges.size(), parts.size());
                for (int i = 0; i < parts.size(); ++i) {
                    const auto p = parts[i].toObject();
                    QCOMPARE(target->ranges[i].romOffset, p["romStart"].toInteger());
                    QCOMPARE(target->ranges[i].size, p["bytes"].toInteger());
                    if (p.contains("vramStart"))
                        QCOMPARE(target->ranges[i].ramAddress, p["vramStart"].toInteger());
                }
                ++checked;
            }
        }
        QCOMPARE(checked, imports["counts"].toObject()["owners"].toInt());
    }
    void strictValidationPreflightAndStructuredRoundTrip() {
        try {
        const QString romFile = testRomPath();
        const QString tools = testToolsPath();
        if (romFile.isEmpty() || !QFileInfo::exists(romFile) || tools.isEmpty())
            QSKIP("LORDLY_TEST_ROM and N64 toolchain required for full CLI export round-trip");

        const QString libRoot = QStringLiteral(LORDLY_SOURCE_DIR);
        const auto sourceRom = Rom::open(romFile);
        const QByteArray originalRomSha = sha256(sourceRom.bytes());
        Project p = Project::fromRom(sourceRom, loadCatalog());
        p.loadTexts();

        // 1. Unknown request keys are rejected immediately.
        bool edited = false;
        QVERIFY_THROWS_EXCEPTION(
            Error, runAgentCommands(
                       p,
                       QJsonArray{QJsonObject{
                           {"op", "records"}, {"table", "classes"}, {"feilds", QJsonArray{"strBase"}}}},
                       libRoot, tools, edited));
        QVERIFY(!edited);

        // 2. --read-batch error envelope handles non-object & unknown ops cleanly.
        const auto batchRes = runAgentCommands(
            p,
            QJsonArray{42, QJsonObject{{"op", "nonexistent_op"}},
                       QJsonObject{{"op", "uses"}, {"kind", "class"}, {"id", 6}}},
            libRoot, tools, edited, true);
        QCOMPARE(batchRes.size(), 3);
        QCOMPARE(batchRes[0].toObject()["ok"].toBool(), false);
        QVERIFY(batchRes[0].toObject()["op"].isString());
        QCOMPARE(batchRes[1].toObject()["ok"].toBool(), false);
        QCOMPARE(batchRes[1].toObject()["error"].toObject()["code"].toString(),
                 QString("unknown_operation"));
        QCOMPARE(batchRes[2].toObject()["ok"].toBool(), true);
        QVERIFY(!batchRes[2].toObject()["result"].toArray().isEmpty());

        // Relative-header C patches need the directory of the selected producer.
        for (const auto &pair : QList<QPair<QString, QString>>{
                 {"game/accepted/library/third_party/lha/ob64/crcio.c", "FUNC_0000C778"},
                 {"game/accepted/library/third_party/lha/ob64/copyfile.c", "FUNC_0000C990"}}) {
            QFile cSource(QDir(libRoot).filePath(pair.first));
            QVERIFY2(cSource.open(QIODevice::ReadOnly), qPrintable(pair.first));
            const auto checkRes = runAgentCommands(
                p,
                QJsonArray{QJsonObject{
                    {"op", "patch.check"},
                    {"patch", QJsonObject{{"id", "rel_hdr_test"},
                                          {"owner", pair.second}, // case-insensitive check too!
                                          {"language", "c"},
                                          {"source", QString::fromUtf8(cSource.readAll())}}}}},
                libRoot, tools, edited);
            QVERIFY2(checkRes[0].toObject()["preflightPassed"].toBool(),
                     qPrintable(QJsonDocument(checkRes[0].toObject()).toJson()));
        }

        // 4. Structured mod-authoring across domains + module patch.check + export & readback.
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        QImage samplePng(16, 16, QImage::Format_RGBA8888);
        samplePng.fill(QColor(40, 120, 200, 255));
        const QString pngPath = tempDir.filePath("sample.png");
        QVERIFY(samplePng.save(pngPath, "PNG"));

        const QJsonArray authorOps{
            // Create custom class from Knight (6): defaults promotable=false.
            QJsonObject{{"op", "create"}, {"table", "classes"}, {"name", "Templar"}, {"template", 6}},
            // Guard raw classes bank 165..224 vs safe classId description write.
            QJsonObject{{"op", "text.set"}, {"classId", 165}, {"text", "Holy vanguard knight."}},
            // Weapon statusOnHit on equipment item 73.
            QJsonObject{{"op", "set"},
                        {"table", "items"},
                        {"ids", QJsonArray{73}},
                        {"values", QJsonObject{{"statusOnHit", 32}}}},
            // Structured attack edit (including executionFamily and scaling).
            QJsonObject{{"op", "attack.set"},
                        {"id", 5},
                        {"executionFamily", 1},
                        {"scaling", 2},
                        {"powerPercent", 125}},
            // Structured promotion gate edit.
            QJsonObject{{"op", "promotion.set"},
                        {"classId", 6},
                        {"gates", QJsonObject{{"str", 48}}}},
            // Structured rules edit.
            QJsonObject{{"op", "rules.set"},
                        {"experienceScalePercent", 140},
                        {"gameRules", QJsonObject{{"poisonStrength", 15}}}},
            // Structured shop & town edits.
            QJsonObject{{"op", "shop.set"}, {"id", 1}, {"consumables", QJsonArray{1, 2, 3}}},
            QJsonObject{{"op", "world.town.set"}, {"id", 1}, {"morale", 64}},
            // Structured scenario & training edits.
            QJsonObject{{"op", "scenario.set"}, {"key", 1}, {"baseLevel", 6}},
            QJsonObject{{"op", "training.set"}, {"row", 0}, {"price", 18}},
            // Structured dialogue edit.
            QJsonObject{{"op", "dialogue.set"},
                        {"archive", 0},
                        {"entry", 0},
                        {"speaker", "Magnus"},
                        {"text", "Stand fast, Southern Cross!"}},
            // Body-only combat hit/recoil motion 17 replacement & icon import.
            QJsonObject{{"op", "combat.replace"},
                        {"classId", 8},
                        {"side", "player"},
                        {"motion", 17},
                        {"files", QJsonArray{pngPath}}},
            QJsonObject{{"op", "artwork.import"},
                        {"kind", "icon"},
                        {"table", "items"},
                        {"id", 73},
                        {"file", pngPath}}};

        // Verify raw bank 165 guard throws before running valid batch.
        QVERIFY_THROWS_EXCEPTION(
            Error, runAgentCommands(
                       p,
                       QJsonArray{
                           QJsonObject{{"op", "create"},
                                       {"table", "classes"},
                                       {"name", "GuardCheck"},
                                       {"template", 6}},
                           QJsonObject{{"op", "text.set"},
                                       {"bank", "classes"},
                                       {"id", 165},
                                       {"text", "Would corrupt UI label"}}},
                       libRoot, tools, edited));

        const auto authored = runAgentCommands(p, authorOps, libRoot, tools, edited);
        QVERIFY(edited);
        const int customClassId = authored[0].toInt();
        QCOMPARE(customClassId, 165);

        // Verify copied class defaulted to promotable=false.
        bool readEdited = false;
        const auto promoRead = runAgentCommands(
            p, QJsonArray{QJsonObject{{"op", "promotions"}, {"ids", QJsonArray{165}}}}, libRoot,
            tools, readEdited);
        QCOMPARE(
            promoRead[0].toObject()["classes"].toArray()[0].toObject()["promotable"].toBool(),
            false);

        // Verify module patch.check works on an active permanent module now that class 165 is present!
        const auto extOpts = runAgentCommands(
            p,
            QJsonArray{
                QJsonObject{{"op", "extension.options"}, {"residency", "permanent"}, {"details", true}}},
            libRoot, tools, readEdited);
        const auto permModules = extOpts[0].toObject()["modules"].toArray();
        QVERIFY(!permModules.isEmpty());
        const auto firstMod = permModules[0].toObject();
        const auto modCheck = runAgentCommands(
            p,
            QJsonArray{QJsonObject{
                {"op", "patch.check"},
                {"patch",
                 QJsonObject{{"id", "mod_preflight_test"},
                             {"language", "c"},
                             {"module", firstMod["module"].toString()},
                             {"expectedSourceSha256", firstMod["expectedSourceSha256"].toString()},
                             {"source", firstMod["source"].toString()}}}}},
            libRoot, tools, readEdited);
        QVERIFY2(modCheck[0].toObject()["preflightPassed"].toBool(),
                 qPrintable(QJsonDocument(modCheck[0].toObject()).toJson()));

        // Verify delete blocks referenced custom class 165, and soft-deletes unreferenced class 166.
        Project delCopy = p;
        bool delEdited = false;
        runAgentCommands(
            delCopy,
            QJsonArray{QJsonObject{
                {"op", "encounter.set"},
                {"poolSlot",
                 QJsonObject{{"pool", 1}, {"slot", 0}, {"firstClassId", 165}, {"secondClassId", 6}}}}},
            libRoot, tools, delEdited);
        QVERIFY_THROWS_EXCEPTION(
            Error,
            runAgentCommands(
                delCopy, QJsonArray{QJsonObject{{"op", "delete"}, {"kind", "classes"}, {"id", 165}}},
                libRoot, tools, delEdited));
        const auto createdBlank = runAgentCommands(
            delCopy,
            QJsonArray{QJsonObject{{"op", "create"}, {"table", "classes"}, {"name", "TempBlank"}}},
            libRoot, tools, delEdited);
        QCOMPARE(createdBlank[0].toInt(), 166);
        runAgentCommands(
            delCopy, QJsonArray{QJsonObject{{"op", "delete"}, {"kind", "classes"}, {"id", 166}}},
            libRoot, tools, delEdited);
        const auto filteredRecs = runAgentCommands(
            delCopy,
            QJsonArray{
                QJsonObject{{"op", "records"}, {"table", "classes"}, {"fields", QJsonArray{}}},
                QJsonObject{{"op", "records"},
                            {"table", "classes"},
                            {"fields", QJsonArray{}},
                            {"includeDeleted", true}},
                QJsonObject{{"op", "restore"}, {"kind", "classes"}, {"id", 166}}},
            libRoot, tools, readEdited);
        QCOMPARE(filteredRecs[0].toArray().size(), 166); // 0..165 only (166 soft-deleted)
        QCOMPARE(filteredRecs[1].toArray().size(), 167); // includes deleted 166
        QCOMPARE(filteredRecs[1].toArray().last().toObject()["deleted"].toBool(), true);
        QVERIFY(!delCopy.contentDeleted("classes", 166));

        // Save project, export ROM, reopen and verify readbacks.
        const QString projPath = tempDir.filePath("overhaul.lcproject");
        ProjectSaveTarget(projPath).save(p);
        const QString outRomPath = tempDir.filePath(QFileInfo(romFile).fileName());
        const auto built = rebuild(p, tools, tempDir.filePath("build"));
        exportRom(p, built, outRomPath);

        const auto exportedRom = Rom::open(outRomPath);
        Project reopened = Project::fromRom(exportedRom, loadCatalog());
        reopened.loadTexts();
        const auto readbacks = runAgentCommands(
            reopened,
            QJsonArray{
                QJsonObject{{"op", "text"}, {"classId", 165}},
                QJsonObject{{"op", "records"},
                            {"table", "items"},
                            {"ids", QJsonArray{73}},
                            {"fields", QJsonArray{"statusOnHit"}}},
                QJsonObject{{"op", "attacks"}, {"ids", QJsonArray{5}}},
                QJsonObject{{"op", "promotions"}, {"ids", QJsonArray{6}}},
                QJsonObject{{"op", "rules"}},
                QJsonObject{{"op", "world.towns"}, {"ids", QJsonArray{1}}},
                QJsonObject{{"op", "scenario"}, {"key", 1}},
                QJsonObject{{"op", "training"}, {"node", 1}},
                QJsonObject{{"op", "dialogue"}, {"archive", 0}, {"entry", 0}}},
            libRoot, tools, readEdited);

        QCOMPARE(readbacks[0].toString(), QString("Holy vanguard knight."));
        QCOMPARE(readbacks[1].toArray()[0].toObject()["values"].toObject()["statusOnHit"].toInt(),
                 32);
        QCOMPARE(readbacks[2].toArray()[0].toObject()["powerPercent"].toInt(), 125);
        QCOMPARE(readbacks[2].toArray()[0].toObject()["executionFamily"].toInt(), 1);
        QCOMPARE(readbacks[2].toArray()[0].toObject()["scaling"].toInt(), 2);
        QCOMPARE(readbacks[3]
                     .toObject()["classes"]
                     .toArray()[0]
                     .toObject()["gates"]
                     .toObject()["str"]
                     .toInt(),
                 48);
        QCOMPARE(readbacks[4].toObject()["experienceScalePercent"].toInt(), 140);
        QCOMPARE(readbacks[4].toObject()["gameRules"].toObject()["poisonStrength"].toInt(), 15);
        QCOMPARE(readbacks[5].toArray()[0].toObject()["morale"].toInt(), 64);
        QCOMPARE(readbacks[6].toObject()["baseLevel"].toInt(), 6);
        QCOMPARE(readbacks[8].toObject()["speaker"].toString(), QString("Magnus"));
        QCOMPARE(readbacks[8].toObject()["text"].toString(),
                 QString("Stand fast, Southern Cross!"));

        // Source ROM must remain byte-for-byte untouched.
        QCOMPARE(sha256(Rom::open(romFile).bytes()), originalRomSha);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void headlessWorkspaceNavigationAndModalGuard() {
        const QString romFile = testRomPath();
        if (romFile.isEmpty() || !QFileInfo::exists(romFile))
            QSKIP("LORDLY_TEST_ROM required for headless workspace navigation test");

        const QString cliExe =
            QDir(QCoreApplication::applicationDirPath()).filePath("LordlyCaliber-cli.exe");
        if (!QFileInfo::exists(cliExe))
            QSKIP("LordlyCaliber-cli.exe not in test binary directory");

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString scriptPath = tempDir.filePath("nav.jsonl");
        const QByteArray script =
            "{\"op\":\"navigate\",\"location\":{\"editor\":\"Consumable effects\",\"id\":1}}\n"
            "{\"op\":\"navigate\",\"location\":{\"editor\":\"Dialogue\",\"id\":0}}\n"
            "{\"op\":\"navigate\",\"location\":{\"editor\":\"Scenario events\",\"id\":1}}\n"
            "{\"op\":\"navigate\",\"location\":{\"editor\":\"Movement types\",\"id\":2}}\n"
            "{\"op\":\"navigate\",\"location\":{\"editor\":\"Names and Descriptions\",\"id\":1}}\n"
            "{\"op\":\"navigate\",\"location\":{\"editor\":\"animation\",\"id\":8}}\n"
            "{\"op\":\"navigate\",\"location\":{\"editor\":\"scene\",\"id\":22}}\n"
            "{\"op\":\"inspect\",\"name\":\"cutsceneScenes\"}\n"
            "{\"op\":\"select\",\"name\":\"sceneActionList\",\"index\":0}\n"
            "{\"op\":\"select\",\"name\":\"sceneActionList\",\"row\":1}\n"
            "{\"op\":\"select\",\"name\":\"sceneActionList\",\"path\":[2]}\n"
            "{\"op\":\"navigate\",\"location\":{\"editor\":\"scene\",\"id\":999999}}\n";
        QFile f(scriptPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(script);
        f.close();

        QProcess proc;
        proc.start(cliExe, {"--rom", romFile, "--library", QStringLiteral(LORDLY_SOURCE_DIR),
                            "--settings-dir", tempDir.filePath("settings"), "--workspace",
                            scriptPath});
        // Previously this hung forever on a modal QMessageBox!
        QVERIFY2(proc.waitForFinished(90000), "Headless workspace hung on navigation");
        QCOMPARE(proc.exitCode(), 1); // Exits 1 on the intentional invalid scene id 999999.

        const auto lines = proc.readAllStandardOutput().trimmed().split('\n');
        QCOMPARE(lines.size(), 13); // 1 ready + 11 ok:true + 1 ok:false
        QVERIFY(QJsonDocument::fromJson(lines[0]).object()["ready"].toBool());
        for (int i = 1; i <= 11; ++i)
            QVERIFY2(QJsonDocument::fromJson(lines[i]).object()["ok"].toBool(), lines[i].constData());
        // Verify scene id:22 actually switched away from selector 0 (Hugo's Report) to Scene 22!
        const auto sceneListInspect =
            QJsonDocument::fromJson(lines[8]).object()["result"].toObject();
        QVERIFY2(sceneListInspect["currentIndex"].toInt() > 0 ||
                     sceneListInspect["value"].toString().contains("Yumil", Qt::CaseInsensitive) ||
                     sceneListInspect["text"].toString().contains("Yumil", Qt::CaseInsensitive),
                 lines[8].constData());
        const auto errReply = QJsonDocument::fromJson(lines[12]).object();
        QCOMPARE(errReply["ok"].toBool(), false);
        QVERIFY(!errReply["error"].toString().isEmpty());
    }

    void blindTestRegressions() {
        try {
            // 1. Nested sub-object schemas & workspaceOperations are documented, not bare {"type":"object"}.
            for (const auto &check : QList<QPair<QString, QString>>{
                     {"dialogue.set", "append"},
                     {"scene.set", "setOperand"},
                     {"scene.set", "insertCommand"},
                     {"scene.set", "insertAction"},
                     {"event.set", "bind"},
                     {"event.set", "trees"},
                     {"event.set", "trigger"}}) {
                const auto opSchema = agentSchema(check.first)["definition"]
                                          .toObject()["request"]
                                          .toObject()["properties"]
                                          .toObject();
                const auto subProps = opSchema[check.second].toObject()["properties"].toObject();
                QVERIFY2(!subProps.isEmpty(),
                         qPrintable(check.first + "." + check.second));
            }
            const auto wsSchema = agentSchema("workspace")["workspaceOperations"].toObject();
            QVERIFY(wsSchema.contains("select"));
            QVERIFY(wsSchema.contains("navigate"));

            // 2. Multi-search --read-batch runs in well under 5s with KnowledgeCorpus caching.
            const QDir root(QStringLiteral(LORDLY_SOURCE_DIR));
            QElapsedTimer timer;
            timer.start();
            for (const char *q : {"story flag", "LCSCLOG1", "dialogue choice"}) {
                const auto res =
                    searchAgentKnowledge(root, QJsonObject{{"query", QString::fromUtf8(q)}, {"limit", 5}});
                QCOMPARE(res["schemaVersion"].toInt(), 1);
            }
            QVERIFY2(timer.elapsed() < 5000,
                     qPrintable(QString("3 cached searches took %1 ms").arg(timer.elapsed())));

            const QString romFile = testRomPath();
            const QString tools = testToolsPath();
            if (romFile.isEmpty() || !QFileInfo::exists(romFile) || tools.isEmpty())
                QSKIP("LORDLY_TEST_ROM and N64 toolchain required for dialogue/scene blind-test regressions");

            const QString libRoot = QStringLiteral(LORDLY_SOURCE_DIR);
            Project p = Project::fromRom(Rom::open(romFile), loadCatalog());
            bool edited = false;

            // 3. Recursive unknown-key rejection inside nested strictShape sub-objects.
            QVERIFY_THROWS_EXCEPTION(
                Error,
                runAgentCommands(
                    p,
                    QJsonArray{QJsonObject{
                        {"op", "scene.set"},
                        {"selector", 22},
                        {"setOperand",
                         QJsonObject{{"command", 0}, {"operand", 0}, {"value", 1}, {"bogusKey", 2}}}}},
                    libRoot, tools, edited));
            QVERIFY(!edited);

            // 4. dialogues skips empty archive slots cleanly; scenes + includeGrammar + page works!
            const auto readChecks = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{{"op", "dialogues"}},
                    QJsonObject{{"op", "dialogues"}, {"query", "Rhade"}},
                    QJsonObject{{"op", "scenes"},
                                {"includeGrammar", true},
                                {"page", QJsonObject{{"start", 0}, {"limit", 5}}}}},
                libRoot, tools, edited);
            QVERIFY(!readChecks[0].toArray().isEmpty());
            QVERIFY(!readChecks[1].toArray().isEmpty());
            const auto pagedScenes = readChecks[2].toObject();
            QCOMPARE(pagedScenes["scenes"].toArray().size(), 5);
            QCOMPARE(pagedScenes["items"].toArray().size(), 5);
            QVERIFY(pagedScenes["total"].toInt() > 50);
            QVERIFY(!pagedScenes["grammar"].toArray().isEmpty());

            // 5. dialogue.set Serifu control tags (@k, @%0) + scene.set insertAction (Choice + Set story flag) + insertCommands + LCSCLOG1 build!
            const auto createdScene = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{{"op", "create"},
                                {"kind", "storyFlags"},
                                {"name", "Refused Rhade Orders"}},
                    QJsonObject{{"op", "create"},
                                {"kind", "scenes"},
                                {"name", "RefuseRhadeBranch"}}},
                libRoot, tools, edited);
            QVERIFY(edited);
            const int flagId = createdScene[0].toInt();
            QCOMPARE(flagId, 256);
            const QString authoredSceneId = createdScene[1].toString();
            QVERIFY(!authoredSceneId.isEmpty());

            bool readEdited = false;
            const auto sceneBefore = runAgentCommands(
                p,
                QJsonArray{QJsonObject{
                    {"op", "scene"}, {"authoredId", authoredSceneId}, {"includeActions", true}}},
                libRoot, tools, readEdited)[0]
                                         .toObject();
            const auto positions = sceneBefore["positions"].toArray();
            int insertCmd = -1;
            for (const auto &pv : positions) {
                if (pv.toObject()["canWait"].toBool()) {
                    insertCmd = pv.toObject()["command"].toInt();
                    break;
                }
            }
            QVERIFY(insertCmd >= 0);

            const auto branchEdits = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{
                        {"op", "dialogue.set"},
                        {"archive", 12},
                        {"append",
                         QJsonObject{{"source",
                                      "@kRhade@n\"How dare you defy me, @%0!!\"@a@c"}}}},
                    QJsonObject{
                        {"op", "scene.set"},
                        {"authoredId", authoredSceneId},
                        {"insertAction",
                         QJsonObject{{"before", insertCmd},
                                     {"kind", "Choice"},
                                     {"archive", 12},
                                     {"option1", "Obey Rhade's orders."},
                                     {"option2", "Refuse to kill them."}}}},
                    QJsonObject{
                        {"op", "scene.set"},
                        {"selector", 22},
                        {"insertCommands",
                         QJsonObject{
                             {"before", 530},
                             {"commands",
                              QJsonArray{QJsonObject{
                                  {"opcode", 0x8e},
                                  {"operands", QJsonArray{0x4C430100, 1}}}}}}}}},
                libRoot, tools, edited);
            QVERIFY(branchEdits[0].toObject()["source"].toString().contains("@kRhade"));
            QVERIFY(branchEdits[1].toObject()["appendedDialogueEntry"].toInt() >= 69);

            // Inspect the newly inserted Choice branch range and insert a Set story flag step inside Option 2!
            const auto afterChoice = runAgentCommands(
                p,
                QJsonArray{QJsonObject{
                    {"op", "scene"}, {"authoredId", authoredSceneId}, {"includeActions", true}}},
                libRoot, tools, readEdited)[0]
                                         .toObject();
            const auto choices = afterChoice["choices"].toArray();
            QVERIFY(!choices.isEmpty());
            const int opt2Start = choices.first().toObject()["secondBegin"].toInt();

            runAgentCommands(
                p,
                QJsonArray{QJsonObject{
                    {"op", "scene.set"},
                    {"authoredId", authoredSceneId},
                    {"insertAction",
                     QJsonObject{{"before", opt2Start},
                                 {"kind", "Set story flag"},
                                 {"fields", QJsonObject{{"Flag", flagId}, {"State", 1}}}}}}},
                libRoot, tools, edited);

            const auto finalScene = runAgentCommands(
                p,
                QJsonArray{QJsonObject{
                    {"op", "scene"}, {"authoredId", authoredSceneId}, {"includeActions", true}}},
                libRoot, tools, readEdited)[0]
                                        .toObject();
            bool sawChoice = false, sawFlagInOpt2 = false;
            for (const auto &av : finalScene["actions"].toArray()) {
                const auto a = av.toObject();
                if (a["name"].toString().startsWith("Choice"))
                    sawChoice = true;
                if (a["name"] == "Set story flag" && a["choiceBranch"].toInt() == 2)
                    sawFlagInOpt2 = true;
            }
            QVERIFY(sawChoice);
            QVERIFY(sawFlagInOpt2);

            QTemporaryDir buildDir;
            QVERIFY(buildDir.isValid());
            const auto built = rebuild(p, tools, buildDir.path());
            bool linkedStoryLogic = false;
            for (const auto &line : built.report)
                linkedStoryLogic |= line.contains("Compiled cutscene choices and sprite motion in Wave A shiftable C");
            QVERIFY2(linkedStoryLogic, qPrintable(built.report.join('\n')));
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void platformUpgradeEndToEnd() {
        const QString romFile = testRomPath();
        const QString tools = testToolsPath();
        if (romFile.isEmpty() || !QFileInfo::exists(romFile) || tools.isEmpty())
            QSKIP("LORDLY_TEST_ROM and N64 toolchain required for platform upgrade tests");

        try {
            const QString libRoot = QStringLiteral(LORDLY_SOURCE_DIR);
            const auto sourceRom = Rom::open(romFile);
            const QByteArray originalSha = sha256(sourceRom.bytes());
            Project p = Project::fromRom(sourceRom, loadCatalog());
            bool edited = false;

            // 1. Assembler j/jal numeric KSEG0 targets + out-of-slice PC-relative 0x80...... branches
            //    + padWithNop + baselineSha256 without expectedSha256 + non-RDRAM jal guard.
            const auto asmChecks = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{
                        {"op", "patch.check"},
                        {"patch",
                         QJsonObject{{"id", "asm_jump_branch_fix"},
                                     {"language", "asm"},
                                     {"offset", "0x002152FC"},
                                     {"address", "0x801D202C"},
                                     {"size", 32},
                                     {"padWithNop", true},
                                     {"source",
                                      "jal 0x801e14c0\nnop\nbne $v0, $zero, 0x801d212c\nnop\n"
                                      "j 0x801d25c8\nnop\n"}}}},
                    QJsonObject{
                        {"op", "patch.check"},
                        {"patch",
                         QJsonObject{{"id", "bad_rom_jal"},
                                     {"language", "asm"},
                                     {"offset", "0x002152FC"},
                                     {"address", "0x801D202C"},
                                     {"size", 8},
                                     {"autoExpectedSha256", true},
                                     {"source", "jal 0x002335e0\nnop\n"}}}}},
                libRoot, tools, edited);

            const auto goodAsm = asmChecks[0].toObject();
            QCOMPARE(goodAsm["status"].toString(), QString("missingExpectedSha256"));
            QVERIFY(!goodAsm["baselineSha256"].toString().isEmpty());
            QVERIFY(goodAsm["compiled"].toBool());
            QVERIFY(goodAsm["fits"].toBool());
            QCOMPARE(goodAsm["installedBytes"].toInt(), 32);
            QCOMPARE(goodAsm["tailPolicy"].toString(), QString("zero-nop-pad"));
            const auto insns = goodAsm["instructions"].toArray();
            QCOMPARE(insns[0].toObject()["word"].toString(), QString("0x0c078530")); // jal 0x801e14c0
            QCOMPARE(insns[2].toObject()["word"].toString(), QString("0x1440003d")); // bne -> 0x801d212c
            QCOMPARE(insns[4].toObject()["word"].toString(), QString("0x08074972")); // j 0x801d25c8

            const auto badAsm = asmChecks[1].toObject();
            QCOMPARE(badAsm["compiled"].toBool(), false);
            QVERIFY(QJsonDocument(badAsm["diagnostics"].toArray())
                        .toJson()
                        .contains("KSEG0 RAM address"));

            // 2. Symbol-first discovery (read, find, assembly, xrefs, symbol, region) & hex-string metadata.
            bool readEdited = false;
            const auto discovery = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{{"op", "region"}, {"offset", "0x002152FC"}},
                    QJsonObject{{"op", "read"}, {"symbol", "func_002335E0"}, {"startLine", 1}, {"endLine", 25}},
                    QJsonObject{{"op", "read"}, {"symbol", "func_0000BF90"}, {"startLine", 1}, {"endLine", 20}},
                    QJsonObject{{"op", "find"}, {"query", "0x82e"}, {"scope", "c"}, {"limit", 5}},
                    QJsonObject{{"op", "assembly"}, {"symbol", "func_002152FC"}, {"count", 4}},
                    QJsonObject{{"op", "assembly"}, {"offset", "0x002152FC"}, {"count", 4}},
                    QJsonObject{{"op", "xrefs"}, {"address", "0x801969b8"}, {"size", 110}, {"limit", 5}},
                    QJsonObject{{"op", "symbol"}, {"address", "0x801f0310"}},
                    QJsonObject{{"op", "files"}, {"query", "battle_update_post_battle_rewards"}},
                    QJsonObject{{"op", "read"}, {"symbol", "battle_count_legion_support_soldiers"}, {"startLine", 1}, {"endLine", 25}},
                    QJsonObject{{"op", "symbol"}, {"name", "battle_set_result_phase"}}},
                libRoot, tools, readEdited);
            QVERIFY(!readEdited);
            QCOMPARE(discovery[0].toObject()["name"].toString(), QString("func_002152FC"));
            QCOMPARE(discovery[1].toObject()["sourceKind"].toString(), QString("c"));
            QCOMPARE(discovery[2].toObject()["sourceKind"].toString(), QString("c"));
            QVERIFY(!discovery[3].toArray().isEmpty());
            QCOMPARE(discovery[4].toArray().size(), 4);
            QCOMPARE(discovery[5].toArray().size(), 4);
            QCOMPARE(discovery[4].toArray()[0].toObject()["address"].toInteger(),
                     discovery[5].toArray()[0].toObject()["address"].toInteger());
            QVERIFY(discovery[6].toObject()["incomingDataAccesses"].toObject()["total"].toInt() > 0);
            QCOMPARE(discovery[7].toObject()["canonicalName"].toString(),
                     QString("battle_count_legion_support_soldiers"));
            QVERIFY(!discovery[8].toArray().isEmpty());
            QCOMPARE(discovery[9].toObject()["sourceKind"].toString(), QString("c"));
            QCOMPARE(discovery[10].toObject()["canonicalName"].toString(),
                     QString("battle_set_result_phase"));
            QCOMPARE(discovery[10].toObject()["region"].toObject()["name"].toString(),
                     QString("func_002152FC"));

            // Hex-string patch.put normalizes integers so changes & agent.edits never show ROM 0x0.
            const auto hexPut = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{{"op", "patch.put"},
                                {"patch",
                                 QJsonObject{{"id", "hex_meta_test"},
                                             {"language", "asm"},
                                             {"offset", "0x002152FC"},
                                             {"address", "0x801D202C"},
                                             {"size", "0x08"},
                                             {"autoExpectedSha256", true},
                                             {"source", "jr $ra\nnop\n"}}}},
                    QJsonObject{{"op", "changes"}},
                    QJsonObject{{"op", "agent.edits"}},
                    QJsonObject{{"op", "patch.remove"}, {"id", "hex_meta_test"}}},
                libRoot, tools, edited);
            QVERIFY(hexPut[1].toString().contains("2152fc", Qt::CaseInsensitive));
            QVERIFY(!hexPut[1].toString().contains("ROM 0x0 "));
            const QString editsJson =
                QString::fromUtf8(QJsonDocument(hexPut[2].toArray()).toJson());
            QVERIFY(editsJson.contains("2152fc", Qt::CaseInsensitive));
            QVERIFY(!editsJson.contains("ROM 0x0\""));

            // 3. Multi-part (code + .rodata switch table) accepted C owner preflight on func_000161a0.
            const auto cOwnerRead = runAgentCommands(
                p, QJsonArray{QJsonObject{{"op", "read"}, {"symbol", "func_000161a0"}}}, libRoot,
                tools, readEdited);
            const QString switchSource = cOwnerRead[0].toObject()["text"].toString();
            QVERIFY(!switchSource.isEmpty());
            const auto multiPartCheck = runAgentCommands(
                p,
                QJsonArray{QJsonObject{
                    {"op", "patch.check"},
                    {"patch", QJsonObject{{"id", "multipart_c_check"},
                                          {"owner", "func_000161a0"},
                                          {"language", "c"},
                                          {"source", switchSource}}}}},
                libRoot, tools, readEdited)[0]
                                            .toObject();
            QVERIFY2(multiPartCheck["preflightPassed"].toBool(),
                     qPrintable(QString::fromUtf8(QJsonDocument(multiPartCheck).toJson())));
            QVERIFY(multiPartCheck["dataSectionBytes"].toObject()[".rodata"].toInt() > 0);

            // 4. User Expansion Pak C module (0x80500000+) + auto-bound in-place hook + export + routine.check + clean removal.
            QTemporaryDir tempDir;
            QVERIFY(tempDir.isValid());
            const QString expCSource =
                "const int k_bonus[4] = {10, 20, 30, 40};\n"
                "int g_accum;\n"
                "int custom_exp_calc(int x) {\n"
                "    g_accum += 5;\n"
                "    return x + k_bonus[1] + g_accum;\n"
                "}\n";
            const auto expFlow = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{{"op", "patch.put"},
                                {"patch", QJsonObject{{"id", "centurion_exp_mod"},
                                                      {"allocation", "expansionPak"},
                                                      {"language", "c"},
                                                      {"source", expCSource}}}},
                    QJsonObject{{"op", "patch.put"},
                                {"patch", QJsonObject{{"id", "hook_2831e0"},
                                                      {"owner", "func_002831E0"},
                                                      {"language", "asm"},
                                                      {"source", "j custom_exp_calc\nnop\n"}}}},
                    QJsonObject{{"op", "extension.options"}, {"newStorage", true}},
                    QJsonObject{
                        {"op", "routine.check"},
                        {"useProjectBuild", true},
                        {"entry", QJsonObject{{"owner", "func_002831E0"}}},
                        {"placements", QJsonArray{"expansionPak"}},
                        {"stubs", QJsonArray{QJsonObject{{"address", "0x800ea838"},
                                                         {"registers", QJsonObject{{"v0", 0}}}}}},
                        {"cases",
                         QJsonArray{QJsonObject{
                             {"name", "exp-pak-hook"},
                             {"registers", QJsonObject{{"a0", 7}, {"a1", 100}}},
                             {"expectOriginal", QJsonObject{{"v0", 0}}},
                             {"expectCandidate", QJsonObject{{"v0", 32}}},
                             {"allowStubDifferences", true},
                             {"allowDifferences", QJsonArray{"v0"}}}}}}},
                libRoot, tools, edited);
            const auto extInfo = expFlow[2].toObject();
            QCOMPARE(extInfo["newAllocation"].toObject()["status"].toString(),
                     QString("available"));
            QCOMPARE(extInfo["memoryMap"]
                         .toObject()["userExpansionPak"]
                         .toObject()["activeModules"]
                         .toArray()
                         .size(),
                     1);
            const auto expRoutine = expFlow[3].toObject();
            QVERIFY2(expRoutine["conclusive"].toBool() && expRoutine["passed"].toBool(),
                     qPrintable(QString::fromUtf8(QJsonDocument(expRoutine).toJson())));

            const QString expRomPath = tempDir.filePath("exp_" + QFileInfo(romFile).fileName());
            const auto expBuilt = rebuild(p, tools, tempDir.filePath("build_exp"));
            exportRom(p, expBuilt, expRomPath);
            const auto reopenedExp = Rom::open(expRomPath);
            const auto uext = UserExtensionPlacement::read(reopenedExp);
            QVERIFY(uext.has_value());
            QCOMPARE(uext->ramAddress, 0x80500000U);
            QVERIFY(uext->bssBytes >= 16U);

            // Disable both patches, re-export, and verify LC06UEXT is cleanly removed.
            runAgentCommands(
                p,
                QJsonArray{QJsonObject{{"op", "patch.enable"},
                                       {"id", "centurion_exp_mod"},
                                       {"enabled", false}},
                           QJsonObject{
                               {"op", "patch.enable"}, {"id", "hook_2831e0"}, {"enabled", false}}},
                libRoot, tools, edited);
            const auto cleanedBuilt = rebuild(p, tools, tempDir.filePath("build_clean"));
            QVERIFY(!UserExtensionPlacement::read(Rom::fromBytes(cleanedBuilt.image)).has_value());

            // 5. Real retail FPU routine.check on func_002152FC (sdc1 $f20 prologue) with placements + stopAddress.
            const auto retailFpuCheck = runAgentCommands(
                p,
                QJsonArray{QJsonObject{
                    {"op", "routine.check"},
                    {"useProjectBuild", true},
                    {"entry", QJsonObject{{"symbol", "func_002152FC"}}},
                    {"placements", QJsonArray{"resource-loader-00213b10"}},
                    {"stopAddress", "0x801d2054"}, // Right after prologue stack + sdc1 $f20, 40($sp)
                    {"cases",
                     QJsonArray{QJsonObject{{"name", "prologue-sdc1-f20"},
                                            {"registers", QJsonObject{{"a0", "0x80020000"}}},
                                            {"floatRegisters", QJsonObject{{"f20", 12.5}}},
                                            {"memory", QJsonArray{QJsonObject{
                                                           {"address", "0x80020000"},
                                                           {"size", 64},
                                                           {"writable", true}}}}}}}}},
                libRoot, tools, readEdited)[0]
                                            .toObject();
            QVERIFY2(retailFpuCheck["conclusive"].toBool() && retailFpuCheck["passed"].toBool(),
                     qPrintable(QString::fromUtf8(QJsonDocument(retailFpuCheck).toJson())));

            // 6. Save/Army builder (Centurion + Soldiers + Legion) + playtest.seed + headless simulators.
            const QString armyPath = tempDir.filePath("centurion_army.sra");
            const QString seededPath = tempDir.filePath("seeded_mission.sra");
            const auto saveAndSim = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{
                        {"op", "save.edit"},
                        {"newArmy", true},
                        {"outputFile", armyPath},
                        {"edits",
                         QJsonArray{
                             QJsonObject{{"action", "setReserveSoldiers"}, {"count", 9}},
                             QJsonObject{{"action", "createSquad"},
                                         {"recruitClassId", 34}, // Centurion (Male), leadership 2
                                         {"name", "Marcus"},
                                         {"level", 15},
                                         {"cell", 4}},
                             QJsonObject{{"action", "createSquad"},
                                         {"recruitClassId", 6},
                                         {"name", "Valeria"},
                                         {"level", 12},
                                         {"cell", 4}}}}},
                    QJsonObject{{"op", "save.inspect"}, {"file", armyPath}}},
                libRoot, tools, readEdited);
            const auto editedSummary = saveAndSim[0].toObject()["applied"].toArray();
            const int marcusSquad = editedSummary[1].toObject()["squad"].toInt();
            const int valeriaSquad = editedSummary[2].toObject()["squad"].toInt();
            QVERIFY(marcusSquad >= 0 && valeriaSquad >= 0);

            const QString legionPath = tempDir.filePath("legion_army.sra");
            const auto legionAndSim = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{
                        {"op", "save.edit"},
                        {"file", armyPath},
                        {"outputFile", legionPath},
                        {"edits",
                         QJsonArray{
                             QJsonObject{
                                 {"action", "addSoldierGroup"}, {"squad", marcusSquad}, {"cell", 1}},
                             QJsonObject{
                                 {"action", "createLegion"}, {"commanderSquad", marcusSquad}},
                             QJsonObject{
                                 {"action", "joinLegion"}, {"legion", 0}, {"squad", valeriaSquad}}}}},
                    QJsonObject{{"op", "playtest.seed"},
                                {"choice", 0},
                                {"saveFile", legionPath},
                                {"outputSave", seededPath}},
                    QJsonObject{{"op", "save.inspect"}, {"file", seededPath}},
                    QJsonObject{{"op", "scene.check"}, {"selector", 12}, {"maxUpdates", 40}},
                    QJsonObject{{"op", "effect.check"}, {"attack", 55}, {"maxFrames", 300}},
                    QJsonObject{{"op", "route.check"}, {"classes", QJsonArray{34, 1, 1, 1, 1}}},
                    QJsonObject{{"op", "route.check"}, {"scenario", 1}, {"squad", 0}}},
                libRoot, tools, readEdited);

            const auto seededInspect = legionAndSim[2].toObject();
            QCOMPARE(seededInspect["legions"].toArray().size(), 1);
            QVERIFY(seededInspect["legions"].toArray()[0].toObject()["squads"].toArray().size() >= 2);
            QVERIFY(legionAndSim[3].toObject()["updatesRun"].toInt() > 0);
            QVERIFY(legionAndSim[4].toObject()["framesRun"].toInt() > 0);
            QVERIFY(legionAndSim[5].toObject().contains("movementType"));
            QVERIFY(legionAndSim[6].toObject().contains("reachable"));

            // Master source ROM remains 100% untouched.
            QCOMPARE(sha256(Rom::open(romFile).bytes()), originalSha);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void fieldTestBatchFixesAndRomToolbox() {
        const QString romFile = testRomPath();
        const QString tools = testToolsPath();
        if (romFile.isEmpty() || !QFileInfo::exists(romFile) || tools.isEmpty())
            QSKIP("Requires LORDLY_TEST_ROM (US Rev 0) and .local/n64-toolchain");

        try {
            const QString libRoot = QStringLiteral(LORDLY_SOURCE_DIR);
            const auto masterRom = Rom::open(romFile);
            QVERIFY(masterRom.isVanillaRetail());
            const auto catalog = loadCatalog();
            QTemporaryDir tempDir;
            QVERIFY(tempDir.isValid());

            // 1. 1-based campaign.map / campaign.map.set + artwork preservation across domain.set
            {
                auto p = Project::fromRom(masterRom, catalog);
                p.loadTexts();
                bool edited = false;

                // Node 0 must be rejected at bounds check
                QVERIFY_THROWS_EXCEPTION(
                    Error,
                    runAgentCommands(
                        p,
                        QJsonArray{QJsonObject{{"op", "campaign.map.set"},
                                               {"node", QJsonObject{{"id", 0}, {"x", 100}, {"y", 100}}}}},
                        libRoot, tools, edited));

                QImage bgImg(512, 320, QImage::Format_ARGB32);
                bgImg.fill(QColor(24, 48, 72));
                const QString bgPath = tempDir.filePath("map_bg.png");
                QVERIFY(bgImg.save(bgPath, "PNG"));

                const auto mapBatch = runAgentCommands(
                    p,
                    QJsonArray{
                        QJsonObject{{"op", "campaign.map"}},
                        QJsonObject{{"op", "campaign.map.set"},
                                    {"node", QJsonObject{{"id", 40},
                                                         {"name", "Edge Keep"},
                                                         {"x", 220},
                                                         {"y", 140},
                                                         {"description", "Northern frontier keep."}}},
                                    {"addRoad", QJsonObject{{"from", 1},
                                                            {"to", 40},
                                                            {"waypoints", QJsonArray{QJsonValue(QJsonArray{150, 120})}}}}},
                        QJsonObject{{"op", "artwork.import"},
                                    {"kind", "campaignBackground"},
                                    {"file", bgPath},
                                    {"dither", false}},
                        QJsonObject{{"op", "domain.set"},
                                    {"name", "campaignMap"},
                                    {"value", QJsonObject{{"version", 1},
                                                          {"nodes", QJsonObject{{"1", QJsonArray{100, 100, 1}}}},
                                                          {"roads", QJsonObject{}}}}},
                        QJsonObject{{"op", "domain"}, {"name", "campaignMap"}},
                        QJsonObject{{"op", "artwork.export"}, {"kind", "campaignIcon"}, {"id", 0}},
                        QJsonObject{{"op", "artwork.export"}, {"kind", "campaignMapPreview"}},
                        QJsonObject{{"op", "text.set"}, {"attackId", 5}, {"text", "Heavy downward slash."}},
                        QJsonObject{{"op", "text"}, {"bank", "actions"}, {"query", "downward"}},
                        QJsonObject{{"op", "changes"}, {"structured", true}}},
                    libRoot, tools, edited);

                const auto initialMap = mapBatch[0].toObject();
                QCOMPARE(initialMap["nodes"].toArray().size(), 40);
                QCOMPARE(initialMap["nodes"].toArray()[0].toObject()["id"].toInt(), 1);
                QCOMPARE(initialMap["nodes"].toArray()[39].toObject()["id"].toInt(), 40);

                const int addedRoad = mapBatch[1].toObject()["addedRoadId"].toInt();
                QVERIFY(addedRoad >= 40);

                // domain.set without "artwork" preserved earlier artwork.import!
                const auto cmapDomain = mapBatch[4].toObject();
                QVERIFY(cmapDomain.contains("artwork"));
                QVERIFY(mapBatch[5].toObject()["width"].toInt() > 0);
                QCOMPARE(mapBatch[6].toObject()["width"].toInt(), 512);
                QCOMPARE(mapBatch[8].toArray().size(), 1);
                QVERIFY(mapBatch[9].isArray() && !mapBatch[9].toArray().isEmpty());
            }

            // 2. Expanded slot 69 blank scenario + New Campaign + addSquad on empty scenario +
            //    battlefield city paving/90-deg rotation + 4 added custom-scenario POI sites +
            //    customStoryFlags + expansionPak C module (LCFLAGS1 + LC06UEXT coexistence) + deterministic reopen!
            {
                auto p = Project::fromRom(masterRom, catalog);
                p.loadTexts();
                p.loadPromotion();
                p.loadShops();
                p.loadConsumableEffects();
                p.loadEncounters();
                bool edited = false;

                const auto unusedRes = runAgentCommands(
                    p,
                    QJsonArray{
                        QJsonObject{{"op", "world.towns"}, {"unusedOnly", true}},
                        QJsonObject{{"op", "battlefield"}, {"key", 1}, {"includeCityAssets", true}}},
                    libRoot, tools, edited);
                const auto unusedTowns = unusedRes[0].toArray();
                QVERIFY(unusedTowns.size() >= 4);
                const auto cityAssets = unusedRes[1].toObject()["cityAssets"].toArray();
                QVERIFY(!cityAssets.isEmpty());
                QVERIFY(cityAssets[0].toObject()["bounds"].isObject());
                QCOMPARE(unusedRes[1].toObject()["modelByteLimit"].toInt(), 524288);
                const QString cityAssetId = cityAssets[0].toObject()["id"].toString();
                const auto wb = unusedRes[1].toObject()["worldBounds"].toObject();
                const double cx = wb["x"].toDouble() + wb["width"].toDouble() * 0.5;
                const double cz = wb["y"].toDouble() + wb["height"].toDouble() * 0.5;
                const int tA = unusedTowns[0].toObject()["id"].toInt();
                const int tB = unusedTowns[1].toObject()["id"].toInt();
                const int tC = unusedTowns[2].toObject()["id"].toInt();
                const int tD = unusedTowns[3].toObject()["id"].toInt();

                runAgentCommands(
                    p,
                    QJsonArray{
                        QJsonObject{{"op", "create"},
                                    {"kind", "scenarios"},
                                    {"targetKey", 69},
                                    {"template", 1},
                                    {"mode", "blank"},
                                    {"name", "Valley Keep"}},
                        QJsonObject{{"op", "campaign.setup.set"},
                                    {"initialize", true},
                                    {"location", 1},
                                    {"goth", 7500}},
                        QJsonObject{{"op", "scenario.set"},
                                    {"id", 69},
                                    {"addSquadTemplateRow", -1},
                                    {"addSquad",
                                     QJsonObject{{"x", 160},
                                                 {"z", 140},
                                                 {"members", QJsonArray{QJsonObject{{"classId", 6},
                                                                                    {"cell", 4}}}}}}},
                        QJsonObject{{"op", "battlefield.set"},
                                    {"id", 69},
                                    {"paint", QJsonObject{{"terrain", 32},
                                                          {"radius", 3.0},
                                                          {"stroke", QJsonArray{QJsonValue(QJsonArray{cx, cz})}}}},
                                    {"placeCity", QJsonObject{{"asset", cityAssetId},
                                                              {"x", cx},
                                                              {"z", cz},
                                                              {"rotation", 90}}}},
                        QJsonObject{{"op", "world.town.set"},
                                    {"id", tA},
                                    {"name", "Tavern Row"},
                                    {"shopId", 1}},
                        QJsonObject{{"op", "world.scenario.set"},
                                    {"id", 69},
                                    {"addSites",
                                     QJsonArray{
                                         QJsonObject{{"townId", tA}, {"allegiance", "allied"}, {"worldX", cx - wb["width"].toDouble() * 0.15}, {"worldZ", cz - wb["height"].toDouble() * 0.15}},
                                         QJsonObject{{"townId", tB}, {"allegiance", "neutral"}, {"worldX", cx + wb["width"].toDouble() * 0.15}, {"worldZ", cz - wb["height"].toDouble() * 0.15}},
                                         QJsonObject{{"townId", tC}, {"allegiance", "allied"}, {"x", 96}, {"z", 96}},
                                         QJsonObject{{"townId", tD}, {"allegiance", "enemy"}, {"x", 160}, {"z", 160}}}}},
                        QJsonObject{{"op", "world.scenario.set"}, {"id", 69}, {"removeSiteRow", 5}},
                        QJsonObject{{"op", "artwork.export"}, {"kind", "battlefieldPreview"}, {"key", 69}, {"pixels", 256}},
                        QJsonObject{{"op", "create"}, {"kind", "storyFlags"}, {"name", "VisitedTavern"}},
                        QJsonObject{{"op", "patch.put"},
                                    {"patch", QJsonObject{{"id", "ext_with_flags"},
                                                          {"allocation", "expansionPak"},
                                                          {"language", "c"},
                                                          {"source", "int helper_fn(int v) { return v + 42; }\n"}}}}},
                    libRoot, tools, edited);

                const auto wsCheck = runAgentCommands(
                    p, QJsonArray{QJsonObject{{"op", "world.scenario"}, {"id", 69}}}, libRoot, tools,
                    edited)[0]
                                         .toObject();
                QCOMPARE(wsCheck["sites"].toArray().size(), 5); // 2 base + 4 added - 1 removed
                QCOMPARE(wsCheck["sites"].toArray()[2].toObject()["allegianceRaw"].toInt(), 0x2002);
                QCOMPARE(wsCheck["sites"].toArray()[0].toObject()["deployableHq"].toBool(), true);
                QCOMPARE(wsCheck["sites"].toArray()[2].toObject()["deployableHq"].toBool(), false);

                const auto built = rebuild(p, tools, tempDir.filePath("build_69"));
                const QString outV64 = tempDir.filePath("valley_keep.v64");
                exportRom(p, built, outV64);

                // Verify both LC06UEXT and LCFLAGS1 coexist and reopen deterministically!
                for (int attempt = 0; attempt < 5; ++attempt) {
                    const auto reopenedRom = Rom::open(outV64);
                    QVERIFY(!reopenedRom.isVanillaRetail());
                    QVERIFY(UserExtensionPlacement::read(reopenedRom).has_value());
                    auto reopenedProj = Project::fromRom(reopenedRom, catalog);
                    reopenedProj.loadWorld();
                    reopenedProj.loadSceneEvents();
                    QCOMPARE(reopenedProj.world()->siteCount(69), 5);
                }
            }

            // 3. Direct ROM Toolbox: bytes/asset/lzss struct schemas, rom.map, rom.diff,
            //    patch.check protectedSpanConflicts, hex/lha/romTail patches, and patch-aware reopen!
            {
                auto p = Project::fromRom(masterRom, catalog);
                p.loadTexts();
                bool edited = false;

                const auto assetsList = runAgentCommands(
                    p, QJsonArray{QJsonObject{{"op", "assets"}, {"query", "s_map"}}}, libRoot, tools,
                    edited)[0]
                                            .toArray();
                QVERIFY(!assetsList.isEmpty());
                const qint64 lhaOffset = assetsList[0].toObject()["offset"].toInteger();

                const auto toolboxReads = runAgentCommands(
                    p,
                    QJsonArray{
                        QJsonObject{{"op", "bytes"},
                                    {"offset", "0x645cc"},
                                    {"size", 36},
                                    {"stride", 12},
                                    {"schema", QJsonArray{
                                                   QJsonObject{{"name", "namePtr"}, {"offset", 0}, {"type", "ptr"}},
                                                   QJsonObject{{"name", "price"}, {"offset", 6}, {"type", "u16"}}}}},
                        QJsonObject{{"op", "asset"}, {"offset", lhaOffset}},
                        QJsonObject{{"op", "rom.map"}, {"filter", "free"}, {"minFreeBytes", 256}},
                        QJsonObject{{"op", "records"}, {"table", "consumables"}, {"ids", QJsonArray{1}}, {"includeHex", true}},
                        QJsonObject{{"op", "patch.check"},
                                    {"patch", QJsonObject{{"id", "warn_span"},
                                                          {"language", "hex"},
                                                          {"offset", "0x1278d4"},
                                                          {"hex", "00 00 00 00"},
                                                          {"autoExpectedSha256", true}}}}},
                    libRoot, tools, edited);

                const auto bytesRes = toolboxReads[0].toObject();
                QCOMPARE(bytesRes["rows"].toArray().size(), 3);
                QVERIFY(bytesRes["hex"].toString().size() == 72);
                QVERIFY(bytesRes["rows"].toArray()[1].toObject()["fields"].toObject()["price"].toInt() > 0);
                QVERIFY(!toolboxReads[1].toObject()["hex"].toString().isEmpty());
                QVERIFY(!toolboxReads[2].toObject()["freePaddingRuns"].toArray().isEmpty());
                QCOMPARE(toolboxReads[3].toArray()[0].toObject()["hex"].toString().size(), 24);
                QVERIFY(!toolboxReads[4].toObject()["protectedSpanConflicts"].toArray().isEmpty());

                // Apply byte-aligned hex patch (3 bytes), record bytePatches, romTail + repoint, AND
                // an intentional in-place patch overlapping 0x1278d4 to verify patch-aware export!
                runAgentCommands(
                    p,
                    QJsonArray{
                        QJsonObject{{"op", "set"},
                                    {"table", "consumables"},
                                    {"ids", QJsonArray{1}},
                                    {"bytePatches", QJsonArray{QJsonObject{{"offset", 9}, {"value", 77}}}}},
                        QJsonObject{{"op", "patch.put"},
                                    {"patch", QJsonObject{{"id", "odd_hex_edit"},
                                                          {"language", "hex"},
                                                          {"offset", "0x645d5"},
                                                          {"hex", "11 22 33  # 3-byte unaligned data edit"},
                                                          {"autoExpectedSha256", true}}}},
                        QJsonObject{{"op", "patch.put"},
                                    {"patch", QJsonObject{{"id", "tail_table"},
                                                          {"language", "data"},
                                                          {"allocation", "romTail"},
                                                          {"stride", 4},
                                                          {"rows", QJsonArray{
                                                                       QJsonObject{{"row", 0},
                                                                                   {"fields", QJsonArray{QJsonObject{
                                                                                                  {"offset", 0},
                                                                                                  {"type", "u32"},
                                                                                                  {"value", "0xdeadbeef"}}}}}}}}}},
                        QJsonObject{{"op", "patch.put"},
                                    {"patch", QJsonObject{{"id", "intentional_site_hook"},
                                                          {"language", "hex"},
                                                          {"offset", "0x1278d4"},
                                                          {"hex", "24 02 00 01"},
                                                          {"autoExpectedSha256", true}}}}},
                    libRoot, tools, edited);

                const auto diffRes = runAgentCommands(
                    p, QJsonArray{QJsonObject{{"op", "rom.diff"}}}, libRoot, tools, edited)[0]
                                         .toObject();
                QVERIFY(!diffRes["identical"].toBool());
                QVERIFY(diffRes["cic6102ChecksumValid"].toBool());
                QVERIFY(diffRes["changedSpanCount"].toInt() >= 3);

                const auto patchedBuilt = rebuild(p, tools, tempDir.filePath("build_patched"));
                const QString patchedOut = tempDir.filePath("patched_toolbox.v64");
                exportRom(p, patchedBuilt, patchedOut);

                // Subprocess CLI raw-ROM fallback & non-vanilla warning check on patchedOut!
                const QString cliExe = QDir(QCoreApplication::applicationDirPath())
                                           .filePath("LordlyCaliber-cli.exe");
                if (QFileInfo::exists(cliExe)) {
                    QProcess proc;
                    proc.start(cliExe, {"--rom", patchedOut, "--read-batch", "--commands", "-"});
                    proc.write("[{\"op\":\"bytes\",\"offset\":\"0x1278d4\",\"size\":4},"
                               "{\"op\":\"rom.map\",\"filter\":\"free\"}]\n");
                    proc.closeWriteChannel();
                    QVERIFY(proc.waitForFinished(30000));
                    QCOMPARE(proc.exitCode(), 0);
                    const auto env = QJsonDocument::fromJson(proc.readAllStandardOutput()).object();
                    QCOMPARE(env["vanillaRom"].toBool(), false);
                    QVERIFY(!env["warnings"].toArray().isEmpty());
                    const auto batchRes = env["results"].toArray();
                    QCOMPARE(batchRes[0].toObject()["ok"].toBool(), true);
                    QCOMPARE(batchRes[0].toObject()["result"].toObject()["hex"].toString(),
                             QString("24020001"));

                    // Also test --workspace - accepting JSON array [...] and save "file"!
                    const QString wsSavePath = tempDir.filePath("ws_array_save.lcproject");
                    QProcess wsProc;
                    wsProc.start(cliExe, {"--rom", romFile, "--workspace", "-"});
                    wsProc.write(QJsonDocument(QJsonArray{
                                     QJsonObject{{"op", "openPage"}, {"page", "Names and Descriptions"}},
                                     QJsonObject{{"op", "save"}, {"file", wsSavePath}}})
                                     .toJson(QJsonDocument::Compact));
                    wsProc.closeWriteChannel();
                    QVERIFY(wsProc.waitForFinished(90000));
                    QCOMPARE(wsProc.exitCode(), 0);
                    QVERIFY(QFileInfo::exists(wsSavePath));
                }
            }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void blindBatchFixes20261206() {
        const QString romFile = testRomPath();
        const QString tools = testToolsPath();
        if (romFile.isEmpty() || !QFileInfo::exists(romFile) || tools.isEmpty())
            QSKIP("Requires LORDLY_TEST_ROM (US Rev 0) and .local/n64-toolchain");

        try {
            const QString libRoot = QStringLiteral(LORDLY_SOURCE_DIR);
            const auto masterRom = Rom::open(romFile);
            const auto catalog = loadCatalog();
            auto p = Project::fromRom(masterRom, catalog);
            p.loadTexts();
            bool edited = false;

            // 1. encounters 1-based (omitted pool = 1..45, pool 45 editable via encounter.set)
            const auto encRes = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{{"op", "encounters"}},
                    QJsonObject{{"op", "encounters"}, {"pool", 45}},
                    QJsonObject{{"op", "encounter.set"},
                                {"poolSlot", QJsonObject{{"pool", 45},
                                                         {"slot", 0},
                                                         {"firstClassId", 1},
                                                         {"secondClassId", 2}}}}},
                libRoot, tools, edited);
            const auto allPools = encRes[0].toObject()["pools"].toArray();
            QCOMPARE(allPools.size(), 45);
            QCOMPARE(allPools.first().toObject()["pool"].toInt(), 1);
            QCOMPARE(allPools.last().toObject()["pool"].toInt(), 45);
            QCOMPARE(encRes[1].toObject()["pools"].toArray().size(), 1);
            QCOMPARE(encRes[1].toObject()["pools"].toArray()[0].toObject()["pool"].toInt(), 45);
            QVERIFY_THROWS_EXCEPTION(
                Error, runAgentCommands(p, QJsonArray{QJsonObject{{"op", "encounters"}, {"pool", 0}}},
                                        libRoot, tools, edited));

            // 2. rules.set leaderAffinity partial rows/values merge
            const auto laRes = runAgentCommands(
                p,
                QJsonArray{QJsonObject{
                    {"op", "rules.set"},
                    {"leaderAffinity",
                     QJsonObject{{"values", QJsonObject{{"9", QJsonArray{15, 12, 12, 12}}}}}}}},
                libRoot, tools, edited);
            const auto row9 =
                laRes[0].toObject()["leaderAffinity"].toObject()["rows"].toObject()["9"].toArray();
            QCOMPARE(row9.size(), 4);
            QCOMPARE(row9[0].toInt(), 15);
            QCOMPARE(row9[1].toInt(), 12);

            // 3. create custom class (165) + custom attack (159), then run effect.check on both!
            const auto createRes = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{{"op", "create"}, {"kind", "classes"}, {"name", "Apex Tamer"}, {"template", 9}},
                    QJsonObject{{"op", "create"}, {"kind", "attacks"}, {"name", "Snare Volley"}, {"template", 12}}},
                libRoot, tools, edited);
            const int customCls = createRes[0].toInt();
            const int customAtk = createRes[1].toInt();
            QVERIFY(customCls >= 165);
            QVERIFY(customAtk >= 159);
            const auto effRes = runAgentCommands(
                p,
                QJsonArray{QJsonObject{{"op", "effect.check"},
                                       {"attack", customAtk},
                                       {"sourceClass", customCls},
                                       {"targetCount", 3}}},
                libRoot, tools, edited);
            QVERIFY(effRes[0].toObject()["framesRun"].toInt() > 0);

            // 4. save.edit setSquadSupplies with 4 items (right-padded to 10) and "items" alias
            const auto saveRes = runAgentCommands(
                p,
                QJsonArray{QJsonObject{
                    {"op", "save.edit"},
                    {"newArmy", true},
                    {"edits",
                     QJsonArray{
                         QJsonObject{{"action", "setTableValue"},
                                     {"table", "consumables"},
                                     {"row", 0},
                                     {"values", QJsonObject{{"id", 1}, {"count", 2}}}},
                         QJsonObject{{"action", "setTableValue"},
                                     {"table", "consumables"},
                                     {"row", 1},
                                     {"values", QJsonObject{{"id", 2}, {"count", 2}}}},
                         QJsonObject{{"action", "createSquad"},
                                     {"recruitClassId", 9},
                                     {"name", "Tamer"},
                                     {"level", 10},
                                     {"cell", 4}},
                         QJsonObject{{"action", "setSquadSupplies"},
                                     {"squad", 0},
                                     {"items", QJsonArray{1, 2}}}}}}},
                libRoot, tools, edited);
            QCOMPARE(saveRes[0].toObject()["applied"].toArray().size(), 4);

            // 5. events row filter + event.set trees aliases ("steps", "town")
            const auto evRes = runAgentCommands(
                p,
                QJsonArray{QJsonObject{{"op", "events"}, {"row", 4}},
                           QJsonObject{{"op", "events"}, {"row", 4}, {"allSites", true}}},
                libRoot, tools, edited);
            const auto row4Sites = evRes[0].toObject()["sites"].toArray();
            const auto allEvSites = evRes[1].toObject()["sites"].toArray();
            QVERIFY(!row4Sites.isEmpty());
            QVERIFY(row4Sites.size() < allEvSites.size());
            for (const auto &sv : row4Sites)
                QCOMPARE(sv.toObject()["row"].toInt(), 4);

            // 6. read endLine clamps to EOF & find excludes search-corpus.json
            const auto readFindRes = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{{"op", "read"},
                                {"path", "game/tools/clock.c"},
                                {"startLine", 1},
                                {"endLine", 9999}},
                    QJsonObject{{"op", "find"},
                                {"query", "lc_clock"},
                                {"scope", "sources"},
                                {"limit", 10}}},
                libRoot, tools, edited);
            QVERIFY(!readFindRes[0].toObject()["text"].toString().isEmpty());
            for (const auto &hv : readFindRes[1].toArray()) {
                const auto hit = hv.toObject();
                QVERIFY(!hit["path"].toString().endsWith("search-corpus.json"));
                QVERIFY(hit["text"].toString().size() <= 340);
            }

            // 7. rename consumable with newline (\n -> \x10c) round-trip
            runAgentCommands(
                p,
                QJsonArray{QJsonObject{
                    {"op", "rename"}, {"kind", "consumables"}, {"id", 4}, {"name", "Heal\nLeaf"}}},
                libRoot, tools, edited);
            QCOMPARE(p.nameTables()->consumableName(4), QString("Heal\nLeaf"));

            // 8. attack.set specific field name on invalid afterEffect
            try {
                runAgentCommands(
                    p,
                    QJsonArray{QJsonObject{
                        {"op", "attack.set"}, {"id", 1}, {"afterEffect", 99}}},
                    libRoot, tools, edited);
                QFAIL("Expected attack.set afterEffect range error");
            } catch (const Error &e) {
                QVERIFY(QString::fromUtf8(e.what()).contains("afterEffect"));
            }

            // 9. save_runtime patch.check with customStoryFlags (expandedArmies=false) includes capacity-save.h
            auto pFlag = Project::fromRom(masterRom, catalog);
            const auto flagOut = runAgentCommands(
                pFlag,
                QJsonArray{
                    QJsonObject{{"op", "create"}, {"kind", "storyFlags"}, {"name", "Night Bonus"}},
                    QJsonObject{
                        {"op", "event.set"},
                        {"trees",
                         QJsonObject{
                             {"row", 4},
                             {"trees",
                              QJsonArray{QJsonObject{
                                  {"id", "night_bonus_evt"},
                                  {"name", "Night Bonus"},
                                  {"group", 1},
                                  {"steps",
                                   QJsonArray{QJsonObject{
                                       {"type", "if"},
                                       {"condition",
                                        QJsonObject{{"type", "town"}, {"town", 19}}},
                                       {"then",
                                        QJsonArray{QJsonObject{{"type", "flag"},
                                                               {"flag", 256},
                                                               {"value", 1}}}},
                                       {"else", QJsonArray{}}}}}}}}}}}},
                libRoot, tools, edited);
            QVERIFY(flagOut[0].toInt() >= 256);
            const auto extOpts = runAgentCommands(
                pFlag,
                QJsonArray{QJsonObject{{"op", "extension.options"}, {"details", true}}},
                libRoot, tools, edited)[0]
                                     .toObject();
            QJsonObject saveMod;
            for (const auto &mv : extOpts["modules"].toArray()) {
                if (mv.toObject()["module"].toString() == "save_runtime")
                    saveMod = mv.toObject();
            }
            QVERIFY(!saveMod.isEmpty());
            QVERIFY(saveMod["headers"].toArray().contains(QString("capacity-save.h")));
            const auto checkSavePatch = runAgentCommands(
                pFlag,
                QJsonArray{QJsonObject{
                    {"op", "patch.check"},
                    {"patch",
                     QJsonObject{{"id", "test_save_rt"},
                                 {"module", "save_runtime"},
                                 {"language", "c"},
                                 {"expectedSourceSha256",
                                  saveMod["expectedSourceSha256"].toString()},
                                 {"source", saveMod["source"].toString()}}}}},
                libRoot, tools, edited)[0]
                                            .toObject();
            QVERIFY2(checkSavePatch["preflightPassed"].toBool(),
                     qPrintable(QString::fromUtf8(QJsonDocument(checkSavePatch).toJson())));

            // 10. Text-bank overflow caught by issues with bank name before export!
            auto pText = Project::fromRom(masterRom, catalog);
            pText.loadTexts();
            quint32 lcg = 0x12345678u;
            for (int id = 1; id <= 30; ++id) {
                QString filler;
                for (int ch = 0; ch < 120; ++ch) {
                    lcg = lcg * 1664525u + 1013904223u;
                    filler += QChar('A' + int((lcg >> 24) % 26));
                }
                pText.setText("consumables", id, filler);
            }
            const auto iss = runAgentCommands(
                pText, QJsonArray{QJsonObject{{"op", "issues"}}}, libRoot, tools, edited)[0]
                                 .toArray();
            // Consumable descriptions now relocate cleanly via LC05TEXT on US Rev 0,
            // so expanded descriptions report no fixed-capacity overflow error.
            for (const auto &iv : iss) {
                const QString msg = iv.toObject()["message"].toString();
                QVERIFY2(!(msg.contains("consumables", Qt::CaseInsensitive) &&
                           msg.contains("Resource needs", Qt::CaseInsensitive)),
                         qPrintable(msg));
            }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void legionDoctrineCliReportRegressions() {
        // 1. save.edit schema exposes per-action oneOf parameters (no ROM needed).
        const auto saveEditSchema = agentSchema("save.edit");
        const auto oneOf = saveEditSchema["definition"]
                               .toObject()["request"]
                               .toObject()["properties"]
                               .toObject()["edits"]
                               .toObject()["items"]
                               .toObject()["oneOf"]
                               .toArray();
        QVERIFY2(oneOf.size() >= 15,
                 qPrintable(QString::fromUtf8(QJsonDocument(saveEditSchema).toJson())));
        const QString schemaJson = QString::fromUtf8(QJsonDocument(oneOf).toJson());
        QVERIFY(schemaJson.contains("commanderSquad"));
        QVERIFY(schemaJson.contains("fromReserve"));
        QVERIFY(schemaJson.contains("setTableValue"));
        QVERIFY(schemaJson.contains("createCharacter"));

        const QString romFile = testRomPath();
        const QString tools = testToolsPath();
        if (romFile.isEmpty() || !QFileInfo::exists(romFile) || tools.isEmpty())
            QSKIP("LORDLY_TEST_ROM and N64 toolchain required for CLI report regression tests");

        try {
            const QString libRoot = QStringLiteral(LORDLY_SOURCE_DIR);
            const auto masterRom = Rom::open(romFile);
            const auto catalog = loadCatalog();
            bool edited = false;

            // 2. createCharacter rejects misplaced squad/cell; createLegion hints commanderSquad.
            auto pSave = Project::fromRom(masterRom, catalog);
            try {
                runAgentCommands(
                    pSave,
                    QJsonArray{QJsonObject{
                        {"op", "save.edit"},
                        {"newArmy", true},
                        {"edits", QJsonArray{QJsonObject{{"action", "createCharacter"},
                                                         {"classId", 2},
                                                         {"squad", 0},
                                                         {"cell", 4}}}}}},
                    libRoot, tools, edited);
                QFAIL("Expected createCharacter to reject squad/cell");
            } catch (const Error &e) {
                const QString msg = QString::fromUtf8(e.what());
                QVERIFY2(msg.contains("fromReserve") && msg.contains("createSquad"),
                         qPrintable(msg));
            }
            try {
                runAgentCommands(
                    pSave,
                    QJsonArray{QJsonObject{
                        {"op", "save.edit"},
                        {"newArmy", true},
                        {"edits", QJsonArray{QJsonObject{{"action", "createLegion"},
                                                         {"squad", 0}}}}}},
                    libRoot, tools, edited);
                QFAIL("Expected createLegion to hint commanderSquad");
            } catch (const Error &e) {
                QVERIFY2(QString::fromUtf8(e.what()).contains("commanderSquad"), e.what());
            }

            // 3. playtest.seed validates custom class 165 against --project (not just vanilla --rom).
            auto pCustom = Project::fromRom(masterRom, catalog);
            const int newClassId = pCustom.appendClass(5, "War Marshal");
            QCOMPARE(newClassId, 165);
            QTemporaryDir tempDir;
            QVERIFY(tempDir.isValid());
            const QString donorPath = tempDir.filePath("war_marshal_donor.sra");
            const QString seededPath = tempDir.filePath("war_marshal_seeded.sra");
            runAgentCommands(
                pCustom,
                QJsonArray{
                    QJsonObject{{"op", "save.edit"},
                                {"newArmy", true},
                                {"outputFile", donorPath},
                                {"edits", QJsonArray{QJsonObject{{"action", "createSquad"},
                                                                 {"recruitClassId", newClassId},
                                                                 {"name", "Marshal"},
                                                                 {"level", 10},
                                                                 {"cell", 4}}}}},
                    QJsonObject{{"op", "playtest.seed"},
                                {"mission", "Tenne"},
                                {"saveFile", donorPath},
                                {"outputSave", seededPath}}},
                libRoot, tools, edited);
            QVERIFY(QFileInfo::exists(seededPath));
            QFile seededFile(seededPath);
            QVERIFY(seededFile.open(QIODevice::ReadOnly));
            const auto seededDoc =
                SaveDocument::open(masterRom, seededFile.readAll(),
                                   int(pCustom.records(Table::Classes).size()));
            QVERIFY(seededDoc.battery());

            // 4. expansionPak C module compiles with #include "game/..." shared domain headers.
            auto pExp = Project::fromRom(masterRom, catalog);
            const QString expHeaderSrc =
                "#include \"game/battle_roster_types.h\"\n"
                "#include \"game/equipment_data.h\"\n"
                "#include \"game/map_unit.h\"\n"
                "#include \"game/army_records.h\"\n"
                "#include \"game/battle_clash.h\"\n"
                "#include \"game/army_org.h\"\n"
                "int read_shared_domains(const BattleRosterRecord *row, const EquipmentRecord *eq,\n"
                "                        const MapUnit *unit, const SquadRecord *sq,\n"
                "                        const BattleClashDescriptor *clash,\n"
                "                        const ArmyOrgWorkspace *org) {\n"
                "    return row->primary_class_id.bytes.low + row->level + eq->category +\n"
                "           unit->squad_index + sq->members[0] + clash->terrain + org->squad_count;\n"
                "}\n";
            const auto expCheck = runAgentCommands(
                pExp,
                QJsonArray{QJsonObject{
                    {"op", "patch.check"},
                    {"patch", QJsonObject{{"id", "exp_with_game_header"},
                                          {"allocation", "expansionPak"},
                                          {"language", "c"},
                                          {"source", expHeaderSrc}}}}},
                libRoot, tools, edited)[0]
                                      .toObject();
            QVERIFY2(expCheck["preflightPassed"].toBool(),
                     qPrintable(QString::fromUtf8(QJsonDocument(expCheck).toJson())));

            // 5. Failing save.edit invoked through LordlyCaliber-cli.exe exits with non-zero code 1.
            const QString cliExe =
                QDir(QCoreApplication::applicationDirPath()).filePath("LordlyCaliber-cli.exe");
            if (QFileInfo::exists(cliExe)) {
                const QString badCmdPath = tempDir.filePath("bad_save_edit.json");
                const QString missingOut = tempDir.filePath("should_not_exist.sra");
                QFile cmdFile(badCmdPath);
                QVERIFY(cmdFile.open(QIODevice::WriteOnly));
                cmdFile.write(QJsonDocument(
                                  QJsonArray{QJsonObject{
                                      {"op", "save.edit"},
                                      {"newArmy", true},
                                      {"outputFile", missingOut},
                                      {"edits", QJsonArray{QJsonObject{{"action", "setTableValue"},
                                                                       {"table", "consumables"},
                                                                       {"row", 0}}}}}})
                                  .toJson());
                cmdFile.close();
                QProcess proc;
                proc.start(cliExe, {"--rom", romFile, "--commands", badCmdPath});
                QVERIFY(proc.waitForFinished(60000));
                QCOMPARE(proc.exitCode(), 1);
                QVERIFY(!QFileInfo::exists(missingOut));
            }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void crimsonSchismCliReportRegressions() {
        const QString romFile = qEnvironmentVariable("LORDLY_TEST_ROM");
        const QString tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if (romFile.isEmpty() || tools.isEmpty())
            QSKIP("Private ROM and N64 toolchain required");
        try {
            const auto masterRom = Rom::open(romFile);
            const auto catalog = loadCatalog();
            const QString libRoot = QStringLiteral(LORDLY_SOURCE_DIR);
            bool edited = false;

            // 1. scenario.set honors both schema key "allied" and legacy alias "ally".
            auto pScen = Project::fromRom(masterRom, catalog);
            runAgentCommands(
                pScen,
                QJsonArray{QJsonObject{
                    {"op", "scenario.set"},
                    {"key", 1},
                    {"addSquad", QJsonObject{{"templateRow", 0}, {"allied", true}, {"x", 40}, {"z", 40}}}}},
                libRoot, tools, edited);
            pScen.loadScenarios();
            const auto &tenne = pScen.scenarios()->scenario(1);
            const int addedRow = int(tenne.layout.deployments.size()) - 1;
            QVERIFY((u8(tenne.layout.deployments[addedRow], 0) & 128) != 0);
            runAgentCommands(
                pScen,
                QJsonArray{QJsonObject{
                    {"op", "scenario.set"},
                    {"key", 1},
                    {"squad", QJsonObject{{"row", addedRow}, {"allied", false}}}}},
                libRoot, tools, edited);
            QCOMPARE(int(u8(pScen.scenarios()->scenario(1).layout.deployments[addedRow], 0) & 128), 0);

            // 2 & 7. event.set accepts top-level row + trees array, optional else on if, and recruit template > 555.
            auto pEv = Project::fromRom(masterRom, catalog);
            const QJsonArray customTrees{QJsonObject{
                {"id", "schism_recruit"},
                {"name", "Schism custom recruit"},
                {"group", 1},
                {"target", 1},
                {"nodes", QJsonArray{QJsonObject{
                              {"type", "if"},
                              {"condition", QJsonObject{{"type", "flag"}, {"flag", 100}, {"value", 0}}},
                              {"then", QJsonArray{QJsonObject{{"type", "recruit"},
                                                              {"template", 560},
                                                              {"mode", 1}}}}}}}}};
            const auto evRes = runAgentCommands(
                pEv,
                QJsonArray{QJsonObject{{"op", "event.set"}, {"row", 4}, {"trees", customTrees}}},
                libRoot, tools, edited)[0]
                                   .toObject();
            QVERIFY(evRes["updated"].toBool());

            // 4. scene.set removeAction on a retail 0xBF separate-control-layout barrier names removeCommand.
            auto pSceneErr = Project::fromRom(masterRom, catalog);
            const QString clonedId = runAgentCommands(
                pSceneErr,
                QJsonArray{QJsonObject{{"op", "create"},
                                       {"kind", "scenes"},
                                       {"name", "Cloned Barrier Check"},
                                       {"template", 610}}},
                libRoot, tools, edited)[0]
                                         .toString();
            QVERIFY(!clonedId.isEmpty());
            pSceneErr.loadScenePrograms();
            SceneId clonedSid;
            clonedSid.authoredId = clonedId;
            const auto clonedProg = pSceneErr.scenePrograms()->program(clonedSid);
            int barrierCmd = -1;
            for (const auto &act : SceneActions::inspect(clonedProg)) {
                if (clonedProg.commands[act.command].opcode == 0xbf &&
                    act.timing != SceneActionTiming::Completion) {
                    barrierCmd = act.command;
                    break;
                }
            }
            if (barrierCmd >= 0) {
                try {
                    runAgentCommands(
                        pSceneErr,
                        QJsonArray{QJsonObject{
                            {"op", "scene.set"}, {"id", clonedId}, {"removeAction", barrierCmd}}},
                        libRoot, tools, edited);
                    QFAIL("Expected removeAction on retail separate-layout 0xBF to guide to removeCommand");
                } catch (const Error &e) {
                    const QString msg = QString::fromUtf8(e.what());
                    QVERIFY2(msg.contains("removeCommand"), qPrintable(msg));
                }
            }

            // 5. patch.put with "after": "class-runtime" + autoExpectedSha256:true on func_00249A14
            //    passes patch.check AND exports cleanly when class-runtime relocates item references.
            auto pAfter = Project::fromRom(masterRom, catalog);
            pAfter.createItem("Oathkeeper");
            const QByteArray retail249a14 = masterRom.bytes().mid(0x249a14, 16);
            QJsonObject afterPatch{{"id", "after_class_runtime_249a14"},
                                   {"language", "asm"},
                                   {"offset", 0x249a14},
                                   {"address", qint64(0x801a9c14)},
                                   {"size", 16},
                                   {"after", "class-runtime"},
                                   {"autoExpectedSha256", true},
                                   {"source", QString(".word 0x%1, 0x%2, 0x%3, 0x%4\n")
                                                  .arg(u32(retail249a14, 0), 8, 16, QChar('0'))
                                                  .arg(u32(retail249a14, 4), 8, 16, QChar('0'))
                                                  .arg(u32(retail249a14, 8), 8, 16, QChar('0'))
                                                  .arg(u32(retail249a14, 12), 8, 16, QChar('0'))}};
            runAgentCommands(pAfter, QJsonArray{QJsonObject{{"op", "patch.put"}, {"patch", afterPatch}}},
                             libRoot, tools, edited);
            const auto checkAfter = runAgentCommands(
                pAfter, QJsonArray{QJsonObject{{"op", "patch.check"}, {"id", "after_class_runtime_249a14"}}},
                libRoot, tools, edited)[0]
                                        .toObject();
            QVERIFY2(checkAfter["fits"].toBool() && checkAfter["baselineBytesMatch"].toBool() &&
                         checkAfter["requiresExportContext"].toBool(),
                     qPrintable(QString::fromUtf8(QJsonDocument(checkAfter).toJson())));
            QTemporaryDir buildWork;
            QVERIFY(buildWork.isValid());
            const auto builtAfter = rebuild(pAfter, tools, buildWork.path());
            QCOMPARE(builtAfter.image.mid(0x249a14, 16), retail249a14);

            // 8. scene.check steps fade query (0x7f), class actors (0x2a), and dialogue (0xbf)
            //    all the way to released, and classifies unmodeled roster launch as vmCoverageLimit.
            auto pSim = Project::fromRom(masterRom, catalog);
            const auto simBatch = runAgentCommands(
                pSim,
                QJsonArray{QJsonObject{{"op", "scene.check"},
                                       {"selector", 12},
                                       {"useLaunchPlan", true},
                                       {"maxUpdates", 2500}},
                           QJsonObject{{"op", "scene.check"},
                                       {"selector", 610},
                                       {"useLaunchPlan", true},
                                       {"maxUpdates", 600}}},
                libRoot, tools, edited);
            const auto sim12 = simBatch[0].toObject();
            const auto sim610 = simBatch[1].toObject();
            QVERIFY2(sim12["completed"].toBool() &&
                         sim12["status"].toString() == "released" &&
                         sim12["stopCategory"].toString() == "completed",
                     qPrintable(QString::fromUtf8(QJsonDocument(sim12).toJson())));
            QVERIFY2(sim610["status"].toString() == "suspended" &&
                         sim610["stopCategory"].toString() == "vmCoverageLimit",
                     qPrintable(QString::fromUtf8(QJsonDocument(sim610).toJson())));

            // 3, 9, 10, 11. CLI inline JSON diagnostics + --workspace Stage automation fixes.
            const QString cliExe =
                QDir(QCoreApplication::applicationDirPath()).filePath("LordlyCaliber-cli.exe");
            if (QFileInfo::exists(cliExe)) {
                // 3a. Malformed inline JSON reports JSON parse error, NOT Win32 filename syntax error.
                {
                    QProcess proc;
                    proc.start(cliExe, {"--rom", romFile, "--commands", "[{op:domains}]"});
                    QVERIFY(proc.waitForFinished(60000));
                    QCOMPARE(proc.exitCode(), 1);
                    const QString err = QString::fromUtf8(proc.readAllStandardError() +
                                                          proc.readAllStandardOutput());
                    QVERIFY2(err.contains("Invalid inline --commands JSON"), qPrintable(err));
                    QVERIFY2(!err.contains("filename, directory name"), qPrintable(err));
                }
                // 3b. Valid inline JSON succeeds directly.
                {
                    QProcess proc;
                    proc.start(cliExe, {"--rom", romFile, "--commands", "[{\"op\":\"domains\"}]"});
                    QVERIFY(proc.waitForFinished(60000));
                    QCOMPARE(proc.exitCode(), 0);
                }
                // 9, 10, 11. Workspace Stage automation: cutsceneScenes select by text under
                // cutsceneModifiedOnly, pointer click, batched activate count, and synchronous scenePosition.
                {
                    QTemporaryDir wsDir;
                    QVERIFY(wsDir.isValid());
                    auto pWs = Project::fromRom(masterRom, catalog);
                    runAgentCommands(
                        pWs,
                        QJsonArray{
                            QJsonObject{{"op", "create"},
                                        {"kind", "scenes"},
                                        {"name", "Schism Test Alpha"},
                                        {"template", 610}},
                            QJsonObject{{"op", "create"},
                                        {"kind", "scenes"},
                                        {"name", "Schism Test Beta"},
                                        {"template", 610}}},
                        libRoot, tools, edited);
                    const QString projPath = wsDir.filePath("schism_ws.lcproject");
                    pWs.saveArchive(projPath);
                    const QString wsCmdPath = wsDir.filePath("ws_cmds.json");
                    QFile wf(wsCmdPath);
                    QVERIFY(wf.open(QIODevice::WriteOnly));
                    const QJsonArray wsCmds{
                        QJsonObject{{"op", "openPage"},
                                    {"path", QJsonArray{"Story and Cutscenes", "Cutscenes", "Stage"}}},
                        QJsonObject{{"op", "activate"}, {"name", "cutsceneModifiedOnly"}},
                        QJsonObject{{"op", "select"},
                                    {"name", "cutsceneScenes"},
                                    {"text", "Schism Test Alpha"}},
                        QJsonObject{{"op", "inspect"}, {"name", "sceneStageTitle"}},
                        QJsonObject{{"op", "set"}, {"name", "scenePlay"}, {"value", false}},
                        QJsonObject{{"op", "set"}, {"name", "scenePosition"}, {"value", 40}},
                        QJsonObject{{"op", "inspect"}, {"name", "scenePosition"}},
                        QJsonObject{{"op", "activate"}, {"name", "sceneStep"}, {"count", 5}},
                        QJsonObject{{"op", "inspect"}, {"name", "scenePosition"}},
                        QJsonObject{{"op", "pointer"},
                                    {"name", "sceneCanvas"},
                                    {"action", "click"},
                                    {"x", 10},
                                    {"y", 10}},
                        QJsonObject{{"op", "select"},
                                    {"name", "cutsceneScenes"},
                                    {"text", "Nonexistent Scene Name"}}};
                    wf.write(QJsonDocument(wsCmds).toJson());
                    wf.close();
                    QProcess proc;
                    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
                    env.insert("QT_QPA_PLATFORM", "offscreen");
                    proc.setProcessEnvironment(env);
                    proc.start(cliExe, {"--rom", romFile, "--project", projPath, "--workspace", wsCmdPath});
                    QVERIFY(proc.waitForFinished(120000));
                    const QByteArray wsOut = proc.readAllStandardOutput();
                    const QByteArray wsErr = proc.readAllStandardError();
                    const QList<QByteArray> lines = wsOut.trimmed().split('\n');
                    QVERIFY2(lines.size() >= 12,
                             qPrintable(QString::fromUtf8(wsOut + "\n" + wsErr)));
                    auto reply = [&](int idx) {
                        return QJsonDocument::fromJson(lines[idx]).object();
                    };
                    // Line 0 is ready banner; command i is line i+1.
                    QVERIFY2(reply(3)["ok"].toBool(), qPrintable(QString::fromUtf8(lines[3])));
                    QCOMPARE(reply(4)["result"].toObject()["text"].toString(),
                             QString("Schism Test Alpha"));
                    // set scenePosition 40 reaches 40 synchronously.
                    QCOMPARE(reply(7)["result"].toObject()["value"].toInt(), 40);
                    // activate sceneStep count=5 advances to 45 in one command.
                    QCOMPARE(reply(9)["result"].toObject()["value"].toInt(), 45);
                    // pointer action:"click" succeeds.
                    QVERIFY2(reply(10)["ok"].toBool(), qPrintable(QString::fromUtf8(lines[10])));
                    // Nonexistent scene text must fail explicitly instead of silently returning ok:true.
                    QVERIFY2(!reply(11)["ok"].toBool(), qPrintable(QString::fromUtf8(lines[11])));
                }
            }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void customAttackHelpTextCli() {
        const QString romFile = testRomPath();
        if (romFile.isEmpty()) QSKIP("Master ROM not found");
        try {
            const auto rom = Rom::open(romFile);
            auto p = Project::fromRom(rom);
            const QString libRoot = QDir(LORDLY_SOURCE_DIR).filePath("game/accepted/library");
            const QString tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
            bool edited = false;
            const auto res = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{{"op", "create"},
                                {"table", "attacks"},
                                {"name", "Starfall"},
                                {"template", 5}},
                    QJsonObject{{"op", "text.set"},
                                {"attackId", 159},
                                {"text", "Calls down radiant starlight."}},
                    QJsonObject{{"op", "text"}, {"attackId", 159}},
                    QJsonObject{{"op", "text"}, {"bank", "actions"}, {"id", 159}}},
                libRoot, tools, edited);
            QVERIFY(edited);
            QCOMPARE(res.size(), 4);
            QCOMPARE(res[0].toInt(), 159);
            QCOMPARE(res[2].toString(), QString("Calls down radiant starlight."));
            QCOMPARE(res[3].toString(), QString("Calls down radiant starlight."));
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
    void docsLibraryAndSectionSlicing() {
        const QString cliExe =
            QDir(QCoreApplication::applicationDirPath()).filePath("LordlyCaliber-cli.exe");
        if (!QFileInfo::exists(cliExe))
            QSKIP("LordlyCaliber-cli.exe not in test binary directory");
        const QString libDir = QStringLiteral(LORDLY_SOURCE_DIR);
        struct CliRun {
            bool finished = false;
            int code = 0;
            QString out, err;
        };
        auto runCli = [&](const QStringList &args) {
            QProcess proc;
            QStringList fullArgs{"--library", libDir};
            fullArgs << args;
            proc.start(cliExe, fullArgs);
            const bool finished = proc.waitForFinished(30000);
            return CliRun{finished, proc.exitCode(), QString::fromUtf8(proc.readAllStandardOutput()),
                          QString::fromUtf8(proc.readAllStandardError())};
        };

        // 1. Tier 1 routers (--guide and --systems)
        {
            auto r = runCli({"--guide"});
            QVERIFY(r.finished);
            QCOMPARE(r.code, 0);
            QVERIFY2(r.out.contains("Pre-export and playtest checklist"), qPrintable(r.err));
            QVERIFY(r.out.contains("--system TOPIC"));
        }
        {
            auto r = runCli({"--systems"});
            QVERIFY(r.finished);
            QCOMPARE(r.code, 0);
            QVERIFY2(r.out.contains("saves-and-playtesting.md"), qPrintable(r.err));
            QVERIFY(r.out.contains("agent-workflows.md"));
        }

        // 2. Universal --system lookup across agent-*, new domain guides, and mechanics-*
        for (const QString &topic :
             {"workflows", "game-code", "saves-and-playtesting", "combat-animations-and-art",
              "campaign-world-map", "rom-and-overlays", "names-and-text", "audio-and-sound",
              "status-effects", "scene-authoring"}) {
            auto r = runCli({"--system", topic});
            QVERIFY(r.finished);
            QVERIFY2(r.code == 0, qPrintable(topic + ": " + r.err));
            QVERIFY2(r.out.contains("# "), qPrintable(topic));
        }

        // 3. --toc returns compact heading index with line ranges
        {
            auto full = runCli({"--system", "scene-authoring"});
            QVERIFY(full.finished);
            QCOMPARE(full.code, 0);
            auto toc = runCli({"--system", "scene-authoring", "--toc"});
            QVERIFY(toc.finished);
            QCOMPARE(toc.code, 0);
            QVERIFY2(toc.out.contains("[L"), qPrintable(toc.out + "\n" + toc.err));
            QVERIFY(toc.out.size() < full.out.size() / 4);
        }

        // 4. --section slices only the matching section(s)
        {
            auto sec = runCli({"--system", "workflows", "--section", "Cutscene Authoring"});
            QVERIFY(sec.finished);
            QCOMPARE(sec.code, 0);
            QVERIFY2(sec.out.contains("Recipe 2: Cutscene Authoring"),
                     qPrintable(sec.out + "\n" + sec.err));
            QVERIFY(!sec.out.contains("Recipe 4: C/ASM Code Patch"));
        }

        // 5. Invalid slugs, missing topics, bad sections, and conflicting flags fail cleanly
        {
            auto r = runCli({"--system", "../bad"});
            QVERIFY(r.finished);
            QVERIFY(r.code != 0);
            QVERIFY(r.err.contains("--systems"));
        }
        {
            auto r = runCli({"--system", "nonexistent-topic"});
            QVERIFY(r.finished);
            QVERIFY(r.code != 0);
            QVERIFY(r.err.contains("No packaged guide"));
        }
        {
            auto r = runCli({"--system", "workflows", "--section", "NoSuchSectionHeading123"});
            QVERIFY(r.finished);
            QVERIFY(r.code != 0);
            QVERIFY(r.err.contains("Available sections:"));
        }
        {
            auto r = runCli({"--guide", "--toc", "--section", "Quick"});
            QVERIFY(r.finished);
            QVERIFY(r.code != 0);
            QVERIFY(r.err.contains("not both"));
        }

        // 6. Search corpus indexes newly added domain guides
        const QString romFile = testRomPath();
        if (!romFile.isEmpty()) {
            const auto rom = Rom::open(romFile);
            auto p = Project::fromRom(rom);
            bool edited = false;
            const auto res = runAgentCommands(
                p, QJsonArray{QJsonObject{{"op", "search"}, {"query", "playtest.seed"}, {"limit", 10}}},
                libDir, testToolsPath(), edited);
            QVERIFY(!edited);
            QCOMPARE(res.size(), 1);
            const auto items = res[0].toObject()["items"].toArray();
            bool foundGuide = false;
            for (const auto &v : items) {
                if (v.toObject()["path"].toString().contains("saves-and-playtesting.md"))
                    foundGuide = true;
            }
            QVERIFY2(foundGuide, qPrintable(QJsonDocument(res[0].toObject()).toJson()));
        }
    }
    void versionStampsAndMismatchWarnings() {
        const QString currentVersion = QStringLiteral(LORDLY_VERSION);
        QCOMPARE(agentCapabilityReport()["version"].toString(), currentVersion);

        const QString cliExe =
            QDir(QCoreApplication::applicationDirPath()).filePath("LordlyCaliber-cli.exe");
        const QString romFile = testRomPath();

        // 1. Library build-info.json version mismatch emits warning on stderr for --guide
        if (QFileInfo::exists(cliExe)) {
            QTemporaryDir libDir;
            QVERIFY(libDir.isValid());
            QVERIFY(QDir(libDir.path()).mkpath("reference"));
            QFile guideCopy(QDir(libDir.path()).filePath("reference/agent-cli.md"));
            QVERIFY(guideCopy.open(QIODevice::WriteOnly));
            guideCopy.write("# Test Guide\n");
            guideCopy.close();

            QFile buildInfo(QDir(libDir.path()).filePath("build-info.json"));
            QVERIFY(buildInfo.open(QIODevice::WriteOnly));
            buildInfo.write(R"({"schemaVersion":1,"version":"9.9.9"})");
            buildInfo.close();

            QProcess proc;
            proc.start(cliExe, {"--library", libDir.path(), "--guide"});
            QVERIFY(proc.waitForFinished(30000));
            QCOMPARE(proc.exitCode(), 0);
            const QString out = QString::fromUtf8(proc.readAllStandardOutput());
            const QString err = QString::fromUtf8(proc.readAllStandardError());
            QVERIFY(out.contains("# Test Guide"));
            QVERIFY2(err.contains("9.9.9") && err.contains(currentVersion), qPrintable(err));
        }

        if (romFile.isEmpty())
            return;

        // 2. Project manifest stamps editorVersion, newer editorVersion warns, newer format errors
        const auto rom = Rom::open(romFile);
        auto project = Project::fromRom(rom, loadCatalog());
        const QJsonObject saved = project.manifest();
        QCOMPARE(saved["editorVersion"].toString(), currentVersion);

        // Same / older / omitted editorVersion produces no version warning.
        for (const QJsonValue &ver : {QJsonValue(currentVersion), QJsonValue("0.5.0"), QJsonValue()}) {
            auto m = saved;
            if (ver.isUndefined())
                m.remove("editorVersion");
            else
                m["editorVersion"] = ver;
            auto loaded = Project::fromRom(rom, loadCatalog());
            loaded.applyManifest(m);
            QVERIFY2(loaded.importWarnings().isEmpty(),
                     qPrintable(loaded.importWarnings().join("\n")));
        }

        // Newer editorVersion succeeds with an explicit warning.
        {
            auto m = saved;
            m["editorVersion"] = "9.9.9";
            auto loaded = Project::fromRom(rom, loadCatalog());
            loaded.applyManifest(m);
            QCOMPARE(loaded.importWarnings().size(), 1);
            QVERIFY2(loaded.importWarnings().first().contains("9.9.9") &&
                         loaded.importWarnings().first().contains(currentVersion),
                     qPrintable(loaded.importWarnings().first()));
        }

        // Future format version (> 1) fails with an update error mentioning editorVersion.
        {
            auto m = saved;
            m["version"] = 2;
            m["editorVersion"] = "9.9.9";
            auto loaded = Project::fromRom(rom, loadCatalog());
            bool threw = false;
            try {
                loaded.applyManifest(m);
            } catch (const Error &e) {
                threw = true;
                const QString msg = QString::fromUtf8(e.what());
                QVERIFY2(msg.contains("format version 2") && msg.contains("9.9.9") &&
                             msg.contains("Update Lordly Caliber"),
                         qPrintable(msg));
            }
            QVERIFY(threw);
        }

        // 3. CLI report surfaces version + both project newer-editorVersion and library mismatch warnings
        if (QFileInfo::exists(cliExe)) {
            QTemporaryDir tmp;
            QVERIFY(tmp.isValid());
            auto m = saved;
            m["editorVersion"] = "9.9.9";
            const QString projFile = QDir(tmp.path()).filePath("future.json");
            QFile pf(projFile);
            QVERIFY(pf.open(QIODevice::WriteOnly));
            pf.write(QJsonDocument(m).toJson());
            pf.close();

            QFile bi(QDir(tmp.path()).filePath("build-info.json"));
            QVERIFY(bi.open(QIODevice::WriteOnly));
            bi.write(R"({"schemaVersion":1,"version":"8.8.8"})");
            bi.close();

            QProcess proc;
            proc.start(cliExe, {"--rom", romFile, "--project", projFile, "--library", tmp.path()});
            QVERIFY(proc.waitForFinished(60000));
            QCOMPARE(proc.exitCode(), 0);
            const auto report = QJsonDocument::fromJson(proc.readAllStandardOutput()).object();
            QCOMPARE(report["version"].toString(), currentVersion);
            const auto warnings = report["warnings"].toArray();
            QStringList joined;
            for (const auto &v : warnings)
                joined << v.toString();
            const QString all = joined.join("\n");
            QVERIFY2(all.contains("9.9.9"), qPrintable(all));
            QVERIFY2(all.contains("8.8.8"), qPrintable(all));
        }
    }
    void dayNightTransformsEndToEnd() {
        try {
        // 1. Model validation & defaults
        {
            DayNightTransforms dn;
            QVERIFY(!dn.modified());
            QCOMPARE(dn.rules().size(), 2);
            QCOMPARE(dn.rules()[0].dayClass, 95);
            QCOMPARE(dn.rules()[0].nightClass, 96);
            QCOMPARE(dn.rules()[1].dayClass, 44);
            QCOMPARE(dn.rules()[1].nightClass, 43);
            QVERIFY(dn.rules()[1].daytimeSleep);
            QVERIFY(dn.rules()[1].worldMapNightForm);

            auto expectFail = [](const QVector<DayNightRule> &bad) {
                DayNightTransforms t;
                bool threw = false;
                try {
                    t.setRules(bad, 165);
                } catch (const Error &) {
                    threw = true;
                }
                QVERIFY(threw);
            };
            expectFail({{3, 3, false, true, false}});
            expectFail({{3, 42, false, true, false}, {42, 43, false, true, false}});
            expectFail({{0, 42, false, true, false}});
            expectFail({{3, 165, false, true, false}});
            QVector<DayNightRule> tooMany;
            for (int i = 0; i < DayNightTransforms::maxRules + 1; ++i)
                tooMany.append({1 + i * 2, 2 + i * 2, false, true, false});
            expectFail(tooMany);
        }

        const QString romFile = testRomPath();
        const QString tools = testToolsPath();
        if (romFile.isEmpty() || tools.isEmpty())
            QSKIP("Master ROM or N64 toolchain not available");

        const auto rom = Rom::open(romFile);
        const QString libDir = QStringLiteral(LORDLY_SOURCE_DIR);

        // 2. Max 16-rule Wave A compile/execute check for both retail and expanded army-capacity modes
        {
            QVector<DayNightRule> maxRules;
            maxRules.append(DayNightTransforms::retailDefaults());
            maxRules.append(DayNightTransforms::genericLycanthropePreset());
            int nextCls = 5;
            while (maxRules.size() < DayNightTransforms::maxRules) {
                if (nextCls == 42 || nextCls == 43 || nextCls == 44 || nextCls == 95 || nextCls == 96) {
                    ++nextCls;
                    continue;
                }
                const int d = nextCls++;
                while (nextCls == 42 || nextCls == 43 || nextCls == 44 || nextCls == 95 || nextCls == 96)
                    ++nextCls;
                const int n = nextCls++;
                maxRules.append({d, n, (maxRules.size() % 3 == 0), true, (maxRules.size() % 2 == 0)});
            }
            DayNightTransforms fullModel;
            fullModel.setRules(maxRules, 165);
            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            for (const bool expanded : {false, true}) {
                auto proj = Project::fromRom(rom, loadCatalog());
                proj.setDayNightTransforms(fullModel.json());
                if (expanded) {
                    proj.loadScenarios();
                    auto sc = *proj.scenarios();
                    while (!proj.expandedArmies()) {
                        sc.addSquad(1, -1, proj.classData());
                        proj.setScenarios(sc.json());
                    }
                }
                const auto built = rebuild(proj, tools, dir.path());
                QVERIFY(built.linkedLayout.has_value());
                QVERIFY(built.telemetry.skippedSymbols.isEmpty());
                validateShiftedRomImage(built.image, *built.linkedLayout);
                const auto romPath = dir.filePath(expanded ? "dn-expanded.z64" : "dn-retail.z64");
                atomicWrite(romPath, built.image);
                atomicWrite(romPath + ".layout.json",
                            QJsonDocument(built.linkedLayout->toJson()).toJson(QJsonDocument::Compact));
                QProcess cpu;
                cpu.start("node", {QFINDTESTDATA("day-night-mips.cjs"), romPath,
                                   expanded ? "expanded" : "retail"});
                QVERIFY(cpu.waitForFinished(60000));
                const auto output = cpu.readAllStandardOutput() + cpu.readAllStandardError();
                QVERIFY2(cpu.exitCode() == 0, output.constData());
                qInfo().noquote() << output;
            }
        }

        // 3. CLI promotions / promotion.set / domain / uses + manifest round-trip
        auto p = Project::fromRom(rom, loadCatalog());
        QVERIFY(!p.manifest().contains("dayNightTransforms"));
        bool edited = false;
        const auto cliRes = runAgentCommands(
            p,
            QJsonArray{
                QJsonObject{{"op", "promotions"}, {"ids", QJsonArray{3}}, {"includeDayNight", true}},
                QJsonObject{{"op", "promotion.set"}, {"addGenericLycanthrope", true}},
                QJsonObject{{"op", "domain"}, {"name", "dayNightTransforms"}},
                QJsonObject{{"op", "uses"}, {"kind", "classes"}, {"id", 42}},
            },
            libDir, tools, edited);
        QVERIFY(edited);
        QCOMPARE(cliRes[0].toObject()["dayNight"].toArray().size(), 2);
        QCOMPARE(cliRes[1].toObject()["dayNight"].toArray().size(), 3);
        QCOMPARE(cliRes[2].toObject()["rules"].toArray().size(), 3);
        QVERIFY(p.manifest().contains("dayNightTransforms"));
        bool foundDayNightUse = false;
        for (const auto &v : cliRes[3].toArray()) {
            if (v.toObject()["subject"].toString().contains("Day / Night Transforms"))
                foundDayNightUse = true;
        }
        QVERIFY(foundDayNightUse);

        // 4. MIPS CPU routine.check on compiled func_0012FE58 across modes 0, 1, and 3 (at night!)
        {
            const QJsonArray stubs{
                QJsonObject{{"address", "0x801D4928"}, {"name", "func_00129068"}, {"registers", QJsonObject{{"v0", 2}}}},
                QJsonObject{{"address", "0x801D4A74"}, {"name", "func_001291B4"}, {"registers", QJsonObject{{"v0", 2}}}},
                QJsonObject{{"address", "0x801B2D2C"}, {"name", "func_0010746C"}, {"registers", QJsonObject{{"v0", 0}}}},
                QJsonObject{{"address", "0x801F6C48"}, {"name", "func_00147E28"}, {"registers", QJsonObject{{"v0", 0}}}},
            };
            auto buildMemory = [](quint16 hour, quint8 e1Pri, quint8 e1Sec, quint8 e2Pri, quint8 e2Sec,
                                  quint8 e3Pri, quint8 e3Sec, quint8 e4Pri, quint8 e4Sec) {
                QByteArray playerChars(100 * 56, 0);
                playerChars[1 * 56 + 0x11] = char(e1Pri);
                playerChars[1 * 56 + 0x12] = char(e1Sec);
                playerChars[2 * 56 + 0x11] = char(e2Pri);
                playerChars[2 * 56 + 0x12] = char(e2Sec);
                playerChars[3 * 56 + 0x11] = char(e3Pri);
                playerChars[3 * 56 + 0x12] = char(e3Sec);
                playerChars[4 * 56 + 0x11] = char(e4Pri);
                playerChars[4 * 56 + 0x12] = char(e4Sec);
                QByteArray scenarioChars(100 * 52, 0);
                QByteArray clock(2, 0);
                put16(clock, 0, hour);
                QByteArray legions(10 * 11, 0);
                QByteArray squads(50 * 25, 0);
                squads[1] = char(5); // squad 0 flags: active + deployed
                squads[2] = char(4); // squad 0 member 0 = entry 4 (Vampire/Coffin)
                QByteArray unitPtrs(50 * 4, 0);
                put32(unitPtrs, 0, 0x80520000u);
                QByteArray mapUnit(0xC0, 0);
                return QJsonArray{
                    QJsonObject{{"address", "0x80193BC0"}, {"hex", QString::fromLatin1(playerChars.toHex())}, {"writable", true}},
                    QJsonObject{{"address", "0x80195560"}, {"hex", QString::fromLatin1(scenarioChars.toHex())}, {"writable", true}},
                    QJsonObject{{"address", "0x80196A2C"}, {"hex", QString::fromLatin1(clock.toHex())}, {"writable", true}},
                    QJsonObject{{"address", "0x801969B8"}, {"hex", QString::fromLatin1(legions.toHex())}, {"writable", true}},
                    QJsonObject{{"address", "0x801971F0"}, {"hex", QString::fromLatin1(squads.toHex())}, {"writable", true}},
                    QJsonObject{{"address", "0x801F0CB0"}, {"hex", QString::fromLatin1(unitPtrs.toHex())}, {"writable", true}},
                    QJsonObject{{"address", "0x80520000"}, {"hex", QString::fromLatin1(mapUnit.toHex())}, {"writable", true}},
                };
            };
            const QJsonArray observe{
                QJsonObject{{"name", "e1_pri"}, {"address", "0x80193C09"}, {"type", "u8"}},
                QJsonObject{{"name", "e1_sec"}, {"address", "0x80193C0A"}, {"type", "u8"}},
                QJsonObject{{"name", "e2_pri"}, {"address", "0x80193C41"}, {"type", "u8"}},
                QJsonObject{{"name", "e2_sec"}, {"address", "0x80193C42"}, {"type", "u8"}},
                QJsonObject{{"name", "e3_pri"}, {"address", "0x80193C79"}, {"type", "u8"}},
                QJsonObject{{"name", "e3_sec"}, {"address", "0x80193C7A"}, {"type", "u8"}},
                QJsonObject{{"name", "e4_pri"}, {"address", "0x80193CB1"}, {"type", "u8"}},
                QJsonObject{{"name", "e4_sec"}, {"address", "0x80193CB2"}, {"type", "u8"}},
                QJsonObject{{"name", "unit_w78"}, {"address", "0x80520078"}, {"type", "u32"}},
            };
            const QJsonArray memDiffs{
                QJsonObject{{"address", "0x80193C09"}, {"size", 2}},
                QJsonObject{{"address", "0x80193C42"}, {"size", 1}},
            };
            const QJsonObject checkCmd{
                {"op", "routine.check"},
                {"useProjectBuild", true},
                {"entry", QJsonObject{{"symbol", "func_0012FE58"}}},
                {"stubs", stubs},
                {"budget", 200000},
                {"cases",
                 QJsonArray{
                     QJsonObject{
                         {"name", "dusk_mode0"},
                         {"registers", QJsonObject{{"a0", 0}}},
                         {"memory", buildMemory(18, 3, 3, 0x51, 3, 95, 95, 43, 44)},
                         {"observe", observe},
                         {"allowStubDifferences", true},
                         {"allowMemoryDifferences", memDiffs},
                         {"allowDifferences", QJsonArray{"e1_pri", "e1_sec", "e2_sec"}},
                         {"expectOriginal",
                          QJsonObject{{"e1_pri", 3}, {"e1_sec", 3}, {"e2_pri", 0x51}, {"e2_sec", 3},
                                      {"e3_pri", 96}, {"e3_sec", 96}, {"e4_pri", 43}, {"e4_sec", 43},
                                      {"unit_w78", 0x02000000}}},
                         {"expectCandidate",
                          QJsonObject{{"e1_pri", 42}, {"e1_sec", 42}, {"e2_pri", 0x51}, {"e2_sec", 42},
                                      {"e3_pri", 96}, {"e3_sec", 96}, {"e4_pri", 43}, {"e4_sec", 43},
                                      {"unit_w78", 0x02000000}}},
                     },
                     QJsonObject{
                         {"name", "dawn_mode1"},
                         {"registers", QJsonObject{{"a0", 1}}},
                         {"memory", buildMemory(6, 42, 42, 0x51, 42, 96, 96, 43, 43)},
                         {"observe", observe},
                         {"allowStubDifferences", true},
                         {"allowMemoryDifferences", memDiffs},
                         {"allowDifferences", QJsonArray{"e1_pri", "e1_sec", "e2_sec"}},
                         {"expectOriginal",
                          QJsonObject{{"e1_pri", 42}, {"e1_sec", 42}, {"e2_pri", 0x51}, {"e2_sec", 42},
                                      {"e3_pri", 95}, {"e3_sec", 95}, {"e4_pri", 43}, {"e4_sec", 44},
                                      {"unit_w78", 0x80000}}},
                         {"expectCandidate",
                          QJsonObject{{"e1_pri", 3}, {"e1_sec", 3}, {"e2_pri", 0x51}, {"e2_sec", 3},
                                      {"e3_pri", 95}, {"e3_sec", 95}, {"e4_pri", 43}, {"e4_sec", 44},
                                      {"unit_w78", 0x80000}}},
                     },
                     QJsonObject{
                         {"name", "stage_start_mode2_at_night"},
                         {"registers", QJsonObject{{"a0", 2}}},
                         {"memory", buildMemory(20, 3, 3, 0x51, 3, 95, 95, 43, 44)},
                         {"observe", observe},
                         {"allowStubDifferences", true},
                         {"allowMemoryDifferences", memDiffs},
                         {"allowDifferences", QJsonArray{"e1_pri", "e1_sec", "e2_sec"}},
                         {"expectOriginal",
                          QJsonObject{{"e1_pri", 3}, {"e1_sec", 3}, {"e2_pri", 0x51}, {"e2_sec", 3},
                                      {"e3_pri", 96}, {"e3_sec", 96}, {"e4_pri", 43}, {"e4_sec", 43},
                                      {"unit_w78", 0}}},
                         {"expectCandidate",
                          QJsonObject{{"e1_pri", 42}, {"e1_sec", 42}, {"e2_pri", 0x51}, {"e2_sec", 42},
                                      {"e3_pri", 96}, {"e3_sec", 96}, {"e4_pri", 43}, {"e4_sec", 43},
                                      {"unit_w78", 0}}},
                     },
                     QJsonObject{
                         {"name", "stage_exit_mode3_at_night"},
                         {"registers", QJsonObject{{"a0", 3}}},
                         {"memory", buildMemory(22, 42, 42, 0x51, 42, 96, 96, 43, 44)},
                         {"observe", observe},
                         {"allowStubDifferences", true},
                         {"allowMemoryDifferences", memDiffs},
                         {"allowDifferences", QJsonArray{"e1_pri", "e1_sec", "e2_sec"}},
                         {"expectOriginal",
                          QJsonObject{{"e1_pri", 42}, {"e1_sec", 42}, {"e2_pri", 0x51}, {"e2_sec", 42},
                                      {"e3_pri", 95}, {"e3_sec", 95}, {"e4_pri", 43}, {"e4_sec", 43}}},
                         {"expectCandidate",
                          QJsonObject{{"e1_pri", 3}, {"e1_sec", 3}, {"e2_pri", 0x51}, {"e2_sec", 3},
                                      {"e3_pri", 95}, {"e3_sec", 95}, {"e4_pri", 43}, {"e4_sec", 43}}},
                     },
                 }},
            };
            bool checkEdited = false;
            const auto checkRes =
                runAgentCommands(p, QJsonArray{checkCmd}, libDir, tools, checkEdited);
            QVERIFY(!checkEdited);
            const auto checkObj = checkRes[0].toObject();
            QVERIFY2(checkObj["passed"].toBool(),
                     qPrintable(QJsonDocument(checkObj).toJson()));
        }

        // 5. Combined export with army-capacity (expanded enemy squads) succeeds cleanly
        {
            p.loadScenarios();
            bool scenEdited = false;
            QJsonArray addCmds;
            for (int i = 0; i < 16; ++i) {
                addCmds.append(QJsonObject{
                    {"op", "scenario.set"},
                    {"key", 1},
                    {"addSquad",
                     QJsonObject{{"members", QJsonArray{QJsonObject{{"classId", 3}, {"cell", 4}}}},
                                 {"x", 100 + i * 8},
                                 {"z", 100}}}});
            }
            runAgentCommands(p, addCmds, libDir, tools, scenEdited);
            QVERIFY(scenEdited);
            QTemporaryDir buildDir;
            QVERIFY(buildDir.isValid());
            const auto built = rebuild(p, tools, buildDir.path());
            QVERIFY(!built.image.isEmpty());
            const QString joinedReport = built.report.join("\n");
            QVERIFY2(joinedReport.contains("day/night class transformation"),
                     qPrintable(joinedReport));
            QVERIFY2(joinedReport.contains("30 enemy/allied squad slots"),
                     qPrintable(joinedReport));
        }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void v081CliParityAndDomains() {
        // Public schema check (runs with or without a ROM in GitHub Actions).
        const auto schema = agentSchema();
        const auto ops = schema["operations"].toObject();
        const auto rulesSetProps = ops["rules.set"].toObject()["request"].toObject()["properties"].toObject();
        QVERIFY(rulesSetProps.contains("hardwareTarget"));
        QVERIFY(rulesSetProps.contains("fatigueTierHud"));
        QVERIFY(rulesSetProps.contains("battleBgm"));
        QVERIFY(rulesSetProps.contains("situationBgm"));
        const auto scenSetProps = ops["scenario.set"].toObject()["request"].toObject()["properties"].toObject();
        QVERIFY(scenSetProps.contains("bgmTrack"));
        const auto sqProps = scenSetProps["squad"].toObject()["properties"].toObject();
        QVERIFY(sqProps.contains("legionGroup"));
        QVERIFY(sqProps.contains("legionPattern"));
        const auto behaviors = sqProps["command"].toObject()["properties"].toObject()["behavior"]
                                   .toObject()["enum"].toArray();
        QVERIFY(behaviors.contains("AdvanceAndGuard"));
        QVERIFY(behaviors.contains("GuardAndFace"));
        QVERIFY(behaviors.contains("EvadeAndDefend"));
        const auto createProps = ops["create"].toObject()["request"].toObject()["properties"].toObject();
        QVERIFY(createProps.contains("equipmentSetListed"));

        const QString romFile = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (romFile.isEmpty())
            QSKIP("Private ROM not supplied");
        try {
            const auto masterRom = Rom::open(romFile);
            const auto catalog = loadCatalog();
            auto p = Project::fromRom(masterRom, catalog);
            bool edited = false;

            // 1. domains lists portalSpawner & customMusic and both read via domain.
            const auto domRes = runAgentCommands(
                p,
                QJsonArray{QJsonObject{{"op", "domains"}},
                           QJsonObject{{"op", "domain"}, {"name", "portalSpawner"}},
                           QJsonObject{{"op", "domain"}, {"name", "customMusic"}}},
                {}, {}, edited);
            QVERIFY(!edited);
            const auto domNames = domRes[0].toArray();
            QVERIFY(domNames.contains("portalSpawner"));
            QVERIFY(domNames.contains("customMusic"));
            QVERIFY(domRes[1].isObject());
            QVERIFY(domRes[2].isObject());

            // 2. rules & rules.set support hardwareTarget, fatigueTierHud, battleBgm, situationBgm.
            const auto rulesBefore = runAgentCommands(
                p, QJsonArray{QJsonObject{{"op", "rules"}}}, {}, {}, edited)[0].toObject();
            QCOMPARE(rulesBefore["hardwareTarget"].toString(), QString("4mb"));
            QVERIFY(rulesBefore.contains("expansionPakRequirements"));
            QVERIFY(rulesBefore["situationBgm"].isObject());

            runAgentCommands(
                p,
                QJsonArray{QJsonObject{{"op", "rules.set"},
                                       {"hardwareTarget", "8mb"},
                                       {"fatigueTierHud", true},
                                       {"battleBgm", QJsonObject{{"normal", 28}}},
                                       {"situationBgm", QJsonObject{{"worldMap", 10}}}}},
                {}, {}, edited);
            QVERIFY(edited);
            const auto rulesAfter = runAgentCommands(
                p, QJsonArray{QJsonObject{{"op", "rules"}}}, {}, {}, edited)[0].toObject();
            QCOMPARE(rulesAfter["hardwareTarget"].toString(), QString("8mb"));
            QCOMPARE(rulesAfter["fatigueTierHud"].toBool(), true);
            QCOMPARE(rulesAfter["battleBgm"].toObject()["normal"].toInt(), 28);
            QCOMPARE(rulesAfter["situationBgm"].toObject()["worldMap"].toInt(), 10);

            // 3. scenario & scenario.set expose Legions, bgmTrack, and all 12 decoded AI behaviors.
            const auto sc33 = runAgentCommands(
                p, QJsonArray{QJsonObject{{"op", "scenario"}, {"key", 33}}}, {}, {}, edited)[0]
                                  .toObject();
            QCOMPARE(sc33["legions"].toArray().size(), 2);
            QVERIFY(sc33["bgmTrack"].toInt() >= 0);
            const auto sc33Squads = sc33["squads"].toArray();
            QCOMPARE(sc33Squads[9].toObject()["legionGroup"].toInt(), 2);
            QCOMPARE(sc33Squads[9].toObject()["legionPattern"].toInt(), 6);
            QCOMPARE(sc33Squads[9].toObject()["isLegionFollower"].toBool(), false);
            QCOMPARE(sc33Squads[10].toObject()["isLegionFollower"].toBool(), true);

            const auto scUpdated = runAgentCommands(
                p,
                QJsonArray{QJsonObject{
                    {"op", "scenario.set"},
                    {"key", 33},
                    {"bgmTrack", 14},
                    {"squad", QJsonObject{{"row", 9},
                                          {"legionGroup", 2},
                                          {"legionPattern", 5},
                                          {"command", QJsonObject{{"behavior", "AdvanceAndGuard"},
                                                                  {"x", 6},
                                                                  {"z", 0}}}}}}},
                {}, {}, edited)[0].toObject();
            QCOMPARE(scUpdated["bgmTrack"].toInt(), 14);
            QCOMPARE(scUpdated["squads"].toArray()[9].toObject()["legionPattern"].toInt(), 5);

            // 4. create (classes) supports equipmentSetListed override cleanly.
            const auto created = runAgentCommands(
                p,
                QJsonArray{QJsonObject{{"op", "create"},
                                       {"kind", "classes"},
                                       {"name", "CLI Boss"},
                                       {"template", 5},
                                       {"promotable", false}},
                           QJsonObject{{"op", "create"},
                                       {"kind", "classes"},
                                       {"name", "CLI Listed Boss"},
                                       {"template", 5},
                                       {"promotable", false},
                                       {"equipmentSetListed", true}}},
                {}, {}, edited);
            p.loadPromotion();
            const int bossId = created[0].toInt();
            const int listedId = created[1].toInt();
            QCOMPARE(u8(p.promotion()->masks, bossId), quint8(0));
            QVERIFY((u8(p.promotion()->flags, bossId) & 0x80) == 0);
            QCOMPARE(u8(p.promotion()->masks, listedId), quint8(0));
            QVERIFY((u8(p.promotion()->flags, listedId) & 0x80) != 0);

            // 5. Bugfix 3.3 <-> LeaderAffinity sync works regardless of edit order, and
            //    Project Changes reports custom consumable effect trees.
            Project pSync = Project::fromRom(Rom::open(testRomPath()), loadCatalog());
            pSync.loadTools();
            pSync.loadConsumableEffects();
            auto la = pSync.tools()->leaderAffinity();
            la.addGroup("Undead", {45, 46, 47, 48}, int(pSync.records(Table::Classes).size()));
            la.set(38, 4, 25); // Lich +25 to Undead
            la.set(9, 0, 22);  // User-customized Beast Tamer row (must NOT be overwritten!)
            auto toolsBefore = pSync.tools()->json();
            toolsBefore["leaderAffinity"] = la.json();
            pSync.setTools(toolsBefore);
            QCOMPARE(pSync.tools()->leaderAffinity().strength(10, 2), 10); // Doll Master still has retail fallthrough

            bool syncEdited = false;
            runAgentCommands(
                pSync,
                QJsonArray{QJsonObject{{"op", "rules.set"},
                                       {"bugfixes", QJsonArray{"fix_leader_affinity_fallthrough_and_petrify"}}}},
                {}, {}, syncEdited);
            QVERIFY(syncEdited);
            // Untouched Doll Master (10) & Dragon Tamer (14) strip fallthrough; custom Lich (38) & edited Beast Tamer (9) preserved.
            QCOMPARE(pSync.tools()->leaderAffinity().strength(10, 1), 10);
            QCOMPARE(pSync.tools()->leaderAffinity().strength(10, 2), 0);
            QCOMPARE(pSync.tools()->leaderAffinity().strength(10, 3), 0);
            QCOMPARE(pSync.tools()->leaderAffinity().strength(14, 3), 0);
            QCOMPARE(pSync.tools()->leaderAffinity().strength(38, 4), 25);
            QCOMPARE(pSync.tools()->leaderAffinity().strength(9, 0), 22);
            QCOMPARE(pSync.tools()->leaderAffinity().strength(9, 1), 10);

            // Toggling Bugfix 3.3 back OFF restores untouched rows back to vanilla fallthrough cleanly.
            runAgentCommands(
                pSync,
                QJsonArray{QJsonObject{{"op", "rules.set"}, {"bugfixes", "none"}}},
                {}, {}, syncEdited);
            QCOMPARE(pSync.tools()->leaderAffinity().strength(10, 2), 10);
            QCOMPARE(pSync.tools()->leaderAffinity().strength(38, 4), 25);
            QCOMPARE(pSync.tools()->leaderAffinity().strength(9, 0), 22);

            // Custom consumable trees appear in Project Changes.
            auto ce = *pSync.consumableEffects();
            ce.setTree(5, {QJsonObject{{"type", "fatigue"}, {"minimum", 50}, {"maximum", 50}},
                           QJsonObject{{"type", "changeUnity"}, {"minimum", 10}, {"maximum", 10}}});
            pSync.setConsumableEffects(ce.json());
            const auto changesText =
                runAgentCommands(pSync, QJsonArray{QJsonObject{{"op", "changes"}}}, {}, {}, syncEdited)[0].toString();
            QVERIFY2(changesText.contains("Angel Fruit") && changesText.contains("Change squad Unity by 10"),
                     qPrintable(changesText));
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void customConsumablesAndBagCapacityCli() {
        try {
            if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
            CommandFixture f;
            auto &p = f.project;
            // Create, rename (custom & retail), set description/tree/shop/bag capacity, delete + reuse.
            const int id45 = f.call({{"op", "create"}, {"kind", "consumables"}, {"name", "Starlight Drop"}}).toInt();
            QCOMPARE(id45, 45);
            const int id46 = f.call({{"op", "create"}, {"kind", "consumables"}, {"name", "Moon Dew"}, {"template", 6}}).toInt();
            QCOMPARE(id46, 46);
            f.call({{"op", "rename"}, {"kind", "consumables"}, {"id", 45}, {"name", "Dawn Elixir"}});
            QCOMPARE(p.record(Table::Consumables, 45).name, QString("Dawn Elixir"));
            // Retail consumable rename (< 45) remains supported.
            f.call({{"op", "rename"}, {"kind", "consumables"}, {"id", 1}, {"name", "Herb Leaf"}});
            QCOMPARE(p.record(Table::Consumables, 1).name, QString("Herb Leaf"));
            // Custom effect tree, description, shop stock, and bag capacity rule.
            f.call({{"op", "text.set"}, {"bank", "consumables"}, {"id", 45}, {"text", "Heals 250 HP."}});
            f.call({{"op", "consumable.effect.set"},
                    {"id", 45},
                    {"tree", QJsonArray{QJsonObject{{"type", "heal"}, {"minimum", 250}, {"maximum", 250}}}}});
            f.call({{"op", "shop.set"}, {"id", 1}, {"consumables", QJsonArray{1, 2, 45, 46}}});
            f.call({{"op", "rules.set"}, {"gameRules", QJsonObject{{"consumableBagCapacity", 80}}}});
            QCOMPARE(p.tools()->gameRules().value("consumableBagCapacity"), 80);
            // Deleting a custom consumable still referenced by Shop 1 is blocked cleanly.
            QVERIFY(f.rejection({{"op", "delete"}, {"kind", "consumables"}, {"id", 46}})
                        .contains("Shop 1"));
            // Remove 46 from Shop 1, then delete custom ID 46 and verify next create reuses slot 46.
            f.call({{"op", "shop.set"}, {"id", 1}, {"consumables", QJsonArray{1, 2, 45}}});
            f.call({{"op", "delete"}, {"kind", "consumables"}, {"id", 46}});
            QVERIFY(p.contentDeleted("consumables", 46));
            const int reused = f.call({{"op", "create"}, {"kind", "consumables"}, {"name", "Sun Elixir"}}).toInt();
            QCOMPARE(reused, 46);
            // save.inspect reports hasConsumableBag and bagCapacity on a v5 SRAM.
            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            const auto sraPath = dir.filePath("v5-bag.sra");
            auto doc = SaveDocument::newArmy(p);
            atomicWrite(sraPath, doc.serialize());
            const auto inspected = f.call({{"op", "save.inspect"}, {"file", sraPath}}).toObject();
            QVERIFY(inspected["hasConsumableBag"].toBool());
            QCOMPARE(inspected["bagCapacity"].toInt(), 80);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }

    void customMusicMidiStudioCli() {
        try {
            if (testRomPath().isEmpty()) QSKIP("Private test ROM required");
            CommandFixture f;
            const auto insts = f.call({{"op", "music.instruments"}}).toObject();
            QCOMPARE(insts["count"].toInt(), 124);
            const auto brass = f.call({{"op", "music.instruments"}, {"family", "Brass"}}).toObject();
            QVERIFY(brass["count"].toInt() >= 10);

            // Build a 2-channel MIDI file (Strings + Bass) and import + re-tweak via CLI.
            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            QByteArray trk;
            trk.append("\x00\xFF\x51\x03\x07\xA1\x20", 7);
            trk.append("\x00\xC0\x33", 3); // Ch 0 -> GM 51 SynthStrings 2 (must map to Strings 79!)
            trk.append("\x00\xC1\x22", 3); // Ch 1 -> GM 34 Picked Bass (maps to Punchy Bass 12)
            trk.append("\x00\x90\x40\x64\x00\x91\x30\x60\x30\x80\x40\x00\x00\x81\x30\x00", 16);
            trk.append("\x00\xFF\x2F\x00", 4);
            QByteArray mid("MThd", 4);
            const char hdr[] = {0, 0, 0, 6, 0, 0, 0, 1, 0, char(48)};
            mid.append(hdr, sizeof(hdr));
            mid.append("MTrk", 4);
            const quint32 len = quint32(trk.size());
            const char lbe[4] = {char((len >> 24) & 0xFF), char((len >> 16) & 0xFF),
                                 char((len >> 8) & 0xFF), char(len & 0xFF)};
            mid.append(lbe, 4);
            mid.append(trk);
            const QString midPath = dir.filePath("cli_song.mid");
            {
                QFile mf(midPath);
                QVERIFY(mf.open(QIODevice::WriteOnly));
                QCOMPARE(mf.write(mid), mid.size());
            }

            const auto insp = f.call({{"op", "music.midi.inspect"}, {"path", midPath}}).toObject();
            QCOMPARE(insp["channelCount"].toInt(), 2);
            QCOMPARE(insp["channels"].toArray()[0].toObject()["ob64Instrument"].toInt(), 79);
            QCOMPARE(insp["channels"].toArray()[1].toObject()["ob64Instrument"].toInt(), 12);

            // Import into auto-assigned slot 66 with mix tweaks.
            const auto imp = f.call({{"op", "music.midi.set"},
                                     {"path", midPath},
                                     {"name", "CLI Battle"},
                                     {"tempoPercent", 110},
                                     {"channelTweaks", QJsonObject{
                                         {"0", QJsonObject{{"volumePercent", 120}, {"transposeSemitones", 12}}}}}}).toObject();
            QCOMPARE(imp["slot"].toInt(), 66);
            QCOMPARE(imp["initialBpm"].toInt(), 132);
            QVERIFY(imp["payloadBytes"].toInt() >= 64);

            // Non-destructive re-tweak by slot ONLY (no path needed!) preserves Ch 0 tweaks while updating Ch 1!
            const auto retweak = f.call({{"op", "music.midi.set"},
                                         {"slot", 66},
                                         {"channelTweaks", QJsonObject{
                                             {"1", QJsonObject{{"ob64Instrument", 48}, {"panOverride", 64}}}}}}).toObject();
            QCOMPARE(retweak["slot"].toInt(), 66);
            QCOMPARE(retweak["initialBpm"].toInt(), 132);
            const auto savedTweaks = retweak["midiTweaks"].toObject()["channelTweaks"].toObject();
            QCOMPARE(savedTweaks["0"].toObject()["volumePercent"].toInt(), 120);
            QCOMPARE(savedTweaks["1"].toObject()["ob64Instrument"].toInt(), 48);

            // Inspect by slot returns savedTweaks cleanly.
            const auto inspSlot = f.call({{"op", "music.midi.inspect"}, {"slot", 66}}).toObject();
            QCOMPARE(inspSlot["savedTweaks"].toObject()["tempoPercent"].toInt(), 110);

            // music.tracks reports custom track with hasMidiSource == true, then remove cleans it up.
            const auto tracks = f.call({{"op", "music.tracks"}, {"customOnly", true}}).toObject();
            QCOMPARE(tracks["tracks"].toArray().size(), 1);
            QVERIFY(tracks["tracks"].toArray()[0].toObject()["hasMidiSource"].toBool());
            f.call({{"op", "music.track.remove"}, {"slot", 66}});
            QCOMPARE(f.call({{"op", "music.tracks"}, {"customOnly", true}}).toObject()["tracks"].toArray().size(), 0);
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
    }
};

QTEST_MAIN(AgentCliTests)
#include "agent_cli_tests.moc"
