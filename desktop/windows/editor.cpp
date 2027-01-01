#include "app.hpp"
#include <windowsx.h>

namespace {
std::wstring fieldText(HWND field) {
    std::wstring text(GetWindowTextLengthW(field) + 1, L'\0');
    text.resize(GetWindowTextW(field, text.data(), static_cast<int>(text.size())));
    const auto start = text.find_first_not_of(L" \t\r\n");
    if (start == std::wstring::npos) return {};
    return text.substr(start, text.find_last_not_of(L" \t\r\n") - start + 1);
}

bool taken(const pd::Settings& settings, const std::wstring& text) {
    for (int i = 0; i < settings.count(); ++i)
        if (CompareStringOrdinal(wide(settings.name(i)).c_str(), -1, text.c_str(), -1, TRUE) == CSTR_EQUAL) return true;
    return false;
}
} // namespace

bool App::applied() const {
    if (displays.empty()) return false;
    const auto profile = settings.profile(displays[display].id);
    return !edited() && layout == profile.layout && gap == profile.gap;
}

void App::focusEditor() {
    const int preset = layout < 0 ? Blank : custom() ? Presets : FirstPreset + layout;
    SetFocus(control(naming ? NameField : !savedTab ? preset : settings.saved.empty() ? NewLayout : Layouts));
}

void App::refreshDisplays() {
    if (editor.dragging()) ReleaseCapture();
    const auto previous = displays.empty() ? std::string{} : displays[display].id;
    const auto oldFormat = format();
    const bool keepDraft = edited();
    displays = connectedDisplays();
    display = 0;
    for (size_t i = 0; i < displays.size(); ++i)
        if (displays[i].id == previous) display = static_cast<int>(i);
    if (displays.empty() || displays[display].id != previous) loadProfile();
    else if (format() != oldFormat && !keepDraft && layout >= 0 && layout < pd::activityCount)
        editor = pd::Editor(settings.layoutZones(layout, format()));
}

