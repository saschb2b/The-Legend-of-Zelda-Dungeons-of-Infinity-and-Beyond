// Tries the layout that a player gives the buttons on the touch screen, and the editor for that: its line in options.ini, many windows, fingers that carry, pull and
// pinch whatever they find, and that everything stays where a thumb can use it. How the buttons work try the other two, system_touch_controls.cpp and
// system_touch_play.cpp.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system/touch_editor.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using Controls = TouchControls;
using Control = Controls::Control;
using Shape = Controls::Shape;
constexpr const char* kNames[] = {"A", "B", "X", "Y", "L", "R", "PAUSE", "BAG", "STATUS", "D-pad"};
constexpr uint32_t kPadBit = 1u << Controls::kPad;

const TouchScreen kPhone{2400, 1080, 3, 90, 0, 90, 63}, kUpright{1080, 2400, 3, 0, 90, 0, 63}, kTablet{2048, 1536, 2, 0, 0, 0, 0};

float middle_x(const Shape& one) { return one.x + one.width / 2; }
float middle_y(const Shape& one) { return one.y + one.height / 2; }

struct Chance {
    uint64_t state = 88172645463325252u;
    uint32_t number(uint32_t below) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return static_cast<uint32_t>(state >> 32) % below;
    }
    float between(float low, float high) { return low + (high - low) * static_cast<float>(number(1000001)) / 1e6f; }
};

std::string name_of(const TouchScreen& screen) {
    std::string name = std::to_string(screen.width) + " x " + std::to_string(screen.height) + " at " + std::to_string(screen.density);
    for (const int edge : {screen.left, screen.top, screen.right, screen.bottom}) name += " " + std::to_string(edge);
    return name;
}

struct Rig {
    Controls touch;
    TouchEditor editor{touch};
    double time = 0;

    explicit Rig(const TouchScreen& screen = kPhone, float size = 1) {
        touch.set_screen(screen);
        touch.show();
        touch.choose({true, size, 0.5f});
        draw();
        editor.start();
    }
    void draw(Controls::Use use = Controls::kShow, double seconds = 0.02) {
        time += seconds;
        touch.set_use(use);
        touch.pieces(time);
    }
    const TouchLayout& layout() const { return touch.layout(touch.upright()); }
    const Shape& shape(int control, Controls::Use use = Controls::kPlay) const { return touch.shape(static_cast<Control>(control), use); }
    Shape around(uint32_t group) const { return Controls::around(touch.shapes(), group); }
    // One that is brought there in so many steps.
    void drag(float x, float y, float end_x, float end_y, int steps = 20, int64_t finger = 1) {
        editor.down(finger, x, y);
        for (int i = 1; i <= steps; i++) {
            const float part = static_cast<float>(i) / static_cast<float>(steps);
            editor.move(finger, x + part * (end_x - x), y + part * (end_y - y));
        }
        editor.up(finger);
    }
    void tap(float x, float y) {
        editor.down(1, x, y);
        editor.up(1);
    }
    void tap(int control) { tap(middle_x(shape(control)), middle_y(shape(control))); }
};

// --- What must hold whatever somebody builds --------------------------------------------------------------------------

void check_places(const Controls& touch, const std::string& name) {
    const TouchScreen& screen = touch.screen();
    Controls always;  // as they are when nobody has chosen anything
    always.set_screen(screen);
    const float left = static_cast<float>(screen.left) - 0.02f, right = static_cast<float>(screen.width - screen.right) + 0.02f;
    const float top = static_cast<float>(screen.top) - 0.02f, bottom = static_cast<float>(screen.height - screen.bottom) + 0.02f, finger = 44 * screen.density;
    for (const Controls::Use use : {Controls::kPage, Controls::kMessage, Controls::kPlay}) {
        const char* const where = use == Controls::kPage ? " on a page" : use == Controls::kMessage ? " during a message" : "";
        for (int i = 0; i < Controls::kControls; i++) {
            if (!touch.has(static_cast<Control>(i), use)) continue;
            const Shape &one = touch.shape(static_cast<Control>(i), use), &usual = always.shape(static_cast<Control>(i), Controls::kPlay);
            const Controls::Limits& limits = touch.limits(static_cast<Control>(i));
            if (one.x < left || one.y < top || one.x + one.width > right || one.y + one.height > bottom) check(false, name + ": " + kNames[i] + where + " lies outside");
            if (one.width < std::min(finger, usual.width) - 0.02f || one.height < std::min(finger, usual.height) - 0.02f) check(false, name + ": " + kNames[i] + where + " is too small");
            if (one.width > limits.most + 0.02f) check(false, name + ": " + kNames[i] + where + " is too large");
            for (int j = 0; j < i; j++) {
                if (touch.has(static_cast<Control>(j), use) && one.touches(touch.shape(static_cast<Control>(j), use))) check(false, name + ": " + kNames[i] + " lies on " + kNames[j] + where);
            }
        }
    }
    if (touch.upright()) {
        // A page ends above all of them. What does not reach into it stays where the player has put it, if there is room for the others then.
        const float end = touch.home(Controls::kL).y - 0.02f;
        for (int i = 0; i < Controls::kControls; i++) {
            const Shape one = touch.shape(static_cast<Control>(i), Controls::kPage);
            if (one.y < std::min(end, static_cast<float>(touch.part().y + touch.part().height))) check(false, name + ": " + kNames[i] + " lies on a page");
        }
    }
    check(true, name);
}

