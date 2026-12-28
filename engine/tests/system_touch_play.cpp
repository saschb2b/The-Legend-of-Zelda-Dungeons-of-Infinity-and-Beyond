// Tries the buttons on the touch screen while the game is played, as the player wants them: every size on many screens, fingers that come down beside a button,
// the corner in which a thumb steers wherever it lands, the D-pad that gives way and the stick. How they are on a page tries system_touch_controls.cpp, and
// here is what differs there: across they go back to their usual places, and upright they stay.
#include <algorithm>
#include <cmath>
#include <vector>

#include "system/touch_controls.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using Controls = TouchControls;
using Control = Controls::Control;
constexpr const char* kNames[] = {"A", "B", "X", "Y", "L", "R", "PAUSE", "BAG", "STATUS", "D-pad"};
constexpr uint32_t kBits[] = {1u << 1, 1u << 0, 1u << 2, 1u << 3, 1u << 4, 1u << 5, 1u << 8, 1u << 9, 1u << 11};
constexpr uint32_t kUp = Controls::kUp, kDown = Controls::kDown, kLeft = Controls::kLeft, kRight = Controls::kRight;
constexpr uint32_t kAround[] = {kRight, kRight | kDown, kDown, kDown | kLeft, kLeft, kLeft | kUp, kUp, kUp | kRight};
constexpr double kPi = 3.14159265358979323846;
constexpr float kMillimetre = 160 / 25.4f * 3;  // pixels of these phones

const TouchScreen kPhone{2400, 1080, 3, 90, 0, 90, 63}, kUpright{1080, 2400, 3, 0, 90, 0, 63};

struct Place {
    float x = 0, y = 0;
};
Place middle_of(const Controls::Shape& shape) { return {shape.x + shape.width / 2, shape.y + shape.height / 2}; }
Place beside(const Place& place, double degrees, double way) {  // 0 degrees is right, 90 is down
    return {place.x + static_cast<float>(way * std::cos(degrees * kPi / 180)), place.y + static_cast<float>(way * std::sin(degrees * kPi / 180))};
}

struct Chance {
    uint64_t state = 88172645463325252u;
    uint32_t number(uint32_t below) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return static_cast<uint32_t>(state >> 32) % below;
    }
    double between(double low, double high) { return low + (high - low) * number(1000001) / 1e6; }
};

struct Rig {
    Controls touch;
    Controls::Use use;
    double time = 0;

    explicit Rig(const Controls::Choice& choice = {}, Controls::Use the_use = Controls::kPlay, const TouchScreen& screen = kPhone) : use(the_use) {
        touch.set_screen(screen);
        touch.show();
        touch.choose(choice);
        draw();
    }
    const std::vector<Controls::Piece>& draw(double seconds = 0) {
        time += seconds;
        touch.set_use(use);
        if (use == Controls::kMessage) for (const Control control : {Controls::kX, Controls::kY, Controls::kL, Controls::kR}) touch.set_aside(control);
        return touch.pieces(time);
    }
    const Controls::Shape& shape(int control) const { return touch.shape(static_cast<Control>(control)); }
    Place middle(int control) const { return middle_of(shape(control)); }
    bool down(int64_t finger, const Place& place) { return touch.down(finger, place.x, place.y); }
    bool move(int64_t finger, const Place& place) { return touch.move(finger, place.x, place.y); }
    uint32_t held() { return touch.take().now; }
    uint32_t tap(const Place& place) {  // what it presses
        down(9, place);
        const uint32_t now = held();
        touch.up(9);
        touch.take();
        return now;
    }
    uint32_t whole_tap(const Place& place, int steps = 5) {  // also what it presses when it leaves
        down(9, place);
        uint32_t any = 0;
        for (int i = 0; i < steps; i++) any |= touch.take().begun;
        touch.up(9);
        const Controls::Held last = touch.take();
        check(last.now == 0 && touch.take().begun == 0, "nothing is held after a tap, and it counts once");
        return any | last.begun;
    }
};

// --- Sizes -----------------------------------------------------------------------------------------------------------

std::string name_of(const TouchScreen& screen, float size) {
    std::string name = std::to_string(screen.width) + " x " + std::to_string(screen.height) + " at " + std::to_string(screen.density);
    for (const int edge : {screen.left, screen.top, screen.right, screen.bottom}) name += " " + std::to_string(edge);
    return name + ", size " + std::to_string(static_cast<int>(std::lround(100 * size)));
}

// How large everything is, compared to 100 %: the D-pad, A to Y, L and R.
struct Grown {
    float pad = 0, round = 0, shoulder = 0;
};

Grown check_size(const TouchScreen& screen, float size) {
    const std::string name = name_of(screen, size);
    Rig usual({}, Controls::kPage, screen), rig({false, size, 0.5f}, Controls::kPlay, screen);
    const float left = static_cast<float>(screen.left) - 0.02f, right = static_cast<float>(screen.width - screen.right) + 0.02f;
    const float top = static_cast<float>(screen.top) - 0.02f, bottom = static_cast<float>(screen.height - screen.bottom) + 0.02f;
    for (int i = 0; i < Controls::kControls; i++) {
        const Controls::Shape &one = rig.shape(i), &before = usual.shape(i);
        const std::string what = name + ": " + kNames[i];
        check(one.x >= left && one.y >= top && one.x + one.width <= right && one.y + one.height <= bottom, what + " lies in the safe part");
        for (int j = 0; j < i; j++) check(!one.touches(rig.shape(j)), what + " and " + kNames[j] + " are apart");
        const float finger = 44 * screen.density;
        check(one.width >= std::min(finger, before.width) - 0.02f && one.height >= std::min(finger, before.height) - 0.02f, what + " is large enough for a finger");
        const bool grows = i < Controls::kSelect || i == Controls::kPad, moves = grows || (rig.touch.upright() && i != Controls::kStatus);
        if (!grows || size == 1) check(one.width == before.width && one.height == before.height, what + " is as large as always");
        if (!moves || size <= 1) check(std::fabs(middle_of(one).y - middle_of(before).y) < (grows ? 1e9f : 0.02f), what + " is where it always is");
        if (size == 1) check(one.x == before.x && one.y == before.y, what + " is where it always is");
        if (size > 1) check(one.width >= before.width && one.height >= before.height, what + " does not get smaller");
        if (rig.touch.upright()) check(one.y >= static_cast<float>(rig.touch.game().y + rig.touch.game().height), what + " is below the game");
    }
    // A page has them as always, whatever somebody has chosen. In an upright window it ends above them, and they stay as they are.
    Rig play({false, size, 0.5f}, Controls::kPlay, screen);
    rig.use = Controls::kPage;
    rig.draw();
    for (int i = 0; i < Controls::kControls; i++) {
        const Controls::Shape &one = rig.shape(i), &before = rig.touch.upright() ? play.shape(i) : usual.shape(i);
        check(one.same(before), name + ": " + kNames[i] + " on a page");
        if (rig.touch.upright()) check(one.y >= usual.shape(Controls::kL).y - 0.02f, name + ": " + kNames[i] + " takes nothing from a page");
    }
    // Beside a message what the thumbs rest on stays where it is, and is not larger than usual.
    rig.use = Controls::kMessage;
    rig.draw();
    for (int i = 0; i < Controls::kControls; i++) {
        const Controls::Shape &one = rig.shape(i), &before = play.shape(i);
        const std::string what = name + ": " + kNames[i] + " during a message";
        const Place now = middle_of(one), then = middle_of(before);
        check(std::hypot(now.x - then.x, now.y - then.y) < 0.02f, what + " keeps its middle");
        const bool shrinks = i <= Controls::kY || i == Controls::kPad;
        check(std::fabs(one.width - (shrinks ? std::min(before.width, usual.shape(i).width) : before.width)) < 0.02f, what + " has the usual size, or less");
        check(rig.touch.shape(static_cast<Control>(i), Controls::kPlay).same(before), what + " and how it is in the game");
    }
    rig.use = Controls::kPlay;
    rig.draw();
    return {rig.shape(Controls::kPad).width / usual.shape(Controls::kPad).width, rig.shape(Controls::kA).width / usual.shape(Controls::kA).width,
            rig.shape(Controls::kL).width / usual.shape(Controls::kL).width};
}

