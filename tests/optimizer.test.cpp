#include "optimizer.h"
#include "support/own_process.h"
#include "support/test_case.h"
#include <psapi.h>
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

using optimizer::ProcessEntry;
using test_support::expectEqual;

namespace {

constexpr std::size_t everyProcess = 100000;

ProcessEntry listedEntryOfThisProcess() {
    for (const ProcessEntry& process : optimizer::topProcessesByWorkingSet(everyProcess)) {
        if (process.processId == GetCurrentProcessId()) {
            return process;
        }
    }
    return {0, "(not listed)", 0};
}

std::string listedNameOfThisProcess() {
    return listedEntryOfThisProcess().processName;
}

void raisePeakWorkingSetOfThisProcess() {
    constexpr std::size_t briefBytes = 32 * 1024 * 1024;
    void* const brief = VirtualAlloc(nullptr, briefBytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (brief == nullptr) {
        throw std::runtime_error("could not allocate memory for the test");
    }
    std::memset(brief, 1, briefBytes);
    VirtualFree(brief, 0, MEM_RELEASE);
}

unsigned long long workingSetOfThisProcess() {
    PROCESS_MEMORY_COUNTERS counters{};
    GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters));
    return counters.WorkingSetSize;
}

}

TEST("topProcessesByWorkingSet", "names an app by its file name") {
    expectEqual(listedNameOfThisProcess(), test_support::ownExecutableName());
}

TEST("topProcessesByWorkingSet", "names an app that blocks memory reads") {
    const test_support::OwnProcessGuardedLikeAGame guard;

    expectEqual(listedNameOfThisProcess(), test_support::ownExecutableName());
}

TEST("topProcessesByWorkingSet", "reports the memory an app holds now, not its peak") {
    raisePeakWorkingSetOfThisProcess();

    const unsigned long long listedBytes = listedEntryOfThisProcess().workingSetBytes;
    const unsigned long long actualBytes = workingSetOfThisProcess();

    const unsigned long long difference =
        listedBytes > actualBytes ? listedBytes - actualBytes : actualBytes - listedBytes;
    expectEqual(difference < 2 * optimizer::bytesPerMegabyte, true);
}

TEST("topProcessesByWorkingSet", "returns no more apps than asked for") {
    expectEqual(optimizer::topProcessesByWorkingSet(3).size(), 3U);
}

TEST("topProcessesByWorkingSet", "puts the biggest app first") {
    const std::vector<ProcessEntry> processes = optimizer::topProcessesByWorkingSet(everyProcess);

    const bool biggestFirst = std::is_sorted(processes.begin(), processes.end(),
                                             [](const ProcessEntry& left, const ProcessEntry& right) {
                                                 return left.workingSetBytes > right.workingSetBytes;
                                             });

    expectEqual(biggestFirst, true);
}

TEST("formatBytes", "shows megabytes below one gigabyte") {
    expectEqual(optimizer::formatBytes(1572864), std::string("1.50 MB"));
}

TEST("formatBytes", "shows gigabytes from one gigabyte up") {
    expectEqual(optimizer::formatBytes(1073741824), std::string("1.00 GB"));
}
