// tests_common.h - tiny test helper shared by the test files (no framework needed)
#ifndef CORETEMP_TESTS_COMMON_H
#define CORETEMP_TESTS_COMMON_H

#include <cmath>
#include <iostream>

namespace coretemp {
namespace tests {

struct Runner {
    static int checks;
    static int failures;
    static void check(bool ok, const char* expr, const char* file, int line)
    {
        ++checks;
        if (!ok) {
            ++failures;
            std::cout << "  FAILED: " << expr << "  (" << file << ":" << line << ")\n";
        }
    }
};

#define CHECK(expr) ::coretemp::tests::Runner::check((expr), #expr, __FILE__, __LINE__)
#define CHECK_NEAR(a, b) CHECK(std::abs((a) - (b)) < 1e-6)

void runLogicTests();   // tests_logic.cpp: pure C++ (templates, buffer, readings, guard)

}  // namespace tests
}  // namespace coretemp

#endif  // CORETEMP_TESTS_COMMON_H