void check_sizes() {
    constexpr int kSizes[][2] = {{640, 360},   {640, 480},   {720, 480},   {854, 480},   {960, 540},   {1024, 768},  {1280, 720},  {1280, 800}, {1600, 720},
                                 {1920, 1080}, {2048, 1536}, {2160, 1080}, {2388, 1668}, {2400, 1080}, {2532, 1170}, {2796, 1290}, {2732, 2048}};
    for (const auto& [wide, high] : kSizes) {
        for (const float density : {1.0f, 1.5f, 2.0f, 2.625f, 3.0f, 4.0f}) {
            const int notch = static_cast<int>(40 * density), bar = static_cast<int>(21 * density);
            const TouchScreen screens[] = {{wide, high, density, 0, 0, 0, 0},     {wide, high, density, notch, 0, 0, 0}, {wide, high, density, notch, 0, notch, bar},
                                           {high, wide, density, 0, 0, 0, 0},     {high, wide, density, 0, notch, 0, bar}};
            for (const TouchScreen& screen : screens) {
                Grown before;
                for (int size = 80; size <= 150; size += 5) {
                    const Grown now = check_size(screen, static_cast<float>(size) / 100);
                    const bool grows = now.pad > before.pad - 0.021f && now.round > before.round - 0.021f && now.shoulder > before.shoulder - 0.021f;
                    check(grows, name_of(screen, static_cast<float>(size) / 100) + ": nothing gets smaller than with a smaller number");
                    before = now;
                }
            }
        }
    }
    const Grown across = check_size(kPhone, 1.5f), upright = check_size(kUpright, 1.5f), tablet = check_size({2048, 1536, 2}, 1.5f);
    check(across.pad > 1.48f && across.round > 1.48f && across.shoulder > 1.48f, "a phone held across has room for 150 %");
    check(tablet.pad > 1.48f && tablet.round > 1.48f && tablet.shoulder > 1.48f, "so has a tablet");
    check(upright.pad > 1.3f && upright.round > 1.3f && upright.shoulder > 1.3f, "held upright, they pass each other: " + std::to_string(upright.pad));
    const Grown small = check_size(kPhone, 0.8f);
    check(small.pad < 0.82f && small.round < 0.86f, "80 % is less");
}

// As long as nobody has chosen a size, that depends on the window: only an upright phone has larger ones.
void check_size_of_window() {
    const struct {
        TouchScreen screen;
        float size;
    } windows[] = {{kPhone, 1}, {kUpright, 1.3f}, {{1179, 2556, 3, 0, 177, 0, 102}, 1.3f}, {{720, 1280, 2}, 1.3f}, {{360, 640, 1}, 1.3f},
                   {{1536, 2048, 2}, 1}, {{800, 1280, 1.33f}, 1}, {{2048, 1536, 2}, 1}, {{640, 480, 1}, 1}};
    for (const bool stick : {false, true}) {
        Rig turned({stick, 0, 0.5f}, Controls::kPlay, kPhone);
        for (const auto& [screen, size] : windows) {
            const std::string name = name_of(screen, size);
            Rig own({stick, 0, 0.5f}, Controls::kPlay, screen), chosen({stick, size, 0.5f}, Controls::kPlay, screen), other({stick, 0.9f, 0.5f}, Controls::kPlay, screen);
            turned.touch.set_screen(screen);
            turned.draw();
            check(own.touch.size() == size && turned.touch.size() == size, name + ": the size of this window");
            check(other.touch.size() == 0.9f, name + ": but whoever has chosen one has that");
            for (int i = 0; i < Controls::kControls; i++) check(own.shape(i).same(chosen.shape(i)) && turned.shape(i).same(chosen.shape(i)), name + ": " + kNames[i]);
        }
    }
}

// --- Beside a button -------------------------------------------------------------------------------------------------

void check_near() {
    for (const TouchScreen& screen : {kPhone, kUpright}) {
        for (const float size : {0.8f, 1.0f, 1.5f}) {
            Rig play({false, size, 0.5f}, Controls::kPlay, screen), message({false, size, 0.5f}, Controls::kMessage, screen);
            for (int control = 0; control < Controls::kPad; control++) {
                const Controls::Shape& shape = play.shape(control);
                const std::string name = std::string(kNames[control]) + (screen.width > screen.height ? ", across, " : ", upright, ") + std::to_string(size);
                const float side = std::min(shape.width, shape.height), reach = side * (control < Controls::kSelect ? 0.4f : 0.333f);
                const bool is_away = control >= Controls::kX && control <= Controls::kR;  // during a message
                for (int degrees = 0; degrees < 360; degrees += 5) {
                    // From its middle outwards until it is so far from its edge.
                    const auto from = [&](const Controls::Shape& one, float away) {
                        float way = 0;
                        for (float step = 1024; step > 0.01f; step /= 2) {
                            const Place there = beside(middle_of(one), degrees, way + step);
                            if (one.away(there.x, there.y) < away) way += step;
                        }
                        return beside(middle_of(one), degrees, way);
                    };
                    const auto at = [&](float away) { return from(shape, away); };
                    const auto is_nearest = [&](const Place& place) {
                        for (int other = 0; other < Controls::kControls; other++) {
                            if (other != control && play.shape(other).away(place.x, place.y) < shape.away(place.x, place.y) + 0.1f) return false;
                        }
                        return true;
                    };
                    const Place near = at(reach - 1), far = at(reach + 1), inside = at(-1);
                    check_same(play.tap(inside), kBits[control], name + ": just inside of its edge");
                    check_same(message.tap(from(message.shape(control), -1)), is_away ? 0 : kBits[control], name + ": the same with a message, if it is there");
                    if (is_nearest(far)) check(play.tap(far) != kBits[control], name + ": that is too far, " + std::to_string(degrees) + " degrees");
                    if (!is_nearest(near)) continue;
                    check_same(play.tap(near), kBits[control], name + ": a near miss, " + std::to_string(degrees) + " degrees");
                    check(!message.down(1, near) && message.touch.take().beside, name + ": it belongs to the message");
                    message.touch.up(1);
                }
            }
        }
    }

    Rig rig;
    const Place a = rig.middle(Controls::kA);
    const Controls::Shape& shape = rig.shape(Controls::kA);
    check_same(rig.tap({a.x + shape.width / 2 + 3 * kMillimetre, a.y}), kBits[Controls::kA], "three millimetres beside A");
    check(!rig.down(1, {a.x - 5 * shape.width, a.y}) && rig.touch.take().beside, "a finger in the middle of the picture means none of them");
    rig.touch.up(1);
    rig.use = Controls::kPage;
    rig.draw();
    check(!rig.down(1, {a.x + shape.width / 2 + 5, a.y}) && rig.touch.take().beside, "on a page a finger beside A belongs to the page");

    // What is set aside takes nothing, and neither does the corner without its D-pad.
    rig.use = Controls::kPlay;
    for (int i = 0; i < 2; i++) {
        for (int control = 0; control < Controls::kControls; control++) rig.touch.set_aside(static_cast<Control>(control));
        rig.draw(1);
    }
    for (int x = 10; x < kPhone.width; x += 30) {
        for (int y = 10; y < kPhone.height; y += 30) {
            check(!rig.down(1, {static_cast<float>(x), static_cast<float>(y)}), "buttons that are set aside hear nothing");
            rig.touch.up(1);
        }
    }
}

// A finger that slides from one to the other.
void check_slide() {
    constexpr int kPairs[][2] = {{Controls::kA, Controls::kB}, {Controls::kB, Controls::kX}, {Controls::kX, Controls::kY}, {Controls::kY, Controls::kA}};
    Rig rig;
    for (const auto& [one, other] : kPairs) {
        const Place from = rig.middle(one), to = rig.middle(other);
        const std::string name = std::string(kNames[one]) + " to " + kNames[other];
        const auto at = [&](float part) { return Place{from.x + part * (to.x - from.x), from.y + part * (to.y - from.y)}; };
        rig.down(1, from);
        float changed = -1, back = -1;
        for (int i = 0; i <= 1000; i++) {
            rig.move(1, at(static_cast<float>(i) / 1000));
            const uint32_t held = rig.held();
            check(held == kBits[one] || held == kBits[other], name + ": something is held all the way");
            if (held == kBits[other] && changed < 0) changed = static_cast<float>(i) / 1000;
            check(held == kBits[changed < 0 ? one : other], name + ": it changes once");
        }
        for (int i = 1000; i >= 0; i--) {
            rig.move(1, at(static_cast<float>(i) / 1000));
            if (rig.held() == kBits[one] && back < 0) back = static_cast<float>(i) / 1000;
        }
        check(changed > 0.5f && changed < 0.54f && back < 0.5f && back > 0.46f, name + ": in the middle, with a little to hold on to: " + std::to_string(changed) + " " + std::to_string(back));
        // One that trembles there changes nothing.
        rig.move(1, from);
        rig.move(1, at(0.5f));
        rig.touch.take();
        for (int i = 0; i < 100; i++) {
            rig.move(1, at(i % 2 ? 0.51f : 0.49f));
            const Controls::Held held = rig.touch.take();
            check(held.now == kBits[one] && held.begun == 0, name + ": no flicker");
        }
        rig.touch.up(1);
        check(rig.held() == 0, name + ": it leaves");
    }
    // Something that opens has to be met. So nobody opens the bag who only slides off a button.
    const Controls::Shape& bag = rig.shape(Controls::kStart);
    rig.down(1, rig.middle(Controls::kB));
    rig.touch.take();
    rig.move(1, {bag.x + bag.width + 6, bag.y + bag.height / 2});
    check(rig.held() == 0, "beside BAG a finger that slides presses nothing");
    rig.move(1, {bag.x + bag.width - 6, bag.y + bag.height / 2});
    check_same(rig.held(), kBits[Controls::kStart], "on it it does");
    rig.touch.release_all();

    // A message comes while a finger lies beside A. It goes on holding that.
    const Controls::Shape& a = rig.shape(Controls::kA);
    const Place near = {a.x + a.width + 12, a.y + a.height / 2};
    rig.down(1, near);
    rig.touch.take();
    rig.use = Controls::kMessage;
    rig.draw();
    rig.move(1, {near.x + 1, near.y});
    check_same(rig.held(), kBits[Controls::kA], "what a finger holds beside A it holds until it leaves");
    rig.touch.up(1);
    check(!rig.down(1, near) && rig.held() == 0, "the next one belongs to the message");
}

