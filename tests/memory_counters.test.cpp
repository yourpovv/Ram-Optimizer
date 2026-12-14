#include "memory_counters.h"
#include "support/test_case.h"
#include "support/windows_counter_names.h"
#include <string>

using test_support::expectEqual;

namespace {

void expectWindowsAgrees(const optimizer::CounterNumber& counter) {
    expectEqual(test_support::windowsCounterNames().at(counter.number) == counter.englishName, true);
}

}

TEST("readMemoryCounters", "asks for the numbers Windows gives these counters") {
    expectWindowsAgrees(optimizer::memoryObject);
    expectWindowsAgrees(optimizer::fileCacheCounter);
    for (const optimizer::CounterNumber& counter : optimizer::standbyCounters) {
        expectWindowsAgrees(counter);
    }
}

TEST("readMemoryCounters", "finds memory in use by the file cache") {
    expectEqual(optimizer::readMemoryCounters().fileCacheBytes > 0, true);
}
