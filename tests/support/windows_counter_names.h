#pragma once

#include <windows.h>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace test_support {

inline std::map<unsigned long, std::wstring> windowsCounterNames() {
    std::vector<wchar_t> list(1024 * 1024);
    DWORD byteCount = static_cast<DWORD>(list.size() * sizeof(wchar_t));
    if (RegQueryValueExW(HKEY_PERFORMANCE_TEXT, L"Counter", nullptr, nullptr,
                         reinterpret_cast<BYTE*>(list.data()), &byteCount)
        != ERROR_SUCCESS) {
        throw std::runtime_error("could not read the Windows counter names");
    }

    std::map<unsigned long, std::wstring> names;
    for (const wchar_t* entry = list.data(); *entry != L'\0';) {
        const std::wstring number = entry;
        entry += number.size() + 1;
        const std::wstring name = entry;
        entry += name.size() + 1;
        names[std::stoul(number)] = name;
    }
    return names;
}

}
