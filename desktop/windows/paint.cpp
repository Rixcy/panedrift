#include "app.hpp"
#include "paint.hpp"

using namespace paint;

namespace {
constexpr COLORREF activeBg = RGB(62, 39, 34), activeLine = RGB(158, 77, 51);
constexpr COLORREF dim = RGB(119, 122, 136), hoverBg = RGB(48, 49, 57);

void fill(HDC dc, pd::Rect r, COLORREF shade) {
    RECT rect{r.x, r.y, r.right(), r.bottom()};
    SetDCBrushColor(dc, shade);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void panel(HDC dc, pd::Rect r, int radius, COLORREF bg, COLORREF border = line, int weight = 0) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    box(g, r, radius, color(bg), color(border), weight);
}

int textWidth(HDC dc, HFONT face, const std::wstring& str) {
    const auto old = SelectObject(dc, face);
    SIZE size{};
    GetTextExtentPoint32W(dc, str.c_str(), static_cast<int>(str.size()), &size);
    SelectObject(dc, old);
    return size.cx;
}

void text(HDC dc, HFONT face, pd::Rect r, const std::wstring& str, COLORREF shade = white,
          UINT flags = DT_LEFT | DT_NOPREFIX) {
    RECT rect{r.x, r.y, r.right(), r.bottom()};
    const auto old = SelectObject(dc, face);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, shade);
    DrawTextW(dc, str.c_str(), -1, &rect, flags | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    SelectObject(dc, old);
}

std::wstring dimensions(pd::Rect r) { return std::to_wstring(r.w) + L" × " + std::to_wstring(r.h); }

void landscape(HDC dc, HBITMAP bitmap, pd::Rect target, int radius) {
    BITMAP size{};
    if (!GetObjectW(bitmap, sizeof(size), &size)) return;
    const auto source = pd::fitPreview({0, 0, size.bmWidth, size.bmHeight}, target);
    const auto path = CreateRoundRectRgn(target.x, target.y, target.right() + 1, target.bottom() + 1,
                                         radius * 2, radius * 2);
    const auto src = CreateCompatibleDC(dc);
    const auto old = SelectObject(src, bitmap);
    const int state = SaveDC(dc);
    SelectClipRgn(dc, path);
    SetStretchBltMode(dc, HALFTONE);
    SetBrushOrgEx(dc, 0, 0, nullptr);
    StretchBlt(dc, target.x, target.y, target.w, target.h, src, (size.bmWidth - source.w) * 4 / 5,
               source.y, source.w, source.h, SRCCOPY);
    RestoreDC(dc, state);
    SelectObject(src, old);
    DeleteDC(src);
    DeleteObject(path);
}

// The glyphs share a 24-unit artboard so their strokes scale with the controls.
void glyph(HDC dc, int id, int x, int y, int size, COLORREF shade) {
    using namespace Gdiplus;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(float(x), float(y));
    g.ScaleTransform(size / 24.f, size / 24.f);
    Pen pen(color(shade), 1.8f);
    pen.SetLineCap(LineCapRound, LineCapRound, DashCapRound);
    pen.SetLineJoin(LineJoinRound);
    SolidBrush brush(color(shade));
    const auto lineTo = [&](int x1, int y1, int x2, int y2) { g.DrawLine(&pen, x1, y1, x2, y2); };
    const auto outline = [&](pd::Rect bounds, int radius) {
        box(g, bounds, radius, Color(0u), color(shade), 2);
    };
    switch (id) {
    case App::FirstPreset:
        for (int x : {2, 13}) for (int y : {2, 13}) outline({x,y,9,9}, 3);
        break;
    case App::FirstPreset + 1: {
        GraphicsPath pad;
        pad.StartFigure();
        pad.AddBezier(2, 15, 3, 8, 4, 4, 8, 5);
        pad.AddBezier(8, 5, 11, 6, 13, 6, 16, 5);
        pad.AddBezier(16, 5, 20, 4, 21, 8, 22, 15);
        pad.AddBezier(22, 15, 23, 21, 20, 21, 16, 16);
        pad.AddLine(16, 16, 8, 16);
        pad.AddBezier(8, 16, 4, 21, 1, 21, 2, 15);
        g.DrawPath(&pen, &pad);
        lineTo(6, 11, 10, 11); lineTo(8, 9, 8, 13);
        g.FillEllipse(&brush, 14, 11, 2, 2); g.FillEllipse(&brush, 17, 8, 2, 2);
        break;
    }
    case App::FirstPreset + 2:
        lineTo(7, 7, 2, 12); lineTo(2, 12, 7, 17);
        lineTo(17, 7, 22, 12); lineTo(22, 12, 17, 17); lineTo(14, 4, 10, 20);
        break;
    case App::FirstPreset + 3:
        for (int y : {5, 19}) {
            g.DrawBezier(&pen, 2, y, 5, y - 2, 9, y - 1, 12, y + 1);
            g.DrawBezier(&pen, 12, y + 1, 15, y - 1, 19, y - 2, 22, y);
        }
        lineTo(2, 5, 2, 19); lineTo(12, 6, 12, 20); lineTo(22, 5, 22, 19);
        break;
    case App::FirstPreset + 4:
        g.FillEllipse(&brush, 10, 10, 4, 4);
        for (int radius : {6, 10}) for (int a : {-45, 135})
            g.DrawArc(&pen, 12 - radius, 12 - radius, 2 * radius, 2 * radius, float(a), 90.f);
        break;
    case App::DisplayBox:
        outline({1,2,22,16}, 4); lineTo(12, 18, 12, 21); lineTo(7, 21, 17, 21);
        break;
    case App::SplitColumns:
    case App::SplitRows:
        outline({2,3,20,18}, 3);
        if (id == App::SplitColumns) lineTo(12, 4, 12, 20);
        else lineTo(3, 12, 21, 12);
        break;
    case App::DeleteLayout:
    case App::Erase:
        lineTo(3, 6, 21, 6); lineTo(9, 3, 15, 3);
        lineTo(5, 6, 7, 21); lineTo(7, 21, 17, 21); lineTo(17, 21, 19, 6);
        lineTo(10, 10, 10, 17); lineTo(14, 10, 14, 17);
        break;
    case App::Reset:
        g.DrawArc(&pen, 4, 4, 16, 16, -152.f, 305.f);
        lineTo(3, 3, 3, 9); lineTo(3, 9, 9, 9);
        break;
    case App::SaveAs:
        lineTo(5, 3, 19, 3); lineTo(5, 3, 5, 21); lineTo(19, 3, 19, 21);
        lineTo(5, 21, 12, 16); lineTo(12, 16, 19, 21);
        break;
    case App::Apply:
        pen.SetWidth(2.4f);
        lineTo(4, 12, 10, 18); lineTo(10, 18, 21, 6);
        break;
    case App::CloseButton:
        lineTo(5, 5, 19, 19); lineTo(5, 19, 19, 5);
        break;
    case App::GapUp:
    case App::Blank:
    case App::NewLayout:
        lineTo(12, 4, 12, 20);
        [[fallthrough]];
    case App::MinButton:
    case App::GapDown:
        lineTo(4, 12, 20, 12);
        break;
    }
}

void thumbnail(HDC dc, const pd::Zones& zones, pd::Rect r, int gap, bool active) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    for (size_t i = 0; i < zones.size(); ++i) {
        auto rect = pd::frame(zones[i], r);
        rect.w = std::max(1, rect.w - gap);
        rect.h = std::max(1, rect.h - gap);
        box(g, rect, gap + 1, color(active ? (i == 0 ? accent : RGB(197, 99, 70)) :
                                           (i == 0 ? RGB(147, 150, 164) : RGB(99, 102, 116))));
    }
}
} // namespace

