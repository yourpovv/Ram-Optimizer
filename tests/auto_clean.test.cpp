#include "auto_clean.h"
#include "support/test_case.h"

using optimizer::AutoCleanMoment;
using optimizer::bytesPerGigabyte;
using test_support::expectEqual;

namespace {

constexpr unsigned long long freeBelowTwoGigabytes = 2 * bytesPerGigabyte;
constexpr bool waitForFullScreenApps = true;
constexpr bool cleanDuringFullScreenApps = false;

AutoCleanMoment lowMemoryMoment() {
    AutoCleanMoment moment;
    moment.memory.standbyBytes = 3 * bytesPerGigabyte;
    moment.memory.freeBytes = bytesPerGigabyte;
    moment.sinceLastClean = optimizer::autoCleanCooldown;
    return moment;
}

}

TEST("isTimeToAutoClean", "cleans when free memory is low and leftover memory is large") {
    expectEqual(optimizer::isTimeToAutoClean(lowMemoryMoment(), freeBelowTwoGigabytes, waitForFullScreenApps),
                true);
}

TEST("isTimeToAutoClean", "leaves memory alone while enough is free") {
    AutoCleanMoment moment = lowMemoryMoment();
    moment.memory.freeBytes = freeBelowTwoGigabytes;

    expectEqual(optimizer::isTimeToAutoClean(moment, freeBelowTwoGigabytes, waitForFullScreenApps), false);
}

TEST("isTimeToAutoClean", "skips a clean that would free almost nothing") {
    AutoCleanMoment moment = lowMemoryMoment();
    moment.memory.standbyBytes = optimizer::leftoverWorthCleaningBytes - 1;

    expectEqual(optimizer::isTimeToAutoClean(moment, freeBelowTwoGigabytes, waitForFullScreenApps), false);
}

TEST("isTimeToAutoClean", "waits out the cooldown after a clean") {
    AutoCleanMoment moment = lowMemoryMoment();
    moment.sinceLastClean = optimizer::autoCleanCooldown - std::chrono::seconds(1);

    expectEqual(optimizer::isTimeToAutoClean(moment, freeBelowTwoGigabytes, waitForFullScreenApps), false);
}

TEST("isTimeToAutoClean", "waits while an app is full screen") {
    AutoCleanMoment moment = lowMemoryMoment();
    moment.fullScreenAppRunning = true;

    expectEqual(optimizer::isTimeToAutoClean(moment, freeBelowTwoGigabytes, waitForFullScreenApps), false);
}

TEST("isTimeToAutoClean", "cleans during a full screen app when told not to wait") {
    AutoCleanMoment moment = lowMemoryMoment();
    moment.fullScreenAppRunning = true;

    expectEqual(optimizer::isTimeToAutoClean(moment, freeBelowTwoGigabytes, cleanDuringFullScreenApps), true);
}