// Pages have them in the usual size, so they move away from under the fingers.
void check_pages() {
    for (const float size : {0.8f, 1.5f}) {
        Rig rig({false, size, 0.5f});
        for (int control = 0; control < Controls::kPad; control++) {
            const std::string name = std::string(kNames[control]) + " at " + std::to_string(size);
            rig.use = Controls::kPlay;
            rig.draw(1);
            const Place place = rig.middle(control);
            rig.down(1, place);
            check_same(rig.held(), kBits[control], name + " opens a page");
            rig.use = Controls::kPage;
            rig.draw(0.016);
            for (int i = 0; i < 40; i++) {
                rig.move(1, beside(place, 9 * i, 4 * i));
                const Controls::Held held = rig.touch.take();
                check(held.now == kBits[control] && held.begun == 0, name + ": the finger goes on holding it, and presses nothing that comes below it");
            }
            rig.touch.up(1);
            check(rig.held() == 0, name + ": until it leaves");
        }
    }
    // A page that shows them as they are in the game has them there and as clear, but no near misses, and nobody steers from beside the D-pad.
    Rig play({true, 1.5f, 1}), shows({true, 1.5f, 1}, Controls::kShow);
    for (int i = 0; i < Controls::kControls; i++) check(shows.shape(i).same(play.shape(i)), std::string(kNames[i]) + " as in the game");
    const Controls::Shape& a = play.shape(Controls::kA);
    const Place near = {a.x + a.width + 5, a.y + a.height / 2}, corner = beside(play.middle(Controls::kPad), -80, 0.62 * play.shape(Controls::kPad).width);
    check(!shows.down(1, near) && !shows.down(2, corner), "what comes beside them belongs to the page");
    check(play.down(1, near) && play.down(2, corner), "and not in the game");
    play.touch.release_all();
    shows.touch.release_all();
    for (const Controls::Piece& piece : shows.draw(1)) check(piece.opacity > 0.6f, "they are as clear as in the game");

    // Whoever makes them larger with the D-pad itself taps on one place, or stays there, and the D-pad grows away from it. That goes on being the same way. A
    // thumb that goes to another place means what it sees there.
    for (const TouchScreen& screen : {kPhone, TouchScreen{2048, 1536, 2}, TouchScreen{1280, 720, 2}}) {
        for (const bool stick : {false, true}) {
            Rig rig({stick, 0.8f, 0.5f}, Controls::kPage, screen);
            const Place middle = rig.middle(Controls::kPad);
            const float arm = rig.shape(Controls::kPad).width / 3;
            for (int size = 80; size <= 150; size += 5) {
                const std::string name = std::string(stick ? "the stick" : "the D-pad") + " while it gets as large as " + std::to_string(size);
                rig.touch.choose({stick, static_cast<float>(size) / 100, 0.5f});
                for (int way = 0; way < 8; way++) {
                    const Place place = beside(middle, 45 * way, arm);
                    rig.use = Controls::kPage;
                    rig.draw(1);
                    check_same(rig.tap(place), kAround[way], name + ", on the page");
                    rig.down(1, place);
                    rig.use = Controls::kShow;
                    rig.draw(1);
                    check_same(rig.held(), kAround[way], name + ": a thumb that stays");
                    rig.touch.up(1);
                    for (int i = 0; i < 8; i++) {
                        const Place about = beside(place, 45 * i, 0.12 * arm * 3);
                        rig.tap(place);
                        check(rig.touch.down(1, about.x, about.y) && (rig.held() & kAround[way]) != 0, name + ": one that taps about there");
                        rig.touch.up(1);
                    }
                    check_same(rig.tap(place), kAround[way], name + ": one that taps");
                    for (int other = 0; other < 8; other++) {
                        const Place seen = beside(rig.middle(Controls::kPad), 45 * other, rig.shape(Controls::kPad).width / 3);
                        if (std::hypot(seen.x - place.x, seen.y - place.y) < 0.26 * 3 * arm) continue;
                        check_same(rig.tap(seen), kAround[other], name + ": one that goes to another way of it");
                        rig.use = Controls::kPage;
                        rig.draw(1);
                        rig.tap(place);
                        rig.use = Controls::kShow;
                        rig.draw(1);
                    }
                }
            }
        }
    }

    // With 100 % nothing moves, and a finger may slide on.
    Rig rig;
    rig.down(1, rig.middle(Controls::kA));
    rig.use = Controls::kPage;
    rig.draw();
    rig.move(1, rig.middle(Controls::kB));
    check_same(rig.held(), kBits[Controls::kB], "a finger slides on");
}

// The smallest phones, the largest, one that folds and a tablet.
const TouchScreen kUprightWindows[] = {{640, 1136, 2, 0, 40, 0, 0}, {360, 640, 1}, {720, 1280, 2}, kUpright,
                                       {1440, 3200, 3.5f, 0, 120, 0, 84}, {1320, 2868, 3, 0, 186, 0, 102}, {1840, 2208, 2.625f}, {1536, 2048, 2}};

// Held upright a page ends above them. So nothing changes for the thumbs when it opens: what a finger has pressed in the game it presses on the page as well, from
// L and R downwards, and above that it belongs to the page.
void check_upright_pages() {
    for (const TouchScreen& screen : kUprightWindows) {
        for (const float size : {0.0f, 0.8f, 1.0f, 1.5f}) {
            for (const bool stick : {false, true}) {
                for (const Controls::Use use : {Controls::kPage, Controls::kShow}) {
                    const std::string name = name_of(screen, size) + (stick ? ", stick" : ", D-pad") + (use == Controls::kPage ? ", a page" : ", a page that shows them");
                    Rig play({stick, size, 0.5f}, Controls::kPlay, screen), page({stick, size, 0.5f}, use, screen);
                    for (int i = 0; i < Controls::kControls; i++) check(page.shape(i).same(play.shape(i)), name + ": " + kNames[i] + " stays");
                    const float top = play.shape(Controls::kL).y, wide = play.shape(Controls::kPad).width, across = static_cast<float>(screen.width) / 29;
                    int steers = 0;
                    for (Place at{3, 3}; at.y < static_cast<float>(screen.height); at.y += across) {
                        for (at.x = 3; at.x < static_cast<float>(screen.width); at.x += across) {
                            const bool taken = play.down(1, at), page_takes = page.down(1, at);
                            check(page_takes == (taken && at.y >= top), name + ": who gets the finger");
                            const uint32_t now = page.held();
                            check(now == (at.y >= top ? play.held() : 0), name + ": it presses the same");
                            if (page_takes && stick && now == 0) {  // it lies on the stick, wherever that is
                                for (Rig* rig : {&play, &page}) rig->move(1, beside(at, 90, 0.2 * wide));
                                check(play.held() == kDown && page.held() == kDown, name + ": a push down is a push down");
                                steers++;
                            }
                            play.touch.release_all();
                            page.touch.release_all();
                        }
                    }
                    check(!stick || steers > 60, name + ": half of the window steers: " + std::to_string(steers));

                    // Whatever has opened it closes it, also with a tap a little beside it, and whatever the thumb has tapped on before.
                    for (int control = 0; control < Controls::kPad; control++) {
                        for (int way = 0; way < 8; way++) {
                            for (const double far : {0.45, 0.55}) {
                                const Controls::Shape& shape = play.shape(control);
                                const Place edge = beside({}, 45 * way, far), middle = middle_of(shape);
                                const Place place = {middle.x + shape.width * edge.x, std::max(top, middle.y + shape.height * edge.y)};
                                const uint32_t first = play.tap(place), second = page.tap(place);
                                check(first == second, name + ": the same place beside " + kNames[control] + " again");
                                check(first != 0 || (stick && far > 0.5), name + ": the first tap beside " + kNames[control]);  // there the stick may be nearer
                                if (shape.contains(place.x, place.y)) check_same(second, kBits[control], name + ": one on " + kNames[control]);
                            }
                        }
                    }
                }
            }
        }
    }

    // The thumb that lies there steers on as if nothing had opened, and so does the finger that has opened it.
    Chance chance;
    for (const bool stick : {false, true}) {
        const std::string name = stick ? "a thumb on the stick" : "a thumb on the D-pad";
        Rig play({stick, 0, 0.5f}, Controls::kPlay, kUpright), both({stick, 0, 0.5f}, Controls::kPlay, kUpright);
        const Place home = play.middle(Controls::kPad), bag = play.middle(Controls::kStart);
        const float wide = play.shape(Controls::kPad).width;
        const auto each = [&](const auto& what) { what(play), what(both); };
        each([&](Rig& rig) {  // somebody who knows it
            rig.down(1, home);
            rig.move(1, beside(home, 0, 0.2 * wide));
            rig.touch.take();
            rig.touch.up(1);
            rig.touch.take();
        });
        int pressed = 0;
        for (int thumb = 0; thumb < 3000; thumb++) {
            const Place start = beside(home, chance.between(0, 360), chance.between(0, 0.7 * wide));
            each([&](Rig& rig) { rig.use = Controls::kPlay, rig.draw(), rig.down(1, start); });
            Place at = start;
            for (int step = 0; step < 40; step++) {
                if (step == 10) each([&](Rig& rig) { rig.down(2, bag); });
                if (step == 11) both.use = Controls::kPage;
                if (step == 11) both.draw(1 / 60.0);
                if (step == 14) each([&](Rig& rig) { rig.touch.up(2); });
                if (chance.number(3) == 0) at = beside(at, chance.between(0, 360), chance.between(0, 0.2 * wide));
                each([&](Rig& rig) { rig.move(1, at); });
                const Controls::Held one = play.touch.take(), other = both.touch.take();
                check(one.now == other.now && one.begun == other.begun, name + " goes on");
                pressed += one.now != 0;
            }
            each([&](Rig& rig) { rig.touch.up(1); });
            check(play.touch.take().begun == both.touch.take().begun, name + " leaves");
        }
        check(pressed > 60000, name + " steers: " + std::to_string(pressed));
    }
}

