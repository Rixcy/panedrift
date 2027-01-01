#include "snap.hpp"

namespace {
constexpr UINT_PTR dragTimer = 2, placeTimer = 3;

Display screen(HMONITOR monitor) {
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info)) return {};
    DISPLAY_DEVICEW device{};
    device.cb = sizeof(device);
    // The monitor interface path survives most changes to Windows' DISPLAYn numbering.
    EnumDisplayDevicesW(info.szDevice, 0, &device, EDD_GET_DEVICE_INTERFACE_NAME);
    const auto id = utf8(*device.DeviceID ? device.DeviceID : info.szDevice);
    const bool primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;
    return {monitor, bounds(info.rcWork), bounds(info.rcMonitor), displayDpi(monitor), id, info.szDevice,
            device.DeviceString, primary};
}

BOOL CALLBACK collect(HMONITOR monitor, HDC, LPRECT, LPARAM data) {
    auto display = screen(monitor);
    if (display.handle) reinterpret_cast<std::vector<Display>*>(data)->push_back(std::move(display));
    return TRUE;
}

// EnumDisplayDevices often reports only "Generic PnP Monitor". Resolve the
// model name for the chooser, keeping the interface path as the profile ID.
void identify(std::vector<Display>& displays) {
    UINT32 pathCount = 0, modeCount = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS) return;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr)
        != ERROR_SUCCESS) return;
    for (UINT32 i = 0; i < pathCount; ++i) {
        const auto& path = paths[i];
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
        DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
        source.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof(source), path.sourceInfo.adapterId, path.sourceInfo.id};
        target.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof(target), path.targetInfo.adapterId, path.targetInfo.id};
        if (DisplayConfigGetDeviceInfo(&source.header) || DisplayConfigGetDeviceInfo(&target.header) ||
            !*target.monitorFriendlyDeviceName) continue;
        for (auto& display : displays)
            if (display.source == source.viewGdiDeviceName) display.name = target.monitorFriendlyDeviceName;
    }
}

DWORD processOf(HWND window) {
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    return process;
}

