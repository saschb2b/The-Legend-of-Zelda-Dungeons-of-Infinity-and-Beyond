// What water shows to an eye that goes around the player (view/water_sight.h).
#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/water_sight.h"

using namespace beyond;

namespace {

void test_pieces() {
    CellGrid grid;
    grid.width = 20;
    grid.height = 10;
    grid.x = 100;
    grid.y = 50;
    grid.cells.assign(200, 0);
    check(waters_of(grid).empty(), "a dry room has no water");
    for (int row = 2; row < 5; row++) {
        for (int column = 3; column < 10; column++) grid.cell(column, row) = kCellWater;
    }
    grid.cell(19, 9) = kCellWater | kCellCover;
    const std::vector<Rectangle> found = waters_of(grid);
    check(found.size() == 3, "a pond over two pieces and a drop in a corner: " + std::to_string(found.size()));
    if (found.size() != 3) return;
    const auto is_there = [&](size_t which, float left, float top, float right, float bottom) {
        const Rectangle& one = found[which];
        return one.left == left && one.top == top && one.right == right && one.bottom == bottom;
    };
    check(is_there(0, 124, 66, 164, 90) && is_there(1, 164, 66, 180, 90) && is_there(2, 252, 122, 260, 130), "each as large as its water");
}

void test_sides() {
    const Rectangle pond{-40, -200, 40, -120};
    const TiltedCamera::Way eye{0, 0, 30};
    const auto shows = [&](const Rectangle& thing) { return is_shown_in(pond, 0, eye, thing, 60); };
    check(shows({-30, -260, 30, -220}), "a house beyond a pond is seen in it");
    check(shows({-30, -180, 30, -150}), "and what stands in the middle of that");
    check(!shows({-30, 40, 30, 80}), "nothing behind the eye");
    check(!shows({-30, -100, 30, -60}), "nor what stands before the pond");
    check(!shows({150, -200, 210, -120}) && !shows({-210, -200, -150, -120}), "nor on its sides");
    check(!shows({-30, -900, 30, -700}), "nor what is too far away");
    check(is_shown_in(pond, 0, {0, 0, 8}, {-30, -900, 30, -700}, 60), "as long as the eye is not lower");
    check(!is_shown_in(pond, 0, {0, 0, -4}, {-30, -260, 30, -220}, 60), "From below one sees nothing in it");
    const TiltedCamera::Way over{0, -160, 30};
    check(is_shown_in(pond, 0, over, {-30, -90, 30, -60}, 60) && is_shown_in(pond, 0, over, {80, -170, 110, -150}, 60), "Over a pond it is everything around");
}

// Ways that go down to a place on the water and up again from there. Whatever they meet has to be said.
void test_ways() {
    std::mt19937 dice(7);
    const auto between = [&](double from, double to) { return from + (to - from) * static_cast<double>(dice() % 10000) / 10000; };
    const auto part = [&](double most) {
        const float left = static_cast<float>(between(-400, 400)), top = static_cast<float>(between(-400, 400));
        return Rectangle{left, top, left + static_cast<float>(between(8, most)), top + static_cast<float>(between(8, most))};
    };
    int met = 0, forgotten = 0, left_out = 0;
    constexpr int kCases = 4000;
    for (int i = 0; i < kCases; i++) {
        const Rectangle water = part(120), thing = part(260);
        const double surface = i % 2 ? -22 : 0, high = between(10, 110);
        const TiltedCamera::Way eye{static_cast<float>(between(-300, 300)), static_cast<float>(between(-300, 300)), static_cast<float>(surface + between(6, 160))};
        const bool shown = is_shown_in(water, surface, eye, thing, high);
        left_out += !shown;
        bool meets = false;
        for (int k = 0; k < 60 && !meets; k++) {
            const double x = between(water.left, water.right), y = between(water.top, water.bottom), across = x - eye.x, down = y - eye.y;
            // It is so high after so much of the same way once more.
            const double most = high / (eye.z - surface);
            for (double much = 0; much <= most && !meets; much += std::max(most / 200, 0.002)) {
                const double at_x = x + across * much, at_y = y + down * much;
                meets = at_x > thing.left && at_x < thing.right && at_y > thing.top && at_y < thing.bottom;
            }
        }
        met += meets;
        forgotten += meets && !shown;
    }
    check(met > 200 && forgotten == 0, "nothing that is seen in water is forgotten: of " + std::to_string(met) + " " + std::to_string(forgotten));
    check(left_out > kCases / 2, "and most of what is not seen there is left out: " + std::to_string(left_out) + " of " + std::to_string(kCases));
}

// All the water before an eye at once, on both floors
void test_many() {
    std::mt19937 dice(11);
    const auto between = [&](double from, double to) { return static_cast<float>(from + (to - from) * static_cast<double>(dice() % 10000) / 10000); };
    const auto part = [&](double most) {
        const float left = between(-500, 500), top = between(-500, 500);
        return Rectangle{left, top, left + between(8, most), top + between(8, most)};
    };
    WaterSight sight;
    int other = 0, shown = 0;
    constexpr int kEyes = 60, kThings = 50;
    for (int i = 0; i < kEyes; i++) {
        const TiltedCamera::Way eye{between(-200, 200), between(-200, 200), between(-30, 120)};
        sight.begin(eye);
        check(sight.is_empty() && !sight.shows({-50, -50, 50, 50}, 60), "without water nothing is seen in it");
        std::vector<Rectangle> waters;
        for (int k = 0; k < i % 6 + 1; k++) waters.push_back(part(64)), sight.add(waters.back());
        for (int k = 0; k < kThings; k++) {
            const Rectangle thing = part(140);
            const double high = static_cast<double>(between(4, 110));
            const bool one = std::any_of(waters.begin(), waters.end(), [&](const Rectangle& water) {
                return is_shown_in(water, -22, eye, thing, high + 22) || is_shown_in(water, 0, eye, thing, high);
            });
            other += one != sight.shows(thing, high);
            shown += one;
        }
    }
    check(other == 0 && shown > 300 && shown < kEyes * kThings * 3 / 4, "all at once say the same as one after the other: " + std::to_string(other) + " not, " + std::to_string(shown) + " shown");
}

}  // namespace

int main() {
    test_pieces();
    test_sides();
    test_ways();
    test_many();
    return result();
}
