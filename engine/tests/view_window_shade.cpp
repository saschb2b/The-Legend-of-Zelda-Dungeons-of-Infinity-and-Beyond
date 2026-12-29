// What stands in the light of a window takes its piece out of that (view/window_shade.h): as long as it is high and that light falls, sharp at its foot and softer further away.
// What lies beside it or higher keeps its light, and so does the floor before the wall of the window itself.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "shade_by_rays.h"
#include "system_checks.h"
#include "view/lighting.h"
#include "view/solids.h"
#include "view/window_shade.h"

using namespace beyond;

namespace {

constexpr float kX = 512, kY = 256;             // where the room begins
constexpr int kWide = 160, kTall = 128;
constexpr float kAcross = 0.30f, kDown = 1.0f;  // the way of the light of a hall
constexpr float kMiddle = 40;                   // so high is the middle of the window

struct Box {
    int left, top, right, bottom;
    float high, under = 0;
    bool is_wall = false;  // and nothing that stands in the room
};

HeightMap room_of(const std::vector<Box>& boxes) {
    HeightMap heights({kX, kY, kX + kWide, kY + kTall}, 0);
    if (std::any_of(boxes.begin(), boxes.end(), [](const Box& box) { return box.under > 0; })) heights.under.assign(heights.rises.size(), HeightMap::kOpen);
    const auto steps_of = [](float high) { return static_cast<int>(high * HeightMap::kSteps) & ~HeightMap::kBits; };
    for (const Box& box : boxes) {
        for (int row = box.top; row < box.bottom; row++) {
            for (int column = box.left; column < box.right; column++) {
                const size_t at = static_cast<size_t>(row * kWide + column);
                heights.rises[at] = static_cast<int16_t>(steps_of(box.high) | (box.is_wall ? 0 : HeightMap::kHasFloor));
                if (!heights.under.empty()) heights.under[at] = static_cast<int16_t>(steps_of(box.under));
            }
        }
        heights.any = true;
    }
    return heights;
}

// One in the wall in the north, whose face is so far below the upper edge of the room
RoomWindows window_at(float column, float row, float near = 0) {
    RoomWindow window;
    window.style = RoomWindow::kTall;
    window.side = WallFrame::kNorth;
    window.sunny = true;
    window.middle = {static_cast<double>(kX + column), static_cast<double>(kY + row), static_cast<double>(kMiddle)};
    window.along = {1, 0, 0};
    window.down = {0, 0, -1};
    window.out = {0, 1, 0};
    RoomWindows windows;
    windows.all = {window};
    windows.across = kAcross;
    windows.down = kDown;
    windows.near = near;
    return windows;
}

RoomShade shade_of(const HeightMap& heights, const RoomWindows& windows) {
    WindowShade builder(heights, windows);
    int pieces = 0;
    while (builder.step() && pieces < 100000) pieces++;
    check(pieces < 100000, "it comes to an end");
    RoomShade shade{heights.width, heights.height, heights.x, heights.y, std::vector<uint8_t>(heights.rises.size() * 4, 255), {}};
    shade.add_panes(builder.take());
    return shade;
}

float light(const RoomShade& shade, float column, float row, float high = 0) { return shade.comes_in(static_cast<double>(kX + column), static_cast<double>(kY + row), high); }
// How high the light that would come to the floor there ends on something
float past(const RoomShade& shade, int column, int row) {
    return static_cast<float>(shade.points[(shade.points.size() / 2) + static_cast<size_t>(row * kWide + column) * 4 + 2]) / 255 * RoomShade::kRange;
}

// A lamp looks past the slender wing and between the bars of a cell. In the window's light only the bars are open.
// A carved back belongs to the window shadow alone, so the short shadow of the room does not fall across its face.
void test_what_is_solid() {
    const auto seen = [](bool bars, bool statue, bool carving) {
        HeightMap heights = room_of({});
        Props props;
        if (bars) props.bars.push_back({kX + 80, kY + 28, kX + 100, kY + 44, 6, statue});
        const uint32_t colour = body_colour(0, 0, 255, Matter::kGold | (carving ? kLies : 0));
        const Corner top[] = {{kX + 84, kY + 34, 12, colour, 0, 0}, {kX + 94, kY + 34, 12, colour, 0, 0},
                              {kX + 94, kY + 40, 12, colour, 0, 0}, {kX + 84, kY + 40, 12, colour, 0, 0}};
        heights.add(top, 1, HeightMap::kBodies, &props);
        check((heights.at(kX + 88, kY + 37) > 10) == !carving, "the short shadow stays as it was");
        check((heights.for_lamps_at(kX + 88, kY + 37) > 10) == (!bars && !carving), "the lamp keeps its exceptions");
        return shade_of(heights, window_at(80, 0));
    };
    check(light(seen(true, false, false), 90, 43) > 0.98f, "the bars let it through");
    check(light(seen(true, true, false), 90, 43) < 0.02f, "a wing casts shade");
    const RoomShade back = seen(false, false, true);
    check(light(back, 90, 43) < 0.02f && light(back, 90, 54) > 0.98f, "the seat lies in shade but the light goes over the back to the floor beyond");
}

void test_a_thing_takes_its_piece() {
    constexpr float kHigh = 12;
    const RoomShade shade = shade_of(room_of({{84, 34, 94, 40, kHigh}}), window_at(80, 0));
    check(shade.has_panes() && shade.rows() == 2 * kTall, "it lies below that of the main light");
    check(light(shade, 90, 43) < 0.02f && light(shade, 91, 48) < 0.05f, "right behind it no light of the window is left");
    check(light(shade, 90, 40 + kHigh * kDown + 2) > 0.95f, "its shadow is as long as it is high and that light falls");
    check(light(shade, 90, 50) < 0.1f, "that is much further than the shadow of the main light");
    check(light(shade, 89, 31) > 0.98f && light(shade, 80, 43) > 0.98f && light(shade, 101, 43) > 0.98f, "before it and beside it all of it is there");
    check(light(shade, 89, 37, kHigh + 1) > 0.95f, "its top is lit");  // to a pixel, as red has it
    check(light(shade, 90, 43, 4) < 0.05f && light(shade, 90, 43, kHigh) > 0.95f, "whatever stands behind it is dark as far as it reaches up");
    float least = 1;
    for (int row = 0; row < kTall; row++) {
        for (int column = 0; column < 70; column++) least = std::min(least, light(shade, static_cast<float>(column) + 0.5f, static_cast<float>(row) + 0.5f));
    }
    check(least >= 1, "where no light of a window comes nothing is said");
    // What stands upright asks for the place on the floor that its light would get to.
    check(std::fabs(past(shade, 89 + static_cast<int>(kAcross * kHigh), 37 + static_cast<int>(kDown * kHigh)) - kHigh) < 1.6f, "the light that would come to the floor ends on its top");
    check(past(shade, 80, 43) == 0, "and beside it on nothing");
}

void test_its_edge_is_sharp_at_its_foot() {
    const RoomShade shade = shade_of(room_of({{70, 24, 86, 28, 30}}), window_at(80, 0));
    const auto edge_at = [&](float row, float high) {
        int some = 0;
        const float side = 86 + kAcross * high;
        for (int i = -6; i <= 6; i++) {
            const float there = light(shade, side + static_cast<float>(i) + 0.5f, row);
            some += there > 0.06f && there < 0.94f;
        }
        return some;
    };
    check(edge_at(30.5f, 2) <= 2 && edge_at(50.5f, 22) >= edge_at(30.5f, 2), "the further it falls the softer is its edge");
}

void test_the_wall_of_a_window_is_not_in_the_way() {
    const std::vector<Box> wall = {{0, 0, kWide, 16, 48, 0, true}};
    const RoomShade alone = shade_of(room_of(wall), window_at(80, 14));
    float least = 1;
    for (int row = 16; row < kTall; row++) {
        for (int column = 0; column < kWide; column++) least = std::min(least, light(alone, static_cast<float>(column) + 0.5f, static_cast<float>(row) + 0.5f));
    }
    check(least >= 1, "the light gets out of its own wall");
    std::vector<Box> with_pillar = wall;
    with_pillar.push_back({88, 24, 94, 30, 40, 0, true});
    check(light(shade_of(room_of(with_pillar), window_at(80, 14)), 95, 42) < 0.05f, "a pillar before it is in its way");
}

void test_light_gets_below_a_beam() {
    const RoomShade shade = shade_of(room_of({{60, 28, 110, 34, 34, 26}}), window_at(80, 0));
    check(light(shade, 90, 37) > 0.95f, "light falls through a gate");
    check(light(shade, 98, 63) < 0.05f, "and its beam throws a shadow further away");
    HeightMap bars = room_of({{84, 34, 94, 40, 20}});
    bars.through.assign(bars.rises.size(), 0);
    check(light(shade_of(bars, window_at(80, 0)), 90, 43) > 0.95f, "and between the bars of a cell");
}

void test_a_lamp_close_behind_an_opening() {
    // It stands 40 pixels over the middle, so its light spreads: what stands beside that throws its shadow further to its side.
    constexpr float kNear = 1.0f / 40;
    const HeightMap heights = room_of({{92, 20, 96, 24, 16}});
    const RoomShade spreads = shade_of(heights, window_at(80, 0, kNear)), even = shade_of(heights, window_at(80, 0));
    const float lamp_x = 80 - kAcross / kNear, lamp_y = -kDown / kNear, lamp_z = kMiddle + 1 / kNear, up = 10;
    const float far = up / (lamp_z - up), x = 94 + (94 - lamp_x) * far, y = 22 + (22 - lamp_y) * far;
    check(light(spreads, x, y) < 0.1f, "it falls away from the lamp");
    check(light(even, 94 + kAcross * up, 22 + kDown * up) < 0.1f, "and that of the sky goes one way");
}

void test_it_is_what_rays_say() {
    const std::vector<Box> boxes = {{74, 24, 80, 30, 9}, {82, 36, 92, 40, 17}, {70, 44, 78, 52, 6}, {90, 48, 98, 52, 11}};
    const HeightMap heights = room_of(boxes);
    const RoomShade shade = shade_of(heights, window_at(80, 0));
    const RoomWindow::Shape& shape = shape_of(RoomWindow::kTall);
    double apart = 0;
    int places = 0, dark = 0;
    for (int row = static_cast<int>(kMiddle - shape.tall) + 1; row < static_cast<int>(kMiddle + shape.tall); row++) {
        for (int column = 60; column < 110; column++) {
            const double x = static_cast<double>(kX) + column + 0.5, y = static_cast<double>(kY) + row + 0.5;
            if (std::fabs(static_cast<float>(column) + 0.5f - kAcross * static_cast<float>(row) - 80) > shape.half || heights.at(x, y) > 0) continue;
            const float slow = light_by_rays(heights, {kAcross, kDown, WindowShade::kSoft}, x, y);
            apart += static_cast<double>(std::fabs(slow - shade.comes_in(x, y, 0)));
            dark += slow < 0.5f;
            places++;
        }
    }
    check(places > 300 && dark > 60, "some of it is dark: " + std::to_string(dark) + " of " + std::to_string(places));
    check(apart / places < 0.05, "the plain way says the same: " + std::to_string(apart / places));
}

void test_without_any_light() {
    RoomWindows none = window_at(80, 0);
    none.across = none.down = 0;
    const RoomShade shade = shade_of(room_of({{84, 34, 94, 40, 12}}), none);
    check(shade.has_panes() && light(shade, 90, 43) >= 1, "at night there is a place for it, and nothing is dark");
    none.all[0].style = RoomWindow::kBroken;
    none.down = 1;
    check(!WindowShade::falls_in(none) && WindowShade::falls_in(window_at(80, 0)), "below a hole in the ceiling all light falls straight down");
}

// How all light goes together in a house was settled by eye. So a lamp keeps its shadow in the light of a window there.
void test_a_house_stays_as_it_is() {
    Lighting::Room room{};
    room.sun = {2, 2, 2};
    room.sunlight.style = RoomWindow::kLattice;
    room.sunlight.count = 1;
    room.sunlight.panes[0].z = 40;
    room.sunlight.panes[0].turn[0] = room.sunlight.panes[0].turn[3] = 1;
    const SunOnFloor hall = room.sun_on(0);
    room.is_settled = true;
    const SunOnFloor house = room.sun_on(0);
    check(hall.count == 1 && hall.thrown > 0 && hall.by_fires(0, 0, 0.1f) < 1, "in a hall the light of a window counts beside that of a lamp");
    check(house.count == 0 && house.thrown <= 0 && house.by_fires(0, 0, 0.1f) >= 1, "and in a house it does not");
}

}  // namespace

int main() {
    test_what_is_solid();
    test_a_thing_takes_its_piece();
    test_its_edge_is_sharp_at_its_foot();
    test_the_wall_of_a_window_is_not_in_the_way();
    test_light_gets_below_a_beam();
    test_a_lamp_close_behind_an_opening();
    test_it_is_what_rays_say();
    test_without_any_light();
    test_a_house_stays_as_it_is();
    return result();
}