void App::paintWindow(HWND target) {
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(target, &paint);
    RECT client{};
    GetClientRect(target, &client);
    const auto r = bounds(client);
    HDC buffer = CreateCompatibleDC(dc);
    HBITMAP bitmap = CreateCompatibleBitmap(dc, r.w, r.h);
    const auto old = SelectObject(buffer, bitmap);
    FillRect(buffer, &client, paperBrush);
    if (target == window) drawPage(buffer);
    else drawGrid(buffer, r);
    BitBlt(dc, 0, 0, r.w, r.h, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, old);
    DeleteObject(bitmap);
    DeleteDC(buffer);
    EndPaint(target, &paint);
}

void App::drawPage(HDC dc) {
    const auto logo = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_PANEDRIFT),
                                                   IMAGE_ICON, px(34), px(34), LR_SHARED));
    DrawIconEx(dc, px(24), px(17), logo, px(34), px(34), 0, nullptr, DI_NORMAL);
    text(dc, brand, area(66, 14, 190, 40), L"Panedrift");
    RECT outer{};
    GetClientRect(window, &outer);
    SetDCBrushColor(dc, edge);
    FrameRect(dc, &outer, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    fill(dc, area(1, 69, 263, 623), rail);
    fill(dc, area(1, 68, 1102, 1), line);
    fill(dc, area(263, 69, 1, 623), line);
    fill(dc, area(1, 692, 1102, 1), line);
    fill(dc, area(994, 22, 1, 24), line);
    auto detail = displays.empty() ? L"No display detected" : dimensions(displays[display].pixels) +
                  L"    ·    " + wide(pd::formatName(format()));
    text(dc, body, area(462, 15, 353, 38), detail, muted);

    panel(dc, area(18, 91, 228, 42), px(10), ink, line, px(1));
    SetTextCharacterExtra(dc, px(1));
    text(dc, caption, area(26, 152, 205, 20), savedTab ? L"YOUR LAYOUTS" : L"BY ACTIVITY", muted);
    if (!savedTab) text(dc, caption, area(26, 480, 205, 20), L"CLASSIC LAYOUTS", muted);
    SetTextCharacterExtra(dc, 0);
    if (savedTab && settings.saved.empty()) {
        glyph(dc, SaveAs, px(117), px(302), px(30), muted);
        text(dc, label, area(14, 344, 236, 24), L"No saved layouts", white, DT_CENTER);
        text(dc, smallText, area(14, 373, 236, 20), L"Use Save as to keep a copy", muted, DT_CENTER);
        text(dc, smallText, area(14, 392, 236, 20), L"of any layout here.", muted, DT_CENTER);
    }

    const bool active = applied() && !paused;
    const auto name = layout < 0 ? L"New layout" : wide(settings.name(layout));
    const int width = std::min(textWidth(dc, title, name) + px(3), px(396));
    text(dc, title, {px(295), px(87), width, px(40)}, name);
    const int x = px(305) + width;
    panel(dc, {x, px(95), px(77), px(24)}, px(12), active ? RGB(30, 52, 45) : surface);
    const auto stateColor = active ? RGB(117, 223, 177) : light;
    if (active) panel(dc, {x + px(12), px(104), px(6), px(6)}, px(3), stateColor);
    text(dc, smallText, {x + (active ? px(12) : 0), px(94), px(active ? 65 : 77), px(26)},
         active ? L"Active" : applied() ? L"Paused" : L"Preview", stateColor, DT_CENTER);
    const bool adaptive = layout >= 0 && layout < pd::activityCount && !edited();
    const auto hint = adaptive ? wide(pd::activities[layout].hint) : editor.zones.empty() ? L"Drag on the display to create your first zone." :
                      L"Drag to draw or move. Pull the lower-right corner to resize.";
    text(dc, body, area(296, 128, 535, 24), hint, muted);
    text(dc, body, area(837, 100, 98, 38), L"Window gap", light, DT_RIGHT);
    panel(dc, area(949, 99, 123, 40), px(9), surface, edge, px(1));
    text(dc, label, area(985, 100, 51, 38), std::to_wstring(gap) + L" px", white, DT_CENTER);

    const auto space = area(296, 168, 776, 436);
    const auto grid = displays.empty() ? space : pd::fitPreview(space, displays[display].work);
    if (space.w - grid.w > px(40) || space.h - grid.h > px(40)) {
        panel(dc, space, px(14), ink, line, px(1));
        for (int x = px(308); x < space.right(); x += px(20))
            for (int y = px(177); y < space.bottom(); y += px(20))
                fill(dc, {x,y,px(2),px(2)}, line);
    }
    if (keyboard && GetFocus() == control(Grid))
        panel(dc, {grid.x - px(3), grid.y - px(3), grid.w + px(6), grid.h + px(6)}, px(16), paper, light, px(1));
    const auto count = std::to_wstring(editor.zones.size()) + (editor.zones.size() == 1 ? L" zone" : L" zones");
    text(dc, smallText, area(764, 626, 109, 38), count, muted, DT_CENTER);

    if (naming) {
        text(dc, label, area(28, 711, 104, 44), L"Layout name");
        panel(dc, area(136, 711, 383, 44), px(9), surface, GetFocus() == control(NameField) ? accent : edge, px(1));
        text(dc, smallText, area(535, 711, 223, 44), nameError, error);
    } else if (paused || !snapper.dragAvailable() || !snapper.shortcutsAvailable()) {
        const auto message = paused ? L"Snapping is paused. Turn it on to use your layouts." :
            !snapper.dragAvailable() ? L"Drag detection unavailable. Try Ctrl + Alt + 1–9 to snap." :
            L"Some shortcuts are in use by another app. You can still Shift-drag to snap.";
        text(dc, body, area(28, 711, 718, 44), message, peach);
    } else {
        const auto key = [&](int x, int w, const wchar_t* name) {
            panel(dc, area(x, 721, w, 24), px(5), surface, edge, px(1));
            text(dc, smallText, area(x, 721, w, 24), name, light, DT_CENTER);
        };
        key(28, 45, L"Shift");
        text(dc, smallText, area(82, 711, 124, 44), L"+ drag to snap", light);
        key(192, 39, L"Ctrl");
        text(dc, smallText, area(240, 711, 105, 44), L"to span zones", light);
        fill(dc, area(352, 722, 1, 22), line);
        key(374, 39, L"Ctrl");
        text(dc, smallText, area(413, 711, 20, 44), L"+", muted, DT_CENTER);
        key(433, 34, L"Alt");
        text(dc, smallText, area(467, 711, 20, 44), L"+", muted, DT_CENTER);
        key(487, 40, L"1–9");
        text(dc, smallText, area(536, 711, 80, 44), L"to snap,", light);
        key(601, 25, L"0");
        text(dc, smallText, area(635, 711, 125, 44), L"to restore", light);
    }
}