// The disc of the handle is to be seen, if there is a corner where it is.
bool shows_handle(const Rig& rig) {
    const TouchScreen& screen = rig.touch.screen();
    const float radius = TouchEditor::kHandleRadius * screen.density - 0.02f, out = 7 * screen.density;
    const auto is_seen = [&](float x, float y) {
        return x - radius >= static_cast<float>(screen.left) && y - radius >= static_cast<float>(screen.top) && x + radius <= static_cast<float>(screen.width - screen.right)
            && y + radius <= static_cast<float>(screen.height - screen.bottom);
    };
    const Shape box = rig.editor.around(), handle = rig.editor.handle();
    bool can_be = false;
    for (const float x : {box.x - out, box.x + box.width + out}) {
        for (const float y : {box.y - out, box.y + box.height + out}) can_be |= is_seen(x, y);
    }
    return is_seen(middle_x(handle), middle_y(handle)) || !can_be;
}

// --- options.ini -----------------------------------------------------------------------------------------------------

TouchLayout any_layout(Chance& chance, const TouchScreen& screen) {
    TouchLayout layout;
    const int often = 1 + static_cast<int>(chance.number(4));
    for (TouchLayout::Place& place : layout.places) {
        if (static_cast<int>(chance.number(4)) >= often) continue;
        const float width = static_cast<float>(screen.width) / screen.density, height = static_cast<float>(screen.height) / screen.density;
        place = {true, chance.number(2) == 0, chance.number(2) == 0, TouchLayout::round(chance.between(0, width)), TouchLayout::round(chance.between(0, height)), 0};
        if (chance.number(2)) place.wide = TouchLayout::round(chance.between(1, 300));
    }
    layout.is_swapped = chance.number(3) == 0;
    return layout;
}

void check_text() {
    check_same(TouchLayout().text(), "", "nothing is written while everything is as always");
    check(TouchLayout::read("").is_usual() && TouchLayout::read("  ; ;").is_usual(), "and nothing is read from nothing");
    TouchLayout layout;
    layout.is_swapped = true;
    layout.places[Controls::kPad] = {true, false, true, 96.5f, 104, 158};
    layout.places[Controls::kA] = {true, true, true, 52, 120.1f, 0};
    layout.places[Controls::kSelect] = {true, true, false, 300, 20, 0};
    check_same(layout.text(), "swapped; A right lower 52 120.1; Pause right upper 300 20; Pad left lower 96.5 104 158", "how it is written");
    check(TouchLayout::read(layout.text()) == layout, "and read");
    check(TouchLayout::read("Pad left lower 96.5 104 158;A right lower 52 120.1 ; swapped;Pause right upper 300 20") == layout, "in any order");
    for (const char* const bad : {"Pad", "Pad left", "Pad left lower", "Pad left lower 1", "Pad middle lower 1 2", "Pad left right 1 2", "pad left lower 1 2", "Pad left lower -1 2",
                                  "Pad left lower 1e3 2", "Pad left lower 1,5 2", "Pad left lower nan inf", "Pad left lower 99999 2", "Pad left lower 1 2 3 4", "Pad left lower . 2 x"}) {
        check(TouchLayout::read(bad).is_usual(), "what nobody can read stays as always: " + std::string(bad));
    }
    Chance chance;
    for (int i = 0; i < 2000; i++) {
        const TouchLayout one = any_layout(chance, kPhone);
        check(TouchLayout::read(one.text()) == one, "written and read: " + one.text());
        // And with signs in it that do not belong there.
        std::string text = one.text();
        for (int change = 0; change < 3 && !text.empty(); change++) text[chance.number(static_cast<uint32_t>(text.size()))] = static_cast<char>(chance.number(256));
        const TouchLayout other = TouchLayout::read(text);
        check(TouchLayout::read(other.text()) == other, "written and read after somebody has changed it");
    }
}

// --- Windows ---------------------------------------------------------------------------------------------------------

