#include "running_parts.h"
#include "elevation.h"
#include <string>

namespace optimizer {

namespace {

constexpr const wchar_t* openWindowMarkerName = L"Local\\RamOptimizerWindowOpen";

// Windows Terminal and the classic console are the two hosts. Elevated consoles add a prefix.
HWND findOpenWindow() {
    for (const wchar_t* host : {L"CASCADIA_HOSTING_WINDOW_CLASS", L"ConsoleWindowClass"}) {
        for (const wchar_t* title : {L"Ram Optimizer", L"Administrator:  Ram Optimizer"}) {
            if (const HWND window = FindWindowW(host, title)) {
                return window;
            }
        }
    }
    return nullptr;
}

void startSelf(const std::wstring& arguments, DWORD creationFlags) {
    const std::wstring ownPath = ownExecutablePath();
    std::wstring commandLine = L"\"" + ownPath + L"\" " + arguments;
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION started{};
    if (!CreateProcessW(ownPath.c_str(), commandLine.data(), nullptr, nullptr, FALSE, creationFlags, nullptr,
                        nullptr, &startup, &started)) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText("could not start another part of the app", errorCode));
    }
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
}

}

OpenWindowMarker::OpenWindowMarker() : marker_(CreateMutexW(nullptr, FALSE, openWindowMarkerName)) {}

bool isWindowOpen() {
    const ScopedHandle marker(OpenMutexW(SYNCHRONIZE, FALSE, openWindowMarkerName));
    return marker.isOpen() || GetLastError() == ERROR_ACCESS_DENIED;
}

bool isTrayRunning() {
    return FindWindowW(trayWindowClass, nullptr) != nullptr;
}

void startTrayIfMissing() {
    if (!isTrayRunning()) {
        startSelf(trayFlag, DETACHED_PROCESS);
    }
}

void showOrOpenWindow() {
    const HWND window = isWindowOpen() ? findOpenWindow() : nullptr;
    if (window == nullptr) {
        startSelf(L"", CREATE_NEW_CONSOLE);
        return;
    }
    if (IsIconic(window)) {
        ShowWindow(window, SW_RESTORE);
    }
    SetForegroundWindow(window);
}

}
