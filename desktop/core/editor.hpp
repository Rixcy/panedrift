#pragma once

#include "layout.hpp"

namespace pd {

class Editor {
    enum class Gesture { idle, draw, move, resize };
    Gesture gesture = Gesture::idle;
    Zones before;
    int startX = 0, startY = 0, previous = -1;

    static int cell(int pixel, int size, int count) {
        return std::clamp((pixel * count + (count - 1) / 2) / size, 0, count - 1);
    }

public:
    Zones zones;
    int selected = -1;

    explicit Editor(Zones initial = {}) : zones(std::move(initial)), selected(zones.empty() ? -1 : 0) {}

    bool dragging() const { return gesture != Gesture::idle; }

    // Keep the grip square even when portrait cells are very narrow.
    Rect handle(Rect bounds) const {
        if (selected < 0) return {};
        const auto tile = frame(zones[selected], bounds);
        const int size = std::max(bounds.w / columns, bounds.h / rows);
        const int w = std::min(tile.w, size), h = std::min(tile.h, size);
        return {tile.right() - w, tile.bottom() - h, w, h};
    }

    bool begin(Rect bounds, int x, int y) {
        if (dragging() || !bounds.contains(x, y)) return false;
        const int hit = hitTest(zones, bounds, x, y);
        if (hit < 0 && zones.size() == maxZones) return false;
        startX = cell(x - bounds.x, bounds.w, columns);
        startY = cell(y - bounds.y, bounds.h, rows);
        before = zones;
        previous = selected;
        if (hit < 0) {
            gesture = Gesture::draw;
            selected = static_cast<int>(zones.size());
            zones.push_back({startX, startY, 1, 1});
        } else {
            gesture = selected == hit && handle(bounds).contains(x, y) ? Gesture::resize : Gesture::move;
            selected = hit;
        }
        return true;
    }

    void move(Rect bounds, int x, int y) {
        if (!dragging()) return;
        const int cx = cell(x - bounds.x, bounds.w, columns);
        const int cy = cell(y - bounds.y, bounds.h, rows);
        auto& z = zones[selected];
        if (gesture == Gesture::draw) {
            z = Rect{startX, startY, 1, 1}.joined({cx, cy, 1, 1});
        } else if (gesture == Gesture::move) {
            z.x = std::clamp(before[selected].x + cx - startX, 0, columns - z.w);
            z.y = std::clamp(before[selected].y + cy - startY, 0, rows - z.h);
        } else {
            z.w = std::clamp(before[selected].w + cx - startX, 1, columns - z.x);
            z.h = std::clamp(before[selected].h + cy - startY, 1, rows - z.y);
        }
    }

    bool end(bool cancel = false) {
        if (!dragging()) return false;
        gesture = Gesture::idle;
        if (cancel || !valid(zones)) {
            zones = std::move(before);
            selected = previous;
            return false;
        }
        return true;
    }

    bool split(bool sideBySide) {
        if (dragging() || selected < 0 || zones.size() == maxZones) return false;
        auto& z = zones[selected];
        int& extent = sideBySide ? z.w : z.h;
        if (extent < 2) return false;
        Rect other = z;
        extent /= 2;
        (sideBySide ? other.x : other.y) += extent;
        (sideBySide ? other.w : other.h) -= extent;
        zones.push_back(other);
        return true;
    }

    void erase() {
        if (selected < 0 || dragging()) return;
        zones.erase(zones.begin() + selected);
        selected = std::min(selected, static_cast<int>(zones.size()) - 1);
    }
};

} // namespace pd