std::vector<TouchScreen> all_screens() {
    std::vector<TouchScreen> screens;
    constexpr int kSizes[][2] = {{640, 360},   {640, 480},   {720, 480},   {854, 480},   {960, 540},   {1024, 768},  {1280, 720},  {1280, 800}, {1600, 720},
                                 {1920, 1080}, {2048, 1536}, {2160, 1080}, {2388, 1668}, {2400, 1080}, {2532, 1170}, {2796, 1290}, {2732, 2048}};
    for (const auto& [wide, high] : kSizes) {
        for (const float density : {1.0f, 1.5f, 2.0f, 2.625f, 3.0f, 4.0f}) {
            const int notch = static_cast<int>(40 * density), bar = static_cast<int>(21 * density);
            screens.insert(screens.end(), {{wide, high, density, 0, 0, 0, 0}, {wide, high, density, notch, 0, notch, bar}, {high, wide, density, 0, 0, 0, 0}, {high, wide, density, 0, notch, 0, bar}});
        }
    }
    return screens;
}

// Whatever stands in options.ini, in whatever window.
void check_windows(int layouts) {
    Chance chance;
    int below = 0, stay = 0;
    for (const TouchScreen& screen : all_screens()) {
        for (int i = 0; i < layouts; i++) {
            const TouchScreen& made_in = i % 2 ? kTablet : screen;
            const TouchLayout layout = any_layout(chance, made_in);
            Controls touch;
            touch.set_screen(screen);
            touch.choose({true, chance.between(0.8f, 1.5f), 0.5f});
            touch.use_shoulders(i % 3 == 0);
            touch.put(touch.upright(), layout);
            check_places(touch, name_of(screen) + ", \"" + layout.text() + "\"");
            check(touch.layout(touch.upright()) == layout, "the player's wish stays, whatever there is room for");
            const bool is_phone = static_cast<float>(screen.width) >= 320 * screen.density && static_cast<float>(screen.height) >= 480 * screen.density;
            if (!touch.upright() || !is_phone || i % 2) continue;
            for (const int control : {Controls::kA, Controls::kB, Controls::kX, Controls::kY, Controls::kSelect, Controls::kStart, Controls::kPad}) {
                const Shape &now = touch.shape(static_cast<Control>(control), Controls::kPlay), &then = touch.shape(static_cast<Control>(control), Controls::kPage);
                if (now.y < touch.home(Controls::kL).y) continue;
                below++;
                stay += then.same(now);
            }
        }
    }
    // Only where so much has been moved together that L and R find no place, they all lie as always on a page. That is so in every eighteenth of these.
    check(stay > 0.93 * below, "what lies below a page of a phone stays there: " + std::to_string(stay) + " of " + std::to_string(below));
}

// The same thumb finds the same place, as far from the corner, in a window that is only a little larger.
void check_corners() {
    Rig rig;
    const Shape pad = rig.shape(Controls::kPad);
    rig.drag(middle_x(pad), middle_y(pad), middle_x(pad) + 90, middle_y(pad) - 120);
    const Shape moved = rig.shape(Controls::kPad), round = rig.shape(Controls::kA);
    check(std::hypot(middle_x(moved) - middle_x(pad), middle_y(moved) - middle_y(pad)) > 100, "it has been moved");
    TouchScreen larger = kPhone;
    larger.width += 200;
    larger.height += 100;
    rig.touch.set_screen(larger);
    const Shape now = rig.shape(Controls::kPad);
    check(std::fabs(middle_x(now) - middle_x(moved)) < 0.5f && std::fabs(middle_y(now) - middle_y(moved) - 100) < 0.5f, "as far from the corner below on the left");
    check(rig.touch.is_own(), "it is the player's");
    rig.touch.set_screen(kUpright);
    check(!rig.touch.is_own() && rig.layout().is_usual(), "held upright it is another layout");
    rig.touch.set_screen(kPhone);
    check(rig.shape(Controls::kPad).same(moved) && rig.shape(Controls::kA).same(round), "and back it is as before");
}

// --- The editor ------------------------------------------------------------------------------------------------------

