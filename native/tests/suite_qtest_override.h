#pragma once
#ifdef __cplusplus
#include <QMetaMethod>
#include <QSet>
#include <QStringList>
#include <QtTest/QtTest>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <string>

namespace lordly::test_suite {
using Runner = std::function<int(int, char **)>;
std::map<std::string, Runner> &registry();
inline void registerSuite(const char *className, const char *filePath, Runner fn) {
    registry()[className] = fn;
    registry()[std::filesystem::path(filePath).stem().string()] = std::move(fn);
}
inline int execWithSharding(QObject *tc, int argc, char **argv) {
    int shardIndex = 0;
    int shardTotal = 0;
    QSet<QString> excluded;
    QStringList args;
    args.reserve(argc);
    for (int i = 0; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QLatin1String("--shard") && i + 1 < argc) {
            const QString spec = QString::fromLocal8Bit(argv[++i]);
            const auto parts = spec.split(QLatin1Char('/'));
            bool okA = false, okB = false;
            const int idx = parts.size() == 2 ? parts[0].toInt(&okA) : 0;
            const int tot = parts.size() == 2 ? parts[1].toInt(&okB) : 0;
            if (!okA || !okB || idx < 1 || tot < 1 || idx > tot) {
                std::fprintf(stderr, "Invalid --shard specification: %s (expected 1..N/N)\n",
                             qPrintable(spec));
                return 2;
            }
            shardIndex = idx;
            shardTotal = tot;
        } else if (arg == QLatin1String("--exclude") && i + 1 < argc) {
            excluded.insert(QString::fromLocal8Bit(argv[++i]));
        } else {
            args.append(arg);
        }
    }
    if (!shardTotal && excluded.isEmpty())
        return QTest::qExec(tc, argc, argv);

    QStringList slotsList;
    const QMetaObject *mo = tc->metaObject();
    for (int i = QObject::staticMetaObject.methodCount(); i < mo->methodCount(); ++i) {
        const QMetaMethod m = mo->method(i);
        if (m.methodType() != QMetaMethod::Slot || m.access() != QMetaMethod::Private ||
            m.parameterCount() != 0 || m.returnType() != QMetaType::Void)
            continue;
        const QString name = QString::fromLatin1(m.name());
        if (name == QLatin1String("initTestCase") || name == QLatin1String("initTestCase_data") ||
            name == QLatin1String("cleanupTestCase") || name == QLatin1String("init") ||
            name == QLatin1String("cleanup") || name.endsWith(QLatin1String("_data")) ||
            excluded.contains(name))
            continue;
        slotsList.append(name);
    }
    QStringList selected;
    for (int i = 0; i < slotsList.size(); ++i) {
        if (!shardTotal || (i % shardTotal) == (shardIndex - 1))
            selected.append(slotsList[i]);
    }
    if (selected.isEmpty())
        return 0;
    args.append(selected);
    return QTest::qExec(tc, args);
}
} // namespace lordly::test_suite

#undef QTEST_MAIN_WRAPPER
#define QTEST_MAIN_WRAPPER(TestObject, ...) \
    static void lordlyRegister_##TestObject() { \
        ::lordly::test_suite::registerSuite(#TestObject, __FILE__, [](int argc, char **argv) -> int { \
            QT_PREPEND_NAMESPACE(QTest::Internal::callInitMain)<TestObject>(); \
            __VA_ARGS__ \
            TestObject tc; \
            QTEST_SET_MAIN_SOURCE_PATH \
            return ::lordly::test_suite::execWithSharding(&tc, argc, argv); \
        }); \
    } \
    Q_CONSTRUCTOR_FUNCTION(lordlyRegister_##TestObject)
#else
typedef int lordly_test_suite_c_pch_t;
#endif
