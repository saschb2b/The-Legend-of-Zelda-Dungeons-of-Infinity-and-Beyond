// What stands still in a room and keeps light from its floor (view/height_map.h, view/room_shade.h, view/fire_shade.h): a shadow begins at the foot of a thing,
// falls the way of the light and is as long as the thing is high. Nothing is dark without something that stands in the way of the light, whatever stands there
// has a shadow, and where the light has no side, a soft dark around its foot. The same for all rooms of the game is in view_owners.cpp.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "shade_by_rays.h"
#include "system_checks.h"
#include "view/brinks.h"
#include "view/fire_shade.h"
#include "view/jails.h"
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

HeightMap room_of(const std::vector<Box>& boxes) {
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

// The light of the village turns while one plays. Its next map only gets the main light and is as if it had been made anew.
void test_turned() {
    constexpr int kBeside = 24;
    const HeightMap heights = room_of({{60, 50, 76, 60, 40}, {4, 30, 20, 40, 30}, {110, 80, 118, 90, 12}});
    const auto shade_beside = [&](const Slant& fall, const RoomShade* known) {
        RoomShadeBuilder builder = known ? RoomShadeBuilder(heights, fall, kBeside, *known) : RoomShadeBuilder(heights, fall, kBeside);
        while (builder.step()) {}
        return builder.take();
    };
    RoomShade shade = shade_beside(Lighting::kEvening.fall, nullptr);
    for (const Slant& fall : {Slant{0.60f, 0.30f, 0.06f}, Slant{1.30f, 0.28f, 0.08f}, Slant{-0.95f, 0.32f, 0.06f}}) {
        const RoomShade anew = shade_beside(fall, nullptr);
        shade = shade_beside(fall, &shade);
        check(shade.points == anew.points && shade.width == kWide - 2 * kBeside && shade.x == anew.x && shade.y == anew.y, "light that has turned throws the same shadows as a new one");
        check(shade.parts.size() == anew.parts.size() && !shade.parts.empty() && std::equal(shade.parts.begin(), shade.parts.end(), anew.parts.begin(), [](const RoomShade::Part& a, const RoomShade::Part& b) {
            return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
        }), "and they lie in the same parts of it");
    }
}

// The edge of a cliff in the west: only a low light that comes over it shows that boulders lie there.
void test_brinks() {
    constexpr int kTop = 30, kFoot = 42, kHigh = 34, kRest = 12;
    constexpr Slant kNoon = Lighting::kDay.fall, kLate{1.4f, 0.4f, 0.05f}, kEarly{-1.4f, 0.4f, 0.05f};
    HeightMap heights({kX, kY, kX + kWide, kY + kTall}, 0);
    heights.any = true;
    for (int row = 0; row < kTall; row++) {
        for (int column = kTop; column < kFoot; column++) {
            heights.rises[static_cast<size_t>(row * kWide + column)] = static_cast<int16_t>(kHigh * HeightMap::kSteps * (kFoot - column) / (kFoot - kTop) & ~HeightMap::kBits);
        }
    }
    const uint64_t straight = heights.sum();
    const auto edges = [&](const Slant& fall) {
        const RoomShade shade = shade_of(heights, fall);
        std::vector<int> all;
        for (int row = 40; row < kTall - 8; row++) {
            int column = kFoot + 2;
            while (column < kWide - 1 && light(shade, column, row) < 0.5f) column++;
            all.push_back(column);
        }
        return all;
    };
    const std::vector<int> before = edges(kLate);
    Brinks brinks;
    brinks.find(heights, kHigh);
    brinks.raise(heights, kNoon, kNoon);
    check(heights.sum() == straight, "at noon it is a straight edge");
    brinks.raise(heights, kEarly, kNoon);
    check(heights.sum() == straight, "and also when the light comes from the other side");
    brinks.raise(heights, kLate, kNoon);
    const std::vector<int> after = edges(kLate);
    const auto [least, most] = std::minmax_element(after.begin(), after.end());
    check(*std::max_element(before.begin(), before.end()) - *std::min_element(before.begin(), before.end()) <= 1, "its shadow was straight");
    check(*most - *least >= 5 && *most - *least <= kRest, "a low light throws the shadows of boulders: they differ by " + std::to_string(*most - *least));
    check(*least >= before.front() - 1, "none of them is shorter than that of the edge");
    int turns = 0;
    for (size_t i = 1; i < after.size(); i++) turns += after[i] != after[i - 1];
    check(turns > 10, "and they are as wide as such are: " + std::to_string(turns));
    brinks.raise(heights, kNoon, kNoon);
    check(heights.sum() == straight, "and at noon it is as it was");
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

// The fire of a hearth lights the room from before it, and has the wall on both sides of it as light as if no hearth were there. A pot beside it has its shadow as always.
void test_hearth(int apart) {
    const HeightMap heights = room_of({{0, 0, kWide, 20, 56, true}, {62, 20, 98, 33, 40}, {104, 24, 114, 34, 12}});
    FireRays rays;
    const auto until = [&](float around, double column, double row) { return rays.shine(heights, kX + 80, kY + 41, 9, 100, apart, 0, false, around).until(static_cast<double>(kX) + column, static_cast<double>(kY) + row); };
    check(until(0, 40, 24) > 8 && until(19, 40, 24) < 1, "no hearth throws a shadow in the light of its own fire: " + std::to_string(until(19, 40, 24)) + " and " + std::to_string(until(0, 40, 24)));
    check(until(19, 120, 26) > 4, "but what stands beside it does");
}

// The shadow of a low thing ends on the floor, however low the lamp is. Behind a wall there is no end.
void test_ends(int apart) {
    constexpr float kFire = 14, kHigh = 10;
    const HeightMap heights = room_of({{90, 40, 100, 60, kHigh}, {90, 90, 100, 110, 45, true}});
    FireRays rays;
    const FireShade shade = rays.shine(heights, kX + 60, kY + 75, kFire, 140, apart);
    const auto until = [&](double column, double row) { return shade.until(static_cast<double>(kX) + column, static_cast<double>(kY) + row); };
    check(until(104, 45) > 6, "right behind it a low thing throws a shadow: " + std::to_string(until(104, 45)));
    check(until(132, 24) < 0.5f, "and that ends at two and a half times its height: " + std::to_string(until(132, 24)));
    for (const auto& [column, row] : {std::pair{104, 104}, {130, 125}, {145, 126}}) check(until(column, row) > 40, "behind a wall there is none of that light anywhere: " + std::to_string(until(column, row)));
}

// Over the edge of a floor the light of a lamp up there comes down onto the lower one, and leaves a strip along its foot dark.
void test_edge_of_floor(int apart) {
    constexpr float kRises = 16, kFire = kRises + 14;
    const HeightMap heights = room_of({{0, 0, 90, kTall, kRises, true}});
    FireRays rays;
    const FireShade shade = rays.shine(heights, kX + 50, kY + 64, kFire, 100, apart, kRises);
    const auto until = [&](double column, double row) { return shade.until(static_cast<double>(kX) + column, static_cast<double>(kY) + row); };
    for (const auto& [column, row] : {std::pair{84, 64}, {50, 100}, {30, 40}, {80, 90}}) check(until(column, row) < kRises + 0.5f, "a lamp lights the floor that it stands on: " + std::to_string(until(column, row)));
    for (const double column : {96.0, 104.0, 112.0}) {
        const float expected = kFire + (kRises - kFire) * static_cast<float>(column - 50) / 40;
        check(std::fabs(until(column, 64) - expected) < static_cast<float>(1 + apart), "below its edge it is dark up to " + std::to_string(expected) + ": " + std::to_string(until(column, 64)));
    }
    check(until(142, 64) < 1, "and further away it is light down there, too: " + std::to_string(until(142, 64)));
}

// The same shade while its flame leans to the right, or to the front.
FireShade leaning(const FireShade& shade, int way) {
    FireShade other = shade;
    other.dark = shade.leaning[way];
    return other;
}

// A flame that leans to one side lets the end of a shadow go to the other, and leaves its foot where it is.
void test_leaning() {
    constexpr float kFire = 20, kColumn = 80, kRow = 24, kFoot = 60;
    const HeightMap heights = room_of({{77, 54, 83, 60, 16}});
    FireRays rays;
    const FireShade shade = rays.shine(heights, kX + kColumn, kY + kRow, kFire, 120, 2, 0, true);
    // Where the middle of the shadow is in a row, and how much of it is there
    const auto middle = [&](const FireShade& from, double row) {
        float all = 0, sum = 0;
        for (double column = 50; column <= 110; column += 0.5) {
            const float here = std::min(from.until(static_cast<double>(kX) + column, static_cast<double>(kY) + row), 5.0f);
            all += here;
            sum += here * static_cast<float>(column);
        }
        return sum / std::max(all, 0.01f);
    };
    check(shade.leans[0] > 1 && shade.leans[1] > 1, "a flame that stands free leans to all sides: " + std::to_string(shade.leans[0]) + " and " + std::to_string(shade.leans[1]));
    const FireShade right = leaning(shade, 0), front = leaning(shade, 1);
    const float foot = middle(right, 62) - middle(shade, 62), further = middle(right, 88) - middle(shade, 88), goes = -shade.leans[0] * (88 - kFoot) / (kFoot - kRow);
    check(std::fabs(foot) < 0.5f, "the foot of a shadow stays while the flame leans: " + std::to_string(foot));
    check(further < 0.5f * goes && further > 1.6f * goes, "and its end goes to the other side: " + std::to_string(further) + " of " + std::to_string(goes));
    check(std::fabs(middle(front, 88) - middle(shade, 88)) < 0.2f, "but not if the flame leans towards it");
}

// A lamp that hangs on a wall lights that and the floor at its foot, to both sides, and the wall stands still while the flame does not.
void test_wall_light(int apart) {
    constexpr float kFire = 8;
    std::vector<Box> wall;
    for (int row = 0; row < 8; row++) wall.push_back({0, row > 0 ? 12 + row : 0, kWide, 13 + row, static_cast<float>(56 - 7 * row), true});
    const HeightMap heights = room_of(wall);
    FireRays rays;
    const FireShade shade = rays.shine(heights, kX + 80, kY + 17, kFire, 120, apart, 0, true);
    const auto until = [&](double column, double row) { return shade.until(static_cast<double>(kX) + column, static_cast<double>(kY) + row); };
    for (const double aside : {-60.0, -45.0, -30.0, 30.0, 45.0, 60.0}) {
        check(until(80 + aside, 24) < 1, "it lights the floor along its wall: " + std::to_string(until(80 + aside, 24)));
        for (int row = 0; row < 7; row++) {
            const float high = heights.at(static_cast<double>(kX) + 80 + aside, static_cast<double>(kY) + 12.5 + row), kept = until(80 + aside, 14.5 + row);
            check(kept < high + 1, "and the wall itself " + std::to_string(high) + " up: " + std::to_string(kept));
        }
    }
    for (int way = 0; way < 2; way++) {
        const FireShade other = leaning(shade, way);
        float most = 0;  // of its light that changes at the foot of the wall
        for (double column = 20; column <= 140; column++) {
            for (double row = 19; row <= 24; row++) {
                const double x = static_cast<double>(kX) + column + 0.5, y = static_cast<double>(kY) + row + 0.5;
                const auto dark = [&](const FireShade& from) { return std::clamp((from.until(x, y) - heights.at(x, y)) / FireShade::kSoft, 0.0f, 1.0f); };
                most = std::max(most, std::fabs(dark(other) - dark(shade)));
            }
        }
        check(most < 0.04f, "which does not move with it: " + std::to_string(most));
    }
}

// The stones of a rough wall have gaps, and a light that hangs in one of them begins before the whole wall.
void test_rough_wall() {
    const auto over = [](float x, float y) { return y > 1 ? -30.0f : x > -2.5f && x < 3 ? 27.0f : x > -3.5f && x <= -2.5f ? -1.0f : 1.0f; };
    float x = 0, y = 0;
    come_out(x, y, over);
    check(over(x, y) <= 0 && y > 4 && std::fabs(x) < 0.1f, "a light on a rough wall begins before its stones and not beside a gap between them");
}

// The same on a wall in the west or in the east, however deep in there its flames are, and with stones on both sides that stand out a little.
void test_side_light(int apart, bool east) {
    constexpr int kRow = 64, kThick = 12;
    constexpr float kFire = 15, kRises = 6;  // so much higher a wall is with each pixel further back
    constexpr int kFoot = 100;
    const int way = east ? 1 : -1;
    for (const float deep : {0.5f, 1.25f, 2.0f, 2.75f, 3.5f, 4.25f}) {
        std::vector<Box> wall;
        const auto add = [&](int first, int top, int bottom) {
            for (int i = first; i < kThick; i++) {
                const int column = east ? kFoot + i : kFoot - 1 - i;
                wall.push_back({column, top, column + 1, bottom, kRises * static_cast<float>(i - first + 1), true});
            }
        };
        add(0, 0, kTall);
        for (const int row : {kRow - 16, kRow + 9}) add(-2, row, row + 7);
        const HeightMap heights = room_of(wall);
        FireRays rays;
        const FireShade shade = rays.shine(heights, kX + kFoot + static_cast<float>(way) * deep, kY + kRow, kFire, 120, apart, 0, true);
        for (const double aside : {-60.0, -48.0, -36.0, 36.0, 48.0, 60.0}) {
            const float dark = shade.until(static_cast<double>(kX) + kFoot - way * 9, static_cast<double>(kY) + kRow + aside);
            check(dark < 1, std::string("a lamp on the wall in the ") + (east ? "east" : "west") + " lights the floor along that " + std::to_string(aside) + " away, from " + std::to_string(deep) + " in there: " + std::to_string(dark));
        }
    }
}

// A lamp in a cell shines out between its bars, and only their sill throws a shadow. What falls from above has one of all of it.
void test_bars() {
    constexpr int kColumn = 6, kRow = 8, kTiles = 20;
    Room room;
    for (int i = 0; i < kTiles; i++) {
        Prop& prop = room.at(Props::kOver, kColumn + i, kRow).prop;
        prop.shape = Prop::kBars;
        prop.at = static_cast<uint8_t>(i == 0 ? 0 : i + 1 == kTiles ? 5 : 1);
        room.at(Props::kLower, kColumn + i, kRow + Jail::kRows - 1).cover = true;  // they stand on the upper floor
    }
    const Props props = room.build();
    check(props.bars.size() == 1, "the front of a cell has bars");
    if (props.bars.empty()) return;
    const Props::Beam& bars = props.bars[0];
    RoomHeights heights;
    heights.upper = HeightMap({static_cast<float>(kLeft), static_cast<float>(kTop), static_cast<float>(kLeft + kColumns * kTile), static_cast<float>(kTop + kRows * kTile)}, 0);
    heights.add(props);
    HeightMap& level = heights.upper;
    const float x = (bars.left + bars.right) / 2 + 20, behind = bars.back - 24, before = bars.front + 14;
    const double sill = static_cast<double>(bars.back + bars.front) / 2;
    HeightMap for_lamps = level;
    for_lamps.rises = level.for_lamps();
    check(level.at(static_cast<double>(x), sill) > 30 && for_lamps.at(static_cast<double>(x), sill) > 5 && for_lamps.at(static_cast<double>(x), sill) < bars.low, "which stand on a sill: " + std::to_string(for_lamps.at(static_cast<double>(x), sill)));
    const auto way = static_cast<size_t>(static_cast<int>(sill) - kTop) * static_cast<size_t>(level.width) + static_cast<size_t>((bars.left + bars.right) / 2) - static_cast<size_t>(kLeft);
    check(!level.under.empty() && level.under[way] > 25 * HeightMap::kSteps && level.under[way] < level.rises[way], "light gets below the wall over the way between them");
    FireRays rays;
    const auto until = [&](float down) { return rays.shine(level, x, behind, 30, 120, 2).until(static_cast<double>(x), static_cast<double>(down)); };
    check(until(before) < 1 && until(bars.front + 3) > 1, "a lamp behind them lights the floor before the shadow of the sill: " + std::to_string(until(before)));
    level.through.clear();
    check(until(before) > 20, "and would not if they were a wall: " + std::to_string(until(before)));
}

// She who stands in a basin of the fairies leans out over its water. A lamp beside her shines past her, onto the rim on the other side.
void test_statue() {
    const Sheet sheet;
    const auto piece = std::find_if(std::begin(kPieceTable), std::end(kPieceTable), [](const Piece& one) { return one.left == 28 && one.top == 0; });
    constexpr int kColumn = 12, kRow = 8;
    Room room;
    for (int at = 0; at < piece->width * piece->height; at++) room.at(Props::kUpper, kColumn + at % piece->width, kRow + at / piece->width).prop = sheet.prop(static_cast<uint32_t>(piece->tile(at)), Sheet::kWall);
    const Props props = room.build();
    check(props.bars.size() == 1, "a statue in a basin is slender");
    if (props.bars.empty()) return;
    const Props::Beam& over = props.bars[0];
    RoomHeights heights;
    heights.upper = HeightMap({static_cast<float>(kLeft), static_cast<float>(kTop), static_cast<float>(kLeft + kColumns * kTile), static_cast<float>(kTop + kRows * kTile)}, 0);
    heights.add(props);
    HeightMap& level = heights.upper;
    const float row = (over.back + over.front) / 2;
    FireRays rays;
    const auto on_rim = [&] { return rays.shine(level, over.left - 28, row, 36, 150, 2).until(static_cast<double>(over.right) - 2.5, static_cast<double>(row)); };
    const float past = on_rim();
    check(past < 7, "and a lamp lights the rim behind her: " + std::to_string(past));
    level.through.clear();
    check(on_rim() > 10, "which it would not if she were a wall: " + std::to_string(on_rim()));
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
    test_turned();
    test_brinks();
    test_fire(2);
    test_fire(4);
    test_stand(2);
    test_stand(4);
    test_hearth(2);
    test_hearth(4);
    test_ends(2);
    test_ends(4);
    test_edge_of_floor(2);
    test_edge_of_floor(4);
    test_leaning();
    test_wall_light(2);
    test_wall_light(4);
    for (const bool east : {false, true}) test_side_light(2, east), test_side_light(4, east);
    test_rough_wall();
    test_bars();
    test_statue();
    return result();
}
