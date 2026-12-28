// The light between walls: what falls in through windows (view/sunlight.h), and how far every place is from the next wall (view/wall_map.h).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <random>
#include <vector>

#include "system_checks.h"
#include "view/relief.h"
#include "view/sunlight.h"
#include "view/wall_map.h"
#include "view/window_light.h"

using namespace beyond;

namespace {

const Rectangle kRoom{0, 0, 256, 224};

// A lattice in the wall in the north, 22 pixels above the floor.
RoomWindow window_at(double x, double y) {
    RoomWindow window;
    window.style = RoomWindow::kLattice;
    window.sunny = true;
    window.middle = {x, y, 22};
    window.along = {1, 0, 0};
    window.down = {0, 0.23, -0.973};
    window.out = {0, 0.973, 0.23};
    return window;
}

void test_way() {
    RoomWindows windows;
    windows.across = 1.9f;
    windows.down = 2.1f;
    windows.all = {window_at(80, 30)};
    const Sunlight light = sunlight_of(windows, kRoom, 0.5f, 128, 112);
    check(light.count == 1 && light.has_sun(), "the sun stands behind the window");
    // Every line from a point of the glass along the way of the light is lit, and beside it none.
    bool whole = true, beside = false;
    for (const double x : {-9.0, 0.0, 9.0}) {
        for (const double y : {-4.0, 0.0, 4.0}) {
            const RoomWindow::Way from = windows.all[0].at(x, y, 0), past = windows.all[0].at(x + 27, y, 0);
            for (double fallen = 1; fallen < from.z; fallen += 3) {
                const float across = static_cast<float>(from.x + windows.across * fallen), down = static_cast<float>(from.y + windows.down * fallen), high = static_cast<float>(from.z - fallen);
                whole = whole && light.through(across, down, high) > 0.8f;
                beside = beside || light.through(static_cast<float>(past.x + windows.across * fallen), down, high) > 0;
            }
        }
    }
    check(whole, "the light goes from the glass to the floor");
    check(!beside, "and beside that there is none");
    check(light.through(80, 60, 40) == 0, "above the window there is none either");
    float steepest = 0, last = 0;
    for (float x = 0; x < 256; x += 0.5f) {
        const float here = light.through(x, 76, 0);
        steepest = std::max(steepest, std::fabs(here - last));
        last = here;
    }
    check(steepest < 0.30f, "who walks into its light gets it bit by bit");
}

// What falls through a tall one lies far into the room.
void test_tall() {
    RoomWindow window;
    window.style = RoomWindow::kTall;
    window.sunny = true;
    window.middle = {77, 25, 67};
    window.along = {1, 0, 0};
    window.down = {0, 0, -1};
    window.out = {0, 1, 0};
    RoomWindows windows;
    windows.across = 0.3f;
    windows.down = 1;
    windows.all = {window};
    const Sunlight light = sunlight_of(windows, kRoom, 0.5f, 128, 112);
    const auto lit = [&](float down, float high) { return light.through(77 + 0.3f * (down - 25), down, high) > 0.5f; };
    int floor = 0, chest = 0;
    for (float down = 28; down < 200; down++) floor += lit(down, 0), chest += lit(down, 7);
    check(floor > 58 && floor < 66 && !lit(50, 0), "the light of a tall window lies nearly four tiles long, and begins before the wall");
    check(chest > 58 && !lit(130, 0) && !lit(20, 30), "who walks there has it all the way, and nobody beyond its end or behind the glass");
    const WindowLight &tall = light_through(windows), &usual = light_through(RoomWindow::kArched);
    check(tall.water > 0 && tall.air > 0 && tall.around < 1 && tall.pool < 1, "it is the light of its room, and all other light is less");
    check(usual.strong == 1 && usual.water == 0 && usual.flares == 0 && usual.air == 0 && usual.around == 1 && usual.pool == 1, "beside other windows a room stays as it is");
}

// What is solid takes it from the places behind it, and from no others.
void test_walls() {
    const LightWall wall{100, 140, 60, 80, 20};
    constexpr float kAcross = 0.3f, kDown = 1;  // to the south and a little to the east
    const auto past = [&](float x, float y, float z) { return wall.past(x, y, z, kAcross, kDown); };
    check(past(120, 40, 0) > 0.99f && past(120, 59, 0) > 0.99f, "before a wall there is light");
    check(past(120, 60, 10) > 0.5f && past(120, 70, 20) > 0.99f, "on its face and on its top as well");
    check(past(120, 81, 0) < 0.1f && past(120, 90, 0) < 0.01f && past(120, 96, 0) < 0.3f, "behind it there is none,");
    check(past(120, 103, 0) > 0.99f && past(120, 90, 15) > 0.99f, "as far as it is high");
    check(past(99, 90, 0) > 0.99f && past(101, 90, 0) > 0.99f && past(106, 90, 0) < 0.01f, "it comes round a corner only as far as it goes to that side");
    check(past(141, 82, 0) < 0.3f && past(150, 82, 0) > 0.99f, "and at the other one the wall reaches so much further");
    const float straight = wall.past(99.9f, 90, 0, 0, 1), beside = wall.past(120, 90, 0, 0, 1), back = wall.past(98, 70, 0, -1, 0.3f);
    check(straight > 0.9f && beside < 0.01f && back < 0.1f, "one that falls straight, or to the left, has the same");
    RoomWindows windows;
    windows.across = kAcross, windows.down = 2;
    windows.all = {window_at(80, 30)};
    const Sunlight bare = sunlight_of(windows, kRoom, 0.5f, 128, 112);
    for (int i = 0; i < 6; i++) windows.walls.push_back({60.0f + 40 * static_cast<float>(i), 90.0f + 40 * static_cast<float>(i), 50, 60, 30});
    const Sunlight light = sunlight_of(windows, kRoom, 0.5f, 60, 60);
    check(light.standing == Sunlight::kWalls && light.walls[0].left < 61, "of many the nearest ones count");
    check(bare.through(87, 74, 0) > 0.5f && light.through(87, 74, 0) < 0.1f && light.through(83, 48, 13) > 0.5f, "and a room asks them");
    check(bare.standing == 0 && find_light_walls(windows, {}).empty(), "a room without walls has none");
}

void test_nearest() {
    RoomWindows windows;
    windows.across = 1.3f;
    windows.down = 1.3f;
    for (int i = 0; i < 9; i++) windows.all.push_back(window_at(40 + 60 * i, 30));
    windows.all[4].sunny = false;
    const Sunlight light = sunlight_of(windows, {0, 0, 640, 224}, 0.5f, 100, 60);
    windows.all.clear();
    check(!sunlight_of(windows, kRoom, 0.5f, 128, 112).has_sun(), "without a window there is no sun");
    // The effects ask for the light of the picture before this one, and since then the room may have been built anew without them.
    bool nearest = light.count == Sunlight::kMost;
    const double wanted[] = {40, 100, 160, 220, 340, 400};
    for (int i = 0; i < light.count; i++) nearest = nearest && std::count(std::begin(wanted), std::end(wanted), light.panes[i].window.middle.x) == 1;
    check(nearest, "of many windows those count that are close to the middle of the picture, and the light knows them by itself");
}

void test_broad() {
    const Sunlight light = sunlight_of({}, kRoom, 0.5f, 128, 112), open;
    check(light.broad(128, 118) == 0.5f && light.broad(128, -100) == 0, "the middle of a room has the most of the other light, and there is none far away");
    check(open.broad(300, 500) == 1, "under the open sky it is the same everywhere");
}

void test_distances() {
    constexpr int kWidth = 40, kHeight = 30;
    std::mt19937 chance(7);
    float worst = 0;
    for (int turn = 0; turn < 20; turn++) {
        std::vector<uint8_t> marked(kWidth * kHeight);
        for (int i = 0; i <= turn * 3; i++) marked[chance() % marked.size()] = 1;
        const std::vector<float> far = distances(marked, kWidth, kHeight);
        for (int i = 0; i < kWidth * kHeight; i++) {
            float least = 1e9f;
            for (int j = 0; j < kWidth * kHeight; j++) {
                if (marked[static_cast<size_t>(j)]) least = std::min(least, std::hypot(static_cast<float>(i % kWidth - j % kWidth), static_cast<float>(i / kWidth - j / kWidth)));
            }
            worst = std::max(worst, std::fabs(least - far[static_cast<size_t>(i)]));
        }
    }
    check(worst < 0.3f, "every cell knows how far it is to the next marked one");
}

}  // namespace

int main() {
    test_way();
    test_tall();
    test_walls();
    test_nearest();
    test_broad();
    test_distances();
    return result();
}
