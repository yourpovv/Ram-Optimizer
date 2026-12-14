#pragma once

#include "windows_support.h"

namespace optimizer {

constexpr const wchar_t* trayWindowClass = L"RamOptimizerTray";
constexpr const wchar_t* trayFlag = L"--tray";

class OpenWindowMarker {
public:
    OpenWindowMarker();

private:
    ScopedHandle marker_;
};

bool isWindowOpen();
bool isTrayRunning();
void startTrayIfMissing();
void showOrOpenWindow();

}
