#include "../core/editor.hpp"

#include <cassert>
#include <climits>
#include <iostream>

using namespace pd;

void geometry() {
    const Rect left{-1919, -153, 1919, 1057};
    const auto& split = basics[1].zones;
    assert((frame(split[0], left, 9) == Rect{-1910, -144, 946, 1039}));
    assert((frame(split[1], left, 9) == Rect{-955, -144, 946, 1039}));
    assert(hitTest(split, left, -960, 0) == 0);
    assert(hitTest(split, left, -959, 0) == 1);
    assert(hitTest(split, left, 0, 0) == -1);
    assert(hitTest(split, left, -1, 904) == -1);
    for (const auto& layout : basics) {
        assert(valid(layout.zones));
        for (int y = -153; y < 904; ++y) for (int x = -1919; x < 0; ++x) {
            assert(hitTest(layout.zones, left, x, y) >= 0);
        }
    }
    Selection choice;
    const auto& stack = basics[0].zones;
    assert(choice.update(stack, left, -9, -100, true) == stack[1]);
    assert((choice.update(stack, left, -50, 700, true) == Rect{15,0,9,12}));
    assert(choice.update(stack, left, -50, 700, false) == stack[2]);
    assert(!choice.update({{2,2,14,7}}, left, -100, 400, true));
}

void monitors() {
    assert(screenFormat(1366, 768) == Format::compact);
    assert(screenFormat(1920, 1080, 144) == Format::compact);
    assert(screenFormat(1280, 1024) == Format::standard);
    assert(screenFormat(1440, 960) == Format::wide);
    assert(screenFormat(3840, 2160, 192) == Format::wide);
    assert(screenFormat(3440, 1440) == Format::ultrawide);
    assert(screenFormat(5120, 1440) == Format::superwide);
    assert(screenFormat(1080, 1920) == Format::portrait);
    assert((fitPreview({5,10,640,320}, {-1920,0,1080,1920}) == Rect{235,10,180,320}));
    assert((fitPreview({5,10,640,320}, {0,0,5120,1440}) == Rect{5,80,640,180}));

    Settings s;
    for (int i = 0; i < activityCount; ++i) {
        for (auto format : {Format::compact, Format::standard, Format::wide,
                            Format::ultrawide, Format::superwide, Format::portrait}) {
            const auto& zones = s.layoutZones(i, format);
            assert(valid(zones) && zones.size() <= std::size(activities[i].roles));
            int area = 0;
            for (size_t j = 0; j < zones.size(); ++j) {
                assert(activities[i].roles[j]);
                area += zones[j].w * zones[j].h;
            }
            assert(area == columns * rows);
        }
    }
    s.displays["desk"] = {1, 0};
    s.displays["left"] = {2, 12};
    const auto restored = Settings::decode(s.encode());
    assert(restored && restored->name(restored->profile("desk").layout) == "Gaming");
    const auto& game = restored->zones("desk", Format::superwide);
    assert((frame(game[0], {0,0,5120,1440}) == Rect{1280,0,2560,1440}));
    assert(hitTest(game, {0,0,5120,1440}, 4700, 700) == 1);
    assert((restored->zones("desk", Format::portrait)[0] == Rect{0,0,24,4}));
    assert(restored->zones("left", Format::ultrawide).size() == 4);
    assert(restored->zones("left", Format::compact).size() == 2);
    assert(restored->profile("left").gap == 12);
}

void editor() {
    Editor e;
    const Rect board{36, 74, 600, 300};
    assert(!e.begin(board, 35, 74));
    assert(e.begin(board, 300, 225));
    e.move(board, 42, 78);
    assert(e.end());
    assert((e.zones == Zones{{0,0,11,7}}));
    assert(e.split(true));
    assert((e.zones == Zones{{0,0,5,7},{5,0,6,7}}));
    assert(e.begin(board, 100, 140));
    e.move(board, 271, 175);
    assert(!valid(e.zones));
    assert(!e.end());
    assert((e.zones[0] == Rect{0,0,5,7}));
    auto handle = e.handle(board);
    assert(e.begin(board, handle.x, handle.y));
    e.move(board, 141, 109);
    assert(e.end());
    assert((e.zones[0] == Rect{0,0,5,2}));
    assert(e.begin(board, 90, 80));
    e.move(board, 2000, 2000);
    assert(e.end());
    assert((e.zones[0] == Rect{19,10,5,2}));
    assert(e.begin(board, 180, 210));
    assert(!e.end(true));
    assert(e.selected == 0);
    e.erase();
    assert((e.zones == Zones{{5,0,6,7}}));
    e.erase();
    assert(!valid(e.zones));
    for (int i = 0; i < maxZones; ++i) {
        assert(e.begin(board, 36 + 25 * i, 74));
        assert(e.end());
    }
    assert(!e.begin(board, 600, 250));
    assert(!e.split(false));
    assert(valid(e.zones));
    assert(!valid({{INT_MAX,0,5,5}}));
    assert(!valid({{22,2,3,5}}));
    assert(!valid({{0,0,0,12}}));

    Editor portrait({{0,0,24,6}});
    const Rect tall{0,0,240,432};
    assert(portrait.begin(tall, 220, 197));
    portrait.move(tall, 220, 197);
    assert((portrait.zones[0] == Rect{0,0,24,6}));
    portrait.move(tall, 200, 161);
    assert(portrait.end());
    assert((portrait.zones[0] == Rect{0,0,22,5}));
}

void persistence() {
    Settings s;
    int first = s.count();
    s.saved.push_back({"Long \"desk\"", {{0,0,17,12}}});
    s.saved.push_back({"Code + chat", {{0,0,20,10}, {20,0,4,12}}});
    s.displays["laptop"] = {first, 10};
    s.displays["desk\\1"] = {first + 1, 4};
    const auto text = s.encode();
    const auto saved = Settings::decode(text);
    assert(saved && saved->encode() == text);
    assert(!Settings::decode(text.substr(0, text.size() - 5)));
    const auto legacy = Settings::decode("panedrift1 1 \"Gaming\" 1 0 1 23 10 3 laptop 5 7 desk 0 12 side 4 0");
    assert(legacy && legacy->profile("laptop").layout == presetCount && legacy->profile("laptop").gap == 7);
    assert(legacy->zones("desk", Format::portrait) == basics[0].zones);
    assert(legacy->zones("side", Format::wide) == basics[4].zones);
    const auto upgraded = Settings::decode(legacy->encode());
    assert(upgraded && upgraded->name(presetCount) == "Gaming");
    assert((upgraded->zones("laptop", Format::wide) == Zones{{0,1,23,10}}));
    assert(upgraded->zones("laptop", Format::wide) == upgraded->zones("laptop", Format::portrait));
    assert(!Settings::decode("panedrift1 0 1 A 5 3"));
    assert(!Settings::decode("panedrift1 0 1 A 2147483647 3"));
    assert(!Settings::decode("panedrift2 0 1 A 10 3"));
    assert(!Settings::decode("panedrift1 1 B 1 0 0 25 12 0"));
    assert(!s.remove(0));
    assert(s.remove(first));
    assert(s.profile("laptop").layout == 0 && s.profile("laptop").gap == 10);
    assert(s.zones("desk\\1", Format::wide) == saved->zones("desk\\1", Format::wide));
    assert(s.zones("new", Format::portrait).size() == 2);
}

int main() {
    geometry();
    monitors();
    editor();
    persistence();
    std::cout << "Geometry, adaptive layouts, editing and profile storage passed.\n";
}
