#include "savings.h"
#include "support/test_case.h"
#include <string>
#include <vector>

using optimizer::AppSaving;
using optimizer::ProcessEntry;
using test_support::expectEqual;

TEST("collectSavings", "skips an app that closed during the clean") {
    const std::vector<ProcessEntry> before{{1, "closed.exe", 900}, {2, "open.exe", 500}};
    const std::vector<ProcessEntry> after{{2, "open.exe", 200}};

    const std::vector<AppSaving> savings = optimizer::collectSavings(before, after);

    expectEqual(savings.size(), 1U);
    expectEqual(savings.front().appName, std::string("open.exe"));
}

TEST("collectSavings", "skips an app that grew") {
    const std::vector<ProcessEntry> before{{1, "growing.exe", 300}};
    const std::vector<ProcessEntry> after{{1, "growing.exe", 400}};

    const std::vector<AppSaving> savings = optimizer::collectSavings(before, after);

    expectEqual(savings.size(), 0U);
}

TEST("collectSavings", "counts every app that shrank") {
    std::vector<ProcessEntry> before;
    std::vector<ProcessEntry> after;
    for (unsigned long processId = 1; processId <= 20; ++processId) {
        before.push_back({processId, "app.exe", 100});
        after.push_back({processId, "app.exe", 40});
    }

    const std::vector<AppSaving> savings = optimizer::collectSavings(before, after);

    expectEqual(savings.size(), 20U);
}

TEST("collectSavings", "puts the biggest saving first") {
    const std::vector<ProcessEntry> before{{1, "large-but-busy.exe", 1000}, {2, "idle.exe", 600}};
    const std::vector<ProcessEntry> after{{1, "large-but-busy.exe", 900}, {2, "idle.exe", 100}};

    const std::vector<AppSaving> savings = optimizer::collectSavings(before, after);

    expectEqual(savings.front().appName, std::string("idle.exe"));
}

TEST("totalSavingsOf", "adds up what each app gave back") {
    const std::vector<AppSaving> savings{{"one.exe", 500, 200}, {"two.exe", 100, 60}};

    const unsigned long long totalBytes = optimizer::totalSavingsOf(savings);

    expectEqual(totalBytes, 340ULL);
}
