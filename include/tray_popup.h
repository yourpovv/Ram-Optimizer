#pragma once

#include "menu_painter.h"
#include "tray_menu.h"
#include <oleacc.h>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

namespace optimizer {

class TrayPopup {
public:
    TrayPopup(HWND owner, std::vector<MenuRow> rows, const MenuPalette& palette, unsigned dotsPerInch);
    ~TrayPopup();
    TrayPopup(const TrayPopup&) = delete;
    TrayPopup& operator=(const TrayPopup&) = delete;

    TrayCommand choose(POINT anchor);
    void rememberMenuWindow(HWND menuWindow);
    void updateUsage(const MenuRow& usage);
    void measure(MEASUREITEMSTRUCT& item) const;
    void paint(const DRAWITEMSTRUCT& item) const;
    LRESULT findByFirstLetter(HMENU menu, wchar_t letter) const;

private:
    struct Entry {
        // Screen readers look for this block at the start of the item data, so it must stay first.
        MSAAMENUINFO accessible;
        std::wstring spoken;
        const MenuRow* row;
    };

    HMENU build(const std::vector<MenuRow>& rows);
    static const Entry& entryFrom(ULONG_PTR itemData);

    HWND owner_;
    std::vector<MenuRow> rows_;
    MenuPainter painter_;
    GdiObject<HBRUSH> background_;
    std::deque<Entry> entries_;
    std::unordered_map<HMENU, const std::vector<MenuRow>*> rowsByMenu_;
    HMENU menu_ = nullptr;
    HWND menuWindow_ = nullptr;
};

}