// On an upright page the stick is wherever the thumb comes down, and its ring is a D-pad for whoever does not push it.
void check_upright_ring() {
    for (const float size : {0.8f, 1.3f, 1.5f}) {
        for (int way = 0; way < 8; way++) {
            const std::string name = "the ring on an upright page, way " + std::to_string(way) + ", size " + std::to_string(size);
            Rig rig({true, size, 0.5f}, Controls::kPage, kUpright);
            const Place home = rig.middle(Controls::kPad);
            const float wide = rig.shape(Controls::kPad).width, ring = 0.38f * wide;
            for (int time = 0; time < 2; time++) {
                for (const float far : {0.6f, 1.0f, 1.4f}) {
                    const Place place = beside(home, 45 * way, far * ring);
                    const bool is_stick = rig.down(1, place) && rig.held() == 0;  // a large one ends beside another button, or in the right half
                    rig.touch.release_all();
                    check(is_stick || far > 1, name + ": it lies there");
                    if (is_stick) check_same(rig.whole_tap(place), kAround[way], name + ": a tap on it is a step");
                }
                for (const float far : {0.0f, 0.3f, 1.7f}) {
                    const Place place = beside(home, 45 * way, far * ring);
                    if (rig.tap(place) == 0) check_same(rig.whole_tap(place), 0u, name + ": one in the middle or beside it is none");
                }
                // Who waits goes on.
                const Place on = beside(home, 45 * way, ring);
                rig.down(1, on);
                for (int i = 0; i < 8; i++) check(rig.held() == 0, name + ": a thumb lies there");
                rig.touch.take();
                for (int i = 0; i < 30; i++) check_same(rig.held(), kAround[way], name + ": and goes that way after a moment");
                rig.touch.up(1);
                check(rig.touch.take().now == 0 && rig.touch.take().begun == 0, name + ": it leaves");

                // Who pushes from there goes only where the thumb goes.
                for (int push = 0; push < 8; push++) {
                    rig.down(1, on);
                    uint32_t any = 0;
                    for (int i = 1; i <= 30; i++) {
                        rig.move(1, beside(on, 45 * push, std::min(0.03 * i, 0.25) * wide));
                        any |= rig.touch.take().begun;
                    }
                    rig.move(1, on);
                    for (int i = 0; i < 30; i++) any |= rig.touch.take().begun;
                    rig.touch.up(1);
                    any |= rig.touch.take().begun;
                    check_same(any, kAround[push], name + ": a push goes only to " + std::to_string(push));
                }

                // Nobody who knows it and rests on it in the game does anything on a page that opens, nor in the game once the page has closed.
                rig.use = Controls::kPlay;
                rig.draw(1);
                rig.down(1, home);
                rig.move(1, beside(home, 0, 0.2 * wide));
                check_same(rig.held(), kRight, name + ": he has pushed it in the game");
                rig.touch.up(1);
                for (const Controls::Use from : {Controls::kPlay, Controls::kPage}) {
                    rig.use = from;
                    rig.draw(1);
                    rig.down(1, on);
                    for (int i = 0; i < 4; i++) check(rig.held() == 0, name + ": it comes down");
                    rig.use = from == Controls::kPlay ? Controls::kPage : Controls::kPlay;
                    rig.draw(1);
                    for (int i = 0; i < 40; i++) check(rig.held() == 0, name + ": and rests, whatever opens");
                    rig.touch.up(1);
                    const Controls::Held last = rig.touch.take();
                    check(last.now == 0 && last.begun == 0, name + ": until it leaves");
                }
                rig.use = Controls::kPage;
                rig.draw(1);
            }
        }
    }
}

// Whoever makes them larger with the D-pad or the stick itself taps on one place, or stays there, while both grow away from it.
void check_upright_size() {
    for (const TouchScreen& screen : kUprightWindows) {
        for (const bool stick : {false, true}) {
            for (int way = 0; way < 8; way++) {
                for (const bool stays : {false, true}) {
                    Rig rig({stick, 0.8f, 0.5f}, Controls::kPage, screen);
                    const Place place = beside(rig.middle(Controls::kPad), 45 * way, rig.shape(Controls::kPad).width / 3);
                    const std::string name = name_of(screen, 0.8f) + (stick ? ", stick" : ", D-pad") + ", way " + std::to_string(way);
                    check_same(rig.whole_tap(place), kAround[way], name + ": the first tap");
                    rig.use = Controls::kShow;
                    rig.draw(1);
                    if (stays) rig.down(1, place);
                    for (int i = 0; stays && i < 10; i++) rig.touch.take();
                    for (int size = 85; size <= 150; size += 5) {
                        rig.touch.choose({stick, static_cast<float>(size) / 100, 0.5f});
                        rig.draw(1);
                        const std::string there = name + " at " + std::to_string(size);
                        if (stays) {
                            const Controls::Held held = rig.touch.take();
                            check(held.now == kAround[way] && held.begun == 0, there + ": a thumb that stays");
                            continue;
                        }
                        for (const Controls::Use use : {Controls::kPage, Controls::kShow}) {  // the page itself comes back after a moment
                            rig.use = use;
                            rig.draw(1);
                            bool lies_there = false;  // another button has come so far, and everybody sees it
                            for (int i = 0; i < Controls::kPad; i++) lies_there |= rig.shape(i).away(place.x, place.y) < 0.15f * 44 * screen.density;
                            if (use == Controls::kPage && lies_there) continue;
                            for (int i = 0; i < 4; i++) check_same(rig.whole_tap(beside(place, 90 * i, 0.1 * 44 * screen.density)), kAround[way], there + ": a tap about there");
                            check_same(rig.whole_tap(place), kAround[way], there + ": a tap");
                        }
                    }
                }
            }
        }
    }
}

