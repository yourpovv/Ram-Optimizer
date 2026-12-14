#pragma once

#include <string>

namespace optimizer {

constexpr unsigned long autoCleanOff = 0;
constexpr unsigned long autoCleanChoicesInGigabytes[] = {1, 2, 4};

struct Settings {
    unsigned long autoCleanBelowGigabytes = autoCleanOff;
    bool waitForFullScreenApps = true;
    bool notifyAfterAutoClean = false;
    bool keepRunningWhenClosed = true;
    bool showUsageOnIcon = true;
    bool trayExplained = false;
};

class SettingsStore {
public:
    explicit SettingsStore(std::wstring registryPath) : registryPath_(std::move(registryPath)) {}

    Settings load() const;
    void save(const Settings& settings) const;

private:
    std::wstring registryPath_;
};

SettingsStore userSettings();

}
