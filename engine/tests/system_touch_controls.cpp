// Tries the buttons on the touch screen without a window: their places on many screens, everything that fingers may do, and the
// numbers of their movement, which were read out of a browser that showed the website's buttons.
#include <algorithm>
#include <cmath>
#include <vector>

#include "system/touch_controls.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using Controls = TouchControls;
constexpr const char* kNames[] = {"A", "B", "X", "Y", "L", "R", "SELECT", "START", "STATUS", "D-pad"};
constexpr uint32_t kBits[] = {1u << 1, 1u << 0, 1u << 2, 1u << 3, 1u << 4, 1u << 5, 1u << 8, 1u << 9, 1u << 11};
constexpr uint32_t kUp = Controls::kUp, kDown = Controls::kDown, kLeft = Controls::kLeft, kRight = Controls::kRight;
constexpr double kPi = 3.14159265358979323846;

const TouchScreen kPhone{2400, 1080, 3, 90, 0, 90, 63};

struct Place {
    float x, y;
};
Place middle_of(const Controls& touch, int control) {
    const Controls::Shape& shape = touch.shape(static_cast<Controls::Control>(control));
    return {shape.x + shape.width / 2, shape.y + shape.height / 2};
}

// --- Places ----------------------------------------------------------------------------------------------------------

std::string name_of(const TouchScreen& screen) {
    std::string name = std::to_string(screen.width) + " x " + std::to_string(screen.height) + " at " + std::to_string(screen.density);
    for (const int edge : {screen.left, screen.top, screen.right, screen.bottom}) name += " " + std::to_string(edge);
    return name;
}

void check_places(const TouchScreen& screen) {
    const std::string name = name_of(screen);
    Controls touch;
    touch.set_screen(screen);
    Controls::Part all = touch.game();
    check(all.x == 0 && all.y == 0 && all.width == screen.width && all.height == screen.height, name + ": hidden buttons need no room");
    touch.show();
    const Controls::Part game = touch.game();
    const float left = static_cast<float>(screen.left) - 0.02f, right = static_cast<float>(screen.width - screen.right) + 0.02f;
    const float top = static_cast<float>(screen.top) - 0.02f, bottom = static_cast<float>(screen.height - screen.bottom) + 0.02f;
    for (int i = 0; i < Controls::kControls; i++) {
        const Controls::Shape& one = touch.shape(static_cast<Controls::Control>(i));
        check(one.width > 0 && one.height > 0, name + ": " + kNames[i] + " has a size");
        check(one.x >= left && one.y >= top && one.x + one.width <= right && one.y + one.height <= bottom,
              name + ": " + kNames[i] + " lies in the safe part");
        for (int j = 0; j < i; j++) {
            const Controls::Shape& other = touch.shape(static_cast<Controls::Control>(j));
            check(!one.touches(other) && !other.touches(one), name + ": " + kNames[i] + " and " + kNames[j] + " are apart");
        }
        const Place middle = middle_of(touch, i);
        for (int j = 0; j < Controls::kControls; j++) {
            const bool inside = touch.shape(static_cast<Controls::Control>(j)).contains(middle.x, middle.y);
            check(inside == (i == j), name + ": the middle of " + kNames[i]);
        }
        if (touch.upright()) check(one.y >= static_cast<float>(game.y + game.height), name + ": " + kNames[i] + " is below the game");
    }
    check(touch.upright() == (screen.width <= screen.height), name + ": upright or not");
    check(game.x >= 0 && game.y >= 0 && game.x + game.width <= screen.width && game.y + game.height <= screen.height,
          name + ": the game's part lies in the window");
    const int across = touch.upright() ? 4 : 16, down = touch.upright() ? 3 : 9;
    check(std::abs(game.width * down - game.height * across) <= across, name + ": the game has " + std::to_string(across) + ":" + std::to_string(down));
    check(std::abs(screen.width - game.width - 2 * game.x) <= 1, name + ": the game is in the middle");
    if (touch.upright() && screen.height < 1.6f * static_cast<float>(screen.width)) return;  // there the buttons need the room
    check(game.width == screen.width || game.height == screen.height, name + ": the game is as large as possible");
}

void check_all_places() {
    constexpr int kSizes[][2] = {{640, 360},  {640, 480},   {720, 480},   {800, 480},   {854, 480},   {960, 540},   {1024, 768},
                                 {1280, 720}, {1280, 800},  {1280, 960},  {1334, 750},  {1600, 720},  {1920, 1080}, {2048, 1536},
                                 {2160, 1080}, {2340, 1080}, {2388, 1668}, {2400, 1080}, {2532, 1170}, {2796, 1290}};
    constexpr float kDensities[] = {1, 1.5f, 2, 2.625f, 3, 3.5f, 4};
    for (const auto& [wide, high] : kSizes) {
        for (const float density : kDensities) {
            const int notch = static_cast<int>(40 * density), bar = static_cast<int>(21 * density);
            const TouchScreen screens[] = {
                {wide, high, density, 0, 0, 0, 0}, {wide, high, density, notch, 0, 0, 0}, {wide, high, density, 0, 0, notch, 0},
                {wide, high, density, notch, 0, notch, bar}, {high, wide, density, 0, 0, 0, 0}, {high, wide, density, 0, notch, 0, bar},
                {high, wide, density, 0, 0, 0, notch},
            };
            for (const TouchScreen& screen : screens) check_places(screen);
        }
    }
    // Two apps beside each other, and a window that somebody makes smaller and smaller.
    for (int side = 1200; side >= 100; side -= 7) {
        check_places({side, 1080, 2.625f, 0, 0, 0, 0});
        check_places({1080, side, 2.625f, 0, 0, 0, 0});
        check_places({side, side, 1, 0, 0, 0, 0});
    }
}

