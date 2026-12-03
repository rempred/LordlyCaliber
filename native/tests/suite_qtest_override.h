#pragma once
#ifdef __cplusplus
#include <QtTest/QtTest>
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
} // namespace lordly::test_suite

#undef QTEST_MAIN_WRAPPER
#define QTEST_MAIN_WRAPPER(TestObject, ...) \
    static void lordlyRegister_##TestObject() { \
        ::lordly::test_suite::registerSuite(#TestObject, __FILE__, [](int argc, char **argv) -> int { \
            QT_PREPEND_NAMESPACE(QTest::Internal::callInitMain)<TestObject>(); \
            __VA_ARGS__ \
            TestObject tc; \
            QTEST_SET_MAIN_SOURCE_PATH \
            return QTest::qExec(&tc, argc, argv); \
        }); \
    } \
    Q_CONSTRUCTOR_FUNCTION(lordlyRegister_##TestObject)
#else
typedef int lordly_test_suite_c_pch_t;
#endif
