#include "app.hpp"
#include "paint.hpp"
#include <commctrl.h>
#include <shlwapi.h>

namespace {
struct Resource {
    BYTE* bytes;
    DWORD size;

    explicit Resource(int id) {
        const auto resource = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
        bytes = static_cast<BYTE*>(LockResource(LoadResource(nullptr, resource)));
        size = SizeofResource(nullptr, resource);
    }
};

HANDLE loadFont(int id) {
    Resource font(id);
    DWORD count = 0;
    return AddFontMemResourceEx(font.bytes, font.size, nullptr, &count);
}

HBITMAP loadWallpaper() {
    Resource image(IDR_VALLEY);
    auto stream = SHCreateMemStream(image.bytes, image.size);
    if (!stream) return nullptr;
    HBITMAP bitmap = nullptr;
    {
        Gdiplus::Bitmap decoded(stream);
        decoded.GetHBITMAP(paint::color(paint::paper), &bitmap);
    }
    stream->Release();
    return bitmap;
}

LRESULT CALLBACK buttonProc(HWND hwnd, UINT message, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    const int id = GetDlgCtrlID(hwnd);
    if (message == WM_SETCURSOR) {
        SetCursor(LoadCursorW(nullptr, IDC_HAND));
        return TRUE;
    }
    if (message == WM_MOUSEMOVE) {
        TRACKMOUSEEVENT tracking{sizeof(tracking), TME_QUERY, hwnd, 0};
        TrackMouseEvent(&tracking);
        if (!(tracking.dwFlags & TME_LEAVE)) {
            tracking = {sizeof(tracking), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tracking);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
    } else if (message == WM_MOUSELEAVE) InvalidateRect(hwnd, nullptr, FALSE);
    if (id >= App::FirstPreset && id <= App::Blank) {
        if (message == WM_GETDLGCODE) return DLGC_WANTARROWS | DLGC_BUTTON;
        if (message == WM_KEYDOWN && w >= VK_LEFT && w <= VK_DOWN) {
            const int step = id >= App::FirstPreset + pd::activityCount && (w == VK_UP || w == VK_DOWN) ? 3 : 1;
            const int next = std::clamp(id + (w < VK_RIGHT ? -step : step), int(App::FirstPreset), int(App::Blank));
            HWND button = GetDlgItem(GetParent(hwnd), next);
            SetFocus(button);
            SendMessageW(button, BM_CLICK, 0, 0);
            return 0;
        }
    }
    return DefSubclassProc(hwnd, message, w, l);
}
} // namespace

bool App::createControls() {
    WNDCLASSW wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpfnWndProc = gridProc;
    wc.lpszClassName = L"Panedrift.Grid";
    if (!RegisterClassW(&wc)) return false;
    regular = loadFont(IDR_REGULAR);
    semibold = loadFont(IDR_SEMIBOLD);
    wallpaper = loadWallpaper();
    paperBrush = CreateSolidBrush(paint::paper);
    fieldBrush = CreateSolidBrush(paint::surface);
    railBrush = CreateSolidBrush(paint::rail);
    const auto add = [&](int id, const wchar_t* type, const wchar_t* name, DWORD style) {
        CreateWindowExW(0, type, name, WS_CHILD | style, 0, 0, 1, 1, window,
                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), wc.hInstance, nullptr);
    };
    const auto button = [&](int id, const wchar_t* name) {
        add(id, WC_BUTTONW, name, WS_TABSTOP | BS_OWNERDRAW);
        SetWindowSubclass(control(id), buttonProc, 1, 0);
    };
    button(MinButton, L"Minimise");
    button(CloseButton, L"Close to tray");
    button(DisplayBox, L"&Display");
    button(Pause, L"Pause snapping");
    button(Presets, L"&Presets");
    button(Saved, L"Saved");
    for (int i = 0; i < pd::presetCount; ++i) button(FirstPreset + i, wide(settings.name(i)).c_str());
    button(Blank, L"Blank");
    add(Layouts, WC_LISTBOXW, L"Saved layouts", WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_HASSTRINGS |
                                               LBS_OWNERDRAWFIXED | LBS_NOINTEGRALHEIGHT);
    button(NewLayout, L"New layout");
    button(DeleteLayout, L"Delete layout");
    button(GapDown, L"Decrease window gap");
    button(GapUp, L"Increase window gap");
    add(Grid, wc.lpszClassName, L"", WS_TABSTOP);
    button(SplitColumns, L"Split &columns");
    button(SplitRows, L"Split &rows");
    button(Erase, L"Remove zone");
    button(Clear, L"Clear all");
    button(Reset, L"Reset");
    add(NameField, WC_EDITW, L"", WS_TABSTOP | ES_AUTOHSCROLL);
    SendMessageW(control(NameField), EM_SETLIMITTEXT, 48, 0);
    button(SaveAs, L"&Save as");
    button(Apply, L"&Apply layout");
    for (int id = MinButton; id <= Apply; ++id) if (!control(id)) return false;
    refreshDisplays();
    return true;
}