// Where Chrome 159 put the website's buttons. There the game had 16:9 also in an upright window. It is higher here, and half of what it
// grew by moves them down, and so does the row with the hearts above it. And the website said SELECT and START, whose shorter words here make the two
// narrower.
void check_places_of_website() {
    struct Case {
        TouchScreen screen;
        float a[4], l[4], select[4], start[4], status[4], pad[4];
        float row = 0;
    };
    const Case cases[] = {
        {{640, 360, 1, 0, 0, 0, 0}, {576.6f, 257.5f, 48, 48}, {15.4f, 9, 69.6f, 40}, {204.7f, 309.2f, 76.4f, 40}, {370.7f, 309.2f, 64.5f, 40},
         {315.3f, 9, 81.4f, 40}, {15.4f, 216.7f, 132.5f, 132.5f}},
        {{1920, 1080, 3, 0, 0, 0, 0}, {1729.9f, 772.5f, 144, 144}, {46.1f, 27, 208.8f, 120}, {614.3f, 927.6f, 229.3f, 120},
         {1112.4f, 927.6f, 193.4f, 120}, {945.9f, 27, 244.2f, 120}, {46.1f, 650, 397.6f, 397.6f}},
        {{2400, 1080, 3, 90, 0, 90, 63}, {2153.4f, 717.9f, 156.6f, 156.6f}, {90, 27, 227.1f, 120}, {802.8f, 897, 248.7f, 120},
         {1387.5f, 897, 209.7f, 120}, {1175.6f, 27, 264.9f, 120}, {90, 585.1f, 431.9f, 431.9f}},
        {{2796, 1290, 3, 177, 0, 177, 63}, {2432, 869.8f, 187, 187}, {177, 32.2f, 271.2f, 140.2f}, {929.8f, 1086.8f, 295.9f, 140.2f},
         {1617.1f, 1086.8f, 249.3f, 140.2f}, {1369.4f, 32.2f, 315.1f, 140.2f}, {177, 712.3f, 514.7f, 514.7f}},
        {{1280, 960, 1, 0, 0, 0, 0}, {1173.3f, 786, 76, 76}, {30.7f, 24, 110.2f, 52}, {453.3f, 879.2f, 105.4f, 52}, {738, 879.2f, 88.7f, 52},
         {660.7f, 24, 112.3f, 52}, {30.7f, 722.5f, 208.7f, 208.7f}},
        {{2048, 1536, 2, 0, 0, 0, 40}, {1846.9f, 1199.6f, 152, 152}, {49.1f, 38.4f, 220.4f, 104}, {686.5f, 1385.9f, 210.7f, 104},
         {1184, 1385.9f, 177.5f, 104}, {1034.6f, 38.4f, 224.5f, 104}, {49.1f, 1072.5f, 417.4f, 417.4f}},
        {{360, 640, 1, 0, 0, 0, 0}, {293.4f, 394.5f, 52.2f, 52.2f}, {14.4f, 270.2f, 75.7f, 40}, {86.6f, 531, 71.3f, 40}, {213.9f, 531, 59.5f, 40},
         {147.4f, 270.2f, 65.3f, 40}, {14.4f, 348.6f, 144, 144}},
        {{1080, 2400, 3, 0, 0, 0, 0}, {880.3f, 1406.5f, 156.6f, 156.6f}, {43.2f, 937.3f, 227.1f, 120}, {259.8f, 1912.3f, 214.1f, 120},
         {641.9f, 1912.3f, 178.4f, 120}, {442.1f, 937.3f, 195.8f, 120}, {43.2f, 1268.9f, 431.9f, 431.9f}},
        {{1290, 2796, 3, 0, 177, 0, 102}, {1051.4f, 1613.5f, 187, 187}, {51.6f, 1182.9f, 271.2f, 140.2f}, {358.5f, 2090.8f, 214.1f, 140.2f},
         {753.1f, 2090.8f, 178.4f, 140.2f}, {528.7f, 1182.9f, 232.7f, 140.2f}, {51.6f, 1449.6f, 514.7f, 514.7f}, 28.6f},
        {{960, 1280, 1, 0, 0, 0, 0}, {845.6f, 870.2f, 76, 76}, {38.4f, 725.7f, 110.2f, 52}, {347.4f, 1038.7f, 71.3f, 52},
         {553.1f, 1038.7f, 59.5f, 52}, {438.6f, 725.7f, 82.9f, 52}, {38.4f, 803.9f, 208.7f, 208.7f}, 25.2f},
    };
    for (const Case& one : cases) {
        Controls touch;
        touch.show();
        touch.set_screen(one.screen);
        const auto compare = [&](Controls::Control control, const float (&expected)[4]) {
            const Controls::Shape& shape = touch.shape(control);
            const float lower = touch.upright() ? (3 / 4.0f - 9 / 16.0f) / 2 * static_cast<float>(one.screen.width) + one.row : 0;
            const float is[] = {shape.x, shape.y - lower, shape.width, shape.height};
            for (int i = 0; i < 4; i++) {
                if (std::fabs(is[i] - expected[i]) <= 0.4f * one.screen.density) continue;
                check(false, name_of(one.screen) + ": " + kNames[control] + ", number " + std::to_string(i) + ": " +
                      std::to_string(is[i]) + " instead of " + std::to_string(expected[i]));
            }
        };
        compare(Controls::kA, one.a);
        compare(Controls::kL, one.l);
        compare(Controls::kSelect, one.select);
        compare(Controls::kStart, one.start);
        compare(Controls::kStatus, one.status);
        compare(Controls::kPad, one.pad);
    }
}

// On nearly every upright phone hearts and counters have a row above the picture, below a notch.
void check_row() {
    const TouchScreen screens[] = {{1080, 1920, 2.625f, 0, 0, 0, 0}, {720, 1280, 2, 0, 0, 0, 0},      {720, 1600, 2, 0, 60, 0, 30},
                                   {1080, 2400, 3, 0, 90, 0, 63},    {1170, 2532, 3, 0, 141, 0, 102}, {1640, 2360, 2, 0, 48, 0, 40}};
    for (const TouchScreen& screen : screens) {
        Controls touch;
        touch.set_screen(screen);
        touch.show();
        const Controls::Part game = touch.game();
        check(static_cast<float>(game.y - screen.top) >= 37 * 0.75f * static_cast<float>(game.height) / 224, name_of(screen) + ": the hearts have a row above the game");
    }
}

