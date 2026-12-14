#include "menu_painter.h"
#include <algorithm>

namespace optimizer {

namespace {

constexpr int standardDotsPerInch = 96;

constexpr int edgePadding = 14;
constexpr int labelOffset = 42;
constexpr int iconWidth = 16;
constexpr int columnGap = 20;
constexpr int entryHeight = 32;
constexpr int compactHeight = 28;
constexpr int dividerHeight = 9;
constexpr int highlightMargin = 4;
constexpr int highlightRadius = 4;

constexpr int usageHeight = 82;
constexpr int usageLabelTop = 10;
constexpr int usageLabelHeight = 20;
constexpr int meterTop = 37;
constexpr int meterHeight = 8;
constexpr int meterRadius = 2;
constexpr int meterGap = 2;
constexpr int legendTop = 53;
constexpr int legendHeight = 18;
constexpr int legendSwatch = 8;
constexpr int legendSwatchGap = 6;
constexpr int legendGap = 16;

constexpr wchar_t checkIcon = 0xE73E;
constexpr wchar_t bulletIcon = 0xE915;
constexpr wchar_t chevronIcon = 0xE76C;
constexpr wchar_t shieldIcon = 0xEA18;

constexpr MenuPalette darkPalette{
    RGB(32, 30, 28),    RGB(54, 50, 46),  RGB(243, 239, 232), RGB(243, 239, 232),
    RGB(176, 168, 156), RGB(62, 58, 54),  RGB(103, 232, 249), RGB(44, 120, 132),
    RGB(74, 70, 65),    RGB(255, 193, 7), RGB(255, 128, 112),
};

constexpr MenuPalette lightPalette{
    RGB(251, 250, 248), RGB(234, 231, 225), RGB(36, 33, 30),   RGB(36, 33, 30),
    RGB(99, 92, 83),    RGB(224, 220, 213), RGB(10, 116, 138), RGB(120, 190, 204),
    RGB(214, 209, 201), RGB(140, 84, 0),    RGB(180, 35, 24),
};

MenuPalette highContrastPalette() {
    const COLORREF text = GetSysColor(COLOR_MENUTEXT);
    const COLORREF highlight = GetSysColor(COLOR_HIGHLIGHT);
    return {
        GetSysColor(COLOR_MENU),
        highlight,
        text,
        GetSysColor(COLOR_HIGHLIGHTTEXT),
        text,
        text,
        text,
        highlight,
        GetSysColor(COLOR_GRAYTEXT),
        text,
        text,
    };
}

HFONT createFont(int height, int weight, const wchar_t* family) {
    return CreateFontW(height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, family);
}

bool isInstalled(const wchar_t* family) {
    const GdiObject<HFONT> font(createFont(-12, FW_NORMAL, family));
    const PixelCanvas canvas(1, 1);
    const HGDIOBJ previous = SelectObject(canvas.device(), font.get());
    wchar_t actualFamily[LF_FACESIZE]{};
    GetTextFaceW(canvas.device(), LF_FACESIZE, actualFamily);
    SelectObject(canvas.device(), previous);
    return lstrcmpiW(actualFamily, family) == 0;
}

const wchar_t* iconFamily() {
    static const bool hasFluentIcons = isInstalled(L"Segoe Fluent Icons");
    return hasFluentIcons ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
}

HFONT menuFont(unsigned dotsPerInch, int weight, int sizePercent) {
    NONCLIENTMETRICSW metrics{};
    metrics.cbSize = sizeof(metrics);
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dotsPerInch);
    return createFont(MulDiv(metrics.lfMenuFont.lfHeight, sizePercent, 100), weight,
                      metrics.lfMenuFont.lfFaceName);
}

struct MeterPart {
    const wchar_t* name;
    unsigned long long bytes;
    COLORREF color;
};

std::vector<MeterPart> meterParts(const MemoryUse& use, const MenuPalette& palette) {
    const MeterPart used{L"In use", use.usedBytes, palette.accent};
    if (!use.leftoverKnown) {
        return {used, {L"Available", use.freeBytes, palette.freeTrack}};
    }
    return {used,
            {L"Leftover", use.leftoverBytes, palette.leftover},
            {L"Free", use.freeBytes, palette.freeTrack}};
}

std::wstring legendText(const MeterPart& part) {
    return std::wstring(part.name) + L" " + shortBytes(part.bytes);
}

bool isSwitch(const MenuRow& row) {
    return row.kind == RowKind::toggle || row.kind == RowKind::choice;
}

wchar_t leadingIcon(const MenuRow& row) {
    if (!isSwitch(row)) {
        return row.icon;
    }
    if (!row.checked) {
        return L'\0';
    }
    return row.kind == RowKind::toggle ? checkIcon : bulletIcon;
}

wchar_t trailingIcon(const MenuRow& row) {
    if (row.kind == RowKind::submenu) {
        return chevronIcon;
    }
    return row.asksPermission ? shieldIcon : L'\0';
}

bool hasIconColumn(const MenuRow& row) {
    return row.kind != RowKind::app && row.kind != RowKind::note;
}

}

