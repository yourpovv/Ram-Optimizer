#include "terminal.h"
#include "resource.h"
#include <windows.h>
#include <conio.h>
#include <cstdio>
#include <thread>

namespace optimizer {

namespace {

constexpr int defaultTerminalWidth = 80;
constexpr const char* clearScreenSequence = "\x1b[2J\x1b[H";
constexpr std::chrono::milliseconds keyCheckInterval{100};

void enableColorSequences() {
    const HANDLE console = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD consoleMode = 0;
    if (GetConsoleMode(console, &consoleMode)) {
        SetConsoleMode(console, consoleMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
}

}

// The manifest tells Windows 11 not to open a console for the tray, so the menu opens its own.
void openConsoleIfMissing() {
    const bool hasOutput = GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) != FILE_TYPE_UNKNOWN;
    if (hasOutput || !AllocConsole()) {
        return;
    }
    FILE* reopened = nullptr;
    freopen_s(&reopened, "CONIN$", "r", stdin);
    freopen_s(&reopened, "CONOUT$", "w", stdout);
    freopen_s(&reopened, "CONOUT$", "w", stderr);
}

void configureConsole() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    enableColorSequences();
}

void showApplicationIdentity() {
    SetConsoleTitleW(L"Ram Optimizer");

    const HWND consoleWindow = GetConsoleWindow();
    const HANDLE icon = LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(APPLICATION_ICON_ID),
                                   IMAGE_ICON, 0, 0, LR_DEFAULTSIZE);
    if (consoleWindow != nullptr && icon != nullptr) {
        SendMessageW(consoleWindow, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
        SendMessageW(consoleWindow, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
    }
}

int getTerminalWidth() {
    CONSOLE_SCREEN_BUFFER_INFO screenInfo{};
    if (!GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &screenInfo)) {
        return defaultTerminalWidth;
    }
    return screenInfo.srWindow.Right - screenInfo.srWindow.Left + 1;
}

void clearScreen() {
    std::fputs(clearScreenSequence, stdout);
    std::fflush(stdout);
}

void printSpaces(int spaceCount) {
    for (int spaceIndex = 0; spaceIndex < spaceCount; ++spaceIndex) {
        std::putchar(' ');
    }
}

int countTextWidth(const char* text) {
    int characterCount = 0;
    for (const unsigned char* character = reinterpret_cast<const unsigned char*>(text); *character;
         ++character) {
        if ((*character & 0xC0) != 0x80) {
            ++characterCount;
        }
    }
    return characterCount;
}

bool keyPressedWithin(std::chrono::milliseconds duration) {
    const auto deadline = std::chrono::steady_clock::now() + duration;
    while (_kbhit() == 0) {
        if (std::chrono::steady_clock::now() >= deadline) {
            return false;
        }
        std::this_thread::sleep_for(keyCheckInterval);
    }
    return true;
}

void discardPendingKeys() {
    while (_kbhit() != 0) {
        _getch();
    }
}

}