void check_picking() {
    Rig rig;
    check(!rig.editor.picked() && !rig.editor.is_carried() && !rig.editor.can_undo(), "at first nothing is picked");
    rig.tap(Controls::kA);
    check(rig.editor.picked() == Controls::kRoundOnes, "A, B, X and Y go together");
    rig.tap(Controls::kB);
    check(rig.editor.picked() == 1u << Controls::kB, "until one of them is tapped a second time");
    rig.tap(Controls::kX);
    check(rig.editor.picked() == 1u << Controls::kX, "then each of them is picked alone");
    rig.tap(Controls::kX);
    check(rig.editor.picked() == Controls::kRoundOnes, "until one is tapped once more");
    rig.tap(Controls::kY);
    rig.tap(Controls::kPad);
    check(rig.editor.picked() == kPadBit, "the D-pad");
    rig.tap(Controls::kPad);
    check(rig.editor.picked() == kPadBit, "stays picked");
    rig.tap(Controls::kA);
    check(rig.editor.picked() == Controls::kRoundOnes, "and they go together again");
    check(!rig.editor.down(5, 1200, 540), "a finger in the middle means nothing here");
    check(!rig.editor.up(5) && !rig.editor.picked(), "and nothing is picked any more");
    check(!rig.editor.can_undo() && rig.layout().is_usual(), "nothing of that has changed anything");
    // Beside a button, but nearer to it than to all others.
    const Shape bag = rig.shape(Controls::kStart);
    check(rig.editor.down(1, bag.x + bag.width + 20, middle_y(bag)) && rig.editor.picked() == 1u << Controls::kStart, "a finger may come down a little beside one");
    rig.editor.up(1);
    // On what lies over them.
    rig.editor.keep_clear({0, 0, 2400, 1080, false});
    check(!rig.editor.down(1, middle_x(bag), middle_y(bag)), "on a panel it is not for them");
    rig.editor.keep_clear({});
}

void check_carrying() {
    Rig rig;
    const Shape pad = rig.shape(Controls::kPad);
    rig.editor.down(1, middle_x(pad), middle_y(pad));
    rig.editor.move(1, middle_x(pad) + 20, middle_y(pad));
    check(!rig.editor.is_carried() && rig.layout().is_usual(), "a finger that slips a little carries nothing");
    rig.editor.move(1, middle_x(pad) + 30, middle_y(pad));
    check(rig.editor.is_carried() && rig.shape(Controls::kPad).same(pad), "then it carries it, from there on");
    rig.editor.move(1, middle_x(pad) + 230, middle_y(pad) - 100);
    const Shape further = rig.shape(Controls::kPad);
    check(rig.touch.is_own() && std::hypot(further.x - pad.x - 200, further.y - pad.y + 100) < 17, "with the finger, or on a line that is near");
    rig.editor.move(1, 2300, 900);
    check_places(rig.touch, "over the others");
    rig.editor.move(1, -400, 3000);
    const Shape corner = rig.shape(Controls::kPad);
    check(std::fabs(corner.x - 90) < 1 && std::fabs(corner.y + corner.height - 1080 + 63) < 1, "never out of the safe part");
    rig.editor.move(1, middle_x(pad) + 38, middle_y(pad) - 6);
    rig.editor.up(1);
    check(rig.layout().is_usual() && !rig.touch.is_own() && rig.shape(Controls::kPad).same(pad), "near to its own place it goes there and belongs to nobody");
    check(!rig.editor.can_undo(), "and there is nothing to take back");

    rig.drag(middle_x(pad), middle_y(pad), middle_x(pad) + 300, middle_y(pad) - 200);
    const TouchLayout first = rig.layout();
    const Shape rounds = rig.around(Controls::kRoundOnes), a = rig.shape(Controls::kA);
    rig.drag(middle_x(a), middle_y(a), middle_x(a) - 200, middle_y(a) - 90);
    const Shape after = rig.around(Controls::kRoundOnes);
    check(std::fabs(after.width - rounds.width) < 0.5f && after.x < rounds.x - 100, "the four go together");
    check(rig.editor.can_undo(), "both can be taken back");
    rig.editor.undo();
    check(rig.layout() == first, "the last one first");
    rig.editor.undo();
    check(rig.layout().is_usual() && !rig.editor.can_undo(), "then the other one");
}