Theme currentTheme() {
    HIGHCONTRASTW contrast{};
    contrast.cbSize = sizeof(contrast);
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0)
        && (contrast.dwFlags & HCF_HIGHCONTRASTON) != 0) {
        return Theme::highContrast;
    }

    DWORD usesLightTheme = 0;
    DWORD byteCount = sizeof(usesLightTheme);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &usesLightTheme, &byteCount);
    return usesLightTheme != 0 ? Theme::light : Theme::dark;
}

MenuPalette paletteFor(Theme theme) {
    if (theme == Theme::highContrast) {
        return highContrastPalette();
    }
    return theme == Theme::light ? lightPalette : darkPalette;
}

COLORREF usageColor(const MenuPalette& palette, unsigned usedPercent) {
    switch (memoryLevelAt(usedPercent)) {
        case MemoryLevel::full:
            return palette.fullUsage;
        case MemoryLevel::high:
            return palette.highUsage;
        case MemoryLevel::calm:
            break;
    }
    return palette.text;
}

MenuPainter::MenuPainter(const MenuPalette& palette, unsigned dotsPerInch)
    : palette_(palette),
      dotsPerInch_(dotsPerInch),
      textFont_(menuFont(dotsPerInch, FW_NORMAL, 115)),
      strongFont_(menuFont(dotsPerInch, FW_SEMIBOLD, 115)),
      smallFont_(menuFont(dotsPerInch, FW_NORMAL, 100)),
      iconFont_(createFont(-scaled(iconWidth), FW_NORMAL, iconFamily())) {}

SIZE MenuPainter::measure(const MenuRow& row) const {
    if (row.kind == RowKind::divider) {
        return {0, scaled(dividerHeight)};
    }
    if (row.kind == RowKind::usage) {
        return {legendWidth(row.memoryUse) + 2 * scaled(edgePadding), scaled(usageHeight)};
    }
    if (row.kind == RowKind::note) {
        return {textWidth(row.label, smallFont_.get()) + 2 * scaled(edgePadding), scaled(compactHeight)};
    }

    int width = scaled(hasIconColumn(row) ? labelOffset : edgePadding) + textWidth(row.label, textFont_.get())
                + scaled(edgePadding);
    if (!row.detail.empty()) {
        width += scaled(columnGap) + textWidth(row.detail, textFont_.get());
    }
    if (trailingIcon(row) != L'\0') {
        width += scaled(columnGap + iconWidth);
    }
    return {width, scaled(row.kind == RowKind::app ? compactHeight : entryHeight)};
}

void MenuPainter::paint(HDC device, const RECT& area, const MenuRow& row, bool selected) const {
    const RECT canvasArea{0, 0, area.right - area.left, area.bottom - area.top};
    const PixelCanvas canvas(canvasArea.right, canvasArea.bottom);
    const GdiObject<HBRUSH> backgroundBrush(CreateSolidBrush(palette_.background));
    FillRect(canvas.device(), &canvasArea, backgroundBrush.get());

    if (row.kind == RowKind::divider) {
        paintDivider(canvas.device(), canvasArea);
    } else if (row.kind == RowKind::usage) {
        paintUsage(canvas.device(), canvasArea, row);
    } else {
        paintEntry(canvas.device(), canvasArea, row, selected && row.enabled);
    }
    BitBlt(device, area.left, area.top, canvasArea.right, canvasArea.bottom, canvas.device(), 0, 0, SRCCOPY);
}

void MenuPainter::paintUsage(HDC device, const RECT& area, const MenuRow& row) const {
    RECT line = inset(area, edgePadding, 0);
    line.top = scaled(usageLabelTop);
    line.bottom = line.top + scaled(usageLabelHeight);
    drawText(device, line, row.label, textFont_.get(), palette_.text, DT_LEFT);
    drawText(device, line, std::to_wstring(row.memoryUse.usedPercent) + L"%", strongFont_.get(),
             usageColor(palette_, row.memoryUse.usedPercent), DT_RIGHT);

    line.top = scaled(meterTop);
    line.bottom = line.top + scaled(meterHeight);
    paintMeter(device, line, row.memoryUse);

    line.top = scaled(legendTop);
    line.bottom = line.top + scaled(legendHeight);
    paintLegend(device, line, row.memoryUse);
}