// --- Fingers ---------------------------------------------------------------------------------------------------------

struct Rig {
    Controls touch;
    Rig() {
        touch.set_screen(kPhone);
        touch.show();
    }
    bool down(int64_t finger, int control) {
        const Place place = middle_of(touch, control);
        return touch.down(finger, place.x, place.y);
    }
    bool move(int64_t finger, int control) {
        const Place place = middle_of(touch, control);
        return touch.move(finger, place.x, place.y);
    }
    // So far from the middle of the D-pad, in parts of its size. 0 degrees is right, 90 is down.
    Place on_pad(double degrees, double distance) const {
        const Place middle = middle_of(touch, Controls::kPad);
        const double size = touch.shape(Controls::kPad).width;
        return {middle.x + static_cast<float>(size * distance * std::cos(degrees * kPi / 180)),
                middle.y + static_cast<float>(size * distance * std::sin(degrees * kPi / 180))};
    }
    void expect(uint32_t now, uint32_t begun, const std::string& what) {
        const Controls::Held held = touch.take();
        check_same(held.now, now, what + ", held");
        check_same(held.begun, begun, what + ", begun");
    }
};

void check_first_touch() {
    Controls touch;
    touch.set_screen(kPhone);
    check(!touch.shown() && touch.pieces(0).empty(), "there is nothing at the beginning");
    const Place a = middle_of(touch, Controls::kA);
    check(!touch.move(1, a.x, a.y) && !touch.up(1) && !touch.shown(), "a finger that nobody saw coming");
    check(touch.down(1, a.x, a.y) && touch.shown(), "the first touch brings the buttons up");
    touch.move(1, a.x + 1, a.y);
    check(touch.take().now == 0, "it presses nothing");
    touch.up(1);
    check(touch.take().begun == 0, "also afterwards");
    check(touch.down(1, a.x, a.y) && touch.take().now == kBits[Controls::kA], "the second one does");
    touch.hide();
    check(!touch.shown() && touch.take().now == 0 && touch.pieces(0).empty(), "a key hides them and lets go");
    check(!touch.move(1, a.x, a.y), "the finger is forgotten");

    check(touch.down(2, 0, 0) && touch.shown(), "they come back");
    touch.set_controller(true);
    check(!touch.shown() && touch.game().width == kPhone.width, "but not with a controller");
    check(!touch.down(3, a.x, a.y) && !touch.shown() && touch.take().now == 0, "a touch changes nothing about that");
    touch.set_controller(false);
    check(touch.shown() && touch.take().now == 0, "without it they are there again");
    touch.hide();
    touch.set_controller(true);
    touch.set_controller(false);
    check(!touch.shown(), "if they were there before");
}

// The place of the title goes on behind the buttons.
void check_filled() {
    Controls touch;
    touch.set_screen(kPhone);
    touch.show();
    const Controls::Part part = touch.game();
    check(part.width < kPhone.width && part.x > 0, "a long phone has room beside the game");
    touch.fill(true);
    check(touch.game().x == 0 && touch.game().width == kPhone.width && touch.game().height == kPhone.height, "something fills all of it");
    check(touch.part().x == part.x && touch.part().width == part.width, "and it is known what the game will have");
    touch.set_screen({kPhone.height, kPhone.width, kPhone.density});
    check(touch.upright() && touch.game().height == kPhone.width && touch.part().height < kPhone.width / 2, "upright as well, where the game has less than half of it");
    touch.set_screen(kPhone);
    touch.fill(false);
    check(touch.game().x == part.x && touch.game().width == part.width, "until that is over");
}

// While somebody pulls a window it may have only a few pixels. Whoever makes a canvas for the game needs one of them all the same.
void check_smallest_windows() {
    for (const int wide : {1, 2, 3, 5, 9, 40, 1600}) {
        for (const int high : {1, 2, 3, 5, 9, 40, 1600}) {
            for (const float density : {1.0f, 2.0f, 4.0f}) {
                for (const int notch : {0, 60}) {
                    const TouchScreen screen{wide, high, density, 0, notch, 0, 0};
                    Controls touch;
                    touch.set_screen(screen);
                    touch.show();
                    const Controls::Part game = touch.game();
                    check(game.width >= 1 && game.height >= 1, name_of(screen) + ": the game has a picture");
                    check(game.x >= 0 && game.y >= 0 && game.x + game.width <= wide && game.y + game.height <= high, name_of(screen) + ": it lies in the window");
                }
            }
        }
    }
}

// Where the game waits for nothing but a tap, that may be anywhere.
void check_beside() {
    Rig rig;
    Controls fresh;
    fresh.set_screen(kPhone);
    const Place a = middle_of(fresh, Controls::kA);
    fresh.down(1, a.x, a.y);
    check(fresh.take().beside, "the finger that brings the buttons up lies on none");
    check(!fresh.take().beside, "it came only once");
    fresh.down(1, a.x, a.y);
    check(!fresh.take().beside, "the next one lies on A");
    check(!fresh.down(2, 1170, 540) && !fresh.move(2, a.x, a.y), "one in the middle of the picture");
    const Controls::Held held = fresh.take();
    check(held.beside && held.now == kBits[Controls::kA] && held.begun == 0, "it does not matter where it goes, nor what the others hold");
    check(!fresh.move(2, 1170, 540) && !fresh.up(2) && !fresh.take().beside, "nor that it leaves");

    rig.touch.set_aside(Controls::kStart);
    rig.touch.pieces(0);
    check(!rig.down(1, Controls::kStart) && rig.touch.take().beside, "where a button was set aside there is none");
    rig.touch.set_controller(true);
    check(!rig.down(2, Controls::kA), "with a controller there are none at all");
    rig.touch.set_controller(true);
    check(rig.touch.take().beside, "also if somebody says again that it is there");
}