// A message has no use for X, Y, L and R, and leaves D-pad, A and B at their places.
void check_messages() {
    for (const float size : {0.8f, 1.0f, 1.5f}) {
        for (const bool stick : {false, true}) {
            const std::string name = std::string(stick ? "stick" : "D-pad") + " at " + std::to_string(size);
            Rig rig({stick, size, 0.5f});
            const auto go = [&](Controls::Use use) {
                rig.use = use;
                rig.draw(0.5);
                return rig.touch.take();
            };
            const Place pad = rig.middle(Controls::kPad);
            const float wide = rig.shape(Controls::kPad).width;

            // Whoever walks into somebody who has something to say walks on afterwards, wherever the thumb has come down.
            for (const Place& start : {beside(pad, 0, 0.1 * wide), beside(pad, -80, 0.62 * wide)}) {
                rig.down(1, start);
                rig.move(1, beside(start, 180, 0.5 * wide));
                check_same(rig.held() & (kLeft | kRight), kLeft, name + ": he goes to the left");
                Controls::Held held = go(Controls::kMessage);
                check((held.now & kLeft) && held.begun == 0, name + ": the message changes nothing");
                rig.move(1, beside(start, 180, 0.52 * wide));
                check(rig.held() & kLeft, name + ": nor does a thumb that moves meanwhile");
                held = go(Controls::kPlay);
                check((held.now & kLeft) && held.begun == 0, name + ": he goes on, without a new press");
                rig.move(1, beside(start, 0, 0.6 * wide));
                check_same(rig.held() & (kLeft | kRight), kRight, name + ": and turns");
                rig.touch.up(1);
                check(rig.held() == 0, name + ": he stands");
            }
            // Beside the D-pad a finger belongs to the message, as long as it stays.
            go(Controls::kMessage);
            check(!rig.down(1, beside(pad, -80, 0.62 * wide)) && rig.touch.take().beside, name + ": a finger beside it belongs to the message");
            check(go(Controls::kPlay).now == 0 && !rig.move(1, beside(pad, -80, 0.6 * wide)) && rig.held() == 0, name + ": afterwards, too");

            for (const int control : {Controls::kX, Controls::kY, Controls::kL, Controls::kR}) {
                const Place place = rig.middle(control);
                rig.down(1, place);
                check_same(rig.held(), kBits[control], name + ": " + kNames[control]);
                check(go(Controls::kMessage).now == 0, name + ": a message takes it away");
                check(!rig.down(2, place) && rig.touch.take().beside, name + ": where it was a finger belongs to the message");
                rig.move(1, {place.x + 1, place.y});
                check(rig.held() == 0 && go(Controls::kPlay).now == 0, name + ": it is back");
                for (int i = 0; i < 30; i++) {
                    rig.move(1, beside(place, 40 * i, 2 * i));
                    rig.move(2, beside(place, 40 * i, 2 * i));
                    const Controls::Held held = rig.touch.take();
                    check(held.now == 0 && held.begun == 0, name + ": fingers that were there press nothing");
                }
                rig.touch.up(1);
                rig.touch.up(2);
                check_same(rig.tap(place), kBits[control], name + ": the next one does");
            }

            // A opens the message, and lets it go on.
            const Place a = rig.middle(Controls::kA);
            const float reach = 0.6f * rig.shape(Controls::kA).width;
            rig.down(1, beside(a, 0, reach));  // a near miss
            check_same(rig.held(), kBits[Controls::kA], name + ": a finger beside A talks to somebody");
            Controls::Held held = go(Controls::kMessage);
            check(held.now == kBits[Controls::kA] && held.begun == 0, name + ": it goes on holding A");
            for (int i = 0; i < 20; i++) {
                rig.move(1, beside(a, 9 * i, reach));
                check(rig.touch.take().begun == 0, name + ": and does not press it again");
            }
            rig.touch.up(1);
            check(!rig.down(1, beside(a, 0, 0.51 * rig.shape(Controls::kA).width)), name + ": during the message only A is A");
            rig.touch.up(1);
            check_same(rig.tap(a), kBits[Controls::kA], name + ": it is where it was");
            rig.down(1, a);
            rig.touch.take();
            held = go(Controls::kPlay);
            check(held.now == kBits[Controls::kA] && held.begun == 0, name + ": who holds A when the message goes has not pressed it again");
            rig.touch.up(1);

            // One that slides away from A during the message does not press it when a near miss counts again.
            go(Controls::kMessage);
            rig.down(1, a);
            rig.move(1, beside(a, 0, 0.6 * rig.shape(Controls::kA).width));
            check(rig.held() == 0, name + ": it has left A");
            go(Controls::kPlay);
            rig.move(1, beside(a, 1, 0.6 * rig.shape(Controls::kA).width));
            check(rig.touch.take().begun == 0, name + ": and presses nothing until it has been lifted");
            rig.touch.up(1);
        }
    }
}

// --- The D-pad -------------------------------------------------------------------------------------------------------

void check_corner() {
    for (const TouchScreen& screen : {kPhone, kUpright, TouchScreen{2048, 1536, 2}}) {
        for (const float size : {0.8f, 1.0f, 1.5f}) {
            for (const bool stick : {false, true}) {
                Rig rig({stick, size, 0.5f}, Controls::kPlay, screen);
                const Controls::Shape &pad = rig.shape(Controls::kPad), &l = rig.shape(Controls::kL), &pause = rig.shape(Controls::kSelect);
                const Place middle = middle_of(pad);
                const bool upright = rig.touch.upright();
                const float end = std::max(pad.x + pad.width, upright ? static_cast<float>(screen.width) / 2 : pause.x);
                const std::string name = name_of(screen, size) + (stick ? ", stick" : ", D-pad");
                int steers = 0;
                for (int x = 3; x < screen.width; x += 17) {
                    for (int y = 3; y < screen.height; y += 17) {
                        const Place place = {static_cast<float>(x), static_cast<float>(y)};
                        const bool is_corner = place.y >= l.y + l.height && place.x < end, is_on = pad.contains(place.x, place.y);
                        const bool taken = rig.down(1, place);
                        const uint32_t now = rig.held();
                        const bool is_way = (now & ~Controls::kDirections) == 0;
                        rig.touch.up(1);
                        if (!is_corner && !is_on) {
                            check(is_way ? now == 0 : taken, name + ": nobody steers from there");
                            continue;
                        }
                        check(taken, name + ": every finger there belongs to the buttons");
                        if (!is_way || (stick && now == 0)) continue;  // one of the others is nearer, and the stick waits for a push
                        steers++;
                        const double turn = std::atan2(place.y - middle.y, place.x - middle.x) * 4 / kPi, border = std::fabs(turn - std::floor(turn) - 0.5);
                        if (std::hypot(place.x - middle.x, place.y - middle.y) < 0.1f * pad.width || border < 0.02) continue;
                        check_same(now, kAround[(static_cast<int>(std::lround(turn)) + 8) % 8], name + ": he goes to where the thumb lies");
                    }
                }
                check(stick || steers > 200, name + ": the corner steers");
            }
        }
    }

    // A palm at the edge does not disturb the thumb, whichever comes first.
    Rig rig;
    const Place middle = rig.middle(Controls::kPad), right = beside(middle, 0, 120), palm = {12, middle.y - 260};
    rig.down(1, right);
    check(!rig.down(2, palm) && rig.held() == kRight, "a palm beside a thumb that steers");
    rig.touch.release_all();
    check(rig.down(2, palm) && rig.held() != 0, "a palm alone looks like a thumb");
    rig.down(1, right);
    check_same(rig.held(), kRight, "but the thumb on the D-pad counts");
    rig.move(2, {palm.x + 1, palm.y});
    check_same(rig.held(), kRight, "and goes on counting");
    rig.touch.up(1);
    check(rig.held() == 0, "when it leaves, the palm does not take over");
    rig.touch.up(2);
    rig.down(1, beside(middle, 0, 120));
    rig.down(2, beside(middle, -90, 120));
    check_same(rig.held(), kUp | kRight, "two fingers on the D-pad press two directions");
    rig.touch.release_all();
}

// Whoever stays on the D-pad and goes on does not notice that anything gives way.
void check_unnoticed() {
    Rig play, page({}, Controls::kPage);
    const Place middle = play.middle(Controls::kPad);
    const float rim = play.shape(Controls::kPad).width / 2;
    Chance chance;
    int steps = 0;
    for (int thumb = 0; thumb < 2000; thumb++) {
        const Place start = beside(middle, chance.between(0, 360), chance.between(0, rim - 1));
        play.down(1, start);
        page.down(1, start);
        uint32_t last = 0;
        int same = 0;  // so many steps one way. After a quarter of a second the middle comes along
        for (int i = 0; i < 12; i++) {
            const Place next = beside(middle, chance.between(0, 360), chance.between(0, rim - 1));
            play.move(1, next);
            page.move(1, next);
            for (int j = 0; j < 14 && same < 15; j++) {
                const Controls::Held a = play.touch.take(), b = page.touch.take();
                check(a.now == b.now && a.begun == b.begun, "the same as the D-pad that stays where it is");
                same = b.now == last ? same + 1 : 1;
                last = b.now;
                steps++;
            }
            if (same == 15) break;
        }
        play.touch.up(1);
        page.touch.up(1);
    }
    check(steps > 100000, "many steps");
}

