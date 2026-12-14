#include "usage_icon.h"
#include "drawing.h"
#include <algorithm>
#include <string>

namespace optimizer {

namespace {

constexpr unsigned largestTwoDigitNumber = 99;

void drawDigits(PixelCanvas& canvas, const std::wstring& digits, int fontHeight) {
    const GdiObject<HFONT> font(CreateFontW(-fontHeight, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                            ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI"));
    const HGDIOBJ previous = SelectObject(canvas.device(), font.get());
    SetBkMode(canvas.device(), TRANSPARENT);
    SetTextColor(canvas.device(), RGB(255, 255, 255));
    PatBlt(canvas.device(), 0, 0, canvas.width(), canvas.height(), BLACKNESS);
    TextOutW(canvas.device(), 0, 0, digits.c_str(), static_cast<int>(digits.size()));
    SelectObject(canvas.device(), previous);
    GdiFlush();
}

RECT inkBounds(PixelCanvas& canvas) {
    RECT bounds{canvas.width(), canvas.height(), 0, 0};
    for (int y = 0; y < canvas.height(); ++y) {
        for (int x = 0; x < canvas.width(); ++x) {
            if ((canvas.pixelAt(x, y) & 0xFF) != 0) {
                bounds.left = std::min<LONG>(bounds.left, x);
                bounds.top = std::min<LONG>(bounds.top, y);
                bounds.right = std::max<LONG>(bounds.right, x + 1);
                bounds.bottom = std::max<LONG>(bounds.bottom, y + 1);
            }
        }
    }
    return bounds;
}

RECT drawLargestFittingDigits(PixelCanvas& canvas, const std::wstring& digits, int size) {
    int fontHeight = size;
    drawDigits(canvas, digits, fontHeight);
    RECT ink = inkBounds(canvas);
    while (ink.right - ink.left > size && fontHeight > 1) {
        --fontHeight;
        drawDigits(canvas, digits, fontHeight);
        ink = inkBounds(canvas);
    }
    return ink;
}

HICON iconFrom(const PixelCanvas& image) {
    const GdiObject<HBITMAP> mask(CreateBitmap(image.width(), image.height(), 1, 1, nullptr));
    ICONINFO parts{};
    parts.fIcon = TRUE;
    parts.hbmColor = image.bitmap();
    parts.hbmMask = mask.get();
    const HICON icon = CreateIconIndirect(&parts);
    if (icon == nullptr) {
        throw OptimizerFailure("could not draw the tray icon");
    }
    return icon;
}

}

HICON createUsageIcon(unsigned usedPercent, int size, COLORREF color) {
    const std::wstring digits = std::to_wstring(std::min(usedPercent, largestTwoDigitNumber));
    PixelCanvas sketch(size * 2, size * 2);
    const RECT ink = drawLargestFittingDigits(sketch, digits, size);

    PixelCanvas image(size, size);
    const int offsetX = (size - (ink.right - ink.left)) / 2 - ink.left;
    const int offsetY = (size - (ink.bottom - ink.top)) / 2 - ink.top;
    const DWORD solidColor = static_cast<DWORD>(RGB(GetBValue(color), GetGValue(color), GetRValue(color)));
    for (int y = ink.top; y < ink.bottom; ++y) {
        for (int x = ink.left; x < ink.right; ++x) {
            const DWORD coverage = sketch.pixelAt(x, y) & 0xFF;
            image.pixelAt(x + offsetX, y + offsetY) = coverage << 24 | solidColor;
        }
    }
    return iconFrom(image);
}

}
