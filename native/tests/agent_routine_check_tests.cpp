#include "app/agent_routine_check.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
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
};
QTEST_GUILESS_MAIN(AgentRoutineCheckTests)
#include "agent_routine_check_tests.moc"
