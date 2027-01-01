#pragma once

#include "win.hpp"
#include <array>

struct Display {
    HMONITOR handle = nullptr;
    pd::Rect work{}, pixels{};
    int dpi = 96;
    std::string id;
    std::wstring source, name;
    bool primary = false;

    pd::Format format() const { return pd::screenFormat(pixels.w, pixels.h, dpi); }
};

std::vector<Display> connectedDisplays();
bool drawOverlay(HWND& overlay, const Display& screen, const pd::Zones& zones, int gap,
                 const std::optional<pd::Rect>& selected);

class Snapper {
    const pd::Settings& settings;
    HWND owner = nullptr, overlay = nullptr;
    HWINEVENTHOOK hook = nullptr;
    std::array<bool, pd::maxZones + 1> shortcuts{};
    bool conflict = false;
    static Snapper* instance;
    static void CALLBACK onMove(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD);

    struct Original {
        DWORD process;
        WINDOWPLACEMENT placement;
    };
    std::map<HWND, Original> originals;
    struct Drag {
        HWND window = nullptr;
        WINDOWPLACEMENT before{};
        pd::Rect start{};
        HMONITOR source = nullptr;
        bool capture = false, caption = false, moved = false;
        ULONGLONG released = 0;
        Display display;
        pd::Selection selection;
        std::optional<pd::Rect> target;
    } drag;
    struct Pending {
        HWND window = nullptr;
        DWORD process = 0;
        pd::Rect frame{};
        int retries = 0;
        bool placed = false;
    } pending;

    void begin(HWND window, bool capture);
    void sample(bool ending);
    void hideOverlay();
    void fit(HWND window, pd::Rect frame, WINDOWPLACEMENT before);
    void place();

public:
    explicit Snapper(const pd::Settings& layouts) : settings(layouts) {}
    void enable(HWND window, bool active);
    void refreshShortcuts();
    void cancel();
    void hotkey(int digit);
    void timer(UINT_PTR id);
    bool dragAvailable() const { return hook != nullptr; }
    bool shortcutsAvailable() const { return !conflict; }
};
