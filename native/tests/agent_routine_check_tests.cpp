#include "app/agent_routine_check.h"
#include "rebuild/elf_linker.h"
#include "rebuild/shiftable_linker.h"
#include "rebuild/user_patches.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTest>

using namespace lordly;
namespace {
QByteArray image(std::initializer_list<quint32> instructions) {
    QByteArray data(0x2000, 0);
    put32(data, 0, 0x80371240);
    qsizetype at = 0x1000;
    for (auto i : instructions) {
        put32(data, at, i);
        at += 4;
    }
    return data;
}
QJsonObject fixture() {
    return {{"name", "output"},
            {"registers", QJsonObject{{"a0", "0x80020000"}}},
            {"memory", QJsonArray{QJsonObject{
                           {"address", "0x80020000"}, {"hex", "00000007"}, {"writable", true}}}}};
}
QJsonObject check(const QByteArray &original, const QByteArray &candidate, QJsonObject c,
                  const QJsonObject &options = {}) {
    QTemporaryDir dir;
    if (!dir.isValid())
        throw Error("Temporary directory unavailable");
    const auto path = dir.filePath("candidate.z64");
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(candidate) != candidate.size())
        throw Error("Cannot write synthetic candidate fixture");
    file.close();
    auto request = options;
    request.insert("candidateRom", path);
    if (!request.contains("entry"))
        request.insert("entry",
                       QJsonObject{{"offset", 0x1000}, {"address", "0x80010000"}, {"size", 64}});
    request.insert("cases", QJsonArray{c});
    const auto result =
        agentRoutineCheck(Rom::fromBytes(original, "original synthetic"), {}, request);
    QFile read(path);
    if (!read.open(QIODevice::ReadOnly) || read.readAll() != candidate)
        throw Error("Comparison modified its candidate input");
    return result;
}
QJsonObject firstCase(const QJsonObject &result) {
    return result.value("cases").toArray().first().toObject();
}
} // namespace

