// Mini marco de pruebas sin dependencias externas.
//
//   TEST(nombre) { CHECK(cond); CHECK_EQ(a, b); CHECK_THROWS(expr); }
//   int main() { return runAllTests(); }
#pragma once
#include <functional>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace check {

struct TestCase {
    std::string name;
    std::function<void()> body;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

inline int& failures() {
    static int count = 0;
    return count;
}

struct Registrar {
    Registrar(std::string name, std::function<void()> body) {
        registry().push_back({std::move(name), std::move(body)});
    }
};

inline void fail(const char* file, int line, const std::string& what) {
    failures()++;
    std::cerr << "  FALLO " << file << ":" << line << ": " << what << "\n";
}

} // namespace check

#define CHECK_CONCAT_(a, b) a##b
#define CHECK_CONCAT(a, b) CHECK_CONCAT_(a, b)

#define TEST(name)                                                         \
    static void name();                                                    \
    static check::Registrar CHECK_CONCAT(registrar_, name)(#name, name);   \
    static void name()

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) check::fail(__FILE__, __LINE__, "CHECK(" #cond ")");  \
    } while (0)

#define CHECK_EQ(a, b)                                                     \
    do {                                                                   \
        auto check_a_ = (a);                                               \
        auto check_b_ = (b);                                               \
        if (!(check_a_ == check_b_)) {                                     \
            check::fail(__FILE__, __LINE__,                                \
                        "CHECK_EQ(" #a ", " #b "): " +                     \
                        std::to_string(check_a_) + " != " +                \
                        std::to_string(check_b_));                         \
        }                                                                  \
    } while (0)

#define CHECK_THROWS(expr)                                                 \
    do {                                                                   \
        bool check_threw_ = false;                                         \
        try { (void)(expr); } catch (...) { check_threw_ = true; }         \
        if (!check_threw_) {                                               \
            check::fail(__FILE__, __LINE__, "CHECK_THROWS(" #expr ")");    \
        }                                                                  \
    } while (0)

inline int runAllTests() {
    int failedTests = 0;
    for (const auto& test : check::registry()) {
        int before = check::failures();
        try {
            test.body();
        } catch (const std::exception& e) {
            check::fail("?", 0, std::string("excepcion inesperada: ") + e.what());
        }
        bool ok = check::failures() == before;
        if (!ok) failedTests++;
        std::cout << (ok ? "[ OK ] " : "[FAIL] ") << test.name << "\n";
    }
    std::cout << check::registry().size() - failedTests << "/"
              << check::registry().size() << " pruebas pasaron\n";
    return failedTests == 0 ? 0 : 1;
}
