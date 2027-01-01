#include "snap.hpp"
#include "paint.hpp"

namespace {
LRESULT CALLBACK overlayProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (message == WM_NCHITTEST) return HTTRANSPARENT;
    if (message == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(window, message, w, l);
}

HWND createOverlay() {
    WNDCLASSW wc{};
    wc.lpfnWndProc = overlayProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"Panedrift.Overlay";
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return nullptr;
    return CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                           wc.lpszClassName, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, wc.hInstance, nullptr);
}

void render(Gdiplus::Bitmap& pixels, const Display& screen, const pd::Zones& zones, int gap,
            const std::optional<pd::Rect>& selected) {
    using namespace paint;
    const auto px = [&](int size) { return MulDiv(size, screen.dpi, 96); };
    const pd::Rect work{0, 0, screen.work.w, screen.work.h};
    Gdiplus::Graphics g(&pixels);
    g.Clear(Gdiplus::Color(0u));
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    for (const auto z : zones)
        box(g, pd::frame(z, work, gap), px(12), color(ink, 62), color(white, 205), px(2));
    if (selected)
        box(g, pd::frame(*selected, work, gap), px(12), color(accent, 118), color(accent), px(4));

    Gdiplus::StringFormat centered;
    centered.SetAlignment(Gdiplus::StringAlignmentCenter);
    centered.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    centered.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap | Gdiplus::StringFormatFlagsNoClip);
    Gdiplus::Font font(Gdiplus::FontFamily::GenericSansSerif(), static_cast<float>(px(23)),
                       Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    for (size_t i = 0; i < zones.size(); ++i) {
        const auto tile = pd::frame(zones[i], work, gap);
        const bool lit = selected && selected->joined(zones[i]) == *selected;
        const int cx = tile.x + tile.w / 2, cy = tile.y + tile.h / 2;
        const int side = px(48);
        box(g, {cx - side / 2, cy - side / 2, side, side}, px(14), color(lit ? accent : ink, 247),
            color(white, 210), px(1));
        Gdiplus::SolidBrush text(color(lit ? ink : white));
        const Gdiplus::PointF center(static_cast<float>(cx), static_cast<float>(cy));
        g.DrawString(std::to_wstring(i + 1).c_str(), -1, &font, center, &centered, &text);
    }
}
} // namespace

bool drawOverlay(HWND& overlay, const Display& screen, const pd::Zones& zones, int gap,
                 const std::optional<pd::Rect>& selected) {
    if (!overlay) overlay = createOverlay();
    if (!overlay) return false;
    const auto work = screen.work;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = work.w;
    info.bmiHeader.biHeight = -work.h;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* data = nullptr;
    HBITMAP surface = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &data, nullptr, 0);
    if (!surface) return false;
    {
        Gdiplus::Bitmap pixels(work.w, work.h, work.w * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(data));
        render(pixels, screen, zones, gap, selected);
    }
    HDC dc = CreateCompatibleDC(nullptr);
    HGDIOBJ previous = SelectObject(dc, surface);
    POINT origin{}, position{work.x, work.y};
    SIZE size{work.w, work.h};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    const bool updated = UpdateLayeredWindow(overlay, nullptr, &position, &size, dc, &origin, 0, &blend, ULW_ALPHA);
    SelectObject(dc, previous);
    DeleteDC(dc);
    DeleteObject(surface);
    if (updated) SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    return updated;
}
