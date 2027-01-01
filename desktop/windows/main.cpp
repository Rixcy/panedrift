#include "app.hpp"
#include "paint.hpp"
#include <commctrl.h>
#include <shellapi.h>
#include <windowsx.h>

namespace {
constexpr wchar_t windowClass[] = L"Panedrift.Window";
constexpr UINT trayEvent = WM_APP + 1, reopen = WM_APP + 2;
constexpr UINT_PTR statusTimer = 1;

HICON icon(int size) {
    return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_PANEDRIFT),
                                        IMAGE_ICON, size, size, LR_SHARED));
}
} // namespace

void App::tray(DWORD action) {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = window;
    data.uID = 1;
    data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    data.uCallbackMessage = trayEvent;
    data.hIcon = icon(GetSystemMetrics(SM_CXSMICON));
    lstrcpynW(data.szTip, paused ? L"Panedrift · Paused" : L"Panedrift · Edit layouts", 128);
    inTray = Shell_NotifyIconW(action, &data) && action != NIM_DELETE;
    if (action == NIM_ADD && inTray) {
        data.uVersion = NOTIFYICON_VERSION_4;
        trayV4 = Shell_NotifyIconW(NIM_SETVERSION, &data);
    }
}

void App::menu() {
    enum { Open = 1, Toggle, Quit };
    const auto popup = CreatePopupMenu();
    AppendMenuW(popup, MF_STRING, Open, L"Edit &layouts");
    SetMenuDefaultItem(popup, Open, FALSE);
    AppendMenuW(popup, MF_STRING, Toggle, paused ? L"&Resume snapping" : L"&Pause snapping");
    AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(popup, MF_STRING, Quit, L"&Quit Panedrift");
    POINT cursor{};
    GetCursorPos(&cursor);
    SetForegroundWindow(window);
    const int choice = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_RIGHTBUTTON, cursor.x, cursor.y, 0, window, nullptr);
    DestroyMenu(popup);
    PostMessageW(window, WM_NULL, 0, 0);
    if (choice == Open) show();
    if (choice == Toggle) command(Pause, BN_CLICKED);
    if (choice == Quit) DestroyWindow(window);
}

void App::show() {
    ShowWindow(window, SW_RESTORE);
    SetForegroundWindow(window);
    keyboard = false;
    focusEditor();
}

void App::sync() {
    snapper.enable(window, !paused);
    SetWindowTextW(control(Pause), paused ? L"Resume snapping" : L"Pause snapping");
    tray(inTray ? NIM_MODIFY : NIM_ADD);
    InvalidateRect(window, nullptr, FALSE);
}

LRESULT CALLBACK App::windowProc(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
    auto* app = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        app = static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
        app->window = hwnd;
    }
    if (app && app->ready) return app->handle(message, w, l);
    return DefWindowProcW(hwnd, message, w, l);
}

