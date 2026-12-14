#pragma once

#include "settings.h"
#include <windows.h>
#include <stdexcept>
#include <string>

namespace test_support {

class TemporarySettings {
public:
    TemporarySettings() { RegDeleteTreeW(HKEY_CURRENT_USER, registryPath()); }
    ~TemporarySettings() { RegDeleteTreeW(HKEY_CURRENT_USER, registryPath()); }
    TemporarySettings(const TemporarySettings&) = delete;
    TemporarySettings& operator=(const TemporarySettings&) = delete;

    optimizer::SettingsStore store() const { return optimizer::SettingsStore(registryPath()); }

    void writeRaw(const wchar_t* valueName, DWORD value) const {
        if (RegSetKeyValueW(HKEY_CURRENT_USER, registryPath(), valueName, REG_DWORD, &value, sizeof(value))
            != ERROR_SUCCESS) {
            throw std::runtime_error("could not write the test setting");
        }
    }

private:
    static const wchar_t* registryPath() { return L"Software\\Ram Optimizer Test Run"; }
};

}
