#include "savings.h"
#include <algorithm>
#include <unordered_map>

namespace optimizer {

namespace {

unsigned long long savedBytes(const AppSaving& saving) {
    return saving.beforeBytes - saving.afterBytes;
}

}

std::vector<AppSaving> collectSavings(const std::vector<ProcessEntry>& before,
                                      const std::vector<ProcessEntry>& after) {
    std::unordered_map<unsigned long, unsigned long long> afterBytesByProcessId;
    for (const ProcessEntry& process : after) {
        afterBytesByProcessId[process.processId] = process.workingSetBytes;
    }

    std::vector<AppSaving> savings;
    for (const ProcessEntry& process : before) {
        const auto match = afterBytesByProcessId.find(process.processId);
        const bool stillRunning = match != afterBytesByProcessId.end();
        if (stillRunning && match->second < process.workingSetBytes) {
            savings.push_back({process.processName, process.workingSetBytes, match->second});
        }
    }

    std::sort(savings.begin(), savings.end(), [](const AppSaving& left, const AppSaving& right) {
        return savedBytes(left) > savedBytes(right);
    });
    return savings;
}

unsigned long long totalSavingsOf(const std::vector<AppSaving>& savings) {
    unsigned long long totalBytes = 0;
    for (const AppSaving& saving : savings) {
        totalBytes += savedBytes(saving);
    }
    return totalBytes;
}

}