void check_sizes() {
    Rig rig;
    rig.tap(Controls::kPad);
    const Shape pad = rig.shape(Controls::kPad), handle = rig.editor.handle();
    check(handle.width >= 44 * 3 && handle.contains(pad.x + pad.width, pad.y), "a handle for a finger lies at its corner");
    check(rig.editor.size() == 100, "it says 100 %");
    rig.drag(middle_x(handle), middle_y(handle), middle_x(handle) + 60, middle_y(handle) - 60);
    const Shape larger = rig.shape(Controls::kPad);
    check(larger.width > pad.width + 40 && std::fabs(larger.x - pad.x) < 1 && std::fabs(larger.y + larger.height - pad.y - pad.height) < 1, "it gets larger, and the other corner stays");
    check(std::abs(rig.editor.size() - static_cast<int>(std::lround(100 * larger.width / pad.width))) <= 1 && rig.editor.size() > 110, "and says how large");
    const Shape there = rig.editor.handle();
    rig.drag(middle_x(there), middle_y(there), middle_x(there) + 1500, middle_y(there) - 900);
    check(rig.editor.size() <= 150 && rig.editor.size() >= 145, "up to 150 %: " + std::to_string(rig.editor.size()));
    const Shape again = rig.editor.handle();
    rig.drag(middle_x(again), middle_y(again), middle_x(again) - 1500, middle_y(again) + 900);
    check(rig.editor.size() == 80, "and down to 80 %: " + std::to_string(rig.editor.size()));
    rig.editor.undo();
    rig.editor.undo();
    rig.editor.undo();
    check(rig.shape(Controls::kPad).same(pad), "all of that can be taken back");

    // With two fingers, the second one beside it.
    const float x = middle_x(pad), y = middle_y(pad);
    rig.editor.down(1, x - 60, y);
    rig.editor.down(2, x + 60, y);
    rig.editor.move(1, x - 75, y);
    rig.editor.move(2, x + 75, y);
    check(std::abs(rig.editor.size() - 125) <= 1, "two fingers make it larger: " + std::to_string(rig.editor.size()));
    rig.editor.up(2);
    const float now_x = middle_x(rig.shape(Controls::kPad));
    rig.editor.move(1, x + 125, y);
    check(middle_x(rig.shape(Controls::kPad)) > now_x + 100, "and the one that stays carries it");
    rig.editor.up(1);
    check(!rig.editor.is_carried(), "until it has left, too");
    rig.editor.undo();
    check(rig.shape(Controls::kPad).same(pad) && !rig.editor.can_undo(), "all of it was one");

    // One of the four.
    const Shape a = rig.shape(Controls::kA);
    rig.tap(Controls::kA);
    rig.tap(Controls::kA);
    rig.drag(middle_x(a), middle_y(a), middle_x(a) - 100, middle_y(a) - 420);
    const Shape one = rig.editor.handle(), before = rig.shape(Controls::kA);
    rig.drag(middle_x(one), middle_y(one), middle_x(one) + (middle_x(one) - middle_x(before)) / 2, middle_y(one) + (middle_y(one) - middle_y(before)) / 2);
    check(rig.shape(Controls::kA).width > a.width * 1.1f && rig.shape(Controls::kB).same(Rig().shape(Controls::kB)), "one of them alone gets larger alone");

    // What Options > Controls says goes for everything that nobody has made larger here, and for those as well.
    const float wide = rig.shape(Controls::kA).width, other = rig.shape(Controls::kB).width;
    rig.touch.choose({true, 0.9f, 0.5f});
    check(std::fabs(rig.shape(Controls::kA).width / wide - 0.9f) < 0.01f && std::fabs(rig.shape(Controls::kB).width / other - 0.9f) < 0.01f, "the size of all of them goes for it, too");
}

// Its handle is never cut off at the edge, nor below what the device hides, also on the way there.
void check_handle() {
    for (const TouchScreen& screen : {kPhone, kUpright, kTablet}) {
        const float width = static_cast<float>(screen.width), height = static_cast<float>(screen.height);
        for (const int control : {+Controls::kPad, +Controls::kA, +Controls::kStatus}) {
            for (int corner = 0; corner < 4; corner++) {
                Rig edge(screen);
                bool is_seen = true;
                const Shape& one = edge.shape(control);
                const float x = middle_x(one), y = middle_y(one), end_x = corner % 2 ? width : 0, end_y = corner / 2 ? height : 0;
                edge.editor.down(1, x, y);
                for (int i = 1; i <= 50; i++) {
                    edge.editor.move(1, x + static_cast<float>(i) / 50 * (end_x - x), y + static_cast<float>(i) / 50 * (end_y - y));
                    is_seen &= shows_handle(edge);
                }
                edge.editor.up(1);
                check(is_seen && shows_handle(edge), name_of(screen) + ": the handle of " + kNames[control] + " is to be seen in corner " + std::to_string(corner));
            }
        }
    }
}

