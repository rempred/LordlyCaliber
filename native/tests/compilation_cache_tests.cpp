#include "rebuild/compiler.h"
#include "engine/rom.h"
#include <exception>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QtTest>
#include <QTemporaryDir>
#include <QScopeGuard>
using namespace lordly;

class CompilationCacheTests final : public QObject {
    Q_OBJECT
  private slots:
    void retailMembers() {
        const auto tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (tools.isEmpty() || path.isEmpty()) QSKIP("N64 compiler and retail ROM required");
        const auto stage = qEnvironmentVariable("LORDLY_STAGE_NATIVE", ":");
        QFile catalog(stage + "/game/accepted/owners.json");
        QVERIFY(catalog.open(QIODevice::ReadOnly));
        const auto rows = QJsonDocument::fromJson(catalog.readAll()).object()["owners"].toArray();
        QCOMPARE(rows.size(), 38);
        QSet<QString> sources;
        for (const auto &v : rows) sources.insert(v.toObject()["source"].toString());
        const auto rom = Rom::open(path);
        QTemporaryDir cache, work;
        QVERIFY(cache.isValid() && work.isValid());
        const auto old = qgetenv("LORDLY_COMPILER_CACHE_DIR");
        const auto disabled = qgetenv("LORDLY_DISABLE_COMPILER_CACHE");
        const auto restore = qScopeGuard([&] {
            qputenv("LORDLY_COMPILER_CACHE_DIR", old);
            qputenv("LORDLY_DISABLE_COMPILER_CACHE", disabled);
        });
        qputenv("LORDLY_COMPILER_CACHE_DIR", cache.path().toUtf8());
        qunsetenv("LORDLY_DISABLE_COMPILER_CACHE");
        auto verify = [&](int builds, int hits) {
            Compiler compiler(tools, {}, stage);
            compiler.authenticate();
            for (const auto &v : rows) {
                const auto o = v.toObject();
                const int at = o["start"].toInt();
                const auto name = o["symbol"].toString();
                const auto code = compiler.compileAcceptedOwner(at, work.path(), name);
                QCOMPARE(sha256(code), o["sha256"].toString().toLatin1());
                QCOMPARE(code, rom.bytes().mid(at, o["size"].toInt()));
                if (o.contains("producer")) {
                    const auto result = compiler.compileQualifiedOwner(o, work.path(), name);
                    QCOMPARE(result.tables.size(), o["tables"].toArray().size());
                    for (auto it = result.tables.cbegin(); it != result.tables.cend(); ++it)
                        QCOMPARE(it.value(), rom.bytes().mid(it.key(), it.value().size()));
                }
            }
            QCOMPARE(compiler.compiledUnits(), builds);
            QCOMPARE(compiler.reusedUnits(), hits);
        };
        auto check = [&](int builds, int hits) {
            try {
                verify(builds, hits);
            } catch (const std::exception &e) {
                QFAIL(e.what());
            }
        };
        const int units = sources.size();
        check(units, 0);
        check(0, units);
        const auto files = QDir(cache.path()).entryList({"*.cache"}, QDir::Files);
        QCOMPARE(files.size(), units);
        QFile file(cache.filePath(files.first()));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("damaged");
        file.close();
        check(1, units - 1);
        qputenv("LORDLY_DISABLE_COMPILER_CACHE", "1");
        check(units, 0);
    }
    void disposableStorage() {
        QTemporaryDir root;
        const auto old = qgetenv("LORDLY_COMPILER_CACHE_DIR");
        const auto disabled = qgetenv("LORDLY_DISABLE_COMPILER_CACHE");
        const auto restore = qScopeGuard([&] {
            qputenv("LORDLY_COMPILER_CACHE_DIR", old);
            qputenv("LORDLY_DISABLE_COMPILER_CACHE", disabled);
        });
        qputenv("LORDLY_COMPILER_CACHE_DIR", root.path().toUtf8());
        qunsetenv("LORDLY_DISABLE_COMPILER_CACHE");
        CompilationCache cache;
        cache.enable("toolchain one");
        const auto key = cache.key("source", "recipe");
        const QMap<QString, QByteArray> files = {{".o", QByteArray::fromHex("0001ff80")},
                                               {".elf", "linked bytes"}};
        const QStringList names = files.keys();
        QVERIFY(cache.load(key, names).isEmpty());
        cache.store(key, files);
        QCOMPARE(cache.load(key, names), files);
        QVERIFY(cache.key("changed source", "recipe") != key);
        QVERIFY(cache.key("source", "changed recipe") != key);
        QVERIFY(cache.load(key, {".o"}).isEmpty());
        CompilationCache other;
        other.enable("toolchain two");
        QVERIFY(other.load(other.key("source", "recipe"), names).isEmpty());
        QFile entry(root.filePath(QString::fromLatin1(key) + ".cache"));
        QVERIFY(entry.open(QIODevice::ReadWrite));
        QVERIFY(entry.seek(140));
        QCOMPARE(entry.write("!"), qint64(1));
        entry.close();
        QVERIFY(cache.load(key, names).isEmpty());
        cache.store(key, files);
        QCOMPARE(cache.load(key, names), files);
        QVERIFY(entry.open(QIODevice::WriteOnly | QIODevice::Truncate));
        entry.write("partial");
        entry.close();
        QVERIFY(cache.load(key, names).isEmpty());
        // A non-directory cache location must not make compilation unavailable.
        qputenv("LORDLY_COMPILER_CACHE_DIR", entry.fileName().toUtf8());
        other.enable("toolchain one");
        QVERIFY(other.key("source", "recipe").isEmpty());
        qputenv("LORDLY_COMPILER_CACHE_DIR", root.path().toUtf8());
        qputenv("LORDLY_DISABLE_COMPILER_CACHE", "1");
        other.enable("toolchain one");
        QVERIFY(other.key("source", "recipe").isEmpty());
    }
    void realCompilerReuseAndInvalidation() {
        const auto tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if (tools.isEmpty()) QSKIP("Bundled N64 compiler required");
        QTemporaryDir root, first, second, fresh;
        const auto old = qgetenv("LORDLY_COMPILER_CACHE_DIR");
        const auto disabled = qgetenv("LORDLY_DISABLE_COMPILER_CACHE");
        const auto restore = qScopeGuard([&] {
            qputenv("LORDLY_COMPILER_CACHE_DIR", old);
            qputenv("LORDLY_DISABLE_COMPILER_CACHE", disabled);
        });
        qputenv("LORDLY_COMPILER_CACHE_DIR", root.path().toUtf8());
        qunsetenv("LORDLY_DISABLE_COMPILER_CACHE");
        Compiler cold(tools); cold.authenticate();
        const QByteArray source = "#include <number.h>\nunsigned int add(unsigned int x) { return x + NUMBER; }\n";
        auto headers = QMap<QString, QByteArray>{{"number.h", "#define NUMBER 7\n"}};
        const auto a = cold.compileModule(source, first.path(), "addition", 0x80200000, headers);
        // Native MIPS: jr ra; addiu v0,a0,7. This is not generated by our cache.
        QCOMPARE(a.bytes.first(8), QByteArray::fromHex("03e0000824820007"));
        QCOMPARE(cold.compiledUnits(), 1);
        Compiler warm(tools); warm.authenticate();
        const auto b = warm.compileModule(source, second.path(), "addition", 0x80200000, headers);
        QCOMPARE(warm.reusedUnits(), 1);
        QCOMPARE(b.bytes, a.bytes);
        QCOMPARE(b.entries, a.entries);
        QCOMPARE(b.functionExtent, a.functionExtent);
        QVERIFY(QFileInfo::exists(second.filePath("addition.compiler.s")));
        QVERIFY(QFileInfo::exists(second.filePath("addition.o")));
        headers["number.h"] = "#define NUMBER 9\n";
        const auto changed = warm.compileModule(source, second.path(), "addition", 0x80200000, headers);
        QCOMPARE(changed.bytes.first(8), QByteArray::fromHex("03e0000824820009"));
        QCOMPARE(warm.compiledUnits(), 1);
        const auto moved = warm.compileModule(source, second.path(), "addition", 0x80201000, headers);
        QCOMPARE(moved.entries["add"], quint32(0x80201000));
        QCOMPARE(warm.compiledUnits(), 2);
        const QByteArray references = "extern unsigned char records[]; unsigned int get(unsigned int i) { return records[i + 69]; }\n";
        auto bind = QMap<QString, quint32>{{"records", 0x80307ff0}};
        const auto refs1 = warm.compileModule(references, second.path(), "refs", 0x80200000, {}, bind);
        bind["records"] = 0x80318120;
        const auto refs2 = warm.compileModule(references, second.path(), "refs", 0x80200000, {}, bind);
        QVERIFY(refs1.bytes != refs2.bytes);
        QVERIFY(!refs2.addressReferences.isEmpty());
        for (const auto &ref : refs2.addressReferences) {
            const auto hi = u32(refs2.bytes, ref.highOffset), lo = u32(refs2.bytes, ref.lowOffset);
            QCOMPARE(((hi & 65535) << 16) + quint32(qint16(lo & 65535)), quint32(0x80318120 + 69));
        }
        const auto refsHit = warm.compileModule(references, second.path(), "refs", 0x80200000, {}, bind);
        QCOMPARE(refsHit.bytes, refs2.bytes);
        QCOMPARE(refsHit.addressReferences.size(), refs2.addressReferences.size());
        const auto values = QByteArray::fromHex("0011fffeab42");
        QCOMPARE(warm.compileData(values, second.path(), "data"), values);
        const auto altered = QByteArray::fromHex("0012fffeab42");
        QCOMPARE(warm.compileData(altered, second.path(), "data"), altered);
        QCOMPARE(warm.compileData(altered, second.path(), "data"), altered);
        // Failed inputs must still fail with a warm cache and cannot create entries.
        const auto entriesBefore = QDir(root.path()).entryList({"*.cache"}, QDir::Files).size();
        QVERIFY_THROWS_EXCEPTION(Error, warm.compileModule(source, second.path(), "addition", 0x80200000));
        QVERIFY_THROWS_EXCEPTION(Error, warm.compile("not C !", second.path(), "bad", 0, ".data"));
        QCOMPARE(QDir(root.path()).entryList({"*.cache"}, QDir::Files).size(), entriesBefore);
        // Compare changed results against a separately forced fresh toolchain run.
        qputenv("LORDLY_DISABLE_COMPILER_CACHE", "1");
        Compiler uncached(tools); uncached.authenticate();
        QCOMPARE(uncached.compileModule(references, fresh.path(), "refs", 0x80200000, {}, bind).bytes, refs2.bytes);
        QCOMPARE(uncached.compileModule(source, fresh.path(), "addition", 0x80201000, headers).bytes, moved.bytes);
        QCOMPARE(uncached.compileData(altered, fresh.path(), "data"), altered);
        QCOMPARE(uncached.reusedUnits(), 0);
        qunsetenv("LORDLY_DISABLE_COMPILER_CACHE");
        const auto changedSource = source + "unsigned int extra(void) { return 11; }\n";
        const auto extra = warm.compileModule(changedSource, second.path(), "addition", 0x80200000, headers);
        QCOMPARE(extra.bytes.mid(extra.entries["extra"] - extra.address, 8),
                 QByteArray::fromHex("03e000082402000b"));
        for (const auto &path : QDir(root.path()).entryList({"*.cache"}, QDir::Files)) {
            QFile broken(root.filePath(path));
            QVERIFY(broken.open(QIODevice::WriteOnly | QIODevice::Truncate));
            broken.write("interrupted cache file");
        }
        const auto misses = warm.compiledUnits();
        QCOMPARE(warm.compileModule(references, second.path(), "refs", 0x80200000, {}, bind).bytes, refs2.bytes);
        QCOMPARE(warm.compiledUnits(), misses + 1);
        // A valid cached artifact cannot let an altered compiler pass authentication.
        QTemporaryDir wrongTools;
        const auto manifest = QJsonDocument::fromJson([] {
            QFile f(":/rebuild/toolchain.json");
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray{};
        }()).object()["tools"].toObject();
        for (auto it = manifest.begin(); it != manifest.end(); ++it)
            QVERIFY(QFile::copy(QDir(tools).filePath(it.key()), wrongTools.filePath(it.key())));
        QFile alteredTool(wrongTools.filePath("cc1.exe"));
        QVERIFY(alteredTool.open(QIODevice::Append)); alteredTool.write("changed"); alteredTool.close();
        Compiler invalid(wrongTools.path());
        QVERIFY_THROWS_EXCEPTION(Error, invalid.authenticate());
    }
};
QTEST_GUILESS_MAIN(CompilationCacheTests)
#include "compilation_cache_tests.moc"