void check_buttons() {
    Rig rig;
    for (int control = 0; control < Controls::kPad; control++) {
        const uint32_t bit = kBits[control];
        const std::string name = kNames[control];
        check(rig.down(7, control), name + " belongs to the buttons");
        rig.expect(bit, bit, name + " pressed");
        rig.expect(bit, 0, name + " held");
        check(rig.touch.up(7) && !rig.touch.up(7), name + " let go, once");
        rig.expect(0, 0, name + " at rest");
        rig.down(7, control);
        rig.touch.up(7);
        rig.expect(0, bit, name + ", a tap within a step");
        rig.expect(0, 0, name + ", that counts only once");
        rig.down(7, control);
        rig.expect(bit, bit, name + " again");
        rig.touch.up(7);
        rig.down(8, control);
        rig.expect(bit, bit, name + ", let go and pressed within a step");
        rig.touch.up(8);
        rig.expect(0, 0, name + " at the end");
    }
    // Sliding.
    rig.down(1, Controls::kB);
    rig.expect(1u << 0, 1u << 0, "B");
    rig.move(1, Controls::kA);
    rig.expect(1u << 1, 1u << 1, "from B to A");
    check(rig.touch.move(1, 1000, 500), "a finger that slides off still belongs to the buttons");
    rig.expect(0, 0, "off the buttons");
    rig.move(1, Controls::kPad);
    rig.expect(0, 0, "over the D-pad");
    rig.move(1, Controls::kX);
    rig.move(1, Controls::kY);
    rig.expect(1u << 3, 1u << 2 | 1u << 3, "over X to Y within a step");
    rig.touch.up(1);
    rig.expect(0, 0, "and away");
    check(!rig.touch.down(1, 1000, 500), "a finger on the picture belongs to the game");
    check(!rig.move(1, Controls::kA), "and stays there");
    rig.expect(0, 0, "also when it slides over a button");
    rig.touch.up(1);

    // The corner of a round button's square is not on it.
    const Controls::Shape& a = rig.touch.shape(Controls::kA);
    check(!rig.touch.down(1, a.x + 1, a.y + 1) && rig.touch.down(1, a.x + 0.15f * a.width, a.y + 0.15f * a.height), "A is round");
    rig.touch.release_all();

    // Several fingers.
    rig.down(1, Controls::kA);
    rig.down(2, Controls::kA);
    rig.down(3, Controls::kL);
    rig.down(4, Controls::kPad);
    const Place right = rig.on_pad(0, 0.3);
    rig.touch.move(4, right.x, right.y);
    rig.expect(kBits[Controls::kA] | kBits[Controls::kL] | kRight, kBits[Controls::kA] | kBits[Controls::kL] | kRight, "four fingers");
    rig.touch.up(1);
    rig.expect(kBits[Controls::kA] | kBits[Controls::kL] | kRight, 0, "A is still held by the other one");
    rig.touch.up(4);
    rig.touch.up(2);
    rig.expect(kBits[Controls::kL], 0, "only L is left");
    rig.touch.up(3);
    rig.expect(0, 0, "all are gone");
}

void check_pad() {
    Rig rig;
    const Place middle = rig.on_pad(0, 0);
    check(rig.touch.down(1, middle.x, middle.y), "the D-pad belongs to the buttons");
    rig.expect(0, 0, "its middle is quiet");
    // By the angle, each of eight directions has 45 degrees. Also outside of the D-pad, where the thumb may go.
    constexpr uint32_t kAround[] = {kRight, kRight | kDown, kDown, kDown | kLeft, kLeft, kLeft | kUp, kUp, kUp | kRight};
    for (const double distance : {0.095, 0.25, 0.49, 0.8, 5.0}) {
        for (int degrees = 0; degrees < 360; degrees++) {
            const Place place = rig.on_pad(degrees + 0.25, distance);
            rig.touch.move(1, place.x, place.y);
            const uint32_t expected = kAround[static_cast<int>((degrees + 0.25 + 22.5) / 45) % 8];
            check_same(rig.touch.take().now, expected, "the D-pad at " + std::to_string(degrees) + " degrees, " + std::to_string(distance));
        }
    }
    for (int degrees = 0; degrees < 360; degrees += 5) {
        const Place place = rig.on_pad(degrees, 0.085);
        rig.touch.move(1, place.x, place.y);
        check_same(rig.touch.take().now, 0u, "the quiet middle");
    }
    const auto go = [&](double degrees, double distance = 0.35) {
        const Place place = rig.on_pad(degrees, distance);
        rig.touch.move(1, place.x, place.y);
    };
    go(0);
    rig.expect(kRight, kRight, "right");
    go(45);
    go(90);
    go(180);
    rig.expect(kLeft, kLeft, "over three directions within a step only the last one counts");
    go(225);
    rig.expect(kLeft | kUp, kUp, "up comes to left");
    go(270);
    go(270, 0.02);
    rig.expect(0, 0, "back in the middle");
    rig.move(1, Controls::kA);
    rig.expect(kRight, kRight, "a thumb over A still drives the D-pad");
    rig.touch.up(1);
    rig.expect(0, 0, "it leaves");

    const Place up = rig.on_pad(-90, 0.4), down = rig.on_pad(90, 0.4);
    rig.touch.down(1, up.x, up.y);
    rig.touch.move(1, up.x + 1, up.y);
    rig.touch.up(1);
    rig.expect(0, kUp, "a tap within a step, with a little movement");
    rig.touch.down(1, up.x, up.y);
    rig.touch.up(1);
    rig.touch.down(1, down.x, down.y);
    rig.expect(kDown, kDown, "two taps within a step, the last one counts");
    rig.touch.release_all();
    rig.expect(0, 0, "everything is let go");
}