LRESULT App::handle(UINT message, WPARAM w, LPARAM l) {
    if (taskbarCreated && message == taskbarCreated) {
        tray(NIM_ADD);
        return 0;
    }
    switch (message) {
    case trayEvent:
        if (LOWORD(l) == NIN_SELECT || LOWORD(l) == NIN_KEYSELECT || LOWORD(l) == WM_LBUTTONUP) show();
        if (LOWORD(l) == WM_CONTEXTMENU || (!trayV4 && LOWORD(l) == WM_RBUTTONUP)) menu();
        return 0;
    case reopen: show(); return 0;
    case WM_TIMER:
        if (w == statusTimer) {
            if (!inTray) tray(NIM_ADD);
            // Some drivers miss a display broadcast when only a secondary
            // screen changes. Check cached bounds before re-enumerating devices.
            if (GetSystemMetrics(SM_CMONITORS) != static_cast<int>(displays.size()) ||
                std::any_of(displays.begin(), displays.end(), [](const auto& d) {
                    MONITORINFO info{};
                    info.cbSize = sizeof(info);
                    return !GetMonitorInfoW(d.handle, &info) || !(bounds(info.rcMonitor) == d.pixels) ||
                           !(bounds(info.rcWork) == d.work) || displayDpi(d.handle) != d.dpi;
                })) SendMessageW(window, WM_DISPLAYCHANGE, 0, 0);
        } else snapper.timer(w);
        return 0;
    case WM_HOTKEY: snapper.hotkey(static_cast<int>(w)); return 0;
    case WM_NCHITTEST: {
        POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        ScreenToClient(window, &p);
        if (p.y >= 0 && p.y < px(68) && ChildWindowFromPointEx(window, p, CWP_SKIPINVISIBLE) == window)
            return HTCAPTION;
        return HTCLIENT;
    }
    case WM_SETTINGCHANGE:
        if (w != SPI_SETWORKAREA && w != SPI_SETLOGICALDPIOVERRIDE) break;
        [[fallthrough]];
    case WM_DPICHANGED:
    case WM_DISPLAYCHANGE:
        snapper.cancel();
        refreshDisplays();
        snapper.refreshShortcuts();
        arrange(message == WM_DPICHANGED ? reinterpret_cast<RECT*>(l) : nullptr);
        return 0;
    case WM_COMMAND: command(LOWORD(w), HIWORD(w)); return 0;
    case WM_MEASUREITEM: {
        auto& item = *reinterpret_cast<MEASUREITEMSTRUCT*>(l);
        if (item.CtlType != ODT_MENU) break;
        item.itemWidth = px(358);
        item.itemHeight = px(66);
        return TRUE;
    }
    case WM_DRAWITEM: drawItem(*reinterpret_cast<DRAWITEMSTRUCT*>(l)); return TRUE;
    case WM_CTLCOLORLISTBOX:
        SetBkColor(reinterpret_cast<HDC>(w), paint::rail);
        return reinterpret_cast<LRESULT>(railBrush);
    case WM_CTLCOLOREDIT:
        SetTextColor(reinterpret_cast<HDC>(w), paint::white);
        SetBkColor(reinterpret_cast<HDC>(w), paint::surface);
        return reinterpret_cast<LRESULT>(fieldBrush);
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: paintWindow(window); return 0;
    case WM_CLOSE:
        ShowWindow(window, SW_HIDE);
        return 0;
    case WM_DESTROY:
        snapper.enable(window, false);
        KillTimer(window, statusTimer);
        tray(NIM_DELETE);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, w, l);
}

int WINAPI wWinMain(HINSTANCE module, HINSTANCE, PWSTR, int) {
    const auto mutex = CreateMutexW(nullptr, FALSE, L"Local\\Panedrift.Window");
    if (!mutex) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (const auto current = FindWindowW(windowClass, nullptr)) {
            SetForegroundWindow(current);
            PostMessageW(current, reopen, 0, 0);
        }
        CloseHandle(mutex);
        return 0;
    }
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    Gdiplus::GdiplusStartupInput options;
    ULONG_PTR graphics = 0;
    if (Gdiplus::GdiplusStartup(&graphics, &options, nullptr) != Gdiplus::Ok) return 1;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.hInstance = module;
    wc.lpszClassName = windowClass;
    wc.lpfnWndProc = App::windowProc;
    wc.hIcon = icon(GetSystemMetrics(SM_CXICON));
    wc.hIconSm = icon(GetSystemMetrics(SM_CXSMICON));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&wc)) return 1;

    App app;
    const DWORD style = WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    if (!CreateWindowExW(WS_EX_CONTROLPARENT, windowClass, L"Panedrift", style, 0, 0, 1104, 774,
                         nullptr, nullptr, module, &app) || !app.createControls()) return 1;
    const auto corners = DWMWCP_ROUND;
    DwmSetWindowAttribute(app.window, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners));
    app.ready = true;
    app.arrange();
    app.sync();
    SetTimer(app.window, statusTimer, 1000, nullptr);
    app.show();
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        const bool previous = app.keyboard;
        if (msg.message == WM_LBUTTONDOWN) app.keyboard = false;
        if (msg.message == WM_SYSKEYDOWN || (msg.message == WM_KEYDOWN &&
            (msg.wParam == VK_TAB || (msg.wParam >= VK_LEFT && msg.wParam <= VK_DOWN)))) app.keyboard = true;
        if (previous != app.keyboard) RedrawWindow(app.window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
        if (!IsDialogMessageW(app.window, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    app.releaseFonts();
    if (app.regular) RemoveFontMemResourceEx(app.regular);
    if (app.semibold) RemoveFontMemResourceEx(app.semibold);
    DeleteObject(app.wallpaper);
    DeleteObject(app.fieldBrush);
    DeleteObject(app.railBrush);
    DeleteObject(app.paperBrush);
    Gdiplus::GdiplusShutdown(graphics);
    CloseHandle(mutex);
    return 0;
}