void check_yields() {
    for (const float size : {0.8f, 1.0f, 1.5f}) {
        Rig rig({false, size, 0.5f});
        const Place middle = rig.middle(Controls::kPad);
        const float width = rig.shape(Controls::kPad).width, rim = width / 2;
        for (int way = 0; way < 8; way++) {
            const std::string name = "way " + std::to_string(way) + " at " + std::to_string(size);
            rig.down(1, beside(middle, 45 * way, 0.6 * rim));
            for (int i = 0; i <= 30; i++) rig.move(1, beside(middle, 45 * way, (0.6 + 0.1 * i) * rim));
            check_same(rig.held(), kAround[way], name + ": the thumb gets three times as far as the rim");
            // Back by as much as from the rim.
            const Place there = beside(middle, 45 * way, 3.6 * rim);
            rig.move(1, beside(there, 45 * way + 180, rim));
            check(rig.held() == 0, name + ": the middle has come along");
            rig.move(1, beside(there, 45 * way + 180, rim + 0.1 * width));
            check_same(rig.held(), kAround[(way + 4) % 8], name + ": a turn back is a turn back");
            rig.touch.up(1);
            check(rig.held() == 0, name + ": it leaves");
            check_same(rig.tap(beside(middle, 45 * way, 0.5 * rim)), kAround[way], name + ": the next thumb finds the D-pad where it was");
        }
    }

    // A thumb that lies a little beside the arm and goes on: later the middle is where it belongs. What is held does not change.
    Rig rig;
    const Place middle = rig.middle(Controls::kPad);
    const float rim = rig.shape(Controls::kPad).width / 2, presses = 0.57f * rim;
    for (int way = 0; way < 8; way++) {
        for (const double beside_arm : {-20.0, -10.0, 10.0, 20.0}) {
            const std::string name = "a thumb that goes on, way " + std::to_string(way) + ", " + std::to_string(beside_arm) + " degrees beside";
            const Place start = beside(middle, 45 * way + beside_arm, 0.8 * rim);
            rig.down(1, start);
            for (int i = 0; i < 150; i++) {
                check_same(rig.held(), kAround[way], name);
                rig.draw(1 / 60.0);
            }
            // From where it lies to the next arm, as the hand knows the way.
            const Place from = beside({}, 45 * way, presses), to = beside({}, 45 * way + 90, presses);
            rig.move(1, {start.x + to.x - from.x, start.y + to.y - from.y});
            check_same(rig.held(), kAround[(way + 2) % 8], name + ": then a turn is exact");
            rig.touch.up(1);
        }
    }
}

// A display that is faster than the game has pictures for which no script says anything. Everything is there as with one picture for each step: where the
// buttons are, what a thumb holds that slides over them or lies beside the arm, and how far the D-pad has yielded.
void check_between() {
    for (const float size : {0.8f, 1.5f}) {
        const std::string name = "with pictures between two steps, size " + std::to_string(size) + ": ";
        Rig one({false, size, 0.5f}), three({false, size, 0.5f});
        const Place pad = beside(one.middle(Controls::kPad), 20, 0.4 * one.shape(Controls::kPad).width), from = one.middle(Controls::kB), to = one.middle(Controls::kA);
        for (Rig* rig : {&one, &three}) rig->down(1, pad), rig->down(2, from);
        for (int step = 0; step < 90; step++) {
            const float way = std::clamp(static_cast<float>(step - 20) / 30, 0.0f, 1.0f);
            for (Rig* rig : {&one, &three}) rig->move(2, {from.x + way * (to.x - from.x), from.y + way * (to.y - from.y)});
            check_same(three.held(), one.held(), name + "what is held");
            one.draw(1 / 60.0);
            three.draw(1 / 180.0);
            for (int i = 0; i < 2; i++) three.touch.pieces(three.time += 1 / 180.0, false);
            for (int i = 0; i < Controls::kControls; i++) check(three.shape(i).same(one.shape(i)), name + kNames[i] + " is where it was");
        }
        const Controls::Piece &there = three.touch.pieces(three.time, false).back(), &here = one.touch.pieces(one.time, false).back();
        check(std::hypot(there.x - here.x, there.y - here.y) < 0.5f, name + "the D-pad yields as much");
        check(std::fabs(here.y + here.height / 2 - one.middle(Controls::kPad).y) > 5, name + "it yields");
    }
}

// Wherever a thumb has been, what counts is where it moved last.
void check_last_way() {
    Chance chance;
    for (const bool stick : {false, true}) {
        for (const float size : {0.8f, 1.0f, 1.5f}) {
            Rig rig({stick, size, 0.5f});
            const float rim = rig.shape(Controls::kPad).width * (stick ? 0.3f : 0.5f);
            for (int thumb = 0; thumb < 3000; thumb++) {
                Place at = beside(rig.middle(Controls::kPad), chance.between(0, 360), chance.between(0, rim));
                rig.down(1, at);
                for (uint32_t i = chance.number(8); i > 0; i--) {
                    at = beside(at, chance.between(0, 360), chance.between(0, 4 * rim));
                    rig.move(1, at);
                    for (uint32_t j = chance.number(30); j > 0; j--) rig.touch.take();
                }
                const int way = static_cast<int>(chance.number(8));
                const double degrees = 45 * way + chance.between(-14, 14);
                for (int i = 0; i < 40; i++) {
                    at = beside(at, degrees, 0.12 * rim);
                    rig.move(1, at);
                }
                check_same(rig.held(), kAround[way], std::string(stick ? "the stick" : "the D-pad") + " goes where the thumb moved last");
                rig.touch.up(1);
                check(rig.held() == 0, "and nowhere without it");
            }
        }
    }
}

// --- The stick -------------------------------------------------------------------------------------------------------

void check_stick() {
    for (const Controls::Use use : {Controls::kPage, Controls::kMessage, Controls::kPlay}) {
        Rig rig({true, 1, 0.5f}, use);
        const float width = rig.shape(Controls::kPad).width, rim = 0.3f * width;
        const bool plays = use == Controls::kPlay;
        const std::string name = plays ? "the stick in the game" : use == Controls::kPage ? "the stick on a page" : "the stick with a message";
        // On a page it has a place, and somebody who comes down on its edge pushes it. In the game it is where the thumb comes down.
        const Place home = rig.middle(Controls::kPad), start = plays ? Place{home.x + 150, home.y - 200} : home;
        for (int way = 0; way < 8; way++) {
            check_same(rig.tap(beside(home, 45 * way, 0.9 * rim)), plays ? 0u : kAround[way], name + ": a finger comes down");
            if (!plays) check(!rig.down(1, beside(home, 45 * way, 0.55 * width)), name + ": beside it lies something else");
            rig.touch.up(1);
        }
        check(rig.down(1, start) && rig.held() == 0, name + ": its middle is quiet");
        rig.move(1, beside(start, 0, 0.25 * rim));
        check(rig.held() == 0, name + ": also a little beside it");
        rig.move(1, beside(start, 0, 0.3 * rim));
        check_same(rig.held(), kRight, name + ": right");
        rig.move(1, beside(start, 0, 0.21 * rim));
        check_same(rig.held(), kRight, name + ": it holds on to that");
        rig.move(1, beside(start, 0, 0.17 * rim));
        check(rig.held() == 0, name + ": and lets go");
        // All around, in both ways.
        for (const int step : {1, -1}) {
            rig.move(1, beside(start, 0, 0.9 * rim));
            check_same(rig.held(), kRight, name + ": right again");
            for (int i = 1; i <= 720; i++) {
                const double degrees = 0.5 * i * step;
                rig.move(1, beside(start, degrees, 0.9 * rim));
                const uint32_t now = rig.held();
                const double turn = degrees / 45 - 0.09 * step;  // the border comes a little later
                const double border = std::fabs(turn - std::floor(turn) - 0.5);
                if (border > 0.02) check_same(now, kAround[(static_cast<int>(std::lround(turn)) + 16) % 8], name + " at " + std::to_string(degrees) + " degrees");
            }
        }
        rig.move(1, beside(start, 22.5, 0.9 * rim));
        const uint32_t before = rig.held();
        for (int i = 0; i < 100; i++) {
            rig.move(1, beside(start, 22.5 + (i % 2 ? 3 : -3), 0.9 * rim));
            const Controls::Held held = rig.touch.take();
            check(held.now == before && held.begun == 0, name + ": it does not flicker between two directions");
        }
        // Past the rim it comes along, where the game is played.
        rig.move(1, beside(start, 0, 4 * rim));
        rig.move(1, beside(start, 0, 2.6 * rim));
        check_same(rig.held(), plays ? kLeft : kRight, name + ": the way back");
        rig.touch.up(1);
        check(rig.held() == 0, name + ": the thumb leaves");
    }

    // The last thumb counts, and the one before does not come back.
    Rig rig({true, 1, 0.5f});
    const Place home = rig.middle(Controls::kPad);
    rig.down(1, {home.x + 250, home.y - 250});
    rig.move(1, {home.x + 350, home.y - 250});
    check_same(rig.held(), kRight, "a first thumb");
    rig.down(2, {home.x - 60, home.y - 300});
    check(rig.held() == 0, "a second one comes");
    rig.move(1, {home.x + 360, home.y - 250});
    check(rig.held() == 0, "the first one means nothing any more");
    rig.move(2, {home.x - 60, home.y - 200});
    check_same(rig.held(), kDown, "the second one does");
    rig.touch.up(2);
    check(rig.held() == 0, "and nobody after it");
    rig.touch.up(1);
    rig.down(1, home);
    check(!rig.down(2, {home.x + 250, home.y - 280}), "one that comes down in the ring is a thumb, and what comes beside it later is none");
}