bool eligible(HWND window) {
    if (!window || !IsWindowVisible(window) || IsIconic(window) || GetAncestor(window, GA_ROOT) != window ||
        window == GetDesktopWindow() || window == GetShellWindow() || processOf(window) == GetCurrentProcessId() ||
        !(GetWindowLongPtrW(window, GWL_STYLE) & WS_THICKFRAME) ||
        (GetWindowLongPtrW(window, GWL_EXSTYLE) & (WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW))) return false;
    wchar_t name[64]{};
    GetClassNameW(window, name, 64);
    for (const auto* excluded : {L"Progman", L"WorkerW", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd"})
        if (!wcscmp(name, excluded)) return false;
    DWORD cloaked = 0;
    DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
    return !cloaked;
}

bool down(int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; }
bool mouseDown() { return down(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON); }
} // namespace

std::vector<Display> connectedDisplays() {
    std::vector<Display> result;
    EnumDisplayMonitors(nullptr, nullptr, collect, reinterpret_cast<LPARAM>(&result));
    std::stable_partition(result.begin(), result.end(), [](const auto& d) { return d.primary; });
    identify(result);
    return result;
}

Snapper* Snapper::instance = nullptr;

void Snapper::enable(HWND window, bool active) {
    if (active == (owner != nullptr)) return;
    if (active) {
        owner = window;
        instance = this;
        hook = SetWinEventHook(EVENT_SYSTEM_CAPTURESTART, EVENT_SYSTEM_MOVESIZEEND, nullptr, onMove,
                               0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
        refreshShortcuts();
    } else {
        instance = nullptr;
        if (hook) UnhookWinEvent(hook);
        hook = nullptr;
        for (int i = 0; i <= pd::maxZones; ++i) if (shortcuts[i]) UnregisterHotKey(owner, i);
        shortcuts.fill(false);
        cancel();
        owner = nullptr;
    }
}

void Snapper::refreshShortcuts() {
    if (!owner) return;
    // Leave unused Ctrl+Alt combinations available to other apps and keyboard layouts.
    int count = 0;
    for (const auto& display : connectedDisplays())
        count = std::max(count, static_cast<int>(settings.zones(display.id, display.format()).size()));
    conflict = false;
    for (int i = 0; i <= pd::maxZones; ++i) {
        if (i <= count) {
            if (!shortcuts[i]) shortcuts[i] = RegisterHotKey(owner, i, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, '0' + i);
            if (!shortcuts[i]) conflict = true;
        } else if (shortcuts[i]) {
            UnregisterHotKey(owner, i);
            shortcuts[i] = false;
        }
    }
}

void Snapper::cancel() {
    if (!owner) return;
    KillTimer(owner, dragTimer);
    KillTimer(owner, placeTimer);
    hideOverlay();
    drag = {};
    pending = {};
}

void Snapper::hideOverlay() {
    if (overlay) DestroyWindow(overlay);
    overlay = nullptr;
    drag.display = {};
    drag.selection = {};
    drag.target.reset();
}

// Some title bars move under mouse capture without entering the system move
// loop. Prefer the move notifications when both pairs of events arrive.
void CALLBACK Snapper::onMove(HWINEVENTHOOK source, DWORD event, HWND window, LONG object, LONG child, DWORD, DWORD) {
    if (!instance || source != instance->hook || !window || object != OBJID_WINDOW || child != CHILDID_SELF) return;
    if (event == EVENT_SYSTEM_MOVESIZESTART) instance->begin(window, false);
    else if (event == EVENT_SYSTEM_CAPTURESTART) {
        if (!instance->drag.window && window == GetForegroundWindow()) instance->begin(window, true);
    } else if (window == instance->drag.window && (event == EVENT_SYSTEM_MOVESIZEEND || instance->drag.capture)) {
        instance->sample(true);
    }
}

void Snapper::begin(HWND window, bool capture) {
    cancel();
    if (!mouseDown() || !eligible(window)) return;
    POINT point{};
    RECT rect{};
    drag.before.length = sizeof(drag.before);
    if (!GetCursorPos(&point) || !GetWindowRect(window, &rect) || !GetWindowPlacement(window, &drag.before)) return;
    DWORD_PTR hit = 0;
    SendMessageTimeoutW(window, WM_NCHITTEST, 0, MAKELPARAM(point.x, point.y),
                        SMTO_ABORTIFHUNG | SMTO_BLOCK, 40, &hit);
    if (capture && hit != HTCAPTION) return;
    if ((hit >= HTSIZEFIRST && hit <= HTSIZELAST) || hit == HTGROWBOX || hit == HTBORDER) {
        originals.erase(window);
        return;
    }
    drag.window = window;
    drag.start = bounds(rect);
    drag.source = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    drag.capture = capture;
    drag.caption = hit == HTCAPTION;
    SetTimer(owner, dragTimer, 16, nullptr);
    sample(false);
}

void Snapper::sample(bool ending) {
    const HWND window = drag.window;
    if (!window || !IsWindow(window)) return cancel();
    if (mouseDown()) {
        if (ending) return cancel(); // Cancelled with Escape, not dropped.
    } else if (!ending) {
        // Let Windows finish its move before changing the frame. Don't leave a
        // stuck overlay if an application exits without an end notification.
        if (!drag.released) drag.released = GetTickCount64();
        if (GetTickCount64() - drag.released > 300) cancel();
        return;
    }
    RECT rect{};
    POINT cursor{};
    if (!GetWindowRect(window, &rect) || !GetCursorPos(&cursor)) return cancel();
    const auto current = bounds(rect);
    if (!drag.moved && !(current == drag.start)) {
        // A delayed hit test can land inside the caption during a resize. Only
        // accept a size change after a move, a restore or a monitor transition.
        const bool sameSize = current.w == drag.start.w && current.h == drag.start.h;
        const bool restored = drag.before.showCmd == SW_SHOWMAXIMIZED && !IsZoomed(window);
        const bool crossed = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST) != drag.source;
        if (!sameSize && !restored && !crossed) {
            originals.erase(window);
            return cancel();
        }
        drag.moved = true;
    }
    // A title-bar click alone must never snap, nor should selecting text.
    if ((!drag.moved && (drag.capture || !drag.caption)) || !down(VK_SHIFT)) {
        if (overlay) hideOverlay();
        if (ending) {
            if (!(current == drag.start)) originals.erase(window);
            cancel();
        }
        return;
    }
    const auto monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    if (monitor != drag.display.handle) {
        hideOverlay();
        drag.display = screen(monitor);
        if (!drag.display.handle) return cancel();
    }
    const auto& display = drag.display;
    const auto& zones = settings.zones(display.id, display.format());
    const int gap = settings.profile(display.id).gap;
    const auto selected = drag.selection.update(zones, display.work, cursor.x, cursor.y, down(VK_CONTROL));
    if (ending) {
        const auto before = drag.before;
        const auto work = display.work;
        cancel();
        if (selected) fit(window, pd::frame(*selected, work, gap), before);
        else originals.erase(window);
    } else if (!overlay || !(selected == drag.target)) {
        drag.target = selected;
        if (!drawOverlay(overlay, display, zones, gap, selected)) cancel();
    }
}

void Snapper::hotkey(int digit) {
    if (!owner || drag.window || digit < 0 || digit > pd::maxZones || !shortcuts[digit]) return;
    const auto window = GetForegroundWindow();
    if (!eligible(window)) return;
    if (!digit) {
        const auto saved = originals.find(window);
        if (saved == originals.end() || saved->second.process != processOf(window)) return;
        cancel();
        auto placement = saved->second.placement;
        placement.flags |= WPF_ASYNCWINDOWPLACEMENT;
        if (!SetWindowPlacement(window, &placement)) {
            // Some windows allow cross-process positioning but reject placement.
            // rcNormalPosition uses workspace coordinates, unlike SetWindowPos.
            auto r = placement.rcNormalPosition;
            MONITORINFO info{};
            info.cbSize = sizeof(info);
            if (!GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &info)) return;
            OffsetRect(&r, info.rcWork.left - info.rcMonitor.left, info.rcWork.top - info.rcMonitor.top);
            if (!SetWindowPos(window, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                              SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_ASYNCWINDOWPOS)) return;
            if (placement.showCmd == SW_SHOWMAXIMIZED) ShowWindowAsync(window, SW_MAXIMIZE);
        }
        originals.erase(saved);
        return;
    }
    const auto display = screen(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST));
    const auto& zones = settings.zones(display.id, display.format());
    if (!display.handle || digit > static_cast<int>(zones.size())) return;
    WINDOWPLACEMENT before{};
    before.length = sizeof(before);
    if (GetWindowPlacement(window, &before))
        fit(window, pd::frame(zones[digit - 1], display.work, settings.profile(display.id).gap), before);
}

