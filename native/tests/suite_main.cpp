#include "tests/suite_qtest_override.h"
#include <cstdio>
#include <vector>

namespace lordly::test_suite {
std::map<std::string, Runner> &registry() {
    static std::map<std::string, Runner> map;
    return map;
}
} // namespace lordly::test_suite

int main(int argc, char *argv[]) {
    if (argc < 2) {
        std::fprintf(stderr, "Usage: %s <suite_name> [qtest_args...]\n", argv[0]);
        return 2;
    }
    const auto &reg = lordly::test_suite::registry();
    const auto it = reg.find(argv[1]);
    if (it == reg.end()) {
        std::fprintf(stderr, "Unknown test suite: %s\n", argv[1]);
        return 2;
    }
    std::vector<char *> forwarded;
    forwarded.reserve(static_cast<size_t>(argc));
    forwarded.push_back(argv[0]);
    for (int i = 2; i < argc; ++i)
        forwarded.push_back(argv[i]);
    forwarded.push_back(nullptr);
    return it->second(argc - 1, forwarded.data());
}
