#pragma once

#include "drawing.h"
#include "tray_menu.h"

namespace optimizer {

enum class Theme { dark, light, highContrast };

struct MenuPalette {
    COLORREF background;
    COLORREF highlight;
    COLORREF text;
    COLORREF highlightedText;
    COLORREF quietText;
    COLORREF divider;
    COLORREF accent;
    COLORREF leftover;
    COLORREF freeTrack;
    COLORREF highUsage;
    COLORREF fullUsage;
};

Theme currentTheme();
MenuPalette paletteFor(Theme theme);
COLORREF usageColor(const MenuPalette& palette, unsigned usedPercent);

class MenuPainter {
public:
    MenuPainter(const MenuPalette& palette, unsigned dotsPerInch);

    COLORREF background() const { return palette_.background; }
    SIZE measure(const MenuRow& row) const;
    void paint(HDC device, const RECT& area, const MenuRow& row, bool selected) const;

private:
    int scaled(int units) const;
    RECT inset(const RECT& area, int horizontal, int vertical) const;
    int textWidth(const std::wstring& text, HFONT font) const;
    int legendWidth(const MemoryUse& use) const;
    void drawText(HDC device, RECT area, const std::wstring& text, HFONT font, COLORREF color,
                  UINT alignment) const;
    void paintUsage(HDC device, const RECT& area, const MenuRow& row) const;
    void paintMeter(HDC device, const RECT& area, const MemoryUse& use) const;
    void paintLegend(HDC device, const RECT& area, const MemoryUse& use) const;
    void paintDivider(HDC device, const RECT& area) const;
    void paintEntry(HDC device, const RECT& area, const MenuRow& row, bool selected) const;

    MenuPalette palette_;
    unsigned dotsPerInch_;
    GdiObject<HFONT> textFont_;
    GdiObject<HFONT> strongFont_;
    GdiObject<HFONT> smallFont_;
    GdiObject<HFONT> iconFont_;
};

}