class AgentRoutineCheckTests : public QObject {
    Q_OBJECT
  private slots:
    void retailMemberEntry() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Retail ROM required");
        const auto rom = Rom::open(path);
        const auto stage = qEnvironmentVariable("LORDLY_STAGE_NATIVE");
        const auto root = stage.isEmpty() ? QStringLiteral(LORDLY_SOURCE_DIR) : stage;
        QStringList names{"class_ids_are_equivalent"};
        if (!stage.isEmpty()) names.append("func_00045e5c");
        for (const auto &name : names) {
            const QJsonObject sample{{"name", "equivalent classes"},
                                     {"registers", QJsonObject{{"a0", 0x51}, {"a1", 0x53}}},
                                     {"expectOriginal", QJsonObject{{"v0", 1}}},
                                     {"expectCandidate", QJsonObject{{"v0", 1}}}};
            const auto result = agentRoutineCheck(rom, root,
                {{"entry", QJsonObject{{"symbol", name}}}, {"cases", QJsonArray{sample}}}, &rom);
            QCOMPARE(result["entryAddress"].toString(), QString("0x8016ff5c"));
            QVERIFY(result["passed"].toBool());
        }
    }
    void movedSlabMember() {
        const auto tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty() || tools.isEmpty()) QSKIP("Private ROM and tools required");
        const auto original = Rom::open(path);
        const auto unit = QStringLiteral("src/engine/class_table_queries.c");
        const auto source = readBuildFile(":/game/accepted/library/" + unit);
        const QJsonObject patch{{"id", "movement"}, {"language", "c"}, {"shiftable", true},
                                {"owner", "class_get_movement_type"},
                                {"expectedSourceSha256", QString::fromLatin1(sha256(source))},
                                {"source", "{ return (u8)(primary_class_id + secondary_class_id); }"}};
        auto image = original.bytes();
        const auto result = ShiftableLinker(tools).link(original.bytes(), image, shiftableOverrides({patch}));
        const auto rom = Rom::fromBytes(image);
        const auto expected = int(u8(original.bytes(), 0x40e80 + (0x80187c14 - 0x8016af80) + 5 * 0x48 + 0x37));
        const QJsonObject sample{{"name", "Knight front attack"},
                                 {"registers", QJsonObject{{"a0", 5}, {"a1", 5}}},
                                 {"expectOriginal", QJsonObject{{"v0", expected}}},
                                 {"expectCandidate", QJsonObject{{"v0", expected}}}};
        const QJsonObject request{{"entry", QJsonObject{{"symbol", "class_get_front_row_attack_id"}}},
                                  {"placements", QJsonArray{"cold-boot-loader-00040e80"}},
                                  {"watchpoints", QJsonArray{QJsonObject{{"address", "0x8016dc2c"}}}},
                                  {"cases", QJsonArray{sample}}};
        const auto response = agentRoutineCheck(original, QStringLiteral(LORDLY_SOURCE_DIR), request,
                                                &rom, &result.layout);
        QVERIFY2(response["passed"].toBool(), QJsonDocument(response).toJson().constData());
        QCOMPARE(response["entryAddress"].toString(), "0x8016dc2c");
        QCOMPARE(response["candidateEntryAddress"].toString(), "0x8016dbe4");
        const auto run = firstCase(response)["candidate"].toObject();
        QCOMPARE(run["watchpointHits"].toArray().first().toObject()["address"].toString(), "0x8016dbe4");
    }

    void equalAndExpectedReturns() {
        const auto original = image({0x8c820000, 0x03e00008, 0}); // lw v0,0(a0); jr ra; nop
        const auto candidate = image({0x03e00008, 0x2402002a});   // return 42, in delay slot
        auto c = fixture();
        QVERIFY(check(original, original, c).value("passed").toBool());
        auto r = check(original, candidate, c);
        QVERIFY(r.value("conclusive").toBool());
        QVERIFY(!r.value("passed").toBool());
        c.insert("expectOriginal", QJsonObject{{"v0", 7}});
        c.insert("expectCandidate", QJsonObject{{"v0", 42}});
        c.insert("allowDifferences", QJsonArray{"v0"});
        r = check(original, candidate, c);
        QVERIFY(r.value("passed").toBool());
        QCOMPARE(
            firstCase(r).value("original").toObject().value("guestInstructionAttempts").toInt(), 3);
        QCOMPARE(
            firstCase(r).value("candidate").toObject().value("guestInstructionAttempts").toInt(),
            2);
        QCOMPARE(firstCase(r).value("candidate").toObject().value("lastAttemptedPc").toString(),
                 QString("0x80010004"));
        c.insert("expectCandidate", QJsonObject{{"v0", 43}});
        QVERIFY(!check(original, candidate, c).value("passed").toBool());
    }
    void writableMemoryRequiresCoverage() {
        const auto original = image({0x24020001, 0x03e00008, 0xac820000});
        const auto candidate = image({0x24020002, 0x03e00008, 0xac820000});
        auto c = fixture();
        c.insert("expectOriginal", QJsonObject{{"v0", 1}, {"counter", 1}});
        c.insert("expectCandidate", QJsonObject{{"v0", 2}, {"counter", 2}});
        c.insert("observe", QJsonArray{QJsonObject{
                                {"name", "counter"}, {"address", "0x80020000"}, {"type", "u32"}}});
        c.insert("allowDifferences", QJsonArray{"v0", "counter"});
        // Delay-slot stores execute, and an observation allowlist alone cannot hide writes.
        QVERIFY(!check(original, candidate, c).value("passed").toBool());
        c.insert("allowMemoryDifferences",
                 QJsonArray{QJsonObject{{"address", "0x80020000"}, {"size", 4}}});
        QVERIFY(check(original, candidate, c).value("passed").toBool());
        c.remove("observe");
        c.insert("expectOriginal", QJsonObject{{"v0", 1}});
        c.insert("expectCandidate", QJsonObject{{"v0", 2}});
        c.insert("allowDifferences", QJsonArray{"v0"});
        QVERIFY(!check(original, candidate, c).value("passed").toBool());
    }
    void rejectsUnknownAndUnsupportedContext() {
        const auto read = image({0x8c820000, 0x03e00008, 0});
        auto c = fixture();
        c.remove("memory");
        auto r = check(read, read, c);
        QVERIFY(!r.value("conclusive").toBool());
        QVERIFY(firstCase(r)
                    .value("original")
                    .toObject()
                    .value("error")
                    .toString()
                    .contains("Undeclared"));
        for (const auto &code : {image({0x0c008000, 0}),    // jal 0x80020000, unsupported callee
                                 image({0xffffffff}),       // unsupported 64-bit store
                                 image({0x46000000}),       // FPU add.s
                                 image({0x1000ffff, 0})}) { // infinite branch
            r = check(code, code, fixture(), {{"budget", 12}});
            QVERIFY(!r.value("passed").toBool());
            QVERIFY(!r.value("conclusive").toBool());
        }
    }
    void preservesAbiAndScratchSemantics() {
        const auto original = image({0x24020001, 0x03e00008, 0});
        const auto scratch = image({0x24030063, 0x03e00008, 0x24020001});
        // v1 is scratch for a scalar-return routine; observe it explicitly if meaningful.
        QVERIFY(check(original, scratch, fixture()).value("passed").toBool());
        auto c = fixture();
        c.insert("observe", QJsonArray{QJsonObject{{"name", "v1"}, {"register", "v1"}}});
        QVERIFY(!check(original, scratch, c).value("passed").toBool());
        const auto clobber = image({0x24100001, 0x03e00008, 0x24020001});
        const auto r = check(original, clobber, fixture());
        QVERIFY(!r.value("passed").toBool());
        QVERIFY(firstCase(r)
                    .value("candidate")
                    .toObject()
                    .value("error")
                    .toString()
                    .contains("preserve"));
    }
    void explicitStubsAreTraced() {
        // Save ra in t0, call service, restore ra, return.
        const auto code = image({0x03e04021, 0x0c00c000, 0, 0x0100f821, 0x03e00008, 0});
        const QJsonObject stub{{"address", "0x80030000"},
                               {"name", "fixed test service"},
                               {"registers", QJsonObject{{"v0", 12}}}};
        const auto r = check(code, code, fixture(), {{"stubs", QJsonArray{stub}}});
        QVERIFY2(r.value("passed").toBool(),
                 qPrintable(QString::fromUtf8(QJsonDocument(r).toJson())));
        const auto call = firstCase(r).value("original").toObject().value("stubCalls").toArray();
        QCOMPARE(call.size(), 1);
        QCOMPARE(call.first().toObject().value("name").toString(), QString("fixed test service"));
    }
    void integerStackArguments() {
        // Read fifth and sixth o32 arguments, including a byte proving big-endian layout.
        const auto code = image({0x8fa20010, 0x8fa30014, 0x03e00008, 0x93a80010});
        auto c = fixture();
        c.insert("stackArguments", QJsonArray{"0x12345678", "0xabcdef01"});
        c.insert("observe", QJsonArray{QJsonObject{{"name", "sixth"}, {"register", "v1"}},
                                       QJsonObject{{"name", "fifthHighByte"}, {"register", "t0"}}});
        c.insert("expectOriginal", QJsonObject{{"v0", double(0x12345678u)},
                                               {"sixth", double(0xabcdef01u)},
                                               {"fifthHighByte", 0x12}});
        c.insert("expectCandidate", c.value("expectOriginal"));
        QVERIFY(check(code, code, c).value("passed").toBool());
    }
    void schemaIsMachineReadable() {
        const auto s = agentRoutineCheckSchema();
        QCOMPARE(s.value("request").toObject().value("type").toString(), QString("object"));
        QVERIFY(s.value("request").toObject().value("$defs").toObject().contains("case"));
        QVERIFY(s.value("response").toObject().contains("properties"));
        QVERIFY(s.value("example").toObject().contains("cases"));
        QVERIFY(s.value("readOnly").toBool());
    }
    void ownerMappingsRequireUsRevisionZero() {
        const auto synthetic = image({0x03e00008, 0});
        auto revisionZero = synthetic;
        revisionZero.resize(0x2800000, 0);
        const QByteArray title = "OgreBattle64";
        revisionZero.replace(0x20, title.size(), title);
        revisionZero.replace(0x3b, 2, "NO");
        put8(revisionZero, 0x3e, 'E');
        auto revisionOne = revisionZero;
        put8(revisionOne, 0x3f, 1);
        Rom::fromBytes(revisionZero).requireSupported();
        Rom::fromBytes(revisionOne).requireSupported();
        const QJsonObject ownerEntry{{"entry", QJsonObject{{"owner", "not-in-catalog"}}}};
        auto rejected = [&](const QByteArray &a, const QByteArray &b, const QJsonObject &options,
                            const QString &imageName) {
            try {
                check(a, b, fixture(), options);
                QFAIL("Implicit unsupported owner mapping was not rejected");
            } catch (const Error &e) {
                const auto message = QString::fromUtf8(e.what());
                QVERIFY2(message.contains("Implicit owner mapping"), qPrintable(message));
                QVERIFY2(message.contains(imageName + " ROM"), qPrintable(message));
                QVERIFY(!message.contains("Cannot read bundled"));
            }
        };
        rejected(synthetic, revisionZero, ownerEntry, "original");
        rejected(revisionZero, synthetic, ownerEntry, "candidate");
        rejected(revisionOne, revisionZero, ownerEntry, "original");
        rejected(revisionZero, revisionOne, ownerEntry, "candidate");
        // An image-specific dependency checks only its selected image, before any catalog read.
        for (const auto &imageName : {QString("original"), QString("candidate")}) {
            const QJsonObject options{
                {"mappings",
                 QJsonArray{QJsonObject{{"owner", "not-in-catalog"}, {"image", imageName}}}}};
            rejected(synthetic, synthetic, options, imageName);
        }
    }
    void fpuStopAddressWatchpointsAndStubOverMount() {
        // 1. Single/double COP1 FPU math + callee-saved $f20..$f21 sdc1/ldc1 preservation:
        //    addiu sp,sp,-16; sdc1 f20,0(sp); lwc1 f20,0(a0); mul.s f0,f12,f20;
        //    add.s f0,f0,f14; swc1 f0,4(a0); ldc1 f20,0(sp); jr ra; addiu sp,sp,16
        const auto fpuOk =
            image({0x27bdfff0, 0xf7b40000, 0xc4940000, 0x46146002, 0x460e0000, 0xe4800004,
                   0xd7b40000, 0x03e00008, 0x27bd0010});
        QJsonObject fpuCase{
            {"name", "fpu-mul-add"},
            {"registers", QJsonObject{{"a0", "0x80020000"}}},
            {"floatRegisters", QJsonObject{{"f12", 1.5}, {"f14", 2.5}, {"f20", 99.0}}},
            {"memory", QJsonArray{QJsonObject{
                           {"address", "0x80020000"},
                           {"hex", "4080000000000000"}, // 4.0f at +0, output at +4
                           {"writable", true}}}},
            {"observe", QJsonArray{QJsonObject{{"name", "retF0"}, {"register", "f0"}},
                                   QJsonObject{
                                       {"name", "memOut"}, {"address", "0x80020004"}, {"type", "f32"}}}},
            {"expectOriginal", QJsonObject{{"v0", 0}, {"retF0", 8.5}, {"memOut", 8.5}}},
            {"expectCandidate", QJsonObject{{"v0", 0}, {"retF0", 8.5}, {"memOut", 8.5}}}};
        const auto fpuRes = check(fpuOk, fpuOk, fpuCase);
        QVERIFY2(fpuRes.value("passed").toBool() && fpuRes.value("conclusive").toBool(),
                 qPrintable(QString::fromUtf8(QJsonDocument(fpuRes).toJson())));

        // Opt-in strictIntegerOnly rejects FPU instructions.
        const auto strictRes =
            check(fpuOk, fpuOk, fpuCase, QJsonObject{{"strictIntegerOnly", true}});
        QVERIFY(!strictRes.value("conclusive").toBool());
        QVERIFY(firstCase(strictRes)
                    .value("original")
                    .toObject()
                    .value("error")
                    .toString()
                    .contains("FPU"));

        // Clobbering callee-saved $f20 without restoring it is caught.
        const auto fpuClobber = image({0xc4940000, 0x03e00008, 0}); // lwc1 f20,0(a0); jr ra; nop
        const auto clobberRes = check(fpuOk, fpuClobber, fpuCase);
        QVERIFY(!clobberRes.value("passed").toBool());
        QVERIFY(firstCase(clobberRes)
                    .value("candidate")
                    .toObject()
                    .value("error")
                    .toString()
                    .contains("preserve"));

        // 2. Stub overriding an address inside mounted read-only code + floatRegisters stub return
        //    + watchpoints + stopAddress halting cleanly before trailing invalid instruction.
        //    0x80010000: jal 0x80010020; nop; swc1 f0,0(a0); <stopAddress 0x8001000c: 0xffffffff>
        //    0x80010020 (inside 64B mounted entry!): 0xffffffff (overridden by stub!)
        const auto prefixImg =
            image({0x0c004008, 0x00000000, 0xe4800000, 0xffffffff, 0, 0, 0, 0, 0xffffffff});
        QJsonObject prefixCase{
            {"name", "prefix-and-mounted-stub"},
            {"registers", QJsonObject{{"a0", "0x80020000"}}},
            {"memory", QJsonArray{QJsonObject{
                           {"address", "0x80020000"}, {"hex", "00000000"}, {"writable", true}}}},
            {"observe",
             QJsonArray{QJsonObject{{"name", "stored"}, {"address", "0x80020000"}, {"type", "f32"}}}},
            {"expectOriginal", QJsonObject{{"stored", 3.25}}},
            {"expectCandidate", QJsonObject{{"stored", 3.25}}}};
        const QJsonObject prefixOpts{
            {"stopAddress", "0x8001000c"},
            {"stubs", QJsonArray{QJsonObject{{"address", "0x80010020"},
                                             {"name", "mounted_float_helper"},
                                             {"floatRegisters", QJsonObject{{"f0", 3.25}}}}}},
            {"watchpoints", QJsonArray{QJsonObject{{"address", "0x80010008"},
                                                   {"name", "beforeStore"},
                                                   {"registers", QJsonArray{"f0"}}}}}};
        const auto prefixRes = check(prefixImg, prefixImg, prefixCase, prefixOpts);
        QVERIFY2(prefixRes.value("passed").toBool() && prefixRes.value("conclusive").toBool(),
                 qPrintable(QString::fromUtf8(QJsonDocument(prefixRes).toJson())));
        const auto origRep = firstCase(prefixRes).value("original").toObject();
        QCOMPARE(origRep.value("stoppedAtAddress").toBool(), true);
        QCOMPARE(origRep.value("stubbedMountedAddresses").toArray().first().toString(),
                 QString("0x80010020"));
        QCOMPARE(origRep.value("watchpointHits").toArray().size(), 1);

        // 3. Explicit writable memory override inside a mounted read-only ROM mapping
        //    splits the read-only placement instead of failing with overlapping regions.
        //    0x80010000: lw v0, 0x20(a0); sw v0, 0x24(a0); jr ra; nop (a0 = 0x80010000)
        //    Mounted entry covers 0x80010000..0x80010030; memory overrides 0x80010020..0x80010028.
        const auto memOvImg =
            image({0x8c820020, 0xac820024, 0x03e00008, 0x00000000, 0, 0, 0, 0, 0x11111111, 0, 0, 0});
        QJsonObject memOvCase{
            {"name", "memory-override-inside-mounted-placement"},
            {"registers", QJsonObject{{"a0", "0x80010000"}}},
            {"memory", QJsonArray{QJsonObject{{"address", "0x80010020"},
                                              {"hex", "1234567800000000"},
                                              {"writable", true}}}},
            {"observe", QJsonArray{QJsonObject{{"name", "copied"},
                                               {"address", "0x80010024"},
                                               {"type", "u32"}}}},
            {"expectOriginal", QJsonObject{{"v0", 0x12345678}, {"copied", 0x12345678}}},
            {"expectCandidate", QJsonObject{{"v0", 0x12345678}, {"copied", 0x12345678}}}};
        const auto memOvRes = check(memOvImg, memOvImg, memOvCase);
        QVERIFY2(memOvRes.value("passed").toBool() && memOvRes.value("conclusive").toBool(),
                 qPrintable(QString::fromUtf8(QJsonDocument(memOvRes).toJson())));
    }

    void requiredStopAndCandidate() {
        const auto bytes = image({0x2402000a, 0x03e00008, 0});
        const auto rom = Rom::fromBytes(bytes);
        const QJsonObject request{{"useProjectBuild", false},
                                  {"entry", QJsonObject{{"offset", 0x1000}, {"address", "0x80010000"}, {"size", 64}}},
                                  {"cases", QJsonArray{fixture()}}};
        QVERIFY_THROWS_EXCEPTION(Error, agentRoutineCheck(rom, {}, request));
        QVERIFY_THROWS_EXCEPTION(Error, agentRoutineCheck(rom, {}, request, &rom));
        auto pass = check(bytes, bytes, fixture(), {{"stopAddress", "0x80010004"}, {"useProjectBuild", false}});
        QVERIFY(pass["passed"].toBool() && pass["conclusive"].toBool());
        for (bool local : {false, true}) {
            auto c = fixture();
            QJsonObject options;
            (local ? c : options)["stopAddress"] = "0x8001000c";
            const auto failed = check(bytes, bytes, c, options);
            QVERIFY(!failed["passed"].toBool() && !failed["conclusive"].toBool());
            const auto row = firstCase(failed);
            QVERIFY(!row["passed"].toBool());
            QVERIFY(!row["original"].toObject()["stoppedAtAddress"].toBool(true));
            QVERIFY(QJsonDocument(row["failures"].toArray()).toJson().contains("stopAddress was not reached"));
        }
    }

    void v0AliasAndAllowMemoryDiagnostics() {
        // 1. Aliasing register v0 under a custom name does not auto-observe "v0" separately.
        //    orig: addiu v0, zero, 10; jr ra; nop
        //    cand: addiu v0, zero, 25; jr ra; nop
        const auto origRet = image({0x2402000a, 0x03e00008, 0x00000000});
        const auto candRet = image({0x24020019, 0x03e00008, 0x00000000});
        QJsonObject aliasCase{
            {"name", "v0-alias"},
            {"observe", QJsonArray{QJsonObject{{"name", "damage"}, {"register", "v0"}}}},
            {"allowDifferences", QJsonArray{"damage"}},
            {"expectOriginal", QJsonObject{{"damage", 10}}},
            {"expectCandidate", QJsonObject{{"damage", 25}}}};
        const auto aliasRes = check(origRet, candRet, aliasCase);
        QVERIFY2(aliasRes.value("passed").toBool() && aliasRes.value("conclusive").toBool(),
                 qPrintable(QString::fromUtf8(QJsonDocument(aliasRes).toJson())));
        const auto origObs = firstCase(aliasRes)["original"].toObject()["observations"].toObject();
        QVERIFY(!origObs.contains("v0"));
        QCOMPARE(origObs["damage"].toInt(), 10);

        // 2. Writable memory byte inside allowMemoryDifferences without a paired typed observe
        //    produces a diagnostic naming the exact address and paired-observation requirement.
        //    orig: addiu t0, zero, 55; sb t0, 3(a0); jr ra; nop
        //    cand: addiu t0, zero, 49; sb t0, 3(a0); jr ra; nop
        const auto origClamp = image({0x24080037, 0xa0880003, 0x03e00008, 0x00000000});
        const auto candClamp = image({0x24080031, 0xa0880003, 0x03e00008, 0x00000000});
        QJsonObject missingObsCase{
            {"name", "allow-mem-missing-observe"},
            {"registers", QJsonObject{{"a0", "0x80020000"}}},
            {"memory", QJsonArray{QJsonObject{{"address", "0x80020000"},
                                              {"hex", "00000000"},
                                              {"writable", true}}}},
            {"allowMemoryDifferences",
             QJsonArray{QJsonObject{{"address", "0x80020003"}, {"size", 1}}}}};
        const auto missingRes = check(origClamp, candClamp, missingObsCase);
        QVERIFY(!missingRes.value("passed").toBool());
        const QString failureText =
            QString::fromUtf8(QJsonDocument(firstCase(missingRes)["failures"].toArray()).toJson());
        QVERIFY2(failureText.contains("0x80020003") && failureText.contains("observe") &&
                     failureText.contains("allowDifferences"),
                 qPrintable(failureText));

        // 3. Adding the paired typed memory observe + allowDifferences + expectations passes cleanly.
        missingObsCase["observe"] =
            QJsonArray{QJsonObject{{"name", "clamped"}, {"address", "0x80020003"}, {"type", "u8"}}};
        missingObsCase["allowDifferences"] = QJsonArray{"clamped"};
        missingObsCase["expectOriginal"] = QJsonObject{{"clamped", 55}};
        missingObsCase["expectCandidate"] = QJsonObject{{"clamped", 49}};
        const auto pairedRes = check(origClamp, candClamp, missingObsCase);
        QVERIFY2(pairedRes.value("passed").toBool() && pairedRes.value("conclusive").toBool(),
                 qPrintable(QString::fromUtf8(QJsonDocument(pairedRes).toJson())));

        // Built-in v0 cannot be replaced with a different register or a memory alias.
        for (const auto &observation : QJsonArray{
                 QJsonObject{{"name", "v0"}, {"register", "v0"}},
                 QJsonObject{{"name", "v0"}, {"register", "a0"}},
                 QJsonObject{{"name", "v0"}, {"address", "0x80020000"}, {"type", "u32"}}}) {
            auto c = fixture();
            c["observe"] = QJsonArray{observation};
            try {
                check(origRet, candRet, c);
                QFAIL("Reserved v0 observation accepted");
            } catch (const Error &e) {
                const auto message = QByteArray(e.what());
                QVERIFY(message.contains("built-in") && message.contains("allowDifferences") &&
                        message.contains("expectOriginal") && message.contains("expectCandidate"));
            }
        }
        const QJsonObject explicitV0Case{{"name", "v0-explicit"},
                                         {"allowDifferences", QJsonArray{"v0"}},
                                         {"expectOriginal", QJsonObject{{"v0", 10}}},
                                         {"expectCandidate", QJsonObject{{"v0", 25}}}};
        QVERIFY(check(origRet, candRet, explicitV0Case)["passed"].toBool());

        QJsonObject unexpectedV0Case{{"name", "v0-unallowed"}};
        const auto unallowedRes = check(origRet, candRet, unexpectedV0Case);
        QVERIFY(!unallowedRes.value("passed").toBool());
        const QString v0FailText = QString::fromUtf8(
            QJsonDocument(firstCase(unallowedRes)["failures"].toArray()).toJson());
        QVERIFY2(v0FailText.contains("v0 is auto-observed") && v0FailText.contains("allowDifferences"),
                 qPrintable(v0FailText));
    }
};
QTEST_GUILESS_MAIN(AgentRoutineCheckTests)
#include "agent_routine_check_tests.moc"
