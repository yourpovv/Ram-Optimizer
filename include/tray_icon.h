#pragma once

#include "windows_support.h"
#include <string>

namespace optimizer {

enum class NoticeTiming { always, unlessBusy };

class TrayIcon {
public:
    TrayIcon(HWND owner, UINT callbackMessage) : owner_(owner), callbackMessage_(callbackMessage) {}
    ~TrayIcon();
    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    void show(HICON newIcon, const std::wstring& tooltip);
    void updateTooltip(const std::wstring& tooltip);
    void addAgain();
    void addIfMissing();
    void notify(const std::wstring& title, const std::wstring& text, NoticeTiming timing);

private:
    void add();

    HWND owner_;
    UINT callbackMessage_;
    HICON icon_ = nullptr;
    std::wstring tooltip_;
    bool added_ = false;
};

}
