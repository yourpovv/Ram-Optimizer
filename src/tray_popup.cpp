#include "tray_popup.h"
#include <optional>

namespace optimizer {

TrayPopup::TrayPopup(HWND owner, std::vector<MenuRow> rows, const MenuPalette& palette, unsigned dotsPerInch)
    : owner_(owner),
      rows_(std::move(rows)),
      painter_(palette, dotsPerInch),
      background_(CreateSolidBrush(palette.background)) {
    menu_ = build(rows_);

    MENUINFO look{};
    look.cbSize = sizeof(look);
    look.fMask = MIM_BACKGROUND | MIM_STYLE | MIM_APPLYTOSUBMENUS;
    look.dwStyle = MNS_NOCHECK;
    look.hbrBack = background_.get();
    SetMenuInfo(menu_, &look);
}

TrayPopup::~TrayPopup() {
    DestroyMenu(menu_);
}

HMENU TrayPopup::build(const std::vector<MenuRow>& rows) {
    const HMENU menu = CreatePopupMenu();
    if (menu == nullptr) {
        const DWORD errorCode = GetLastError();
        throw OptimizerFailure(windowsErrorText("could not create the tray menu", errorCode));
    }

    rowsByMenu_[menu] = &rows;
    UINT position = 0;
    for (const MenuRow& row : rows) {
        Entry& entry = entries_.emplace_back(Entry{{}, spokenText(row), &row});
        entry.accessible = {MSAA_MENU_SIG, static_cast<DWORD>(entry.spoken.size()), entry.spoken.data()};

        MENUITEMINFOW item{};
        item.cbSize = sizeof(item);
        item.fMask = MIIM_FTYPE | MIIM_ID | MIIM_DATA | MIIM_STATE | MIIM_SUBMENU;
        item.fType = MFT_OWNERDRAW | (row.kind == RowKind::divider ? MFT_SEPARATOR : 0U);
        item.fState = row.enabled ? MFS_ENABLED : MFS_DISABLED;
        item.wID = static_cast<UINT>(row.command);
        item.dwItemData = reinterpret_cast<ULONG_PTR>(&entry);
        item.hSubMenu = row.children.empty() ? nullptr : build(row.children);
        InsertMenuItemW(menu, position, TRUE, &item);
        ++position;
    }
    return menu;
}

TrayCommand TrayPopup::choose(POINT anchor) {
    // Without this the menu stays open when the user clicks somewhere else.
    SetForegroundWindow(owner_);
    const BOOL chosen = TrackPopupMenuEx(menu_, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, anchor.x,
                                         anchor.y, owner_, nullptr);
    return static_cast<TrayCommand>(chosen);
}

void TrayPopup::rememberMenuWindow(HWND menuWindow) {
    if (menuWindow_ == nullptr) {
        menuWindow_ = menuWindow;
    }
}

void TrayPopup::updateUsage(const MenuRow& usage) {
    rows_.front() = usage;
    RECT area{};
    if (menuWindow_ != nullptr && GetMenuItemRect(nullptr, menu_, 0, &area)) {
        MapWindowPoints(nullptr, menuWindow_, reinterpret_cast<POINT*>(&area), 2);
        InvalidateRect(menuWindow_, &area, FALSE);
    }
}

void TrayPopup::measure(MEASUREITEMSTRUCT& item) const {
    const SIZE size = painter_.measure(*entryFrom(item.itemData).row);
    item.itemWidth = static_cast<UINT>(size.cx);
    item.itemHeight = static_cast<UINT>(size.cy);
}

void TrayPopup::paint(const DRAWITEMSTRUCT& item) const {
    painter_.paint(item.hDC, item.rcItem, *entryFrom(item.itemData).row,
                   (item.itemState & ODS_SELECTED) != 0);
    // Windows draws its own black submenu arrow after this call. Clipping the row keeps it out.
    ExcludeClipRect(item.hDC, item.rcItem.left, item.rcItem.top, item.rcItem.right, item.rcItem.bottom);
}

LRESULT TrayPopup::findByFirstLetter(HMENU menu, wchar_t letter) const {
    const std::vector<MenuRow>& rows = *rowsByMenu_.at(menu);
    std::size_t highlighted = rows.size() - 1;
    for (std::size_t position = 0; position < rows.size(); ++position) {
        if ((GetMenuState(menu, static_cast<UINT>(position), MF_BYPOSITION) & MF_HILITE) != 0) {
            highlighted = position;
        }
    }
    const std::optional<std::size_t> match = rowStartingWith(rows, letter, highlighted);
    return match ? MAKELRESULT(*match, MNC_SELECT) : MAKELRESULT(0, MNC_IGNORE);
}

const TrayPopup::Entry& TrayPopup::entryFrom(ULONG_PTR itemData) {
    return *reinterpret_cast<const Entry*>(itemData);
}

}