void check_lost_releases() {
    Rig rig;
    rig.down(1, Controls::kA);
    rig.touch.take();
    rig.down(1, Controls::kB);
    rig.expect(1u << 0, 1u << 0, "the same finger comes down again, so it was away");
    check(!rig.touch.down(1, 1000, 500), "this time on the picture");
    rig.expect(0, 0, "so it holds nothing");
    rig.down(1, Controls::kPad);
    rig.down(2, Controls::kStart);
    rig.touch.release_all();
    rig.expect(0, 0, "another app comes to the front, not even the tap counts");
    check(!rig.move(2, Controls::kA) && !rig.touch.up(2), "and the finger is forgotten");
    rig.down(1, Controls::kR);
    rig.touch.take();
    rig.touch.set_screen(kPhone);
    rig.expect(kBits[Controls::kR], 0, "the same screen again changes nothing");
    rig.touch.set_screen({1080, 2400, 3, 0, 90, 0, 63});
    rig.expect(0, 0, "the phone is turned");
    rig.down(1, Controls::kR);
    rig.touch.set_controller(true);
    rig.touch.set_controller(false);
    rig.expect(0, 0, "a controller comes and goes");
}

// --- Looks -----------------------------------------------------------------------------------------------------------

// How a button looks: all of its pieces are at the same place, and together they are as opaque as one.
struct Look {
    float opacity = 0, size = 0;
    float pressed = 0;  // how much is seen of the picture of the pressed one, 0 to 1
    size_t pieces = 0;
};
Look look_at(Controls& touch, double time, int control) {
    const Controls::Shape& shape = touch.shape(static_cast<Controls::Control>(control));
    Look look;
    float width = 0;
    for (const Controls::Piece& piece : touch.pieces(time)) {
        const float x = piece.x + piece.width / 2 - shape.x - shape.width / 2, y = piece.y + piece.height / 2 - shape.y - shape.height / 2;
        if (std::fabs(x) > 1 || std::fabs(y) > 1) continue;
        look.pieces++;
        look.opacity += (1 - look.opacity) * piece.opacity;
        width = piece.width / (piece.right - piece.left);  // of the whole place
        const bool resting = piece.place == control || piece.place == 24;
        look.pressed = look.pressed * (1 - piece.opacity) + (resting ? 0 : piece.opacity);
    }
    look.pressed /= look.opacity;
    look.size = width;
    return look;
}

void check_looks() {
    const auto close = [](float a, float b) { return std::fabs(a - b) < 0.002f; };
    Rig rig;
    rig.touch.set_use(Controls::kPage);
    for (const Controls::Piece& piece : rig.touch.pieces(0)) check(piece.opacity == 0.48f, "the field shows through at rest");
    // The picture has the button 1.65 times as large as with a key of 72.
    const Look rest = look_at(rig.touch, 0, Controls::kA);
    check(close(rest.size / 256 * 118.8f, rig.touch.shape(Controls::kA).width), "the picture is as large as the button");

    struct Point {
        double after;  // seconds
        float opacity, size;
    };
    const auto compare = [&](double start, const std::vector<Point>& points, const std::string& what) {
        for (const Point& point : points) {
            const Look look = look_at(rig.touch, start + point.after, Controls::kA);
            const float size = look.size / rest.size;
            check(close(look.opacity, point.opacity) && close(size, point.size), what + " after " + std::to_string(point.after) + ": " +
                  std::to_string(look.opacity) + " " + std::to_string(size) + ", not " + std::to_string(point.opacity) + " " +
                  std::to_string(point.size));
        }
    };
    const std::vector<Point> press = {{0, 0.48f, 1},          {0.005, 0.5723f, 0.95872f}, {0.01, 0.6566f, 0.93966f},
                                      {0.015, 0.7339f, 0.93322f}, {0.02, 0.804f, 0.93259f},   {0.03, 0.9188f, 0.93639f},
                                      {0.04, 0.9892f, 0.93956f},  {0.045, 1, 0.94f},          {9, 1, 0.94f}};
    const std::vector<Point> release = {{0, 1, 0.94f},            {0.015, 0.9299f, 0.97341f}, {0.03, 0.8646f, 0.99296f},
                                        {0.045, 0.8034f, 1.00279f}, {0.06, 0.7461f, 1.00678f},  {0.09, 0.644f, 1.00674f},
                                        {0.12, 0.5612f, 1.00361f},  {0.15, 0.5031f, 1.00097f},  {0.18, 0.48f, 1},
                                        {9, 0.48f, 1}};
    rig.down(1, Controls::kA);
    compare(10, press, "pressed");
    const Look held = look_at(rig.touch, 19, Controls::kA);
    check(held.pieces == 1 && held.pressed == 1, "with the picture of a pressed button");
    rig.touch.up(1);
    compare(20, release, "let go");
    const Look free = look_at(rig.touch, 29, Controls::kA);
    check(free.pieces == 1 && free.pressed == 0, "with the picture at rest");

    rig.down(1, Controls::kA);
    compare(30, {press.begin(), press.begin() + 5}, "pressed shortly");
    const float light = look_at(rig.touch, 30.02, Controls::kA).pressed;
    check(light > 0.3f && light < 0.9f, "both pictures are seen on the way");
    rig.touch.up(1);
    check(close(look_at(rig.touch, 30.02, Controls::kA).pressed, light), "it turns back without a jump");
    compare(30.02, {{0, 0.804f, 0.93259f}, {0.03, 0.6737f, 0.99209f}, {0.06, 0.5702f, 1.00761f}, {0.09, 0.4997f, 1.00757f},
                    {0.12, 0.48f, 1.00405f}, {0.18, 0.48f, 1}}, "the shorter way back");
    rig.down(1, Controls::kA);
    look_at(rig.touch, 40, Controls::kA);
    look_at(rig.touch, 41, Controls::kA);
    rig.touch.up(1);
    look_at(rig.touch, 41, Controls::kA);
    look_at(rig.touch, 41.06, Controls::kA);
    rig.down(1, Controls::kA);
    compare(41.06, {{0, 0.7461f, 1.00678f}, {0.005, 0.8342f, 0.96083f}, {0.01, 0.9073f, 0.93963f}, {0.02, 0.9965f, 0.93175f},
                    {0.03, 1, 0.93598f}, {0.045, 1, 0.94f}}, "pressed again on the way");
    rig.touch.up(1);

    // The D-pad has a picture for each direction, and goes from one to the other without a break.
    constexpr int kPlaces[] = {25, 28, 27, 26, 23, 20, 21, 22};
    const Place middle = rig.on_pad(0, 0);
    rig.touch.down(1, middle.x, middle.y);
    check(look_at(rig.touch, 50, Controls::kPad).pressed == 0, "the thumb in the quiet middle");
    for (int i = 0; i < 8; i++) {
        const Place place = rig.on_pad(45 * i, 0.3);
        rig.touch.move(1, place.x, place.y);
        const double time = 60 + i;
        look_at(rig.touch, time, Controls::kPad);
        const Look half = look_at(rig.touch, time + 0.02, Controls::kPad), done = look_at(rig.touch, time + 0.05, Controls::kPad);
        check(half.pieces == 2 && done.pieces == 1, "one direction goes over into the next");
        if (i > 0) check(close(half.opacity, 1), "as opaque as before");
        check_same(rig.touch.pieces(time + 0.05).back().place, kPlaces[i], "the picture for direction " + std::to_string(i));
        check(close(done.size / 256 * 197.84f, 0.98f * rig.touch.shape(Controls::kPad).width), "pressed a little");
    }
    rig.touch.release_all();
    look_at(rig.touch, 70, Controls::kPad);
    check_same(rig.touch.pieces(71).back().place, 24, "the picture at rest");

    rig.touch.set_screen({1080, 2400, 3, 0, 90, 0, 63});
    check(rig.touch.pieces(80).front().opacity == 0.78f, "upright they hide nothing, so they are more opaque");

    // For players who want less movement, a button only changes its picture.
    TouchScreen still = kPhone;
    still.still = true;
    rig.touch.set_screen(still);
    look_at(rig.touch, 90, Controls::kA);
    for (int i = 0; i < 3; i++) {
        rig.down(1, Controls::kA);
        const Look now = look_at(rig.touch, 90 + i, Controls::kA);
        check(now.pieces == 1 && now.pressed == 1 && now.opacity == 1, "pressed at once");
        check(close(now.size, rest.size), "and as large as before");
        rig.touch.up(1);
        const Look then = look_at(rig.touch, 90 + i, Controls::kA);
        check(then.pieces == 1 && then.pressed == 0 && then.opacity == 0.48f && close(then.size, rest.size), "at rest at once");
    }
}