void App::drawItem(const DRAWITEMSTRUCT& item) {
    const auto dc = item.hDC;
    const auto r = bounds(item.rcItem);
    const int id = item.CtlID;
    const bool focus = keyboard && (item.itemState & ODS_FOCUS);
    const bool pressed = item.itemState & ODS_SELECTED, disabled = item.itemState & ODS_DISABLED;
    if (item.CtlType == ODT_MENU) {
        if (!item.itemID || item.itemID > displays.size()) return;
        const auto i = item.itemID - 1;
        const auto& screen = displays[i];
        const auto number = std::to_wstring(i + 1);
        const bool generic = screen.name.empty() || screen.name == L"Display" + number || screen.name == L"Display " + number;
        const auto name = L"Display " + number + (screen.primary ? L"  ·  Primary" : L"") +
                          (generic ? L"" : L"  ·  " + screen.name);
        const auto info = dimensions(screen.pixels) + L"  ·  " + wide(pd::formatName(screen.format())) +
                          L"  ·  " + wide(settings.name(settings.profile(screen.id).layout));
        fill(dc, r, pressed ? hoverBg : surface);
        glyph(dc, DisplayBox, r.x + px(15), r.y + px(21), px(23), light);
        text(dc, label, {r.x + px(52), r.y + px(10), r.w - px(95), px(24)}, name);
        text(dc, smallText, {r.x + px(52), r.y + px(32), r.w - px(95), px(23)}, info, muted);
        if (int(i) == display) glyph(dc, Apply, r.right() - px(36), r.y + px(23), px(20), accent);
        return;
    }
    if (id == Layouts) {
        if (item.itemID >= settings.saved.size()) return;
        const auto& entry = settings.saved[item.itemID];
        fill(dc, r, rail);
        if (pressed || focus) panel(dc, {r.x, r.y + px(3), r.w, r.h - px(6)}, px(9), pressed ? activeBg : surface,
                                    focus ? light : activeLine, px(1));
        thumbnail(dc, entry.zones, {r.x + px(12), r.y + px(16), px(42), px(26)}, px(2), pressed);
        text(dc, label, {r.x + px(63), r.y, r.w - px(70), r.h}, wide(entry.name), pressed ? peach : white);
        return;
    }
    POINT cursor{};
    GetCursorPos(&cursor);
    const bool hover = !disabled && WindowFromPoint(cursor) == item.hwndItem;
    const bool side = id >= Presets && id <= DeleteLayout;
    const bool step = id == GapDown || id == GapUp;
    const bool tab = id == Presets || id == Saved;
    const COLORREF base = tab ? ink : side ? rail : step ? surface : paper;
    const COLORREF hot = pressed ? edge : hover ? hoverBg : base;
    const auto stroke = focus ? white : edge;
    const auto fg = disabled ? dim : hover ? white : light;
    fill(dc, r, base);
    wchar_t caption[64]{};
    GetWindowTextW(item.hwndItem, caption, 64);
    std::wstring name = caption;
    const bool cues = keyboard && !(item.itemState & ODS_NOACCEL);
    if (!cues) {
        for (size_t i = 0; (i = name.find(L'&', i)) != name.npos; ++i) name.erase(i, 1);
    }
    const UINT flags = DT_CENTER | (cues ? 0 : DT_NOPREFIX);
    if (id == MinButton || id == CloseButton || step) {
        panel(dc, r, px(7), id == CloseButton && hover ? RGB(193, 52, 49) : hot, stroke, focus ? px(1) : 0);
        glyph(dc, id, (r.w - px(18)) / 2, (r.h - px(18)) / 2, px(18), fg);
    } else if (id == DisplayBox) {
        panel(dc, r, px(9), hover ? hoverBg : surface, stroke, px(1));
        glyph(dc, DisplayBox, px(13), px(9), px(20), light);
        text(dc, label, area(37, 0, 78, 38), name, white, flags);
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::Pen pen(color(muted), px(2));
        g.DrawLine(&pen, px(119), px(17), px(124), px(22));
        g.DrawLine(&pen, px(124), px(22), px(129), px(17));
    } else if (id == Pause) {
        panel(dc, r, px(8), hot, stroke, focus ? px(1) : 0);
        text(dc, label, area(4, 0, 91, 40), paused ? L"Paused" : L"Snapping", fg, DT_RIGHT);
        panel(dc, area(106, 10, 36, 20), px(10), paused ? dim : accent);
        panel(dc, area(paused ? 109 : 125, 13, 14, 14), px(7), white);
    } else if (tab) {
        const bool selected = (id == Saved) == savedTab;
        panel(dc, r, px(7), selected ? hoverBg : hot, stroke, focus || selected ? px(1) : 0);
        text(dc, label, r, name, selected || hover ? white : muted, flags);
    } else if (id >= FirstPreset && id <= Blank) {
        const int index = id == Blank ? -1 : id - FirstPreset;
        const bool selected = index == layout;
        const bool activity = index >= 0 && index < pd::activityCount;
        const auto bg = selected ? activeBg : activity || hover ? hot : RGB(35, 36, 42);
        const auto border = focus ? white : selected ? activeLine : hover ? edge : line;
        panel(dc, r, px(9), bg, border, !activity || focus || selected ? px(1) : 0);
        if (activity) {
            glyph(dc, id, px(14), px(14), px(22), selected ? peach : light);
            text(dc, label, area(49, 0, 114, 50), name, selected ? peach : white);
            const auto mini = area(171, 13, 45, 26);
            thumbnail(dc, settings.layoutZones(index, format()), displays.empty() ? mini :
                      pd::fitPreview(mini, displays[display].work), px(2), selected);
        } else {
            if (index < 0) glyph(dc, Blank, px(23), px(14), px(24), selected ? peach : muted);
            else thumbnail(dc, settings.layoutZones(index, format()), area(16, 13, 40, 27), px(2), selected);
            text(dc, smallText, area(1, 44, 68, 21), name, selected ? peach : light, DT_CENTER);
        }
    } else {
        const bool primary = !disabled && id == Apply;
        const bool flat = id == Clear || id == Reset || id == DeleteLayout;
        const auto bg = primary ? (pressed ? RGB(230, 76, 35) : hover ? peach : accent) :
                        flat || hover || pressed ? hot : surface;
        panel(dc, r, px(9), bg, focus ? white : primary ? peach : edge, flat && !focus ? 0 : px(1));
        const auto shade = primary ? ink : id == DeleteLayout ? error : fg;
        const bool icon = id != Clear && !(id == SaveAs && naming);
        if (icon) {
            RECT measure{};
            const auto old = SelectObject(dc, label);
            DrawTextW(dc, name.c_str(), -1, &measure, DT_CALCRECT | DT_SINGLELINE | (flags & DT_NOPREFIX));
            SelectObject(dc, old);
            glyph(dc, id, (r.w - measure.right - px(26)) / 2, (r.h - px(18)) / 2, px(18), shade);
        }
        const int inset = icon ? px(26) : 0;
        text(dc, label, {inset, 0, r.w - inset, r.h}, name, shade, flags);
    }
}

