// Tiny self-contained test framework (no dependencies). Macro names follow Catch2 so tests read the same.
//   ./tester1            run everything
//   ./tester1 [edge]     run only the test cases tagged [edge]
#pragma once

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace mini {
struct Case {
    std::string name, tags;
    void (*fn)();
};
inline std::vector<Case>& registry() {
    static std::vector<Case> r;
    return r;
}
struct Registrar {
    Registrar(const char* name, const char* tags, void (*fn)()) { registry().push_back({name, tags, fn}); }
};
struct Failure {
    std::string message;
};
inline int& checks() {
    static int c = 0;
    return c;
}
inline int run(int argc, char** argv) {
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int ran = 0, failed = 0;
    for (const Case& c : registry()) {
        if (filter && c.tags.find(filter) == std::string::npos) continue;
        ran++;
        try {
            c.fn();
            std::printf("[ PASS ] %-62s %s\n", c.name.c_str(), c.tags.c_str());
        } catch (const Failure& f) {
            failed++;
            std::printf("[ FAIL ] %-62s %s\n         %s\n", c.name.c_str(), c.tags.c_str(), f.message.c_str());
        }
    }
    std::printf("\n%d test cases, %d passed, %d failed (%d assertions)\n", ran, ran - failed, failed, checks());
    return failed ? 1 : 0;
}
}  // namespace mini

#define MINI_CAT2(a, b) a##b
#define MINI_CAT(a, b) MINI_CAT2(a, b)
#define TEST_CASE(name, tags)                                                   \
    static void MINI_CAT(mini_fn_, __LINE__)();                                 \
    static mini::Registrar MINI_CAT(mini_reg_, __LINE__)(name, tags, &MINI_CAT(mini_fn_, __LINE__)); \
    static void MINI_CAT(mini_fn_, __LINE__)()

#define REQUIRE(cond)                                                                          \
    do {                                                                                       \
        mini::checks()++;                                                                      \
        if (!(cond))                                                                           \
            throw mini::Failure{std::string(__FILE__) + ":" + std::to_string(__LINE__) +       \
                                ": REQUIRE(" #cond ") failed"};                                \
    } while (0)

#define REQUIRE_EQ(actual, expected)                                                           \
    do {                                                                                       \
        mini::checks()++;                                                                      \
        long long mini_a = (long long)(actual), mini_e = (long long)(expected);                \
        if (mini_a != mini_e)                                                                  \
            throw mini::Failure{std::string(__FILE__) + ":" + std::to_string(__LINE__) +       \
                                ": " #actual " = " + std::to_string(mini_a) + ", expected " +  \
                                std::to_string(mini_e)};                                       \
    } while (0)

#define MINI_TEST_MAIN() \
    int main(int argc, char** argv) { return mini::run(argc, argv); }
