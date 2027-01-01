#pragma once

#include "win.hpp"
#include <objidl.h>
#include <gdiplus.h>

namespace paint {
constexpr COLORREF paper = RGB(22, 23, 27), rail = RGB(28, 29, 34), surface = RGB(38, 39, 46);
constexpr COLORREF ink = RGB(18, 19, 23), white = RGB(251, 251, 252), muted = RGB(167, 169, 181);
constexpr COLORREF line = RGB(52, 53, 62), edge = RGB(65, 66, 76), light = RGB(213, 214, 222);
constexpr COLORREF accent = RGB(255, 101, 60), peach = RGB(255, 133, 95), error = RGB(255, 135, 129);

inline Gdiplus::Color color(COLORREF value, BYTE alpha = 255) {
    return {alpha, GetRValue(value), GetGValue(value), GetBValue(value)};
}

inline void box(Gdiplus::Graphics& g, pd::Rect r, int radius, Gdiplus::Color fill,
                Gdiplus::Color border = Gdiplus::Color(0u), int weight = 0) {
    if (r.w <= weight || r.h <= weight) return;
    const float x = r.x + weight * .5f, y = r.y + weight * .5f;
    const float w = static_cast<float>(r.w - weight), h = static_cast<float>(r.h - weight);
    const float d = std::min({2.f * radius, w, h});
    Gdiplus::GraphicsPath path;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
    Gdiplus::SolidBrush brush(fill);
    g.FillPath(&brush, &path);
    if (weight) {
        Gdiplus::Pen pen(border, static_cast<float>(weight));
        g.DrawPath(&pen, &path);
    }
}
} // namespace paint