void check_sides() {
    for (const TouchScreen& screen : {kPhone, kUpright, kTablet}) {
        Rig rig(screen);
        const std::string name = name_of(screen);
        const float width = static_cast<float>(screen.width);
        const Shape pad = rig.shape(Controls::kPad), rounds = rig.around(Controls::kRoundOnes);
        rig.editor.swap_sides();
        const Shape there = rig.shape(Controls::kPad);
        check(std::fabs(width - there.x - there.width - pad.x) < 1 && std::fabs(there.y - pad.y) < 1, name + ": the D-pad lies on the right, as far from the edge");
        check(std::fabs(rig.around(Controls::kRoundOnes).x - (width - rounds.x - rounds.width)) < 1, name + ": and the four round ones on the left");
        check(rig.shape(Controls::kA).x > rig.shape(Controls::kY).x && rig.shape(Controls::kX).x < rig.shape(Controls::kB).x, name + ": to each other they lie as always");
        check(rig.touch.is_swapped() && rig.shape(Controls::kPad, Controls::kPage).x > width / 2 && rig.shape(Controls::kPad, Controls::kMessage).x > width / 2, name + ": on pages, too");
        check(rig.shape(Controls::kL).x < rig.shape(Controls::kR).x, name + ": L stays on the left");
        check_places(rig.touch, name + " swapped");
        rig.editor.swap_sides();
        check(rig.layout().is_usual() && rig.shape(Controls::kPad).same(pad), name + ": and back");
        // With one that has been moved.
        rig.drag(middle_x(pad), middle_y(pad), middle_x(pad) + 50, middle_y(pad) - 60);
        const TouchLayout own = rig.layout();
        const Shape moved = rig.shape(Controls::kPad);
        rig.editor.swap_sides();
        const Shape mirrored = rig.shape(Controls::kPad);
        check(std::fabs(width - mirrored.x - mirrored.width - moved.x) < 1 && std::fabs(mirrored.y - moved.y) < 1, name + ": one that has been moved is as far from the other side");
        rig.editor.swap_sides();
        check(rig.layout().text() == own.text(), name + ": and back it is where it was: " + rig.layout().text() + " and " + own.text());
        rig.editor.undo();
        rig.editor.undo();
        check(rig.layout() == own, name + ": it can be taken back");
        rig.editor.reset();
        check(rig.layout().is_usual() && rig.editor.can_undo(), name + ": and everything brought back");
        rig.editor.undo();
        check(rig.layout() == own, name + ": even that can be taken back");
    }
    // Who carries the D-pad to the right and the others to the left has it so on pages as well.
    Rig rig;
    rig.editor.swap_sides();
    const Shape pad = rig.shape(Controls::kPad), a = rig.shape(Controls::kA);
    rig.editor.undo();
    const Shape first_pad = rig.shape(Controls::kPad), first_a = rig.shape(Controls::kA);
    rig.drag(middle_x(first_pad), middle_y(first_pad), 1000, 700);
    rig.drag(middle_x(first_a), middle_y(first_a), middle_x(a), middle_y(a));
    const Shape now = rig.shape(Controls::kPad);
    rig.drag(middle_x(now), middle_y(now), middle_x(pad), middle_y(pad));
    check(rig.touch.is_swapped() && rig.shape(Controls::kPad, Controls::kPage).x > 1200, "by hand it is the same");
}

// --- Lines -----------------------------------------------------------------------------------------------------------

// Whether a line says something that is so.
bool is_true(const Rig& rig, const TouchEditor::Line& line) {
    const Shape box = rig.editor.around();
    const float width = static_cast<float>(rig.touch.screen().width);
    const auto near = [](float one, float other) { return std::fabs(one - other) < 0.8f; };
    std::vector<uint32_t> groups = {Controls::kRoundOnes};
    for (int i = 0; i < Controls::kControls; i++) if (rig.touch.has(static_cast<Control>(i), Controls::kPlay)) groups.push_back(1u << i);
    if (line.x == line.end_x) {
        if (!near(middle_x(box), line.x)) return false;
        if (near(line.x, width / 2)) return true;
        return std::any_of(groups.begin(), groups.end(), [&](uint32_t group) { return !(group & rig.editor.picked()) && near(middle_x(rig.around(group)), line.x); });
    }
    if (line.y != line.end_y) return false;
    return std::any_of(groups.begin(), groups.end(), [&](uint32_t group) {
        if (group & rig.editor.picked()) return false;
        const Shape one = rig.around(group);
        // As far from one side as this one from the other side. That line goes from one of them to its side.
        const bool is_opposite = near(box.x, width - one.x - one.width) || near(one.x, width - box.x - box.width);
        if (is_opposite && (near(middle_y(one), line.y) || near(middle_y(box), line.y))) return true;
        return (near(middle_y(one), line.y) && near(middle_y(box), line.y)) || (near(one.y, line.y) && near(box.y, line.y)) ||
               (near(one.y + one.height, line.y) && near(box.y + box.height, line.y));
    });
}

// Whether it stays outside of all frames, so that every letter can be read.
bool is_clear(const Rig& rig, const TouchEditor::Line& line) {
    const float unit = rig.touch.screen().density, far = std::hypot(line.end_x - line.x, line.end_y - line.y), slip = 0.5f;
    const Shape box = rig.editor.around();
    for (float at = 0; at <= far; at += unit / 2) {
        const float x = line.x + (line.end_x - line.x) * at / far, y = line.y + (line.end_y - line.y) * at / far;
        const float wide = TouchEditor::kPickedFrame * unit - slip;
        if (x > box.x - wide && x < box.x + box.width + wide && y > box.y - wide && y < box.y + box.height + wide) return false;
        for (int i = 0; i < Controls::kControls; i++) {
            if (rig.editor.picked() >> i & 1 || !rig.touch.has(static_cast<Control>(i), Controls::kPlay)) continue;
            const Shape& one = rig.touch.shapes()[i];
            const float beside = TouchEditor::kFrame * unit - slip;
            if (one.round ? one.away(x, y) < beside : x > one.x - beside && x < one.x + one.width + beside && y > one.y - beside && y < one.y + one.height + beside) return false;
        }
    }
    return true;
}