void MenuPainter::paintMeter(HDC device, const RECT& area, const MemoryUse& use) const {
    const std::vector<MeterPart> parts = meterParts(use, palette_);
    const int gap = scaled(meterGap);
    const double drawableWidth = area.right - area.left - gap * (static_cast<int>(parts.size()) - 1);
    const double totalBytes = static_cast<double>(use.usedBytes + use.leftoverBytes + use.freeBytes);

    unsigned long long bytesSoFar = 0;
    int gapsSoFar = 0;
    int left = area.left;
    for (const MeterPart& part : parts) {
        bytesSoFar += part.bytes;
        const double filledWidth = static_cast<double>(bytesSoFar) / totalBytes * drawableWidth;
        const int right = area.left + gapsSoFar + static_cast<int>(filledWidth);
        fillRoundedRectangle(device, {left, area.top, right, area.bottom}, scaled(meterRadius), part.color);
        left = right + gap;
        gapsSoFar += gap;
    }
}

void MenuPainter::paintLegend(HDC device, const RECT& area, const MemoryUse& use) const {
    const int swatch = scaled(legendSwatch);
    const int swatchTop = (area.top + area.bottom - swatch) / 2;
    RECT remaining = area;
    for (const MeterPart& part : meterParts(use, palette_)) {
        fillRoundedRectangle(device, {remaining.left, swatchTop, remaining.left + swatch, swatchTop + swatch},
                             scaled(meterRadius), part.color);
        remaining.left += scaled(legendSwatch + legendSwatchGap);
        drawText(device, remaining, legendText(part), smallFont_.get(), palette_.quietText, DT_LEFT);
        remaining.left += textWidth(legendText(part), smallFont_.get()) + scaled(legendGap);
    }
}

void MenuPainter::paintDivider(HDC device, const RECT& area) const {
    const int thickness = scaled(1);
    const int top = (area.bottom - thickness) / 2;
    const RECT line{0, top, area.right, top + thickness};
    const GdiObject<HBRUSH> brush(CreateSolidBrush(palette_.divider));
    FillRect(device, &line, brush.get());
}

void MenuPainter::paintEntry(HDC device, const RECT& area, const MenuRow& row, bool selected) const {
    if (selected) {
        fillRoundedRectangle(device, inset(area, highlightMargin, highlightMargin / 2),
                             scaled(highlightRadius), palette_.highlight);
    }
    const COLORREF restingColor =
        row.enabled || row.kind == RowKind::app ? palette_.text : palette_.quietText;
    const COLORREF labelColor = selected ? palette_.highlightedText : restingColor;
    const COLORREF quietColor = selected ? palette_.highlightedText : palette_.quietText;
    const COLORREF iconColor = isSwitch(row) && !selected ? palette_.accent : labelColor;
    const HFONT labelFont = row.kind == RowKind::note ? smallFont_.get() : textFont_.get();

    RECT content = inset(area, edgePadding, 0);
    if (const wchar_t icon = leadingIcon(row)) {
        drawText(device, content, std::wstring(1, icon), iconFont_.get(), iconColor, DT_LEFT);
    }
    if (hasIconColumn(row)) {
        content.left = area.left + scaled(labelOffset);
    }
    drawText(device, content, row.label, labelFont, labelColor, DT_LEFT);

    if (const wchar_t icon = trailingIcon(row)) {
        drawText(device, content, std::wstring(1, icon), iconFont_.get(), quietColor, DT_RIGHT);
        content.right -= scaled(iconWidth + legendSwatchGap);
    }
    drawText(device, content, row.detail, textFont_.get(), quietColor, DT_RIGHT);
}

int MenuPainter::scaled(int units) const {
    return MulDiv(units, static_cast<int>(dotsPerInch_), standardDotsPerInch);
}

RECT MenuPainter::inset(const RECT& area, int horizontal, int vertical) const {
    return {area.left + scaled(horizontal), area.top + scaled(vertical), area.right - scaled(horizontal),
            area.bottom - scaled(vertical)};
}

int MenuPainter::textWidth(const std::wstring& text, HFONT font) const {
    const PixelCanvas canvas(1, 1);
    const HGDIOBJ previous = SelectObject(canvas.device(), font);
    SIZE size{};
    GetTextExtentPoint32W(canvas.device(), text.c_str(), static_cast<int>(text.size()), &size);
    SelectObject(canvas.device(), previous);
    return size.cx;
}

int MenuPainter::legendWidth(const MemoryUse& use) const {
    int width = 0;
    for (const MeterPart& part : meterParts(use, palette_)) {
        width += scaled(legendSwatch + legendSwatchGap + legendGap)
                 + textWidth(legendText(part), smallFont_.get());
    }
    return width - scaled(legendGap);
}

void MenuPainter::drawText(HDC device, RECT area, const std::wstring& text, HFONT font, COLORREF color,
                           UINT alignment) const {
    const HGDIOBJ previous = SelectObject(device, font);
    SetBkMode(device, TRANSPARENT);
    SetTextColor(device, color);
    DrawTextW(device, text.c_str(), static_cast<int>(text.size()), &area,
              alignment | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(device, previous);
}

}