// Whoever has never used a stick presses its ring as a D-pad, and waits.
void check_ring() {
    for (const TouchScreen& screen : {kPhone, kUpright}) {
        for (int way = 0; way < 8; way++) {
            const std::string name = "the ring of the stick, way " + std::to_string(way);
            Rig rig({true, 0, 0.5f}, Controls::kPlay, screen);
            const Place home = rig.middle(Controls::kPad);
            const float ring = 0.38f * rig.shape(Controls::kPad).width;
            const auto steps = [&](int count) {
                uint32_t held = 0;
                for (int i = 0; i < count; i++) held |= rig.held();
                return held;
            };
            const auto lands = [&](const Place& place) {  // not on another button that lies there
                return rig.down(1, place) && !rig.held() ? true : !rig.touch.up(1) && false;
            };
            const auto check_drawn = [&](const Place& place, const std::string& what, float most = 1) {
                rig.draw(1 / 60.0);
                const Controls::Shape now = rig.touch.seen(Controls::kPad);
                check(std::hypot(now.x + now.width / 2 - place.x, now.y + now.height / 2 - place.y) < most, name + ": " + what);
            };
            for (const float far : {0.8f, 1.0f, 1.4f}) {
                if (!lands(beside(home, 45 * way, far * ring))) continue;
                check_drawn(home, "the ring stays, for nobody knows what the thumb wants");
                check(steps(7) == 0, name + ": it lies there");
                steps(1);
                check_same(steps(60), kAround[way], name + ": after a moment he goes there");
                check_drawn(home, "that is a press on the ring, which gives way if it was beside that", 1 + std::max(0.0f, far - 0.3f / 0.38f) * ring);
                if (far < 1) {
                    rig.move(1, beside(home, 45 * way + 90, 0.8 * ring));
                    check_same(steps(60), kAround[(way + 2) % 8], name + ": it slides to another arm of the D-pad that is none");
                    rig.move(1, home);
                    check(steps(60) == 0, name + ": in the middle he stands");
                }
                rig.touch.up(1);
                check(steps(60) == 0, name + ": and without the thumb");
            }
            // Where one comes down who wants to push it, and further beside it, nothing happens.
            for (const float far : {0.0f, 0.3f, 0.48f, 1.62f, 1.9f}) {
                const Place place = beside(home, 45 * way, far * ring);
                if (!lands(place)) continue;
                check_drawn(place, "the ring comes to the thumb");
                check(steps(100) == 0, name + ": a thumb rests " + std::to_string(far));
                rig.touch.up(1);
            }
            // Whoever has pushed it once knows it, and may rest the thumb wherever he likes.
            const Place start = beside(home, 45 * way, 0.8 * ring);
            check(lands(start), name + ": a thumb on the ring");
            rig.move(1, beside(start, 45 * way + 180, 0.4 * ring));
            check_same(steps(5), kAround[(way + 4) % 8], name + ": a push");
            check_drawn(start, "the ring comes to a thumb that pushes");
            rig.touch.up(1);
            check(lands(start), name + ": it comes back");
            check(steps(100) == 0, name + ": from then on it is a stick");
            check_drawn(start, "and the ring is always where the thumb is");
            rig.touch.up(1);
        }
    }
}

// --- Looks -----------------------------------------------------------------------------------------------------------

const Controls::Piece* find(const std::vector<Controls::Piece>& pieces, int place) {
    const Controls::Piece* found = nullptr;
    for (const Controls::Piece& piece : pieces) {
        if (piece.place == place && (!found || piece.opacity > found->opacity)) found = &piece;
    }
    return found;
}
Place middle_of(const Controls::Piece& piece) { return {piece.x + piece.width / 2, piece.y + piece.height / 2}; }
float far_from(const Place& a, const Place& b) { return std::hypot(a.x - b.x, a.y - b.y); }

void check_looks() {
    // How clear they are.
    constexpr int kA = Controls::kA, kPadAtRest = 24, kRing = 9, kKnob = 29, kLight = 31;
    for (const TouchScreen& screen : {kPhone, kUpright}) {
        const float usual = screen.width > screen.height ? 0.48f : 0.78f;
        float before = 0;
        for (int i = 0; i <= 10; i++) {
            Rig rig({false, 1, static_cast<float>(i) / 10}, Controls::kPlay, screen);
            const float now = find(rig.draw(1), kA)->opacity;
            check(now > before + 0.02f && now <= 1.0001f, "from hardly there to solid: " + std::to_string(now));
            before = now;
            if (i == 5) check(std::fabs(now - usual) < 0.001f, "in the middle as always");
            if (i == 0) check(now >= 0.08f && now <= 0.15f, "one still sees where they are");
            rig.down(1, rig.middle(kA));
            rig.draw(1);
            const float pressed = find(rig.draw(1), kA + 10)->opacity;
            check(pressed >= std::max(now, 0.4f) && (i < 5 || pressed > 0.999f), "one sees what is pressed: " + std::to_string(pressed));
            rig.touch.up(1);
            rig.use = Controls::kPage;
            rig.draw(1);
            check(std::fabs(find(rig.draw(1), kA)->opacity - usual) < 0.001f, "on a page as always");
        }
    }

    // They glide over from the game into a page and back, without a jump.
    Rig rig({false, 1.5f, 0.5f});
    rig.draw(1);
    for (const Controls::Use use : {Controls::kPage, Controls::kPlay, Controls::kPage, Controls::kPlay}) {
        Place at = middle_of(*find(rig.draw(0), kA));
        const float started = find(rig.draw(0), kA)->width;
        rig.use = use;
        const Place goal = [&] {
            rig.draw(0);
            return rig.middle(kA);
        }();
        const float all = far_from(at, goal);
        check(all > 20 && far_from(at, middle_of(*find(rig.draw(0), kA))) < 0.01f, "they begin where they were");
        for (int i = 0; i < 20; i++) {
            const Controls::Piece& now = *find(rig.draw(1 / 60.0), kA);
            check(far_from(at, middle_of(now)) < 0.35f * all, "no jump on the way");
            at = middle_of(now);
        }
        check(far_from(at, goal) < 0.01f && std::fabs(find(rig.draw(0), kA)->width / started - (use == Controls::kPage ? 1 / 1.5f : 1.5f)) < 0.001f, "after a third of a second they are there");
    }

    // During a message A gets smaller where it is and X goes. Both wait until it is sure that no other message follows.
    rig.draw(1);
    const Place a = rig.middle(kA);
    const float large = find(rig.draw(0), kA)->width;
    rig.use = Controls::kMessage;
    for (int i = 0; i < 30; i++) check(far_from(a, middle_of(*find(rig.draw(1 / 60.0), kA))) < 0.02f, "A stays where it is");
    check(std::fabs(large / find(rig.draw(0), kA)->width - 1.5f) < 0.001f && !find(rig.draw(0), Controls::kX), "A is as large as usual, X is away");
    rig.use = Controls::kPlay;
    for (int i = 0; i < 14; i++) check(find(rig.draw(1 / 60.0), kA)->width < 0.67f * large && !find(rig.draw(0), Controls::kX), "both wait");
    float width = 0;
    for (int i = 0; i < 14; i++) {
        const float now = find(rig.draw(1 / 60.0), kA)->width;
        check(now >= width, "it grows");
        width = now;
    }
    check(std::fabs(width - large) < 0.01f && find(rig.draw(0), Controls::kX), "everything is as before");

    // The picture of the D-pad goes along a little, and home.
    Rig yields;
    const Place home = yields.middle(Controls::kPad);
    yields.down(1, home);
    yields.move(1, beside(home, 0, 600));
    float far = 0;
    for (int i = 0; i < 60; i++) {
        const float now = far_from(home, middle_of(*find(yields.draw(1 / 60.0), 25)));
        check(now >= far - 0.01f && now - far < 15, "it follows softly");
        far = now;
    }
    check(far > 40 && far <= 42.1f, "by 14 units at most: " + std::to_string(far));
    yields.touch.up(1);
    yields.draw(0);
    for (int i = 0; i < 40; i++) {
        const Controls::Piece& now = *find(yields.draw(1 / 60.0), kPadAtRest);
        check(far_from(home, middle_of(now)) <= far + 0.01f, "it goes home");
        far = far_from(home, middle_of(now));
    }
    check(far < 0.01f, "and is there again");

    // The stick: at rest a ring with a knob in its middle, for that is what one looks for, and where the thumb comes down with all it has.
    Rig stick({true, 1, 0.5f});
    const auto check_rest = [&](const std::string& where) {
        const std::vector<Controls::Piece> pieces = stick.draw(1);
        const Controls::Piece *ring = find(pieces, kRing), *knob = find(pieces, kKnob);
        check(ring && knob && !find(pieces, kKnob + 1) && !find(pieces, kLight) && !find(pieces, kPadAtRest), where + ": a ring with a knob, and nothing else");
        if (!ring || !knob) return;
        check(far_from(home, middle_of(*ring)) < 0.01f && far_from(home, middle_of(*knob)) < 0.01f, where + ": the knob lies in its middle");
        check(std::fabs(ring->opacity - 0.48f) < 0.001f && std::fabs(knob->opacity - 0.48f) < 0.001f, where + ": both are as clear as the buttons");
    };
    check_rest("in the game");
    stick.down(1, home);  // somebody who knows it
    stick.move(1, {home.x + 100, home.y});
    stick.touch.take();
    stick.touch.up(1);
    stick.draw(1);
    const Place there = {home.x + 200, home.y - 150};
    stick.down(1, there);
    stick.draw(0);
    stick.draw(0.05);
    const Controls::Piece pressed = *find(stick.draw(0), kRing + 10), knob = *find(stick.draw(0), kKnob + 1);
    check(far_from(there, middle_of(pressed)) < 0.01f && far_from(there, middle_of(knob)) < 0.01f && pressed.opacity > 0.99f && knob.opacity > 0.99f, "ring and knob are under the thumb");
    check(!find(stick.draw(0), kLight), "it goes nowhere yet");
    const Place pushed = beside(there, -90, 100);
    stick.move(1, pushed);
    const std::vector<Controls::Piece>& pieces = stick.draw(1 / 60.0);
    const float rim = 0.3f * stick.shape(Controls::kPad).width;
    check(far_from(pushed, middle_of(*find(pieces, kKnob + 1))) < 0.01f, "the knob stays under the thumb");
    check(std::fabs(far_from(pushed, middle_of(*find(pieces, kRing + 10))) - std::min(rim, 100.0f)) < 0.01f, "the ring comes along");
    const Place light = middle_of(*find(pieces, kLight)), now_ring = middle_of(*find(pieces, kRing + 10));
    check(light.y < now_ring.y - rim && std::fabs(light.x - now_ring.x) < 0.01f, "and shows that it goes up");
    check(light.y < pushed.y - 0.25f * stick.shape(Controls::kPad).width, "above the thumb, which lies on the ring");
    stick.touch.up(1);
    for (int i = 0; i < 60; i++) stick.draw(1 / 60.0);
    check(far_from(home, middle_of(*find(stick.draw(0), kRing))) < 0.01f && !find(stick.draw(0), kKnob + 1), "it goes home");
    stick.use = Controls::kPage;
    stick.draw(1);
    check_rest("on a page");
}

