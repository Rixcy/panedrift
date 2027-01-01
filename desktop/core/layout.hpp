#pragma once

#include <algorithm>
#include <iomanip>
#include <iterator>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace pd {

// Layouts use cells, with the origin at the upper left on both platforms.
constexpr int columns = 24, rows = 12, maxZones = 9, maxGap = 32;

struct Rect {
    int x, y, w, h;

    int right() const { return x + w; }
    int bottom() const { return y + h; }
    bool contains(int px, int py) const {
        return x <= px && px < right() && y <= py && py < bottom();
    }
    bool intersects(Rect b) const {
        return x < b.right() && b.x < right() && y < b.bottom() && b.y < bottom();
    }
    Rect joined(Rect b) const {
        const int left = std::min(x, b.x), top = std::min(y, b.y);
        return {left, top, std::max(right(), b.right()) - left, std::max(bottom(), b.bottom()) - top};
    }
    bool operator==(Rect b) const { return x == b.x && y == b.y && w == b.w && h == b.h; }
};

using Zones = std::vector<Rect>;

inline bool valid(const Zones& zones) {
    if (zones.empty() || zones.size() > maxZones) return false;
    for (size_t i = 0; i < zones.size(); ++i) {
        const auto z = zones[i];
        if (z.x < 0 || z.y < 0 || z.w < 1 || z.h < 1 || z.w > columns || z.h > rows ||
            z.x > columns - z.w || z.y > rows - z.h) return false;
        for (size_t j = 0; j < i; ++j) if (z.intersects(zones[j])) return false;
    }
    return true;
}

// Round shared edges once. Subtracting the gap from each tile gives the same
// space between neighbours as around the outside, even on odd-sized displays.
inline Rect frame(Rect zone, Rect work, int gap = 0) {
    gap = std::clamp(gap, 0, std::max(0, std::min(work.w / (columns + 1), work.h / (rows + 1)) - 1));
    const auto x = [&](int c) { return work.x + (c * (work.w - gap) + columns / 2) / columns; };
    const auto y = [&](int r) { return work.y + (r * (work.h - gap) + rows / 2) / rows; };
    return {x(zone.x) + gap, y(zone.y) + gap, x(zone.right()) - x(zone.x) - gap,
            y(zone.bottom()) - y(zone.y) - gap};
}

inline int hitTest(const Zones& zones, Rect work, int x, int y) {
    for (size_t i = 0; i < zones.size(); ++i) {
        if (frame(zones[i], work).contains(x, y)) return static_cast<int>(i);
    }
    return -1;
}

// Reset on Shift release, display change or at the end of a drag. Holding
// Control pins the first tile so a drag can span a rectangular group.
struct Selection {
    int anchor = -1;
    std::optional<Rect> update(const Zones& zones, Rect work, int x, int y, bool extend) {
        const int hit = hitTest(zones, work, x, y);
        if (!extend) anchor = -1;
        if (hit < 0) return std::nullopt;
        if (!extend) return zones[hit];
        if (anchor < 0 || anchor >= static_cast<int>(zones.size())) anchor = hit;
        return zones[anchor].joined(zones[hit]);
    }
};

struct Layout {
    std::string name;
    Zones zones;
};

enum class Format { compact, standard, wide, ultrawide, superwide, portrait };

// Classify the panel, not its work area: moving the taskbar shouldn't change
// the layout. A scaled laptop needs fewer panes than a desktop of the same shape.
inline Format screenFormat(int width, int height, int dpi = 96) {
    if (width < height) return Format::portrait;
    if (width * 2 < height * 3) return Format::standard;
    if (width * 96 < 1440 * dpi) return Format::compact;
    if (width >= height * 3) return Format::superwide;
    if (width * 10 >= height * 21) return Format::ultrawide;
    return Format::wide;
}

inline const char* formatName(Format format) {
    constexpr const char* names[]{"Compact", "Standard", "Widescreen", "Ultrawide", "Super ultrawide", "Portrait"};
    return names[static_cast<int>(format)];
}

inline Rect fitPreview(Rect space, Rect work) {
    const int w = std::min(space.w, (space.h * work.w + work.h / 2) / work.h);
    const int h = std::min(space.h, (space.w * work.h + work.w / 2) / work.w);
    return {space.x + (space.w - w) / 2, space.y + (space.h - h) / 2, w, h};
}

struct Activity {
    std::string name;
    const char* hint;
    const char* roles[4];
    Zones byFormat[6];
};

