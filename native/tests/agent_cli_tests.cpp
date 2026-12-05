#include "app/agent_commands.h"
#include "app/agent_disassembly.h"
#include "app/agent_knowledge.h"
#include "app/agent_workspace.h"
#include "app/agent_xrefs.h"
#include "app/project_save_target.h"
#include "engine/user_extension.h"
#include "rebuild/compiler.h"
#include <QBuffer>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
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
} // namespace

class AgentCliTests : public QObject {
    Q_OBJECT

  private slots:
    void schemaAndCapabilityParity() {
        const auto caps = agentCapabilities();
        const auto schema = agentSchema()["operations"].toObject();
        QCOMPARE(caps.keys(), schema.keys());

        for (const auto &op : caps.keys()) {
            const auto def = schema[op].toObject();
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
        const auto weaponAliases = symbols->findAliasesByName("func_0020C2C0");
        bool foundWeaponHit = false;
        for (int idx : weaponAliases)
            foundWeaponHit |= symbols->aliases()[idx].path == "game/items/weapon-hit.json";
        QVERIFY(foundWeaponHit);

        // 2. Case-insensitive C target lookup.
        const auto lower = lookupAgentSymbol(root, {}, "func_0019bd14");
        const auto upper = lookupAgentSymbol(root, {}, "FUNC_0019BD14");
        QCOMPARE(lower["canonicalName"].toString(), upper["canonicalName"].toString());
        QVERIFY(!lower["owner"].toObject().isEmpty());

        // 3. Unmatched assembly symbol resolves from rom-index.json.
        const auto unmatched = lookupAgentSymbol(root, {}, "func_00219470");
        QVERIFY(unmatched["region"].isObject());
        QCOMPARE(unmatched["region"].toObject()["name"].toString(), QString("func_00219470"));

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
                root, rom.bytes(), QJsonObject{{"name", "D_80193BC0"}, {"limit", 20}});
            QVERIFY(xrefs["incomingDataAccesses"].toObject()["total"].toInt() > 0);
            const auto asmSym = lookupAgentSymbol(root, rom.bytes(), "func_00219470");
            QVERIFY(asmSym["resolved"].toObject()["directCalls"].toObject()["available"].toBool());
        }
        } catch (const std::exception &e) {
            QFAIL(e.what());
        }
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

        // 3. Relative-header accepted C owners (src/boot/bitstream.h & third_party/lha/ob64/huf.h) compile in patch.check!
        for (const auto &pair : QList<QPair<QString, QString>>{
                 {"game/accepted/library/src/boot/boot_bitstream_cursor_helpers.c",
                  "BOOT_BITSTREAM_CURSOR_HELPERS"},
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
            // Structured attack edit.
            QJsonObject{{"op", "attack.set"}, {"id", 5}, {"powerPercent", 125}},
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
        QVERIFY2(proc.waitForFinished(30000), "Headless workspace hung on navigation");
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
                linkedStoryLogic |= line.contains("Linked cutscene choices to saved story flags");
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
                    QJsonObject{{"op", "read"}, {"symbol", "func_002152FC"}, {"startLine", 1}, {"endLine", 20}},
                    QJsonObject{{"op", "find"}, {"query", "0x82e"}, {"scope", "c"}, {"limit", 5}},
                    QJsonObject{{"op", "assembly"}, {"symbol", "func_002152FC"}, {"count", 4}},
                    QJsonObject{{"op", "assembly"}, {"offset", "0x002152FC"}, {"count", 4}},
                    QJsonObject{{"op", "xrefs"}, {"address", "0x801969b8"}, {"size", 110}, {"limit", 5}},
                    QJsonObject{{"op", "symbol"}, {"address", "0x801f0310"}},
                    QJsonObject{{"op", "files"}, {"query", "func_002152fc"}}},
                libRoot, tools, readEdited);
            QVERIFY(!readEdited);
            QCOMPARE(discovery[0].toObject()["name"].toString(), QString("func_002152FC"));
            QCOMPARE(discovery[1].toObject()["sourceKind"].toString(), QString("c"));
            QCOMPARE(discovery[2].toObject()["sourceKind"].toString(), QString("asm"));
            QVERIFY(!discovery[3].toArray().isEmpty());
            QCOMPARE(discovery[4].toArray().size(), 4);
            QCOMPARE(discovery[5].toArray().size(), 4);
            QCOMPARE(discovery[4].toArray()[0].toObject()["address"].toInteger(),
                     discovery[5].toArray()[0].toObject()["address"].toInteger());
            QVERIFY(discovery[6].toObject()["incomingDataAccesses"].toObject()["total"].toInt() > 0);
            QCOMPARE(discovery[7].toObject()["canonicalName"].toString(), QString("func_002335E0"));
            QVERIFY(!discovery[8].toArray().isEmpty());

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

            // 3. Multi-part (code + .rodata switch table) accepted C owner preflight on func_0022F580.
            const auto cOwnerRead = runAgentCommands(
                p, QJsonArray{QJsonObject{{"op", "read"}, {"symbol", "func_0022F580"}}}, libRoot,
                tools, readEdited);
            const QString func22f580Src = cOwnerRead[0].toObject()["text"].toString();
            QVERIFY(!func22f580Src.isEmpty());
            const auto multiPartCheck = runAgentCommands(
                p,
                QJsonArray{QJsonObject{
                    {"op", "patch.check"},
                    {"patch", QJsonObject{{"id", "multipart_c_check"},
                                          {"owner", "func_0022F580"},
                                          {"language", "c"},
                                          {"source", func22f580Src}}}}},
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

            const auto legionAndSim = runAgentCommands(
                p,
                QJsonArray{
                    QJsonObject{
                        {"op", "save.edit"},
                        {"file", armyPath},
                        {"outputFile", armyPath},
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
                                {"saveFile", armyPath},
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
};

QTEST_MAIN(AgentCliTests)
#include "agent_cli_tests.moc"
