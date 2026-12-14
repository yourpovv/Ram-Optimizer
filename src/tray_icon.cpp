#include "tray_icon.h"
#include <shellapi.h>
#include <iterator>

namespace optimizer {

namespace {

constexpr UINT iconId = 1;

NOTIFYICONDATAW iconData(HWND owner) {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = owner;
    data.uID = iconId;
    return data;
}

template <std::size_t Size>
void copyInto(wchar_t (&destination)[Size], const std::wstring& text) {
    lstrcpynW(destination, text.c_str(), static_cast<int>(Size));
}

}

TrayIcon::~TrayIcon() {
    NOTIFYICONDATAW data = iconData(owner_);
    Shell_NotifyIconW(NIM_DELETE, &data);
    DestroyIcon(icon_);
}

void TrayIcon::show(HICON newIcon, const std::wstring& tooltip) {
    const HICON replacedIcon = icon_;
    icon_ = newIcon;
    tooltip_ = tooltip;
    if (added_) {
        NOTIFYICONDATAW data = iconData(owner_);
        data.uFlags = NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        data.hIcon = icon_;
        copyInto(data.szTip, tooltip_);
        Shell_NotifyIconW(NIM_MODIFY, &data);
    } else {
        add();
    }
    DestroyIcon(replacedIcon);
}

void TrayIcon::updateTooltip(const std::wstring& tooltip) {
    if (tooltip == tooltip_) {
        return;
    }
    tooltip_ = tooltip;
    NOTIFYICONDATAW data = iconData(owner_);
    data.uFlags = NIF_TIP | NIF_SHOWTIP;
    copyInto(data.szTip, tooltip_);
    Shell_NotifyIconW(NIM_MODIFY, &data);
}

void TrayIcon::addAgain() {
    added_ = false;
    add();
}

void TrayIcon::addIfMissing() {
    if (!added_) {
        add();
    }
}

void TrayIcon::add() {
    NOTIFYICONDATAW data = iconData(owner_);
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    data.uCallbackMessage = callbackMessage_;
    data.hIcon = icon_;
    copyInto(data.szTip, tooltip_);
    // Fails while the taskbar is still loading at sign-in. The next update tries again.
    added_ = Shell_NotifyIconW(NIM_ADD, &data) != FALSE;
    data.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &data);
}

void TrayIcon::notify(const std::wstring& title, const std::wstring& text, NoticeTiming timing) {
    NOTIFYICONDATAW data = iconData(owner_);
    data.uFlags = NIF_INFO;
    data.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON | NIIF_NOSOUND;
    if (timing == NoticeTiming::unlessBusy) {
        data.dwInfoFlags |= NIIF_RESPECT_QUIET_TIME;
    }
    copyInto(data.szInfoTitle, title);
    copyInto(data.szInfo, text);
    Shell_NotifyIconW(NIM_MODIFY, &data);
}

}