// The light that says where he goes: in the window, and never below the knob, on which a thumb lies.
void check_light() {
    for (const TouchScreen& screen : {kPhone, kUpright}) {
        for (const float size : {0.8f, 1.0f, 1.5f}) {
            for (int way = 0; way < 8; way++) {
                Rig rig({true, size, 0.5f}, Controls::kPlay, screen);
                const Place home = rig.middle(Controls::kPad);
                const float wide = rig.shape(Controls::kPad).width, half = 0.06f * wide;
                rig.down(1, home);
                rig.move(1, beside(home, 45 * way, 0.3 * wide));
                rig.draw(0.5);
                const std::vector<Controls::Piece>& pieces = rig.draw(0.5);
                const std::string name = name_of(screen, size) + ", " + std::to_string(45 * way) + " degrees: ";
                const Controls::Piece *light = find(pieces, 31), *knob = find(pieces, 30);
                check(light && knob, name + "a light and a knob");
                if (!light || !knob) continue;
                const Place at = middle_of(*light);
                check(at.x >= half && at.y >= half && at.x <= static_cast<float>(screen.width) - half && at.y <= static_cast<float>(screen.height) - half, name + "the light is in the window");
                check(far_from(at, middle_of(*knob)) > 0.21f * wide, name + "beside the knob");
            }
        }
    }
    // Somebody steers while the system makes the window a single pixel wide or high.
    for (const TouchScreen& screen : {TouchScreen{1, 3000, 3, 0, 0, 0, 0}, TouchScreen{3000, 1, 3, 0, 0, 0, 0}}) {
        for (int way = 0; way < 8; way++) {
            Rig rig({true, 1, 0.5f}, Controls::kPlay, screen);
            const Place home = rig.middle(Controls::kPad), thumb = {std::min(home.x, static_cast<float>(screen.width)), std::max(home.y, 0.5f)};
            rig.down(1, thumb);
            rig.move(1, beside(thumb, 45 * way, 0.3 * rig.shape(Controls::kPad).width));
            rig.draw(0.5);
            const Controls::Piece* light = find(rig.draw(0.5), 31);
            check(light != nullptr, "a light in a window of one pixel");
            if (light) check(middle_of(*light).x >= 0 && middle_of(*light).y >= 0, "it does not leave a window of one pixel to the left or upwards");
        }
    }
}

// --- A million steps -------------------------------------------------------------------------------------------------

void check_random_fingers(int steps) {
    const TouchScreen screens[] = {kPhone, {1080, 2400, 2.625f, 0, 100, 0, 63}, {1280, 960, 1, 0, 0, 0, 0}, {640, 360, 1, 0, 0, 0, 0}};
    Chance chance;
    Rig rig;
    TouchScreen screen = kPhone;
    std::vector<int64_t> fingers;
    int pressed = 0, empty = 0;
    for (int step = 0; step < steps; step++) {
        for (uint32_t events = chance.number(5); events > 0; events--) {
            const uint32_t what = chance.number(1000);
            Place place = rig.middle(static_cast<int>(chance.number(Controls::kControls)));  // many near a button, the others anywhere
            place = beside(place, chance.between(0, 360), chance.between(0, 150));
            if (chance.number(3) == 0) place = {static_cast<float>(chance.number(static_cast<uint32_t>(screen.width))), static_cast<float>(chance.number(static_cast<uint32_t>(screen.height)))};
            if (what < 350 && fingers.size() < 6) {
                const int64_t finger = chance.number(8);
                if (std::find(fingers.begin(), fingers.end(), finger) != fingers.end()) continue;
                rig.down(finger, place);
                fingers.push_back(finger);
            } else if (what < 700 && !fingers.empty()) {
                rig.move(fingers[chance.number(static_cast<uint32_t>(fingers.size()))], place);
            } else if (what < 980 && !fingers.empty()) {
                const size_t which = chance.number(static_cast<uint32_t>(fingers.size()));
                rig.touch.up(fingers[which]);
                fingers.erase(fingers.begin() + static_cast<std::ptrdiff_t>(which));
            } else if (what < 984) {
                rig.use = static_cast<Controls::Use>(chance.number(4));
            } else if (what < 988) {
                rig.touch.choose({chance.number(2) == 0, static_cast<float>(chance.between(0.8, 1.5)), static_cast<float>(chance.between(0, 1))});
            } else if (what < 990) {
                rig.touch.release_all();
            } else if (what < 992) {
                screen = screens[chance.number(4)];
                rig.touch.set_screen(screen);
            } else if (what < 994) {
                rig.touch.use_shoulders(chance.number(2) == 0);
            } else if (what < 995) {
                TouchLayout layout;
                layout.is_swapped = chance.number(4) == 0;
                for (TouchLayout::Place& one : layout.places) {
                    const auto length = [&](double least, double most) { return static_cast<float>(chance.between(least, most)); };
                    if (chance.number(3) == 0) one = {true, chance.number(2) == 0, chance.number(2) == 0, length(0, 400), length(0, 300), length(40, 200)};
                }
                rig.touch.put(chance.number(2) == 0, layout);
            }
        }
        const Controls::Held held = rig.touch.take();
        if (fingers.empty()) {
            empty++;
            check(held.now == 0, "step " + std::to_string(step) + ": a button is held without a finger");
            check(rig.touch.take().begun == 0, "step " + std::to_string(step) + ": a tap counts twice");
        }
        pressed += held.now != 0;
        if (step % 4 == 0) {
            const auto& pieces = rig.draw(4 / 60.0);
            constexpr uint32_t kAway = kBits[Controls::kX] | kBits[Controls::kY] | kBits[Controls::kL] | kBits[Controls::kR];
            if (rig.use == Controls::kMessage && rig.touch.shown()) check((rig.held() & kAway) == 0, "step " + std::to_string(step) + ": a message has buttons that are away");
            for (const Controls::Piece& piece : pieces) {
                if (piece.opacity >= 0 && piece.opacity <= 1.0001f && piece.place >= 0 && piece.place < 32 && piece.width > 0 && std::isfinite(piece.x) && std::isfinite(piece.y)) continue;
                check(false, "step " + std::to_string(step) + ": a piece that cannot be drawn");
            }
        }
        if (failures > 20) return;
    }
    check(pressed > steps / 10 && empty > steps / 100, "the random fingers do something: " + std::to_string(pressed) + " " + std::to_string(empty));
}

}  // namespace

int main() {
    check_sizes();
    check_size_of_window();
    check_near();
    check_slide();
    check_pages();
    check_upright_pages();
    check_upright_ring();
    check_upright_size();
    check_messages();
    check_corner();
    check_unnoticed();
    check_yields();
    check_between();
    check_last_way();
    check_stick();
    check_ring();
    check_looks();
    check_light();
    check_random_fingers(1000000);
    return result();
}