void Snapper::fit(HWND window, pd::Rect frame, WINDOWPLACEMENT before) {
    if (!eligible(window)) return;
    for (auto it = originals.begin(); it != originals.end();) {
        if (processOf(it->first) != it->second.process) it = originals.erase(it);
        else ++it;
    }
    const DWORD pid = processOf(window);
    originals.try_emplace(window, Original{pid, before}); // Keep the first unsnapped placement across repeated snaps.
    pending = {window, pid, frame};
    if (IsZoomed(window)) ShowWindowAsync(window, SW_RESTORE);
    SetTimer(owner, placeTimer, 60, nullptr);
    place();
}

void Snapper::place() {
    const auto window = pending.window;
    RECT outer{}, visible{};
    if (processOf(window) != pending.process || !GetWindowRect(window, &outer) ||
        ++pending.retries > 8) return cancel();
    if (IsZoomed(window)) return;
    auto target = pending.frame;
    // In a per-monitor-aware process, both rectangles are in physical screen
    // pixels. Inflate by the invisible resize margins, not a fixed border.
    if (SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &visible, sizeof(visible))) &&
        !IsRectEmpty(&visible) && visible.left >= outer.left && visible.top >= outer.top &&
        visible.right <= outer.right && visible.bottom <= outer.bottom) {
        const int left = visible.left - outer.left, top = visible.top - outer.top;
        target.x -= left;
        target.y -= top;
        target.w += left + outer.right - visible.right;
        target.h += top + outer.bottom - visible.bottom;
    }
    if (bounds(outer) == target) return cancel();
    const bool sent = SetWindowPos(window, nullptr, target.x, target.y, target.w, target.h,
                                   SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_ASYNCWINDOWPOS);
    // One follow-up corrects the margins after a cross-monitor DPI transition.
    if (!sent || pending.placed) cancel();
    else pending.placed = true;
}

void Snapper::timer(UINT_PTR id) {
    if (!owner) return;
    if (id == dragTimer && drag.window) sample(false);
    if (id == placeTimer && pending.window) place();
}
