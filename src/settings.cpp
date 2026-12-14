#include "settings.h"
#include "windows_support.h"
#include <algorithm>
#include <iterator>
#include <optional>

namespace optimizer {

namespace {

constexpr const wchar_t* autoCleanValue = L"AutoCleanBelowGigabytes";

struct Toggle {
    const wchar_t* valueName;
    bool Settings::* field;
};

constexpr Toggle toggles[] = {
    {L"WaitForFullScreenApps", &Settings::waitForFullScreenApps},
    {L"NotifyAfterAutoClean", &Settings::notifyAfterAutoClean},
    {L"KeepRunningWhenClosed", &Settings::keepRunningWhenClosed},
    {L"ShowUsageOnIcon", &Settings::showUsageOnIcon},
    {L"TrayExplained", &Settings::trayExplained},
};

std::optional<DWORD> findNumber(const std::wstring& registryPath, const wchar_t* valueName) {
    DWORD number = 0;
    DWORD byteCount = sizeof(number);
    const LSTATUS status = RegGetValueW(HKEY_CURRENT_USER, registryPath.c_str(), valueName, RRF_RT_REG_DWORD,
                                        nullptr, &number, &byteCount);
    return status == ERROR_SUCCESS ? std::optional<DWORD>(number) : std::nullopt;
}

void saveNumber(const std::wstring& registryPath, const wchar_t* valueName, DWORD number) {
    const LSTATUS status = RegSetKeyValueW(HKEY_CURRENT_USER, registryPath.c_str(), valueName, REG_DWORD,
                                           &number, sizeof(number));
    if (status != ERROR_SUCCESS) {
        throw OptimizerFailure(
            windowsErrorText("could not save your options", static_cast<unsigned long>(status)));
    }
}

bool isOfferedChoice(unsigned long gigabytes) {
    return std::find(std::begin(autoCleanChoicesInGigabytes), std::end(autoCleanChoicesInGigabytes),
                     gigabytes)
           != std::end(autoCleanChoicesInGigabytes);
}

}

Settings SettingsStore::load() const {
    Settings settings;
    const unsigned long savedGigabytes = findNumber(registryPath_, autoCleanValue).value_or(autoCleanOff);
    settings.autoCleanBelowGigabytes = isOfferedChoice(savedGigabytes) ? savedGigabytes : autoCleanOff;
    for (const Toggle& toggle : toggles) {
        if (const std::optional<DWORD> saved = findNumber(registryPath_, toggle.valueName)) {
            settings.*toggle.field = *saved != 0;
        }
    }
    return settings;
}

void SettingsStore::save(const Settings& settings) const {
    saveNumber(registryPath_, autoCleanValue, settings.autoCleanBelowGigabytes);
    for (const Toggle& toggle : toggles) {
        saveNumber(registryPath_, toggle.valueName, settings.*toggle.field ? 1 : 0);
    }
}

SettingsStore userSettings() {
    return SettingsStore(L"Software\\YourPOV\\Ram Optimizer");
}

}