// A button that the game has no use for fades away, and so long its place belongs to something else.
void check_aside() {
    Rig rig;
    constexpr uint32_t kBit = kBits[Controls::kStart];
    const auto see = [&](double time, bool aside, int control = Controls::kStart) {
        rig.touch.set_use(Controls::kPage);
        if (aside) rig.touch.set_aside(Controls::kStart);
        float opacity = 0;
        for (const Controls::Piece& piece : rig.touch.pieces(time)) {
            if (piece.place == control || piece.place == control + 10) opacity = std::max(opacity, piece.opacity);
        }
        return opacity;
    };
    check(see(0, false) == 0.48f, "START is there");
    rig.down(1, Controls::kStart);
    rig.expect(kBit, kBit, "and pressed");
    see(1, true);
    rig.expect(0, 0, "what is set aside is let go");
    const float half = see(1.05, true);
    check(half > 0.1f && half < 0.4f, "it fades: " + std::to_string(half));
    check(see(1.15, true) == 0, "it is away");
    check(see(1.15, true, Controls::kSelect) == 0.48f && see(1.15, true, Controls::kA) == 0.48f, "the others stay");
    check(!rig.down(2, Controls::kStart), "a finger there does not belong to the buttons");
    check(rig.move(1, Controls::kStart), "the old one still does");
    rig.down(3, Controls::kSelect);
    rig.move(3, Controls::kStart);
    rig.expect(0, kBits[Controls::kSelect], "but nothing is pressed there");

    check(see(2, false) == 0 && see(2.2, false) == 0, "it does not come back at once");
    check(see(2.25, true) == 0 && see(2.6, true) == 0, "because the next message may follow");
    check(see(3, false) == 0 && see(3.25, false) == 0, "it waits again");
    const float back = see(3.3, false);
    check(back > 0.1f && back < 0.48f && see(3.4, false) == 0.48f, "then it comes back: " + std::to_string(back));
    rig.expect(0, 0, "fingers that were there all the time press nothing");
    rig.touch.release_all();

    see(4, true);
    check(see(4.2, true) == 0 && see(5, false) == 0, "away once more");
    rig.down(1, Controls::kStart);
    rig.expect(kBit, kBit, "it works before it is seen");
    see(5.1, false);
    check(see(5.15, false) == 1, "and is seen as soon as it is pressed");

    rig.touch.hide();
    rig.touch.set_aside(Controls::kStart);
    rig.down(1, Controls::kA);
    check(see(6, false) == 0.48f, "what was said while there are no buttons is forgotten");
    rig.touch.hide();
    rig.down(1, Controls::kA);
    check(see(7, true) == 0 && see(7, true, Controls::kA) == 0.48f, "buttons that come during a message come without it");

    const Place right = rig.on_pad(0, 0.3);
    rig.touch.release_all();
    rig.touch.down(1, right.x, right.y);
    rig.expect(kRight, kRight, "the D-pad");
    rig.touch.set_aside(Controls::kPad);
    check_same(rig.touch.pieces(8).back().place, 24, "it begins to go");
    rig.touch.move(1, right.x, right.y + 1);
    rig.expect(0, 0, "is let go too");
    check(!rig.touch.down(2, right.x, right.y), "and leaves its place");

    TouchScreen still = kPhone;
    still.still = true;
    rig.touch.set_screen(still);
    see(10, false);
    check(see(11, true) == 0 && see(11.1, false) == 0 && see(11.4, false) == 0.48f, "with less movement it only waits");
}

