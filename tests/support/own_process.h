#pragma once

#include <windows.h>
#include <sddl.h>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace test_support {

inline std::string ownExecutableName() {
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return std::filesystem::path(path).filename().u8string();
}

// Anti-cheat drivers strip memory-read rights from a game's process. This does the same to the
// test process, so lookups that ask for more than basic information fail here too.
class OwnProcessGuardedLikeAGame {
public:
    OwnProcessGuardedLikeAGame() {
        DWORD neededBytes = 0;
        GetKernelObjectSecurity(GetCurrentProcess(), DACL_SECURITY_INFORMATION, nullptr, 0, &neededBytes);
        originalAccess_.resize(neededBytes);
        if (!GetKernelObjectSecurity(GetCurrentProcess(), DACL_SECURITY_INFORMATION, originalAccess_.data(),
                                     neededBytes, &neededBytes)) {
            throw std::runtime_error("could not read the test process access list");
        }

        PSECURITY_DESCRIPTOR basicInformationOnly = nullptr;
        if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:(A;;0x1000;;;WD)", SDDL_REVISION_1,
                                                                  &basicInformationOnly, nullptr)) {
            throw std::runtime_error("could not build the guarded access list");
        }
        const BOOL guarded =
            SetKernelObjectSecurity(GetCurrentProcess(), DACL_SECURITY_INFORMATION, basicInformationOnly);
        LocalFree(basicInformationOnly);
        if (!guarded) {
            throw std::runtime_error("could not guard the test process");
        }
    }

    ~OwnProcessGuardedLikeAGame() {
        SetKernelObjectSecurity(GetCurrentProcess(), DACL_SECURITY_INFORMATION, originalAccess_.data());
    }

    OwnProcessGuardedLikeAGame(const OwnProcessGuardedLikeAGame&) = delete;
    OwnProcessGuardedLikeAGame& operator=(const OwnProcessGuardedLikeAGame&) = delete;

private:
    std::vector<unsigned char> originalAccess_;
};

}
