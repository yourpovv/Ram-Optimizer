#pragma once

#include <sstream>
#include <stdexcept>
#include <vector>

namespace test_support {

struct TestCase {
    const char* unit;
    const char* promise;
    void (*prove)();
};

inline std::vector<TestCase>& registeredTests() {
    static std::vector<TestCase> tests;
    return tests;
}

struct TestRegistration {
    explicit TestRegistration(const TestCase& test) { registeredTests().push_back(test); }
};

template <typename Actual, typename Expected>
void expectEqual(const Actual& actual, const Expected& expected) {
    if (actual == expected) {
        return;
    }
    std::ostringstream difference;
    difference << "expected " << expected << ", got " << actual;
    throw std::runtime_error(difference.str());
}

}

#define TEST_NAME_AT(prefix, line) prefix##line
#define TEST_NAME(prefix, line) TEST_NAME_AT(prefix, line)
#define TEST(unit, promise)                                                                                 \
    static void TEST_NAME(proveLine, __LINE__)();                                                           \
    static const test_support::TestRegistration TEST_NAME(                                                  \
        registrationLine, __LINE__)(test_support::TestCase{unit, promise, TEST_NAME(proveLine, __LINE__)}); \
    static void TEST_NAME(proveLine, __LINE__)()
