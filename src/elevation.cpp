#include "elevation.h"
#include "windows_support.h"
#include <windows.h>
#include <shellapi.h>
#include <optional>

namespace optimizer {

namespace {

std::optional<HANDLE> launchAsAdministrator(const std::wstring& arguments, int windowMode) {
    const std::wstring ownPath = ownExecutablePath();
    SHELLEXECUTEINFOW launch{};
    launch.cbSize = sizeof(launch);
    launch.fMask = SEE_MASK_NOCLOSEPROCESS;
    launch.lpVerb = L"runas";
    launch.lpFile = ownPath.c_str();
    launch.lpParameters = arguments.c_str();
    launch.nShow = windowMode;
    if (ShellExecuteExW(&launch)) {
        return launch.hProcess;
    }

    const DWORD errorCode = GetLastError();
    if (errorCode == ERROR_CANCELLED) {
        return std::nullopt;
    }
    throw OptimizerFailure(windowsErrorText("could not restart as administrator", errorCode));
}

}

std::wstring ownExecutablePath() {
    std::wstring path(maxPathCharacters, L'\0');
    const DWORD pathLength = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (pathLength == 0 || pathLength == path.size()) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText("could not find the app's own path", errorCode));
    }
    path.resize(pathLength);
    return path;
}

bool runningAsAdministrator() {
    HANDLE rawToken = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &rawToken)) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText("could not open the process token", errorCode));
    }
    const ScopedHandle token(rawToken);

    TOKEN_ELEVATION elevation{};
    DWORD returnedBytes = 0;
    if (!GetTokenInformation(token.get(), TokenElevation, &elevation, sizeof(elevation), &returnedBytes)) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText("could not read administrator status", errorCode));
    }
    return elevation.TokenIsElevated != 0;
}

ElevatedRun runSelfAsAdministrator(const std::wstring& arguments) {
    const std::optional<HANDLE> process = launchAsAdministrator(arguments, SW_SHOWNORMAL);
    if (!process) {
        return ElevatedRun::declinedByUser;
    }
    const ScopedHandle elevatedProcess(*process);
    WaitForSingleObject(elevatedProcess.get(), INFINITE);
    return ElevatedRun::finished;
}

ElevatedStart startSelfHiddenAsAdministrator(const std::wstring& arguments) {
    const std::optional<HANDLE> process = launchAsAdministrator(arguments, SW_HIDE);
    if (!process) {
        return ElevatedStart::declinedByUser;
    }
    const ScopedHandle elevatedProcess(*process);
    return ElevatedStart::started;
}

}