void App::releaseFonts() {
    for (const auto font : {body, label, smallText, caption, title, brand, zoneLabel}) if (font) DeleteObject(font);
}

void App::positionGrid() {
    const auto space = area(296, 168, 776, 436);
    const auto r = displays.empty() ? space : pd::fitPreview(space, displays[display].work);
    SetWindowPos(control(Grid), nullptr, r.x, r.y, r.w, r.h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void App::arrange(const RECT* suggested) {
    const auto monitor = suggested ? MonitorFromRect(suggested, MONITOR_DEFAULTTONEAREST)
                                   : MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info)) return;
    const auto work = bounds(info.rcWork);
    constexpr int width = 1104, height = 774;
    dpi = std::max(48, std::min({displayDpi(monitor), (work.w - 12) * 96 / width, (work.h - 12) * 96 / height}));
    const int w = px(width), h = px(height);
    const int x = suggested ? suggested->left : work.x + (work.w - w) / 2;
    const int y = suggested ? suggested->top : work.y + (work.h - h) / 2;
    SetWindowPos(window, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    releaseFonts();
    const auto font = [&](int size, bool bold = false) {
        const auto face = regular && semibold ? (bold ? L"Geist SemiBold" : L"Geist") : L"Segoe UI";
        return CreateFontW(-px(size), 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
    };
    body = font(15);
    label = font(14, true);
    smallText = font(13);
    caption = font(11, true);
    title = font(29, true);
    brand = font(21, true);
    zoneLabel = font(17, true);
    for (int id = MinButton; id <= Apply; ++id) {
        const auto face = id == NameField ? body : label;
        SendMessageW(control(id), WM_SETFONT, reinterpret_cast<WPARAM>(face), FALSE);
    }
    const auto place = [&](int id, int left, int top, int width, int height) {
        const auto r = area(left, top, width, height);
        SetWindowPos(control(id), nullptr, r.x, r.y, r.w, r.h, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    };
    place(MinButton, width - 94, 15, 38, 38);
    place(CloseButton, width - 52, 15, 38, 38);
    place(DisplayBox, 296, 15, 146, 38);
    place(Pause, 825, 14, 150, 40);
    place(Presets, 22, 95, 109, 34);
    place(Saved, 133, 95, 109, 34);
    for (int i = 0; i < pd::activityCount; ++i) place(FirstPreset + i, 18, 182 + 55 * i, 228, 50);
    for (int i = FirstPreset + pd::activityCount; i <= Blank; ++i) {
        const int n = i - FirstPreset - pd::activityCount;
        place(i, 18 + 79 * (n % 3), 514 + 82 * (n / 3), 70, 74);
    }
    SendMessageW(control(Layouts), LB_SETITEMHEIGHT, 0, px(56));
    place(Layouts, 18, 179, 228, 392);
    place(NewLayout, 18, 583, 228, 40);
    place(DeleteLayout, 18, 631, 228, 40);
    place(GapDown, 953, 103, 32, 32);
    place(GapUp, 1036, 103, 32, 32);
    positionGrid();
    place(SplitColumns, 296, 626, 153, 38);
    place(SplitRows, 459, 626, 132, 38);
    place(Erase, 601, 626, 151, 38);
    place(Clear, 880, 626, 92, 38);
    place(Reset, 978, 626, 94, 38);
    place(NameField, 150, 722, 355, 24);
    place(SaveAs, 772, 711, 124, 44);
    place(Apply, 908, 711, 164, 44);
    updateEditor();
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}
