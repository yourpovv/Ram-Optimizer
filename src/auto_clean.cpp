#include "auto_clean.h"

namespace optimizer {

bool needsCleaning(const MemoryBreakdown& memory, unsigned long long freeBelowBytes) {
    return memory.standbyBytes >= leftoverWorthCleaningBytes && memory.freeBytes < freeBelowBytes;
}

bool isTimeToAutoClean(const AutoCleanMoment& moment, unsigned long long freeBelowBytes,
                       bool waitForFullScreenApps) {
    const bool mustWaitForApp = waitForFullScreenApps && moment.fullScreenAppRunning;
    return !mustWaitForApp && moment.sinceLastClean >= autoCleanCooldown
           && needsCleaning(moment.memory, freeBelowBytes);
}

}
