#include "settings.h"
#include "support/temporary_settings.h"
#include "support/test_case.h"

using optimizer::Settings;
using test_support::expectEqual;
using test_support::TemporarySettings;

TEST("SettingsStore", "starts with auto clean off and the tray kept running") {
    const TemporarySettings temporary;

    const Settings settings = temporary.store().load();

    expectEqual(settings.autoCleanBelowGigabytes, optimizer::autoCleanOff);
    expectEqual(settings.keepRunningWhenClosed, true);
}

TEST("SettingsStore", "brings back every option that was saved") {
    const TemporarySettings temporary;
    Settings changed;
    changed.autoCleanBelowGigabytes = 4;
    changed.waitForFullScreenApps = false;
    changed.notifyAfterAutoClean = true;
    changed.keepRunningWhenClosed = false;
    changed.showUsageOnIcon = false;
    changed.trayExplained = true;

    temporary.store().save(changed);
    const Settings loaded = temporary.store().load();

    expectEqual(loaded.autoCleanBelowGigabytes, 4UL);
    expectEqual(loaded.waitForFullScreenApps, false);
    expectEqual(loaded.notifyAfterAutoClean, true);
    expectEqual(loaded.keepRunningWhenClosed, false);
    expectEqual(loaded.showUsageOnIcon, false);
    expectEqual(loaded.trayExplained, true);
}

TEST("SettingsStore", "turns auto clean off when the saved amount is not one we offer") {
    const TemporarySettings temporary;
    temporary.writeRaw(L"AutoCleanBelowGigabytes", 5000);

    const Settings settings = temporary.store().load();

    expectEqual(settings.autoCleanBelowGigabytes, optimizer::autoCleanOff);
}
