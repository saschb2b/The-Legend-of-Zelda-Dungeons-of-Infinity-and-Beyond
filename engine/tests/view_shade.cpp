// What stands still in a room and keeps light from its floor (view/height_map.h, view/room_shade.h, view/fire_shade.h): a shadow begins at the foot of a thing,
// falls the way of the light and is as long as the thing is high. Nothing is dark without something that stands in the way of the light, whatever stands there
// has a shadow, and where the light has no side, a soft dark around its foot. The same for all rooms of the game is in view_owners.cpp.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "shade_by_rays.h"
#include "system_checks.h"
#include "view/fire_shade.h"
#include "view/lighting.h"
#include "view/pieces.h"
#include "view_scenery.h"

using namespace beyond;

namespace {

constexpr float kX = 512, kY = 256;                 // where the room begins
constexpr int kWide = 160, kTall = 128;
constexpr Slant kWindow{-0.30f, 0.25f, 0.07f};      // as light falls from a window in the east
constexpr Slant kNoSide = Lighting::kInside.fall;

struct Box {
    int left, top, right, bottom;
    float high;
    bool is_wall = false;  // and nothing that stands in the room
};

HeightMap room_of(std::initializer_list<Box> boxes) {
    HeightMap heights({kX, kY, kX + kWide, kY + kTall}, 0);
    for (const Box& box : boxes) {
        for (int row = box.top; row < box.bottom; row++) {
            for (int column = box.left; column < box.right; column++) {
                heights.rises[static_cast<size_t>(row * kWide + column)] = static_cast<int16_t>((static_cast<int>(box.high * HeightMap::kSteps) & ~HeightMap::kBits) | (box.is_wall ? 0 : HeightMap::kHasFloor));
            }
        }
        heights.any = true;
    }
    return heights;
}

RoomShade shade_of(const HeightMap& heights, const Slant& fall) {
    RoomShadeBuilder builder(heights, fall);
    while (builder.step()) {}
    return builder.take();
}

float light(const RoomShade& shade, double column, double row, float high = 0) { return shade.light_at(static_cast<double>(kX) + column, static_cast<double>(kY) + row, high); }

// How much of the light from everywhere the floor has.
float around(const RoomShade& shade, int column, int row) { return static_cast<float>(shade.points[static_cast<size_t>(row * shade.width + column) * 4 + 2]) / 255; }

// --- The main light --------------------------------------------------------------------------------------------------

void test_length() {
    constexpr float kHigh = 40;
    const HeightMap heights = room_of({{60, 50, 76, 60, kHigh}});
    for (const Slant& fall : {Lighting::kDay.fall, Lighting::kEvening.fall, Lighting::kWinter.fall, kWindow}) {
        const RoomShade shade = shade_of(heights, fall);
        // Down the middle of the shadow, from the foot on.
        const auto along = [&](float up, float high = 0) { return light(shade, static_cast<double>(68 + fall.across * up), static_cast<double>(60 + (fall.down) * up - 1), high); };
        check(along(10) < 0.05f && along(20) < 0.05f, "it is dark behind a thing");
        check(along(kHigh * 0.7f) < 0.4f, "nearly as far as that is high");
        check(along(kHigh * 1.7f) > 0.95f, "and no further");
        const float across = fall.across > 0 ? -1.0f : 1.0f;
        check(light(shade, static_cast<double>(68 + across * 12), 55) > 0.95f && light(shade, 68, 46) > 0.95f, "the side towards the light has all of it");
        check(along(20, kHigh) > 0.95f && along(20, 2) < 0.1f, "above a shadow it is light again");
    }
}

void test_rays() {
    // Two that stand close to each other, a wall with a step, and a low slab.
    const HeightMap heights = room_of({{0, 0, 14, 128, 34}, {14, 0, 22, 60, 16}, {60, 50, 76, 60, 28}, {80, 58, 90, 66, 44}, {110, 90, 140, 104, 6}});
    for (const Slant& fall : {Lighting::kDay.fall, Lighting::kEvening.fall, Lighting::kWinter.fall, Lighting::kDusk.fall, kWindow, Slant{0, 0.3f, 0.02f}, Slant{0.4f, -0.1f, 0.05f}}) {
        const RoomShade shade = shade_of(heights, fall);
        const ShadeCompared all = compare_shade(heights, fall, shade, 1);
        const std::string way = "light that falls " + std::to_string(fall.across) + ", " + std::to_string(fall.down);
        check(all.dark > 200 && all.apart < 0.02, way + ": the quick shadows are those of slow rays, but for " + std::to_string(all.apart));
        check(all.without_owner == 0, way + ": nothing is dark without an owner");
        check(all.missing == 0, way + ": nothing lacks its shadow");
        // Whatever is dark lies in one of the parts that a picture draws.
        bool all_there = true;
        for (int row = 0; row < kTall; row++) {
            for (int column = 0; column < kWide; column++) {
                const bool dark = light(shade, column + 0.5, row + 0.5) < 0.95f && static_cast<double>(heights.at(static_cast<double>(kX) + column, static_cast<double>(kY) + row)) == 0.0;
                all_there = all_there && (!dark || std::any_of(shade.parts.begin(), shade.parts.end(), [&](const RoomShade::Part& part) { return column >= part.left && column < part.right && row >= part.top && row < part.bottom; }));
            }
        }
        check(all_there, way + ": a picture draws all of them");
    }
}

// Light gets below the crown of a tree, so its shadow lies away from the trunk.
void test_crown() {
    HeightMap heights = room_of({});
    heights.under.assign(heights.rises.size(), HeightMap::kOpen);
    constexpr float kRadius = 12;
    for (int row = 0; row < kTall; row++) {
        for (int column = 0; column < kWide; column++) {
            const float far = std::hypot(static_cast<float>(column) - 60, static_cast<float>(row) - 50);
            const size_t place = static_cast<size_t>(row * kWide + column);
            if (far > kRadius) continue;
            heights.rises[place] = static_cast<int16_t>(50 * HeightMap::kSteps | HeightMap::kIsCrown | HeightMap::kHasFloor);
            heights.under[place] = static_cast<int16_t>(far < 2 ? 0 : 30 * HeightMap::kSteps);
        }
    }
    heights.any = true;
    const Slant fall = Lighting::kEvening.fall;
    const RoomShade shade = shade_of(heights, fall);
    const auto below = [&](float up) { return light(shade, static_cast<double>(60 + fall.across * up), static_cast<double>(50 + fall.down * up)); };
    check(below(40) < 0.1f, "a crown has its shadow where the light goes");
    check(light(shade, 54, 58) > 0.9f, "and below it, beside the trunk, the light gets in");
    const ShadeCompared all = compare_shade(heights, fall, shade, 1);
    check(all.without_owner == 0 && all.missing == 0 && all.apart < 0.02, "so slow rays say, too: " + std::to_string(all.apart));
}

// The gates of the village have a beam over their way: light gets below it, and it has a shadow of its own there.
void test_beams() {
    const Sheet sheet;
    struct Where {
        int left, top;
    };
    for (const Where& where : {Where{30, 86}, Where{19, 76}}) {
        const auto piece = std::find_if(std::begin(kPieceTable), std::end(kPieceTable), [&](const Piece& one) { return one.left == where.left && one.top == where.top; });
        constexpr int kColumn = 12, kRow = 8;
        Room room;
        for (int at = 0; at < piece->width * piece->height; at++) room.at(Props::kUpper, kColumn + at % piece->width, kRow + at / piece->width).prop = sheet.prop(static_cast<uint32_t>(piece->tile(at)), Sheet::kWall);
        const Props props = room.build();
        const std::string name = "the beam at " + std::to_string(where.left) + ", " + std::to_string(where.top);
        check(props.beams.size() == 1, name + " is one");
        if (props.beams.empty()) continue;
        const Props::Beam& beam = props.beams[0];
        RoomHeights heights;
        heights.upper = HeightMap({static_cast<float>(kLeft), static_cast<float>(kTop), static_cast<float>(kLeft + kColumns * kTile), static_cast<float>(kTop + kRows * kTile)}, 0);
        heights.add(props);
        const Slant fall = Lighting::kEvening.fall;  // that of the village
        const RoomShade shade = shade_of(heights.upper, fall);
        const double x = static_cast<double>(beam.left + beam.right) / 2, y = static_cast<double>(beam.back + beam.front) / 2, high = static_cast<double>(heights.upper.at(x, y)), low = static_cast<double>(beam.low);
        check(low > 24 && high > low + 4, name + " lies over his head: " + std::to_string(low) + " to " + std::to_string(high));
        const auto below = [&](double up) { return shade.light_at(x + static_cast<double>(fall.across) * up, y + static_cast<double>(fall.down) * up, 0); };
        check(below(0) > 0.95f, name + " leaves the way right below it light: " + std::to_string(below(0)));
        check(below((low + high) / 2) < 0.2f, name + " has a shadow where its light would go on to");
        const size_t place = (static_cast<size_t>(y - kTop) * static_cast<size_t>(heights.upper.width) + static_cast<size_t>(x - kLeft)) * 4;
        check(shade.points[place + 2] > 100, name + " leaves the floor right below it some light from everywhere: " + std::to_string(shade.points[place + 2]));
        const ShadeCompared all = compare_shade(heights.upper, fall, shade, 1);
        check(all.without_owner == 0 && all.missing == 0 && all.apart < 0.02, "so slow rays say, too: " + std::to_string(all.apart));
    }
}

// Two rooms without a wall between them: each of them knows what stands right beside it in the other, so a shadow goes on over their border.
void test_two_rooms() {
    constexpr int kBeside = 40, kHalf = kWide / 2;
    const HeightMap all = room_of({{52, 30, 66, 40, 40}, {71, 58, 79, 66, 44}, {86, 84, 98, 94, 36}, {82, 104, 92, 112, 24}});
    for (const Slant& fall : {Lighting::kEvening.fall, Lighting::kWinter.fall, Lighting::kDusk.fall, kWindow}) {
        const RoomShade whole = shade_of(all, fall);
        for (const bool east : {false, true}) {
            const auto half_of = [](bool of_east) { return HeightMap({kX + (of_east ? kHalf : 0), kY, kX + (of_east ? kWide : kHalf), kY + kTall}, 0); };
            constexpr float kFar = kBeside;
            HeightMap own = half_of(east), other = half_of(!east), joined({own.x - kFar, own.y - kFar, own.x + kHalf + kFar, own.y + kTall + kFar}, 0);
            own.take_in(all);
            other.take_in(all);
            joined.take_in(own);
            joined.take_in(other);
            RoomShadeBuilder builder(joined, fall, kBeside);
            while (builder.step()) {}
            const RoomShade shade = builder.take();
            check(shade.width == kHalf && shade.height == kTall && shade.x == own.x && shade.y == own.y && shade.points.size() == own.rises.size() * 4, "a room has shadows as large as it is");
            const int first = east ? kHalf : 0;
            double apart = 0, most = 0;
            for (int row = 0; row < kTall; row++) {
                for (int column = first; column < first + kHalf; column++) {
                    const double way = std::fabs(static_cast<double>(light(shade, column + 0.5, row + 0.5) - light(whole, column + 0.5, row + 0.5)));
                    const double open = std::fabs(static_cast<double>(around(shade, column - first, row) - around(whole, column, row)));
                    apart += std::max(way, open);
                    most = std::max(most, open);
                }
            }
            apart /= kHalf * kTall;
            check(apart < 0.012 && most < 0.3, std::string(east ? "the eastern" : "the western") + " half has the light of the whole room, but for " + std::to_string(apart) + ", and " + std::to_string(most) + " at most");
        }
    }
}

// --- Light without a side --------------------------------------------------------------------------------------------

void test_feet() {
    HeightMap heights = room_of({{60, 50, 74, 60, 9}});
    constexpr float kEdge = AroundFoot::kEdge;
    heights.feet.push_back({67, 55, 7 + kEdge, 5 + kEdge, false});
    heights.feet.push_back({120, 90, 6 + kEdge, 5 + kEdge, true});
    const RoomShade shade = shade_of(heights, kNoSide);
    check(around(shade, 67, 61) < 0.35f && around(shade, 58, 55) < 0.45f && around(shade, 120, 96) < 0.45f, "around the foot of a low barrel the floor is dark");
    check(around(shade, 67, 66) > around(shade, 67, 62) + 0.15f, "and gets lighter from there");
    const int far = static_cast<int>(AroundFoot::kFar);
    check(around(shade, 67, 60 + far + 2) > 0.9f && around(shade, 120, 95 + far + 2) > 0.98f, "until it is gone");
    check(light(shade, 67, 63) > 0.95f || around(shade, 67, 63) < 0.6f, "nothing falls to a side");
    // Where the main light has one, that says where a thing stands.
    const RoomShade sunny = shade_of(heights, Lighting::kDay.fall);
    check(around(sunny, 120, 96) > 0.95f, "in the sun a foot has no such dark besides its shadow");
}

// Every piece of furniture and every pillar, statue and barrel of the sheet, on its own in a room.
void test_furniture() {
    const Sheet sheet;
    int found = 0;
    for (const Piece& piece : kPieceTable) {
        if (piece.below || !piece.width) continue;
        constexpr int kColumn = 12, kRow = 8;
        Room room;
        for (int at = 0; at < piece.width * piece.height; at++) {
            Prop prop = sheet.prop(static_cast<uint32_t>(piece.tile(at)), Sheet::kWall);
            if (!prop.piece) prop = sheet.prop(static_cast<uint32_t>(piece.tile(at)), Sheet::kFloor);
            room.at(Props::kUpper, kColumn + at % piece.width, kRow + at / piece.width).prop = prop;
        }
        RoomHeights heights;
        heights.upper = HeightMap({static_cast<float>(kLeft), static_cast<float>(kTop), static_cast<float>(kLeft + kColumns * kTile), static_cast<float>(kTop + kRows * kTile)}, 0);
        heights.add(room.build());
        const HeightMap& level = heights.upper;
        const std::string name = "the piece at " + std::to_string(piece.left) + ", " + std::to_string(piece.top);
        if (!level.any) continue;  // it lies flat on the floor
        found++;
        const RoomShade side = shade_of(level, Lighting::kEvening.fall), none = shade_of(level, kNoSide);
        int shaded = 0;
        for (size_t place = 0; place < level.rises.size(); place++) shaded += level.rises[place] == 0 && side.points[place * 4] < 128;
        check(shaded >= 6, name + " throws no shadow");
        check(piece.under > 0 || !level.feet.empty(), name + " has no foot");  // what lies on others touches no floor
        for (const HeightMap::Foot& foot : level.feet) {
            float least = 1;
            const int row = std::clamp(static_cast<int>(foot.y + foot.deep - AroundFoot::kEdge), 0, level.height - 1);  // right in front of it
            for (int column = static_cast<int>(foot.x - foot.wide); column <= static_cast<int>(foot.x + foot.wide); column++) least = std::min(least, around(none, std::clamp(column, 0, level.width - 1), row));
            check(least < 0.5f, name + " floats where the light has no side: " + std::to_string(least));
        }
    }
    check(found > 70, "there are many of them: " + std::to_string(found));
}

// --- Lamps -----------------------------------------------------------------------------------------------------------

// With places as far apart as in the smaller qualities, and as in the others
void test_fire(int apart) {
    constexpr float kHigh = 20, kFire = 50;
    const HeightMap heights = room_of({{90, 60, 100, 70, kHigh}});
    FireRays rays;
    rays.shine(heights, kX + 20, kY + 20, kFire, 150, apart);  // another lamp leaves nothing behind
    const FireShade shade = rays.shine(heights, kX + 60, kY + 65, kFire, 80, apart);
    const auto until = [&](double column, double row) { return shade.until(static_cast<double>(kX) + column, static_cast<double>(kY) + row); };
    check(until(75, 65) == 0 && until(60, 40) == 0 && until(95, 90) < 1, "before a thing and beside it a flame lights the floor");
    // Over its far edge: the light comes down from the flame past the top, so that a shadow gets lower on its way.
    for (const double column : {104.0, 110.0, 116.0}) {
        const float expected = kFire + (kHigh - kFire) * static_cast<float>(column - 60) / 40;
        check(std::fabs(until(column, 65) - expected) < static_cast<float>(1 + apart), "behind it there is none up to " + std::to_string(expected) + ": " + std::to_string(until(column, 65)));
    }
    check(until(136, 65) < 1, "and at the end of its shadow it is there again");
    ShadeOfLamps lamps;
    lamps.until[2] = until(104, 65) / FireShade::kHighest;
    check(lamps.kept(2, 0) == 1 && lamps.kept(2, kHigh + 10) == 0 && lamps.kept(1, 0) == 0, "who stands there has light on his head, and none of that lamp on his feet");
}

// The body that a lamp stands on belongs to it. What stands beside that has a shadow as always, and no wall lets light through.
void test_stand(int apart) {
    constexpr float kFire = 15;
    const HeightMap heights = room_of({{70, 54, 90, 74, 9}, {110, 58, 118, 70, 9}, {60, 78, 100, 86, 20, true}});
    FireRays rays;
    const FireShade shade = rays.shine(heights, kX + 80, kY + 64, kFire, 80, apart);
    const auto until = [&](double column, double row) { return shade.until(static_cast<double>(kX) + column, static_cast<double>(kY) + row); };
    for (const auto& [column, row] : {std::pair{60, 64}, {100, 64}, {80, 44}, {62, 50}, {96, 46}}) check(until(column, row) < 0.5f, "what a lamp stands on leaves the floor around it light");
    check(until(124, 64) > 4, "what stands beside that throws a shadow");
    check(until(80, 92) > 10, "and so does a wall right before it");
}

}  // namespace

int main() {
    test_length();
    test_rays();
    test_crown();
    test_beams();
    test_two_rooms();
    test_feet();
    test_furniture();
    test_fire(2);
    test_fire(4);
    test_stand(2);
    test_stand(4);
    return result();
}