// One that somebody stands behind can be seen through, and it works all the time.
void check_faint() {
    Rig rig;
    const auto see = [&](double time, bool faint, int control = Controls::kStart) {
        rig.touch.set_use(Controls::kPage);
        if (faint) rig.touch.set_faint(Controls::kStart);
        float opacity = 0;
        for (const Controls::Piece& piece : rig.touch.pieces(time)) {
            if (piece.place == control || piece.place == control + 10) opacity = std::max(opacity, piece.opacity);
        }
        return opacity;
    };
    check(see(0, false) == 0.48f, "nobody is behind START");
    see(1, true);
    const float half = see(1.05, true), faint = see(1.2, true);
    check(half < 0.4f && half > faint && faint > 0.1f && faint < 0.16f, "it gets faint: " + std::to_string(half) + " " + std::to_string(faint));
    check(see(1.2, true, Controls::kA) == 0.48f, "the others do not");
    rig.down(1, Controls::kStart);
    rig.expect(kBits[Controls::kStart], kBits[Controls::kStart], "it works");
    see(1.3, true);
    const float pressed = see(1.5, true);
    check(pressed > 0.4f && pressed < 0.5f, "one sees that it is pressed, and what is behind it: " + std::to_string(pressed));
    rig.touch.release_all();
    see(2, true);
    check(see(2.5, true) == faint, "and faint again");
    check(see(3, false) == faint && see(3.2, false) == faint, "it does not come back at once");
    check(see(3.5, false) == 0.48f, "but a moment later");
}

// The first rooms of the program say nothing, and the title after them has no use for any of them. So they stay away until somebody says something.
void check_first_pictures() {
    Rig rig;
    for (int i = 0; i < 20; i++) {
        check(rig.touch.pieces(i / 60.0).empty(), "nobody knows yet whether they are needed");
        check(rig.touch.pieces((i + 0.5) / 60.0, false).empty(), "also in the pictures between the steps");
    }
    for (int i = 0; i < Controls::kControls; i++) rig.touch.set_aside(static_cast<Controls::Control>(i));
    check(rig.touch.pieces(1).empty(), "and nobody has seen those that are not");
    rig.touch.hide();
    rig.touch.show();
    check(!rig.touch.pieces(2).empty(), "later they are there without a word");
    Rig other;
    other.touch.set_use(Controls::kPlay);
    check(!other.touch.pieces(0).empty(), "who says what it is has them at once");
    check(other.down(1, Controls::kA) && other.touch.take().now == kBits[Controls::kA], "and they work");

    Rig stick;
    stick.touch.choose({true, 1, 0.5f});
    stick.touch.set_use(Controls::kPlay);
    const std::vector<Controls::Piece> first = stick.touch.pieces(0), later = stick.touch.pieces(1);
    check_same(first.size(), later.size(), "the first picture has the stick, and no D-pad that turns into it");
    for (size_t i = 0; i < std::min(first.size(), later.size()); i++) check(first[i].place == later[i].place && first[i].opacity == later[i].opacity, "and it looks as it always does");
}

// The parts of a button with a word have to fit together without a gap, and none may lie on another, because they are not opaque.
void check_parts() {
    const TouchScreen screens[] = {
        kPhone, {1080, 2400, 3, 0, 90, 0, 63}, {1080, 2340, 2.625f, 0, 0, 0, 0}, {1290, 2796, 3, 0, 177, 0, 102},
        {1280, 960, 1, 0, 0, 0, 0}, {1536, 2048, 2, 0, 0, 0, 0}, {640, 360, 1, 0, 0, 0, 0}, {640, 360, 2, 0, 0, 0, 0},
        {500, 500, 2, 0, 0, 0, 0}, {800, 480, 1.5f, 0, 0, 0, 0},
    };
    for (const TouchScreen& screen : screens) {
        const std::string name = name_of(screen);
        Controls touch;
        touch.show();
        touch.set_screen(screen);
        touch.set_use(Controls::kPage);
        const std::vector<Controls::Piece>& pieces = touch.pieces(0);
        for (int control = 0; control < Controls::kControls; control++) {
            const Controls::Shape& shape = touch.shape(static_cast<Controls::Control>(control));
            const std::string what = name + ": " + kNames[control];
            float left = 1e9f, top = 1e9f, right = 0, bottom = 0, area = 0, letters = 0;
            for (const Controls::Piece& one : pieces) {
                if (one.light || one.place != (control == Controls::kPad ? 24 : control)) continue;
                check(one.width > -0.01f && one.height > -0.01f, what + " has a part of a wrong size");
                for (const float edge : {one.left, one.top, one.right, one.bottom}) {
                    check(edge >= 0 && edge <= 1, what + " needs too much of its place");
                }
                left = std::min(left, one.x);
                top = std::min(top, one.y);
                right = std::max(right, one.x + one.width);
                bottom = std::max(bottom, one.y + one.height);
                area += one.width * one.height;
                const float across = one.width / (one.right - one.left), down = one.height / (one.bottom - one.top);
                // The letter in the middle, or the symbol before a word
                const bool has_word = control >= Controls::kSelect && control <= Controls::kStatus;
                const bool middle = std::fabs(one.x + one.width / 2 - shape.x - shape.width / 2) < 0.2f * shape.width;
                if (has_word ? std::fabs(one.right - one.left - 33.6f * 1.65f / 256) < 0.0001f : middle && one.right > one.left) letters = across / down;
            }
            if (control == Controls::kStatus && letters == 0) letters = 1;  // it has no symbol where there is little room
            check(std::fabs(area / ((right - left) * (bottom - top)) - 1) < 0.001f, what + " has gaps");
            check(left < shape.x && right > shape.x + shape.width, what + " is there from left to right");
            check(top < shape.y && bottom > shape.y + shape.height, what + " is there from top to bottom");
            check(std::fabs((left + right) / 2 - shape.x - shape.width / 2) < 0.1f, what + " is drawn where it is");
            check(std::fabs((top + bottom) / 2 - shape.y - shape.height / 2) < 0.1f, what + " is drawn as high as it is");
            const bool narrow = shape.width < shape.height;  // L and R in a small window, with a narrower letter
            check(std::fabs(letters - 1) < 0.001f || narrow, what + ": its letters are not as wide as they should be");
        }
    }
}