// Zone 1 is the main task, even when it's in the middle of the display.
// Each row follows Format: compact, standard, wide, ultrawide, superwide, portrait.
inline const Activity activities[]{
    {"Everyday", "Keep your main window in focus and essentials close by.", {"Workspace", "Messages", "Notes", "Browser"}, {
        {{0,0,15,12}, {15,0,9,12}},
        {{0,0,24,8}, {0,8,12,4}, {12,8,12,4}},
        {{0,0,15,12}, {15,0,9,6}, {15,6,9,6}},
        {{6,0,12,12}, {0,0,6,12}, {18,0,6,12}},
        {{6,0,8,12}, {0,0,6,12}, {20,0,4,12}, {14,0,6,12}},
        {{0,0,24,7}, {0,7,24,5}}
    }},
    {"Gaming", "Play in windowed mode with chat always in view.", {"Game", "Chat", "Music"}, {
        {{0,0,18,12}, {18,0,6,12}},
        {{0,0,24,9}, {0,9,15,3}, {15,9,9,3}},
        {{0,0,18,9}, {18,0,6,12}, {0,9,18,3}},
        {{0,0,18,12}, {18,0,6,8}, {18,8,6,4}},
        {{6,0,12,12}, {18,0,6,12}, {0,0,6,12}},
        {{0,0,24,4}, {0,4,24,5}, {0,9,24,3}}
    }},
    {"Coding", "Keep your terminal open as you write and test code.", {"Editor", "Terminal", "Docs", "Preview"}, {
        {{0,0,24,8}, {0,8,24,4}},
        {{0,0,16,8}, {0,8,24,4}, {16,0,8,8}},
        {{0,0,16,8}, {0,8,16,4}, {16,0,8,12}},
        {{6,0,12,12}, {18,0,6,5}, {0,0,6,12}, {18,5,6,7}},
        {{5,0,9,12}, {19,0,5,12}, {0,0,5,12}, {14,0,5,12}},
        {{0,0,24,8}, {0,8,24,4}}
    }},
    {"Research", "Take notes without losing sight of your sources.", {"Source", "Notes", "Reference", "Library"}, {
        {{0,0,12,12}, {12,0,12,12}},
        {{0,0,14,12}, {14,0,10,12}},
        {{0,0,13,12}, {13,7,11,5}, {13,0,11,7}},
        {{0,0,8,12}, {16,0,8,12}, {8,0,8,12}},
        {{5,0,7,12}, {19,0,5,12}, {12,0,7,12}, {0,0,5,12}},
        {{0,0,24,5}, {0,9,24,3}, {0,5,24,4}}
    }},
    {"Streaming", "Watch your stream, follow chat and adjust controls.", {"Preview", "Chat", "Controls", "Mixer"}, {
        {{0,0,16,12}, {16,0,8,7}, {16,7,8,5}},
        {{0,0,24,7}, {15,7,9,5}, {0,7,15,5}},
        {{0,0,17,8}, {17,0,7,12}, {0,8,10,4}, {10,8,7,4}},
        {{0,0,16,9}, {16,0,8,8}, {0,9,16,3}, {16,8,8,4}},
        {{6,0,12,12}, {18,0,6,12}, {0,0,6,7}, {0,7,6,5}},
        {{0,0,24,5}, {0,5,24,4}, {0,9,24,3}}
    }}
};

inline const Layout basics[]{
    {"Stack", {{0,0,15,12}, {15,0,9,6}, {15,6,9,6}}},
    {"Split", {{0,0,12,12}, {12,0,12,12}}},
    {"Thirds", {{0,0,8,12}, {8,0,8,12}, {16,0,8,12}}},
    {"Focus", {{0,0,6,12}, {6,0,12,12}, {18,0,6,12}}},
    {"Quarters", {{0,0,12,6}, {12,0,12,6}, {0,6,12,6}, {12,6,12,6}}}
};

constexpr int activityCount = std::size(activities), presetCount = activityCount + std::size(basics);

struct Profile {
    int layout = 0;
    int gap = 8;
};

struct Settings {
    std::vector<Layout> saved;
    std::map<std::string, Profile> displays;

    int count() const { return presetCount + static_cast<int>(saved.size()); }
    const std::string& name(int index) const {
        if (index < activityCount) return activities[index].name;
        if (index < presetCount) return basics[index - activityCount].name;
        return saved[index - presetCount].name;
    }
    const Zones& layoutZones(int index, Format format) const {
        if (index < activityCount) return activities[index].byFormat[static_cast<int>(format)];
        if (index < presetCount) return basics[index - activityCount].zones;
        return saved[index - presetCount].zones;
    }
    Profile profile(const std::string& display) const {
        const auto it = displays.find(display);
        return it == displays.end() ? Profile{} : it->second;
    }
    const Zones& zones(const std::string& display, Format format) const {
        return layoutZones(profile(display).layout, format);
    }
    bool remove(int index) {
        if (index < presetCount || index >= count()) return false;
        saved.erase(saved.begin() + (index - presetCount));
        for (auto& [id, p] : displays) {
            if (p.layout == index) p.layout = 0;
            else if (p.layout > index) --p.layout;
        }
        return true;
    }

    std::string encode() const {
        std::ostringstream out;
        out << "panedrift2 " << saved.size() << '\n';
        for (const auto& layout : saved) {
            out << std::quoted(layout.name) << ' ' << layout.zones.size();
            for (const auto z : layout.zones) out << ' ' << z.x << ' ' << z.y << ' ' << z.w << ' ' << z.h;
            out << '\n';
        }
        out << displays.size() << '\n';
        for (const auto& [id, p] : displays) out << std::quoted(id) << ' ' << p.layout << ' ' << p.gap << '\n';
        return out.str();
    }

    static std::optional<Settings> decode(const std::string& text) {
        std::istringstream in(text);
        std::string version;
        int count;
        if (!(in >> version >> count) || (version != "panedrift1" && version != "panedrift2") || count < 0)
            return std::nullopt;
        const int offset = version == "panedrift1" ? activityCount : 0;
        Settings result;
        for (int i = 0; i < count; ++i) {
            Layout layout;
            int n;
            if (!(in >> std::quoted(layout.name) >> n) || layout.name.empty() || n < 1 || n > maxZones)
                return std::nullopt;
            layout.zones.resize(n);
            for (auto& z : layout.zones) if (!(in >> z.x >> z.y >> z.w >> z.h)) return std::nullopt;
            if (!valid(layout.zones)) return std::nullopt;
            result.saved.push_back(std::move(layout));
        }
        if (!(in >> count) || count < 0) return std::nullopt;
        for (int i = 0; i < count; ++i) {
            Profile p;
            std::string id;
            if (!(in >> std::quoted(id) >> p.layout >> p.gap) || id.empty() || p.gap < 0 || p.gap > maxGap ||
                p.layout < 0 || p.layout >= result.count() - offset) return std::nullopt;
            p.layout += offset;
            result.displays[id] = p;
        }
        if (!(in >> std::ws).eof()) return std::nullopt;
        return result;
    }
};

} // namespace pd