void check_lines() {
    Rig rig;
    const Shape pad = rig.shape(Controls::kPad), rounds = rig.around(Controls::kRoundOnes);
    rig.drag(middle_x(pad), middle_y(pad), middle_x(pad) + 150, middle_y(pad) - 200);
    // The four round ones as far from the right side as the D-pad from the left one, and as high.
    const Shape there = rig.shape(Controls::kPad);
    const float to_x = 2400 - there.x - rounds.width, to_y = middle_y(there) - rounds.height / 2;
    const Shape a = rig.shape(Controls::kA);
    rig.editor.down(1, middle_x(a), middle_y(a));
    const float slip = 40;
    rig.editor.move(1, middle_x(a) - slip, middle_y(a));
    rig.editor.move(1, middle_x(a) - slip + to_x - rounds.x + 8, middle_y(a) + to_y - rounds.y - 9);
    const Shape now = rig.around(Controls::kRoundOnes);
    check(std::fabs(now.x - to_x) < 0.6f && std::fabs(now.y - to_y) < 0.6f, "it is drawn to where it is in line");
    check(rig.editor.lines().size() == 3, "and lines say so: " + std::to_string(rig.editor.lines().size()));
    for (const TouchEditor::Line& line : rig.editor.lines()) check(is_true(rig, line) && is_clear(rig, line), "which are true, and end where the buttons do");
    // The one between both, and those to the sides of the screen.
    const float unit = rig.touch.screen().density;
    const auto has = [&](float from, float till) {
        const auto& lines = rig.editor.lines();
        return std::any_of(lines.begin(), lines.end(), [&](const TouchEditor::Line& line) { return std::fabs(line.x - from) < 1 && std::fabs(line.end_x - till) < 1; });
    };
    const float pad_frame = TouchEditor::kFrame * unit, frame = TouchEditor::kPickedFrame * unit;
    const Shape x = rig.shape(Controls::kX);
    check(has(there.x + there.width + pad_frame, x.x - frame), "one goes from the frame of the D-pad to that around the four, and not on to X");
    check(has(0, there.x - pad_frame) && has(now.x + now.width + frame, 2400), "and one from each of them to its side");
    rig.editor.up(1);
    check(rig.editor.lines().empty(), "until the finger leaves");

    // A alone goes above B, and Y lies between them.
    rig.editor.reset();
    rig.tap(Controls::kB);
    rig.tap(Controls::kA);
    const Shape one = rig.shape(Controls::kA), y = rig.shape(Controls::kY);
    rig.editor.down(1, middle_x(one), middle_y(one));
    rig.editor.move(1, middle_x(one) - slip, middle_y(one));
    rig.editor.move(1, middle_x(y) - slip + 6, y.y - one.height);
    check(rig.editor.lines().size() == 2, "a line leaves out what lies between: " + std::to_string(rig.editor.lines().size()));
    for (const TouchEditor::Line& line : rig.editor.lines()) check(is_true(rig, line) && is_clear(rig, line), "on both sides of it");
    rig.editor.up(1);
}

// --- A long time -----------------------------------------------------------------------------------------------------

