#include "test_case.h"
#include <cstdlib>
#include <exception>
#include <iostream>

int main() {
    int failedCount = 0;
    for (const test_support::TestCase& test : test_support::registeredTests()) {
        try {
            test.prove();
            std::cout << "pass  " << test.unit << ": " << test.promise << "\n";
        } catch (const std::exception& failure) {
            ++failedCount;
            std::cout << "FAIL  " << test.unit << ": " << test.promise << " (" << failure.what() << ")\n";
        }
    }
    std::cout << test_support::registeredTests().size() << " tests, " << failedCount << " failed\n";
    return failedCount == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