void App::drawGrid(HDC dc, pd::Rect canvas) {
    landscape(dc, wallpaper, canvas, px(14));
    const bool valid = pd::valid(editor.zones);
    const auto work = displays.empty() ? canvas : displays[display].work;
    const int previewGap = MulDiv(gap, canvas.w, work.w);
    const auto tile = [&](size_t i) {
        auto r = pd::frame(editor.zones[i], canvas, previewGap);
        const int inset = std::min({px(4), r.w / 6, r.h / 6});
        return pd::Rect{r.x + inset, r.y + inset, r.w - 2 * inset, r.h - 2 * inset};
    };
    {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        box(g, canvas, px(14), color(ink, editor.zones.empty() ? 114 : 30));
        if (editor.dragging() || edited() || editor.zones.empty()) {
            Gdiplus::SolidBrush dot(color(white, 130));
            for (int y = 1; y < pd::rows; ++y) for (int x = 1; x < pd::columns; ++x) {
                const auto p = pd::frame({x,y,1,1}, canvas);
                g.FillEllipse(&dot, p.x - px(1), p.y - px(1), px(2), px(2));
            }
        }
        for (size_t i = 0; i < editor.zones.size(); ++i) {
            const bool selected = static_cast<int>(i) == editor.selected;
            const auto r = tile(i);
            const auto stroke = selected ? color(valid ? accent : error) : color(white, 164);
            const auto tint = selected ? color(RGB(50, 24, 39), 94) : color(RGB(13, 21, 44), 111);
            box(g, r, px(10), tint, stroke, px(selected ? 2 : 1));
            if (selected && std::min(r.w, r.h) >= px(30)) {
                Gdiplus::Pen grip(stroke, float(px(2)));
                grip.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
                for (int d : {12, 17})
                    g.DrawLine(&grip, r.right() - px(d), r.bottom() - px(7), r.right() - px(7), r.bottom() - px(d));
            }
        }
    }
    const bool roles = layout >= 0 && layout < pd::activityCount && !edited();
    for (size_t i = 0; i < editor.zones.size(); ++i) {
        const auto r = tile(i);
        const auto number = std::to_wstring(i + 1);
        if (std::min(r.w, r.h) < px(46)) {
            text(dc, smallText, r, number, white, DT_CENTER);
            continue;
        }
        const bool selected = static_cast<int>(i) == editor.selected;
        const bool details = r.w >= px(115) && r.h >= px(111);
        const bool role = roles && r.w >= px(93) && r.h >= px(82);
        const bool inlineLabel = roles && !details && r.w >= px(175) && r.h >= px(52);
        const int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
        const int top = cy - px(20 + (role ? 16 : 0) + (details ? 11 : 0));
        const pd::Rect badge = inlineLabel ? pd::Rect{cx - px(65), cy - px(20), px(40), px(40)} :
                                             pd::Rect{cx - px(20), top, px(40), px(40)};
        {
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            box(g, badge, px(11), selected ? color(accent) : color(ink, 144), color(white, 110), px(1));
        }
        text(dc, brand, badge, number, white, DT_CENTER);
        if (inlineLabel) {
            text(dc, zoneLabel, {cx - px(12), cy - px(23), px(98), px(24)}, wide(pd::activities[layout].roles[i]));
            text(dc, smallText, {cx - px(12), cy + px(2), px(98), px(20)}, dimensions(pd::frame(editor.zones[i], work, gap)));
            continue;
        }
        if (role) text(dc, zoneLabel, {r.x, top + px(49), r.w, px(24)}, wide(pd::activities[layout].roles[i]), white, DT_CENTER);
        if (details) text(dc, smallText, {r.x, top + px(role ? 74 : 49), r.w, px(20)},
                          dimensions(pd::frame(editor.zones[i], work, gap)), white, DT_CENTER);
    }
    if (editor.zones.empty()) {
        const auto w = std::min(canvas.w - px(10), px(252));
        const pd::Rect prompt{(canvas.w - w) / 2, (canvas.h - px(44)) / 2, w, px(44)};
        panel(dc, prompt, px(12), paper);
        text(dc, label, prompt, w < px(218) ? L"Drag to draw" : L"Drag to draw your first zone", white, DT_CENTER);
    }
}