// --- A million steps -------------------------------------------------------------------------------------------------

struct Chance {
    uint64_t state = 88172645463325252u;
    uint32_t number(uint32_t below) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return static_cast<uint32_t>(state >> 32) % below;
    }
};

void check_random_fingers(int steps) {
    const TouchScreen screens[] = {kPhone, {1080, 2400, 2.625f, 0, 100, 0, 63}, {1280, 960, 1, 0, 0, 0, 0}, {640, 360, 1, 0, 0, 0, 0}};
    uint32_t all = Controls::kDirections;
    for (const uint32_t bit : kBits) all |= bit;
    Chance chance;
    Controls touch;
    TouchScreen screen = screens[0];
    touch.set_screen(screen);
    touch.show();
    std::vector<int64_t> fingers;   // that lie on the screen
    std::vector<int64_t> lost;      // that left without a word
    int pressed = 0, empty = 0;
    for (int step = 0; step < steps; step++) {
        for (uint32_t events = chance.number(5); events > 0; events--) {
            const uint32_t what = chance.number(1000);
            const int control = static_cast<int>(chance.number(Controls::kControls));
            Place place = middle_of(touch, control);  // half of them near a button, the others anywhere
            place.x += static_cast<float>(chance.number(200)) - 100;
            place.y += static_cast<float>(chance.number(200)) - 100;
            if (chance.number(2)) {
                place.x = static_cast<float>(chance.number(static_cast<uint32_t>(screen.width)));
                place.y = static_cast<float>(chance.number(static_cast<uint32_t>(screen.height)));
            }
            if (what < 350 && fingers.size() < 6) {
                int64_t finger = chance.number(8);
                if (std::find(fingers.begin(), fingers.end(), finger) != fingers.end()) continue;
                touch.down(finger, place.x, place.y);
                fingers.push_back(finger);
                lost.erase(std::remove(lost.begin(), lost.end(), finger), lost.end());
            } else if (what < 700 && !fingers.empty()) {
                touch.move(fingers[chance.number(static_cast<uint32_t>(fingers.size()))], place.x, place.y);
            } else if (what < 980 && !fingers.empty()) {
                const size_t which = chance.number(static_cast<uint32_t>(fingers.size()));
                touch.up(fingers[which]);
                fingers.erase(fingers.begin() + static_cast<std::ptrdiff_t>(which));
            } else if (what < 984 && !fingers.empty()) {
                lost.push_back(fingers.back());
                fingers.pop_back();
            } else if (what < 988) {
                touch.release_all();
                lost.clear();
            } else if (what < 991) {
                const TouchScreen& next = screens[chance.number(4)];
                if (next.width == screen.width) continue;  // the same screen again changes nothing
                screen = next;
                touch.set_screen(screen);
                lost.clear();
            } else if (what < 994) {
                touch.set_controller(true);
                lost.clear();
            } else if (what < 998) {
                touch.set_controller(false);
            } else {
                touch.hide();
                lost.clear();
            }
        }
        const Controls::Held held = touch.take();
        if (fingers.empty() && lost.empty()) {
            empty++;
            check(held.now == 0, "step " + std::to_string(step) + ": a button is held without a finger");
            check(touch.take().begun == 0, "step " + std::to_string(step) + ": a tap counts twice");
        }
        if (!touch.shown()) check(held.now == 0 && held.begun == 0, "step " + std::to_string(step) + ": hidden buttons are pressed");
        check(((held.now | held.begun) & ~all) == 0, "step " + std::to_string(step) + ": buttons that are not there");
        pressed += held.now != 0;
        if (step % 16 == 0) {
            const uint32_t aside = chance.number(4 * Controls::kControls);
            if (aside < Controls::kControls) touch.set_aside(static_cast<Controls::Control>(aside));
            for (const Controls::Piece& piece : touch.pieces(step / 60.0)) {
                if (piece.opacity >= 0 && piece.opacity <= 1.0001f && piece.place >= 0 && piece.place < 29 && piece.width > 0) continue;
                check(false, "step " + std::to_string(step) + ": a piece that cannot be drawn");
            }
            const uint32_t gone = aside < Controls::kPad ? kBits[aside] : aside == Controls::kPad ? Controls::kDirections : 0;
            check((touch.take().now & gone) == 0, "step " + std::to_string(step) + ": a button that is set aside is held");
        }
        if (failures > 20) return;
    }
    const std::string counts = std::to_string(pressed) + " " + std::to_string(empty);
    check(pressed > steps / 10 && empty > steps / 100, "the random fingers do something: " + counts);
}

}  // namespace

int main() {
    check_all_places();
    check_places_of_website();
    check_row();
    check_first_touch();
    check_filled();
    check_smallest_windows();
    check_beside();
    check_buttons();
    check_pad();
    check_lost_releases();
    check_looks();
    check_aside();
    check_faint();
    check_first_pictures();
    check_parts();
    check_random_fingers(1000000);
    return result();
}