// Fingers that do anything, on phones that are turned. The layouts are kept as the editor should have them.
void check_random_gestures(int steps, uint64_t seed) {
    Chance chance;
    chance.state ^= seed * 0x9E3779B97F4A7C15u;
    const TouchScreen screens[] = {kPhone, kUpright, kTablet, {1280, 720, 2, 0, 0, 0, 0}, {720, 1280, 2, 0, 40, 0, 30}, {640, 360, 1, 0, 0, 0, 0}, {2732, 2048, 2, 0, 0, 0, 0}};
    Rig rig(screens[seed % std::size(screens)]);
    rig.touch.use_shoulders(seed % 2 == 0);  // L and R are not always there
    Shift at[3] = {};
    bool is_down[3] = {};
    std::vector<TouchLayout> history;
    TouchLayout before;
    bool is_busy = false;
    int lines = 0, carried = 0;
    const auto keep = [&](const TouchLayout& one) {
        if (one == rig.layout()) return;
        history.push_back(one);
        if (history.size() > 100) history.erase(history.begin());
    };
    const auto follow = [&] {  // one that has ended goes into the history
        const bool busy = rig.editor.is_busy();
        if (is_busy && !busy) keep(before);
        if (!is_busy && busy) before = rig.layout();
        is_busy = busy;
    };
    for (int step = 0; step < steps; step++) {
        const TouchScreen& screen = rig.touch.screen();
        const float width = static_cast<float>(screen.width), height = static_cast<float>(screen.height);
        const int finger = static_cast<int>(chance.number(3)), what = static_cast<int>(chance.number(1000));
        const std::string name = "step " + std::to_string(step) + " of " + std::to_string(seed) + ", " + name_of(screen);
        if (what < 30) {
            if (!is_down[finger]) {
                const Shape& one = rig.shape(static_cast<int>(chance.number(Controls::kControls)));
                at[finger] = {middle_x(one) + chance.between(-0.6f, 0.6f) * one.width, middle_y(one) + chance.between(-0.6f, 0.6f) * one.height};
                const Shape handle = rig.editor.handle();
                if (rig.editor.picked() && chance.number(3) == 0) at[finger] = {middle_x(handle), middle_y(handle)};
                if (chance.number(8) == 0) at[finger] = {chance.between(0, width), chance.between(0, height)};
                const TouchLayout then = rig.layout();
                rig.editor.down(finger, at[finger].x, at[finger].y);
                check(rig.layout() == then || is_busy, name + ": a finger that comes changes nothing");
                is_down[finger] = true;
            } else {
                rig.editor.up(finger);
                is_down[finger] = false;
            }
        } else if (what < 990) {
            const float far = chance.number(20) == 0 ? 400 * screen.density : 6 * screen.density;
            at[finger].x += chance.between(-far, far);
            at[finger].y += chance.between(-far, far);
            if (is_down[finger]) rig.editor.move(finger, at[finger].x, at[finger].y);
        } else if (what < 994) {
            if (is_busy) keep(before);  // that ends as if the finger had left
            rig.editor.undo();
            if (!history.empty()) {
                check(rig.layout() == history.back(), name + ": what was before comes back");
                history.pop_back();
            }
            is_busy = false;
        } else if (what < 996) {
            rig.editor.release_all();
            follow();
            const TouchLayout then = rig.layout();
            rig.editor.swap_sides();
            keep(then);
        } else if (what < 997) {
            rig.editor.release_all();
            follow();
            const TouchLayout then = rig.layout();
            rig.editor.reset();
            check(rig.layout().is_usual() && !rig.touch.is_own(), name + ": everything is as always");
            keep(then);
        } else if (what < 998 && !is_busy) {
            rig.touch.choose({chance.number(2) == 0, chance.between(0.8f, 1.5f), 0.5f});
        } else if (chance.number(10) == 0) {
            const TouchScreen& next = screens[chance.number(static_cast<uint32_t>(std::size(screens)))];
            if (next.width == screen.width && next.height == screen.height) continue;
            const bool is_turned = (next.width <= next.height) != rig.touch.upright();
            rig.touch.set_screen(next);
            rig.editor.follow_window();
            follow();
            if (is_turned) history.clear();
            check(!rig.editor.is_carried() && !rig.editor.picked(), name + ": nothing is picked in another window");
        }
        follow();
        if (rig.editor.picked() && !rig.editor.is_busy() && !shows_handle(rig)) check(false, name + ": its handle is cut off");
        lines += static_cast<int>(rig.editor.lines().size());
        carried += rig.editor.is_carried();
        for (const TouchEditor::Line& line : rig.editor.lines()) {
            const Shape box = rig.editor.around();
            const auto words = [](float a, float b, float c, float d) { return " " + std::to_string(a) + " " + std::to_string(b) + " " + std::to_string(c) + " " + std::to_string(d); };
            check(is_true(rig, line) && is_clear(rig, line), name + ": a line that is not true or goes over a button" + words(line.x, line.y, line.end_x, line.end_y) + ", box" + words(box.x, box.y, box.x + box.width, box.y + box.height) + " " + std::to_string(rig.editor.picked()));
        }
        check_places(rig.touch, name);
        const Controls::Held held = rig.touch.take();
        check(!held.now && !held.begun, name + ": nothing is pressed");
        check(rig.editor.can_undo() == !history.empty(), name + ": there is something to take back");
        if (failures > 20) return;
    }
    check(lines > steps / 200 && carried > steps / 10, "fingers have carried something: " + std::to_string(carried) + ", lines: " + std::to_string(lines));
}

}  // namespace

int main(int count, char** words) {
    const int times = count > 1 ? std::atoi(words[1]) : 1;
    check_text();
    check_windows(6 * times);
    check_corners();
    check_picking();
    check_carrying();
    check_sizes();
    check_handle();
    check_sides();
    check_lines();
    for (uint64_t seed = 0; seed < 7u * static_cast<unsigned>(times); seed++) check_random_gestures(20000, seed);
    return result();
}