void App::chooseDisplay() {
    const auto menu = CreatePopupMenu();
    MENUINFO style{};
    style.cbSize = sizeof(style);
    style.fMask = MIM_BACKGROUND | MIM_STYLE;
    style.hbrBack = fieldBrush;
    style.dwStyle = MNS_NOCHECK;
    SetMenuInfo(menu, &style);
    for (size_t i = 0; i < displays.size(); ++i) {
        const auto name = L"Display " + std::to_wstring(i + 1) + L" · " + displays[i].name;
        AppendMenuW(menu, MF_STRING, i + 1, name.c_str());
        MENUITEMINFOW info{};
        info.cbSize = sizeof(info);
        info.fMask = MIIM_FTYPE;
        info.fType = MFT_OWNERDRAW;
        SetMenuItemInfoW(menu, static_cast<UINT>(i), TRUE, &info);
    }
    RECT anchor{};
    GetWindowRect(control(DisplayBox), &anchor);
    const int index = TrackPopupMenu(menu, TPM_RETURNCMD, anchor.left, anchor.bottom + px(5), 0, window, nullptr) - 1;
    DestroyMenu(menu);
    if (index < 0 || index == display || index >= static_cast<int>(displays.size())) return;
    const auto id = displays[index].id;
    const bool draft = naming || edited() || gap != settings.profile(displays[display].id).gap;
    if (draft && MessageBoxW(window, L"Discard your changes and switch displays?", L"Panedrift",
                             MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES) return;
    if (index >= static_cast<int>(displays.size()) || displays[index].id != id) return;
    display = index;
    loadProfile();
}

void App::loadProfile() {
    const auto profile = displays.empty() ? pd::Profile{} : settings.profile(displays[display].id);
    gap = profile.gap;
    savedTab = profile.layout >= pd::presetCount;
    SendMessageW(control(Layouts), LB_RESETCONTENT, 0, 0);
    for (const auto& item : settings.saved)
        SendMessageW(control(Layouts), LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(wide(item.name).c_str()));
    positionGrid();
    selectLayout(profile.layout);
}

void App::selectLayout(int index) {
    naming = false;
    layout = index;
    editor = layout < 0 ? pd::Editor() : pd::Editor(settings.layoutZones(layout, format()));
    SendMessageW(control(Layouts), LB_SETCURSEL, custom() ? layout - pd::presetCount : -1, 0);
    updateEditor();
}

void App::updateEditor() {
    for (int id = FirstPreset; id <= Blank; ++id) ShowWindow(control(id), savedTab ? SW_HIDE : SW_SHOWNA);
    ShowWindow(control(Layouts), savedTab && !settings.saved.empty() ? SW_SHOWNA : SW_HIDE);
    ShowWindow(control(NewLayout), savedTab ? SW_SHOWNA : SW_HIDE);
    ShowWindow(control(DeleteLayout), savedTab && custom() ? SW_SHOWNA : SW_HIDE);
    ShowWindow(control(NameField), naming ? SW_SHOWNA : SW_HIDE);
    const auto zone = editor.selected < 0 ? pd::Rect{} : editor.zones[editor.selected];
    const bool room = editor.zones.size() < pd::maxZones;
    const bool valid = !displays.empty() && pd::valid(editor.zones);
    EnableWindow(control(DisplayBox), !displays.empty());
    EnableWindow(control(GapDown), gap > 0);
    EnableWindow(control(GapUp), gap < pd::maxGap);
    EnableWindow(control(SplitColumns), room && zone.w > 1);
    EnableWindow(control(SplitRows), room && zone.h > 1);
    EnableWindow(control(Erase), editor.selected >= 0);
    EnableWindow(control(Clear), !editor.zones.empty());
    EnableWindow(control(Reset), !applied());
    EnableWindow(control(SaveAs), valid || naming);
    EnableWindow(control(Apply), valid);
    SetWindowTextW(control(DisplayBox), (L"&Display " + std::to_wstring(display + 1)).c_str());
    SetWindowTextW(control(SaveAs), naming ? L"Cancel" : L"&Save as");
    SetWindowTextW(control(Apply), naming ? L"Save && apply" : applied() ? L"Done" : L"&Apply layout");
    const auto description = editor.selected < 0 ? L"Empty zone grid" :
        L"Zone " + std::to_wstring(editor.selected + 1) + L" of " + std::to_wstring(editor.zones.size()) +
        L". Use arrows or numbers to select a zone, Delete to erase.";
    SetWindowTextW(control(Grid), description.c_str());
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

void App::persist(pd::Settings next) {
    if (!storeSettings(next)) {
        MessageBoxW(window, L"Windows couldn’t save your layouts. No changes were applied.", L"Panedrift", MB_ICONERROR);
        return;
    }
    snapper.cancel();
    settings = std::move(next);
    snapper.refreshShortcuts();
    loadProfile();
    focusEditor();
}

void App::save() {
    if (displays.empty() || !pd::valid(editor.zones)) return;
    auto next = settings;
    int index = layout;
    if (naming) {
        const auto name = fieldText(control(NameField));
        if (name.empty() || taken(settings, name)) {
            nameError = name.empty() ? L"Enter a name." : L"That name is already in use.";
            SetFocus(control(NameField));
            SendMessageW(control(NameField), EM_SETSEL, 0, -1);
            InvalidateRect(window, nullptr, FALSE);
            return;
        }
        index = next.count();
        next.saved.push_back({utf8(name), editor.zones});
    } else if (custom()) {
        next.saved[layout - pd::presetCount].zones = editor.zones;
    }
    next.displays[displays[display].id] = {index, gap};
    persist(std::move(next));
}

void App::command(int id, int event) {
    if (id == IDCANCEL) {
        if (editor.dragging()) ReleaseCapture();
        else if (naming) command(SaveAs, BN_CLICKED);
        else SendMessageW(window, WM_CLOSE, 0, 0);
        return;
    }
    if (id == IDOK) {
        const int focus = GetDlgCtrlID(GetFocus());
        if (focus == Grid || focus == Layouts || focus == NameField || (focus >= FirstPreset && focus <= Blank)) id = Apply;
        else id = focus;
    }
    if (id == CloseButton || id == MinButton) {
        if (event == BN_CLICKED) {
            if (id == CloseButton) SendMessageW(window, WM_CLOSE, 0, 0);
            else ShowWindow(window, SW_MINIMIZE);
        }
        return;
    }
    if (editor.dragging()) return;
    if (id == Pause && event == BN_CLICKED) {
        paused = !paused;
        sync();
        updateEditor();
    } else if (id == NameField) {
        if (event == EN_CHANGE) nameError.clear();
        InvalidateRect(window, nullptr, FALSE);
    } else if (id == DisplayBox && event == BN_CLICKED) {
        chooseDisplay();
    } else if ((id == Presets || id == Saved) && event == BN_CLICKED) {
        savedTab = id == Saved;
        updateEditor();
    } else if ((id == Layouts && event == LBN_SELCHANGE) ||
               (event == BN_CLICKED && ((id >= FirstPreset && id <= Blank) || id == NewLayout))) {
        int index = id == Blank || id == NewLayout ? -1 : id - FirstPreset;
        if (id == Layouts) {
            const auto item = SendMessageW(control(Layouts), LB_GETCURSEL, 0, 0);
            if (item == LB_ERR) return;
            index = pd::presetCount + static_cast<int>(item);
        }
        if (index == layout && index >= 0) return;
        if ((naming || edited()) && MessageBoxW(window, L"Discard your unsaved layout changes?", L"Panedrift",
                                                MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES) {
            SendMessageW(control(Layouts), LB_SETCURSEL, custom() ? layout - pd::presetCount : -1, 0);
            return;
        }
        selectLayout(index);
        if (index < 0) SetFocus(control(Grid));
    } else if ((id == GapDown || id == GapUp) && (event == BN_CLICKED || event == BN_DOUBLECLICKED)) {
        gap = std::clamp(gap + (id == GapUp ? 1 : -1), 0, pd::maxGap);
        updateEditor();
    } else if (event == BN_CLICKED && id == DeleteLayout && custom()) {
        const auto prompt = L"Delete “" + wide(settings.name(layout)) + L"”? Displays using it will return to Everyday.";
        if (MessageBoxW(window, prompt.c_str(), L"Delete layout", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES) return;
        auto next = settings;
        if (next.remove(layout)) persist(std::move(next));
    } else if (event == BN_CLICKED && (id == Apply || id == SaveAs)) {
        if (id == Apply && !naming && applied()) SendMessageW(window, WM_CLOSE, 0, 0);
        else if (id == SaveAs || (!naming && !custom() && edited())) {
            naming = !naming;
            if (naming) {
                int n = 1;
                std::wstring name;
                do name = L"Custom " + std::to_wstring(n++); while (taken(settings, name));
                SetWindowTextW(control(NameField), name.c_str());
                SendMessageW(control(NameField), EM_SETSEL, 0, -1);
            }
            updateEditor();
            focusEditor();
        } else save();
    } else if (event == BN_CLICKED && id == Reset) {
        loadProfile();
        focusEditor();
    } else if (event == BN_CLICKED && id >= SplitColumns && id <= Clear) {
        if (id == Clear) editor = pd::Editor();
        else if (id == Erase) editor.erase();
        else editor.split(id == SplitColumns);
        SetFocus(control(Grid));
        updateEditor();
    }
}

LRESULT CALLBACK App::gridProc(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
    auto* app = reinterpret_cast<App*>(GetWindowLongPtrW(GetParent(hwnd), GWLP_USERDATA));
    if (!app || !app->ready) return DefWindowProcW(hwnd, message, w, l);
    auto& edit = app->editor;
    RECT client{};
    GetClientRect(hwnd, &client);
    const auto canvas = bounds(client);
    const int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
    switch (message) {
    case WM_PAINT: app->paintWindow(hwnd); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_GETDLGCODE: return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_KILLFOCUS:
    case WM_SETFOCUS: InvalidateRect(app->window, nullptr, FALSE); return 0;
    case WM_SETCURSOR: {
        POINT p{};
        GetCursorPos(&p);
        ScreenToClient(hwnd, &p);
        const bool resize = edit.handle(canvas).contains(p.x, p.y);
        const bool move = pd::hitTest(edit.zones, canvas, p.x, p.y) >= 0;
        SetCursor(LoadCursorW(nullptr, resize ? IDC_SIZENWSE : move ? IDC_SIZEALL : IDC_CROSS));
        return TRUE;
    }
    case WM_LBUTTONDOWN:
        SetFocus(hwnd);
        if (edit.begin(canvas, x, y)) {
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_MOUSEMOVE:
        if (edit.dragging()) {
            edit.move(canvas, x, y);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (edit.dragging()) {
            edit.move(canvas, x, y);
            edit.end();
            ReleaseCapture();
            app->updateEditor();
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (edit.dragging()) {
            edit.end(true);
            app->updateEditor();
        }
        return 0;
    case WM_KEYDOWN: {
        const int count = static_cast<int>(edit.zones.size());
        if (edit.dragging() || !count) return 0;
        if (w == VK_DELETE) edit.erase();
        else if (w == VK_LEFT || w == VK_UP) edit.selected = (edit.selected + count - 1) % count;
        else if (w == VK_RIGHT || w == VK_DOWN) edit.selected = (edit.selected + 1) % count;
        else if (w >= '1' && w <= static_cast<WPARAM>('0' + count)) edit.selected = static_cast<int>(w - '1');
        else break;
        app->updateEditor();
        return 0;
    }
    }
    return DefWindowProcW(hwnd, message, w, l);
}
