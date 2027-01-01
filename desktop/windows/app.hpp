#pragma once

#include "resource.h"
#include "snap.hpp"
#include "../core/editor.hpp"

pd::Settings loadSettings();
bool storeSettings(const pd::Settings& settings);

struct App {
    enum Control {
        MinButton = 200, CloseButton,
        DisplayBox, Pause, Presets, Saved, FirstPreset, Blank = FirstPreset + pd::presetCount,
        Layouts, NewLayout, DeleteLayout, GapDown, GapUp, Grid, SplitColumns, SplitRows,
        Erase, Clear, Reset, NameField, SaveAs, Apply
    };

    HWND window = nullptr;
    pd::Settings settings = loadSettings();
    Snapper snapper{settings};
    bool ready = false, paused = false, inTray = false, trayV4 = false;
    bool keyboard = false;
    UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    static LRESULT CALLBACK windowProc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK gridProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT handle(UINT message, WPARAM w, LPARAM l);
    void show();
    void sync();
    void tray(DWORD action);
    void menu();

    int dpi = 96;
    HFONT body = nullptr, label = nullptr, smallText = nullptr, caption = nullptr;
    HFONT title = nullptr, brand = nullptr, zoneLabel = nullptr;
    HANDLE regular = nullptr, semibold = nullptr;
    HBRUSH paperBrush = nullptr, fieldBrush = nullptr, railBrush = nullptr;
    HBITMAP wallpaper = nullptr;
    HWND control(int id) const { return GetDlgItem(window, id); }
    int px(int n) const { return MulDiv(n, dpi, 96); }
    pd::Rect area(int x, int y, int w, int h) const { return {px(x), px(y), px(x + w) - px(x), px(y + h) - px(y)}; }
    bool createControls();
    void releaseFonts();
    void arrange(const RECT* suggested = nullptr);
    void positionGrid();
    void paintWindow(HWND target);
    void drawPage(HDC dc);
    void drawItem(const DRAWITEMSTRUCT& item);
    void drawGrid(HDC dc, pd::Rect canvas);

    std::vector<Display> displays;
    int display = 0, layout = 0, gap = 8;
    pd::Editor editor;
    bool savedTab = false, naming = false;
    std::wstring nameError;
    pd::Format format() const { return displays.empty() ? pd::Format::wide : displays[display].format(); }
    bool custom() const { return layout >= pd::presetCount; }
    bool edited() const { return layout < 0 ? !editor.zones.empty() : editor.zones != settings.layoutZones(layout, format()); }
    bool applied() const;
    void focusEditor();
    void refreshDisplays();
    void chooseDisplay();
    void loadProfile();
    void selectLayout(int index);
    void updateEditor();
    void command(int id, int event);
    void save();
    void persist(pd::Settings next);
};
