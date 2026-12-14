#include "drawing.h"
#include <algorithm>
#include <cmath>

namespace optimizer {

namespace {

constexpr BYTE opaque = 255;

double roundedCoverage(double x, double y, double width, double height, double radius) {
    const double outsideX = std::max(std::abs(x - width / 2) - (width / 2 - radius), 0.0);
    const double outsideY = std::max(std::abs(y - height / 2) - (height / 2 - radius), 0.0);
    return std::clamp(radius - std::hypot(outsideX, outsideY) + 0.5, 0.0, 1.0);
}

DWORD premultiplied(COLORREF color, unsigned alpha) {
    const auto scaled = [&](unsigned channel) { return channel * alpha / opaque; };
    return alpha << 24 | scaled(GetRValue(color)) << 16 | scaled(GetGValue(color)) << 8
           | scaled(GetBValue(color));
}

}

PixelCanvas::PixelCanvas(int width, int height) : width_(width), height_(height) {
    BITMAPINFO format{};
    format.bmiHeader.biSize = sizeof(format.bmiHeader);
    format.bmiHeader.biWidth = width;
    format.bmiHeader.biHeight = -height;
    format.bmiHeader.biPlanes = 1;
    format.bmiHeader.biBitCount = 32;
    format.bmiHeader.biCompression = BI_RGB;

    void* pixels = nullptr;
    device_ = CreateCompatibleDC(nullptr);
    bitmap_ = CreateDIBSection(device_, &format, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (bitmap_ == nullptr) {
        DeleteDC(device_);
        throw OptimizerFailure("could not create a drawing surface");
    }
    pixels_ = static_cast<DWORD*>(pixels);
    previousBitmap_ = SelectObject(device_, bitmap_);
}

PixelCanvas::~PixelCanvas() {
    SelectObject(device_, previousBitmap_);
    DeleteObject(bitmap_);
    DeleteDC(device_);
}

void fillRoundedRectangle(HDC device, const RECT& area, double radius, COLORREF color) {
    const int width = area.right - area.left;
    const int height = area.bottom - area.top;
    if (width <= 0 || height <= 0) {
        return;
    }

    PixelCanvas shape(width, height);
    const double fittingRadius = std::min({radius, width / 2.0, height / 2.0});
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const double coverage = roundedCoverage(x + 0.5, y + 0.5, width, height, fittingRadius);
            shape.pixelAt(x, y) = premultiplied(color, static_cast<unsigned>(std::lround(coverage * opaque)));
        }
    }

    const BLENDFUNCTION blend{AC_SRC_OVER, 0, opaque, AC_SRC_ALPHA};
    GdiAlphaBlend(device, area.left, area.top, width, height, shape.device(), 0, 0, width, height, blend);
}

}
