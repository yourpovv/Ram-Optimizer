#pragma once

#include "optimizer.h"
#include <chrono>

namespace optimizer {

constexpr unsigned long long leftoverWorthCleaningBytes = bytesPerGigabyte;
constexpr std::chrono::seconds autoCleanCooldown{60};

struct AutoCleanMoment {
    MemoryBreakdown memory;
    std::chrono::seconds sinceLastClean{0};
    bool fullScreenAppRunning = false;
};

bool needsCleaning(const MemoryBreakdown& memory, unsigned long long freeBelowBytes);
bool isTimeToAutoClean(const AutoCleanMoment& moment, unsigned long long freeBelowBytes,
                       bool waitForFullScreenApps);

}
