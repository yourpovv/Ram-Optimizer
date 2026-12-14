#include "app_usage.h"
#include "support/test_case.h"
#include <string>
#include <vector>

using optimizer::AppUsage;
using optimizer::ProcessEntry;
using test_support::expectEqual;

TEST("biggestApps", "adds up every process of one app") {
    const std::vector<ProcessEntry> processes{
        {1, "Code.exe", 300}, {2, "Game.exe", 500}, {3, "Code.exe", 400}};

    const std::vector<AppUsage> apps = optimizer::biggestApps(processes, 5);

    expectEqual(apps.front().appName, std::string("Code"));
    expectEqual(apps.front().bytes, 700ULL);
}

TEST("biggestApps", "returns no more apps than asked for") {
    const std::vector<ProcessEntry> processes{{1, "a.exe", 3}, {2, "b.exe", 2}, {3, "c.exe", 1}};

    expectEqual(optimizer::biggestApps(processes, 2).size(), 2U);
}
