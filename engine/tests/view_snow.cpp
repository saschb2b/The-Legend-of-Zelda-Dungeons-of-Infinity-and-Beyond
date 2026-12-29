// Winter in the village (view/snow.h): cushions on whatever is level (view/snow_caps.h), blankets on hedges (view/hedge_snow.h) and on the roofs of
// houses (view/house_snow.cpp), ice in the troughs, the snowman above the square, and the evening on which the year ends (view/lanterns.h).
// view_ground.cpp has the snow that one walks on.
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/cells.h"
#include "view/fires.h"
#include "view/height_map.h"
#include "view/hedge_snow.h"
#include "view/houses.h"
#include "view/lanterns.h"
#include "view/lighting.h"
#include "view/mood.h"
#include "view/paint_box.h"
#include "view/prop_builder.h"
#include "view/snow_caps.h"
#include "view/snowman.h"
#include "view/village_models.h"
#include "view_scenery.h"

using namespace beyond;

namespace {

using Corners = std::vector<Corner>;

bool shows(const Corner& corner, PaintBox::Colour colour) {
    const Modeller::Paint paint = painted(colour, Matter::kSand);
    return corner.v >= Modeller::kPlain && is_near(corner.u, paint.column) && is_near(std::fmod(corner.v, Modeller::kPlain), paint.row);
}
bool is_made_of(const Corner& corner, Matter::Kind matter) { return static_cast<int>(corner.colour >> 24 & 31) == matter; }

// Only the faces for whose first corner that is true
template <typename Is>
Corners only(const Corners& corners, Is&& is) {
    Corners some;
    for (size_t at = 0; at + 4 <= corners.size(); at += 4) {
        if (is(corners[at])) some.insert(some.end(), corners.begin() + static_cast<ptrdiff_t>(at), corners.begin() + static_cast<ptrdiff_t>(at + 4));
    }
    return some;
}
Corners snow_in(const Corners& corners) { return only(corners, [](const Corner& corner) { return shows(corner, PaintBox::kSnow); }); }

// How high the highest face is above a place, and whether that is snow
struct Top {
    double z = -1e6;
    bool snow = false;
};
Top top_at(const Corners& corners, double x, double y) {
    Top top;
    for (size_t at = 0; at + 4 <= corners.size(); at += 4) {
        const Corner* const quad = &corners[at];
        if (is_shade(*quad)) continue;
        for (const auto& [i, j, k] : {std::array{0, 1, 2}, {0, 2, 3}, {0, 1, 3}, {1, 2, 3}}) {
            const Corner &a = quad[i], &b = quad[j], &c = quad[k];
            const double ab_x = b.x - a.x, ab_y = b.y - a.y, ac_x = c.x - a.x, ac_y = c.y - a.y, all = ab_x * ac_y - ab_y * ac_x;
            if (std::fabs(all) < 1e-6) continue;
            const double to_b = ((x - a.x) * ac_y - (y - a.y) * ac_x) / all, to_c = (ab_x * (y - a.y) - ab_y * (x - a.x)) / all;
            if (to_b < 0 || to_c < 0 || to_b + to_c > 1) continue;
            const double z = a.z + (b.z - a.z) * to_b + (c.z - a.z) * to_c;
            if (z > top.z) top = {z, shows(*quad, PaintBox::kSnow)};
        }
    }
    return top;
}

template <typename Add>
Corners made(bool fine, const Add& add) {
    Corners corners;
    Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, corners);
    add(to);
    return corners;
}

// --- Cushions --------------------------------------------------------------------------------------------------------

void test_cushions() {
    constexpr double kWide = 20, kDeep = 14, kHigh = 9;
    const Modeller::Paint wood = painted(PaintBox::kUmber, Matter::kWood);
    for (const bool fine : {true, false}) {
        const std::string way = fine ? "" : ", also with fewer faces";
        const Corners table = made(fine, [&](Modeller& to) { to.block({0, 0, 0}, {kWide, kDeep, kHigh}, 1, wood); });
        SnowCap cap;
        if (!fine) cap.cell = 2, cap.joins = 2;
        Corners snowy = table;
        cover_with_snow(snowy, cap);
        const Corners snow = snow_in(snowy), rest = only(snowy, [](const Corner& corner) { return !shows(corner, PaintBox::kSnow); });
        const Extent size = extent_of(snow);
        check(snow.size() + rest.size() == snowy.size() && rest.size() == table.size(), "snow comes to what is there, and takes nothing away" + way);
        const double little = cap.cell * cap.joins / 4;
        check(size.left > -little && size.right < kWide + little && size.back > -little && size.front < kDeep + little, "a cushion hangs over no edge" + way + told(size));
        check(size.low > kHigh - 1.2 && size.high > kHigh + 0.8 * cap.thick && size.high < kHigh + 1.3 * cap.thick, "and is as thick as it should be" + way + told(size));
        check(top_at(snowy, kWide / 2, kDeep / 2).snow && top_at(snow, kWide / 2, kDeep / 2).z > top_at(snow, 0.7, kDeep / 2).z + 0.3, "it is round: lower at its edge than in its middle" + way);

        SnowCap none = cap;
        none.much = [](const Vector&) { return 0.0; };
        Corners bare = table;
        cover_with_snow(bare, none);
        check(bare.size() == table.size(), "where none stays there is none" + way);
    }
    const auto faces = [&](double cell, double joins) {
        Corners snowy = made(false, [&](Modeller& to) { to.block({0, 0, 0}, {kWide, kDeep, kHigh}, 1, wood); });
        SnowCap cap;
        cap.cell = cell, cap.joins = joins;
        cover_with_snow(snowy, cap);
        return snow_in(snowy).size() / 4;
    };
    check(faces(2, 2) * 2 < faces(2, 1) && faces(1, 4) * 8 < faces(1, 1), "cells that become one face are fewer faces: " + std::to_string(faces(2, 2)) + " of " + std::to_string(faces(2, 1)) + " and " + std::to_string(faces(1, 4)) + " of " + std::to_string(faces(1, 1)));
    // Two steps of a stair
    Corners steps = made(true, [&](Modeller& to) { to.block({0, 0, 0}, {kWide, 8, 14}, 0.4, wood), to.block({0, 8, 0}, {kWide, 16, 6}, 0.4, wood); });
    cover_with_snow(steps, {});
    const Corners on_both = snow_in(steps);
    bool joins = false;
    for (size_t at = 0; at + 4 <= on_both.size(); at += 4) {
        const Extent face = extent_of({on_both[at], on_both[at + 1], on_both[at + 2], on_both[at + 3]});
        joins = joins || face.high - face.low > 3;
    }
    check(!joins && top_at(on_both, 10, 4).z > 14 && top_at(on_both, 10, 12).z > 6 && top_at(on_both, 10, 12).z < 9, "each of two steps has its own, and nothing hangs between them");

    const auto gets_some = [](const auto& add) {
        Corners corners = made(true, add);
        cover_with_snow(corners, {});
        return !snow_in(corners).empty();
    };
    check(!gets_some([&](Modeller& to) { to.surface(4, 4, wood, [](double across, double below) { return Vector{across * 20, below * 6, (1 - below) * 20}; }); }), "from what is steep it slides off");
    check(!gets_some([](Modeller& to) { to.block({0, 0, 0}, {16, 16, 4}, 0.5, painted(PaintBox::kDimGlow, Matter::kFire)); }), "what burns melts it");
    Corners plank = made(false, [&](Modeller& to) { to.surface(1, 1, wood, [](double across, double below) { return Vector{across * 24, below * 2, 3}; }); });
    SnowCap broad;
    broad.cell = 2;
    cover_with_snow(plank, broad);
    check(snow_in(plank).empty(), "nothing lies on what is as narrow as the pieces that it is made of, for it would be a flat strip");
    // Shadows lie on the boards of a bridge as on a floor, and so they do on its snow.
    for (const uint8_t flags : {uint8_t{0}, uint8_t{kLies}}) {
        Corners board = made(true, [&](Modeller& to) { to.block({0, 0, 0}, {24, 12, 1}, 0.4, painted(PaintBox::kUmber, Matter::kWood, 1, 0.75, flags)); });
        cover_with_snow(board, {});
        const Corners snow = snow_in(board);
        check(!snow.empty() && std::all_of(snow.begin(), snow.end(), [&](const Corner& corner) { return (corner.colour >> 24 & kLies) == flags; }), "snow lies as low as what it covers");
    }
    check(!gets_some([&](Modeller& to) { to.rod({{{0, 0, 6}, 0.7}, {{20, 0, 6}, 0.7}}, wood); }), "and on a thin rail nothing stays");
    // The rail of a fence is only a little wider than what its snow needs.
    const VillageModel rail = find_wooden_body(27, 84)->model;
    for (const bool fine : {true, false}) {
        int bare = 0;
        for (int seed = 0; seed < 4096; seed += 64) {
            Corners corners = made(fine, [&](Modeller& to) { rail(to, seed); });
            SnowCap cap;
            if (!fine) cap.cell *= 2;
            cover_with_snow(corners, cap);
            if (snow_in(corners).empty()) bare++;
        }
        check(bare == 0, "snow lies on every rail of a fence" + std::string(fine ? "" : ", also with fewer faces") + ", bare: " + std::to_string(bare));
    }
}

// --- Hedges ----------------------------------------------------------------------------------------------------------

constexpr int kHedgeWide = 14, kHedgeDeep = 10;  // tiles of one that is clipped flat
constexpr double kHedgeHigh = 11;

HedgeTile hedge_tile(int column, int row) {
    HedgeTile tile;
    tile.x = 40 + column * kTile;
    tile.y = 72 + row * kTile;
    tile.z = kHedgeHigh;
    tile.deep = 33;
    tile.snows = true;
    tile.open[HedgeTile::kWest] = column == 0;
    tile.open[HedgeTile::kEast] = column == kHedgeWide - 1;
    tile.open[HedgeTile::kNorth] = row == 0;
    tile.open[HedgeTile::kSouth] = row == kHedgeDeep - 1;
    return tile;
}

// Whether every corner of one of them on their common edge lies on an edge of the other, too. Its own round edges do not count: what of them faces away is not made.
bool meet(const Corners& one, const Corners& other, bool down, double line) {
    const auto along = [&](const Corner& corner) { return static_cast<double>(down ? corner.x : corner.y); };
    const auto on_line = [&](const Corner& corner) { return is_near(down ? corner.y : corner.x, line, 1e-3); };
    for (const Corner& corner : one) {
        if (!on_line(corner) || corner.z < static_cast<float>(kHedgeHigh + 1)) continue;
        double nearest = 1e6;
        for (size_t at = 0; at + 4 <= other.size(); at += 4) {
            for (const auto& [i, j] : {std::pair<size_t, size_t>{0, 1}, {1, 3}, {3, 2}, {2, 0}}) {
                const Corner &a = other[at + i], &b = other[at + j];
                if (!on_line(a) || !on_line(b)) continue;
                const double from = along(a), wide = along(b) - from, part = std::fabs(wide) < 1e-6 ? 0 : std::clamp((along(corner) - from) / wide, 0.0, 1.0);
                nearest = std::min(nearest, std::hypot(from + wide * part - along(corner), a.z + (b.z - a.z) * part - corner.z));
            }
        }
        if (nearest > 0.12) return false;
    }
    return true;
}

void test_hedges() {
    for (const bool fine : {true, false}) {
        const std::string way = fine ? "" : ", also with fewer faces";
        std::vector<Corners> tiles;
        for (int i = 0; i < kHedgeWide * kHedgeDeep; i++) tiles.push_back(cover_hedge(hedge_tile(i % kHedgeWide, i / kHedgeWide), fine));
        bool keeps = true, joins = true;
        int covered = 0, bare = 0, seen = 0;
        double over = 0;
        for (int i = 0; i < kHedgeWide * kHedgeDeep; i++) {
            const int column = i % kHedgeWide, row = i / kHedgeWide;
            const HedgeTile tile = hedge_tile(column, row);
            const Corners& snow = tiles[static_cast<size_t>(i)];
            if (!snow.empty()) {
                const Extent size = extent_of(snow);
                const double beyond[] = {tile.y - size.back, size.right - tile.x - kTile, size.front - tile.y - kTile, tile.x - size.left};
                for (int side = 0; side < HedgeTile::kSides; side++) keeps = keeps && beyond[side] < (tile.open[side] ? 3.3 : 1e-3), over = std::max(over, beyond[side]);
                keeps = keeps && size.high < tile.z + 3.5 && size.low > tile.z - 6;
            }
            if (column + 1 < kHedgeWide) joins = joins && meet(snow, tiles[static_cast<size_t>(i + 1)], false, tile.x + kTile) && meet(tiles[static_cast<size_t>(i + 1)], snow, false, tile.x + kTile);
            if (row + 1 < kHedgeDeep) joins = joins && meet(snow, tiles[static_cast<size_t>(i + kHedgeWide)], true, tile.y + kTile);
            for (int spot = 0; spot < 16; spot++) {
                const bool has = top_at(snow, tile.x + (spot % 4 + 0.5) * 2, tile.y + (spot / 4 + 0.5) * 2).z > 0;
                seen++, covered += has, bare += !has;
            }
        }
        check(keeps, "the blanket on a hedge ends with it, or hangs a little over its edge" + way);
        check(over > 0.8, "that it does at some places" + way + ": " + std::to_string(over));
        check(joins, "and it goes on from tile to tile without a seam" + way);
        check(covered > seen / 2 && bare > seen / 20, "most of it is white, and leaves come through here and there" + way + ": " + std::to_string(covered) + " of " + std::to_string(seen));
    }
}

// --- Houses ----------------------------------------------------------------------------------------------------------

struct Day {
    bool snows = false, evening = false, square = false;
};
Props build_on(const Room& room, bool fine, const Day& day) {
    Props props = room.look();
    props.snows = day.snows;
    props.evening = day.evening;
    props.pole.there = day.square;
    PropBuilder builder(props, fine);
    while (builder.step()) {}
    builder.finish();
    return props;
}

void test_awnings() {
    House house;
    house.columns = 12, house.rows = 8, house.door = 40;
    house.windows = {20, 76};
    house.front = House::Front::kPlaster;
    AllAround::set(true);
    for (const bool fine : {false, true}) {
        for (const bool winter : {false, true}) {
            house.snows = winter;
            Corners wall;
            add_front(space_on_floor(0, 0, 0, 0, 0), house, fine, wall);
            bool soft = true, found = false;
            for (const Corner& corner : wall) {
                if (corner.z < 17 || !shows(corner, PaintBox::kSnow)) continue;
                found = true;
                soft = soft && is_made_of(corner, Matter::kSand);
            }
            check(found == winter && soft, "only in winter the awnings have the same snow as the roof");
        }
    }
    AllAround::set(false);
}

void test_houses() {
    constexpr int kColumn = 8, kRow = 6, kWide = 12, kHigh = 6;
    const double left = kLeft + kColumn * kTile, back = kTop + kRow * kTile, foot = back + kHigh * kTile;
    for (const bool golden : {false, true}) {
        Room room;
        if (golden) room.shop(kColumn, kRow, kWide, kHigh);
        else room.house(kColumn, kRow, kWide, kHigh);
        const House house = find_houses(room.look()).front();
        for (const bool fine : {true, false}) {
            const std::string name = std::string(golden ? "the jeweller's roof" : "a red roof") + (fine ? "" : ", also with fewer faces");
            const Corners summer = bodies(build_on(room, fine, {}), Props::kOnLower), winter = bodies(build_on(room, fine, {true}), Props::kOnLower);
            const Extent before = extent_of(summer), now = extent_of(winter);
            check(winter.size() > summer.size() && !snow_in(winter).empty() && snow_in(summer).empty(), "in winter snow lies on " + name);
            check(now.left > before.left - 1 && now.right < before.right + 1 && now.back > before.back - 2 && now.front < before.front + 1 && now.high < before.high + 6, "the house stays as large as it is under " + name + told(now));
            int white = 0, all = 0;
            for (double y = back + 4; y < foot - 4; y += 2) {
                for (double x = left + 2; x < left + kWide * kTile - 2; x += 2) all++, white += top_at(winter, x, y).snow;
            }
            const double part = static_cast<double>(white) / all;
            check(golden ? part > 0.08 && part < 0.5 : part > 0.25 && part < 0.8, "one still sees which colour it has, " + name + ": " + std::to_string(part));
            if (golden) {
                AllAround::set(true);
                const Corners shop = bodies(build_on(room, fine, {true}), Props::kOnLower);
                AllAround::set(false);
                bool stone = false, snow = false, lies = true;
                for (const Corner& corner : shop) {
                    if (corner.y >= house.y - 2 || corner.z > house.z + 4) continue;
                    if (shows(corner, PaintBox::kSnow)) snow = true;
                    else if (shows(corner, PaintBox::kDarkStone)) stone = true;
                    else continue;
                    lies = lies && (corner.colour >> 24 & kLies);
                }
                check(stone && snow && lies, "the paving behind the jeweller and the snow on it share the shade of the street");
            }
            // Nobody's head meets anything that is not there on other days.
            const auto count_in_door = [&](const Corners& corners) {
                return std::count_if(corners.begin(), corners.end(), [&](const Corner& corner) {
                    return !is_shade(corner) && corner.x > left + house.door && corner.x < left + house.door + 16 && corner.y > foot - 1 && corner.z < kLowerFloor + House::kWall - 3;
                });
            };
            check(count_in_door(summer) == count_in_door(winter), "and nothing hangs or lies in the way through its door below " + name);
        }
    }
}

void test_hut() {
    Room room;
    room.hut(6, 4);
    const Hut hut = find_huts(room.look()).front();
    for (const bool fine : {true, false}) {
        const Corners winter = bodies(build_on(room, fine, {true}), Props::kOnLower);
        const Extent snow = extent_of(snow_in(winter));
        const double middle = hut.x + hut.columns * kTile / 2, join = hut.y + hut.rows * kTile;
        check(top_at(winter, hut.x + kTile, hut.y + 2 * kTile).snow && top_at(winter, middle, join).snow && top_at(winter, middle, join + kTile).snow,
              "snow lies across the reed mat and over the way in");
        check(snow.low > hut.z + Hut::kHigh && snow.high < hut.z + Hut::kHigh + 12, "it stays above the boards and the pillars" + told(snow));
        check(snow_in(bodies(build_on(room, fine, {}), Props::kOnLower)).empty(), "the reed is bare in summer");
    }
}

// Look at the cut end from the four sides. The small cap must rise above the wood all around its centre.
void test_fence_posts() {
    Room room;
    constexpr int kColumn = 8, kRow = 6;
    for (int i = 0; i < 8; i++) room.put_all(Props::kLower, kColumn + i * 2, kRow, 1, 2, i % 2 ? 26 : 29, 84);
    AllAround::set(true);
    for (const bool fine : {false, true}) {
        const Corners winter = bodies(build_on(room, fine, {true}), Props::kOnLower);
        bool covered = true;
        for (int i = 0; i < 8; i++) {
            const double x = kLeft + (kColumn + i * 2) * kTile + 4, y = kTop + kRow * kTile + 11;
            for (const double dx : {-1.0, 1.0}) {
                for (const double dy : {-1.0, 1.0}) covered = covered && top_at(winter, x + dx, y + dy).snow;
            }
        }
        check(covered, "snow covers the middle of every cut end" + std::string(fine ? "" : ", also with fewer faces"));
    }
    AllAround::set(false);
}

// The end of a stake is hardly wider than coarse snow would be fine.
void test_stakes() {
    constexpr int kColumn = 6, kRow = 5, kTiles = 12, kStakes = 2 * kTiles;
    Room room;
    for (int i = 0; i < kTiles; i++) room.put(Props::kLower, kColumn, kRow + i, 113, 35);
    for (const bool fine : {true, false}) {
        const Corners snow = snow_in(bodies(build_on(room, fine, {true}), Props::kOnLower));
        int covered = 0;
        for (int i = 0; i < kStakes; i++) {
            const double x = kLeft + (kColumn + 0.5) * kTile, y = kTop + kRow * kTile + 3.4 + 4 * i;
            covered += std::any_of(snow.begin(), snow.end(), [&](const Corner& corner) { return std::hypot(corner.x - x, corner.y - y) < 1.9; });
        }
        check(covered == kStakes, std::string("every stake at the river has snow on it") + (fine ? "" : ", also with fewer faces") + ": " + std::to_string(covered));
    }
}

// Water in the village freezes, in a trough that stays the same.
void test_ice() {
    int count = 0;
    for (int row = 0; row < 128; row++) {
        for (int column = 0; column < Sheet::kColumns; column++) {
            const VillageBody* const body = find_village_body(column, row);
            if (!body || !body->frozen) continue;
            count++;
            const std::string name = "the one with water at " + std::to_string(column) + ", " + std::to_string(row);
            for (const bool fine : {true, false}) {
                for (const int seed : {1, 2, 3}) {
                    const Corners water = made(fine, [&](Modeller& to) { body->model(to, seed); }), ice = made(fine, [&](Modeller& to) { body->frozen(to, seed); });
                    const Extent before = extent_of(water), now = extent_of(ice);
                    check(is_near(before.left, now.left) && is_near(before.right, now.right) && is_near(before.back, now.back) && is_near(before.front, now.front) && is_near(before.low, now.low) && is_near(before.high, now.high, 0.3),
                          name + " is as large with ice in it" + told(now));
                    check(std::any_of(water.begin(), water.end(), [](const Corner& corner) { return is_made_of(corner, Matter::kCrystal); }) &&
                              std::none_of(ice.begin(), ice.end(), [](const Corner& corner) { return is_made_of(corner, Matter::kCrystal); }),
                          name + " does not shine any more");
                    const auto at_hole = [](const Corner& corner) { return shows(corner, PaintBox::kNight); };
                    const Extent hole = extent_of(only(ice, at_hole));
                    check(hole.right - hole.left > 3 && hole.left > now.left + 3 && hole.right < now.right - 3 && hole.back > now.back + 2 && hole.front < now.front - 2, name + " has a hole to draw from" + told(hole));
                }
            }
        }
    }
    check(count == 2, "a trough and a tub have ice: " + std::to_string(count));
}

// --- The square ------------------------------------------------------------------------------------------------------

void test_square() {
    const Room room;
    for (const bool fine : {true, false}) {
        const std::string way = fine ? "" : ", also with fewer faces";
        const Props summer = build_on(room, fine, {false, false, true}), elsewhere = build_on(room, fine, {true, true, false});
        check(summer.corners.empty() && summer.fires.empty() && elsewhere.corners.empty() && elsewhere.fires.empty(), "nothing of it is there on other days or in other rooms" + way);
        const Props winter = build_on(room, fine, {true, false, true});
        const Extent man = extent_of(bodies(winter, Props::kOnWalls));
        check(bodies(winter, Props::kOnLower).empty() && winter.fires.empty() && !bodies(winter, Props::kOnWalls).empty(), "in winter somebody has built a snowman, and nothing else" + way);
        check(man.left > kLeft + 450 && man.right < kLeft + 490 && man.back > kTop + 440 && man.front < kTop + 475 && man.low > -0.1 && man.high < 30, "he stands on the rocks beside the square" + way + told(man));

        AllAround::set(true);
        const Props behind = build_on(room, fine, {true, false, true});
        const Corners above = bodies(behind, Props::kOnWalls);
        AllAround::set(false);
        // Seen from all sides the bottom of the ball goes a pixel into the rock. Its skirt sits on top.
        const Extent raised = extent_of(above);
        const auto skirt = [](const Corner& at) { return !is_shade(at) && is_near(at.z, kWallHeight) && is_near(std::hypot(at.x - kLeft - 469, at.y - kTop - 459), 7.3, 0.1); };
        const Corners shade = only(behind.corners, is_shade);
        check(std::any_of(above.begin(), above.end(), skirt) && is_near(raised.high, man.high + kWallHeight, 0.1), "his foot lies on the top of the rocks from every side" + way + told(raised));
        check(!shade.empty() && std::all_of(shade.begin(), shade.end(), [](const Corner& at) { return is_near(at.z, kWallHeight + 0.1); }), "his shadow lies there too" + way);

        const Props evening = build_on(room, fine, {true, true, true});
        const Corners hung = bodies(evening, Props::kOnLower), paper = only(hung, [](const Corner& corner) { return is_made_of(corner, Matter::kFire); });
        constexpr double kReach = kLowerFloor + 28;  // higher than anybody is tall
        check(!paper.empty() && extent_of(paper).low > kReach, "on the last evening lanterns hang higher than anybody reaches" + way + told(extent_of(paper)));
        std::vector<Props::Fire> lamps = evening.fires;
        check(lamps.size() >= 3 && lamps.size() <= 6 && std::all_of(lamps.begin(), lamps.end(), [](const Props::Fire& fire) { return fire.kind == RoomFire::kLantern && fire.lower && fire.z > kReach; }),
              "a few of them are lamps, so that bursts of the fireworks have room beside them (Lamps::kMost)" + way);
        constexpr float kSquare = 512;  // The square's room is larger than this one.
        HeightMap heights({static_cast<float>(kLeft), static_cast<float>(kTop), static_cast<float>(kLeft) + kSquare, static_cast<float>(kTop) + kSquare}, static_cast<float>(kLowerFloor));
        heights.add(hung.data(), hung.size() / 4, HeightMap::kBodies);
        check(std::all_of(lamps.begin(), lamps.end(), [&](const Props::Fire& fire) { return heights.at(fire.x, fire.y) == 0.0f; }) && heights.at(kLeft + 149, kTop + 351) > 40, "light passes below them, and only their poles throw a shadow" + way);
        // Its paper breathes as the lamp in it, and none beside it does (Burning::home_of). `u` says by its place in the field of a colour which lamp that is.
        struct Paper { double x, y; int home; };
        std::vector<Paper> papers;
        for (const Corner& corner : paper) {
            papers.push_back({static_cast<double>(corner.x), static_cast<double>(corner.y), Burning::home_of(static_cast<double>(std::fmod(corner.u - Props::kOnCanvas, 4.0f)) - 1.5)});
        }
        for (const Props::Fire& one : lamps) {
            constexpr double kWide = 5, kBeside = 30;
            int own = 0, wrong = 0, together = 0;
            for (const Paper& piece : papers) {
                const double away = std::hypot(piece.x - one.x, piece.y - one.y);
                const bool is_alike = piece.home == Burning::home_of(one.sleeps);
                if (away < kWide) own++, wrong += !is_alike;
                else if (away < kBeside) together += is_alike;
            }
            check(own > 0 && wrong == 0, "the paper breathes as the lamp in it" + way);
            check(together == 0, "and that of the lanterns beside it as others" + way);
        }
        for (const Props::Fire& one : lamps) {
            const auto is_close = [&](const Props::Fire& other) { return &other != &one && std::hypot(other.x - one.x, other.y - one.y) < 60; };
            check(std::none_of(lamps.begin(), lamps.end(), is_close), "and those hang far from each other" + way);
        }
    }
}

// --- Light -----------------------------------------------------------------------------------------------------------

float bright(const Colour& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; }

void test_light() {
    const Mood &evening = mood_of_the_last_evening(), &winter = mood_of_the_winter(), house = mood_of_a_house_in_the_evening();
    check(bright(evening.ambient) + bright(evening.key) < 0.6f, "the last evening is dark enough for the light of a burst (Lighting::light_up)");
    check(evening.ambient.blue > 1.6f * evening.ambient.red && evening.key.blue > evening.key.red, "and blue");
    check(winter.key.red > winter.key.blue && winter.ambient.blue > winter.ambient.red, "by day the sun is golden and the shade is blue");
    check(house.panes > 0 && house.panes < 0.5f * mood_of_a_house().panes && house.sun.blue > house.sun.red, "in a house little and blue light comes through the windows on that evening");
    check(bright(house.ambient) + bright(house.key) > 0.9f * (bright(mood_of_a_house().ambient) + bright(mood_of_a_house().key)), "and it is as bright there as on any other");
    for (const Lighting::Sun& sun : {Lighting::kDay, Lighting::kEvening, Lighting::kWinter, Lighting::kDusk, Lighting::kInside}) {
        const auto length = [](const float (&way)[3]) { return std::hypot(way[0], way[1], way[2]); };
        check(is_near(length(sun.from), 1, 0.005) && is_near(length(sun.shine), 1, 0.005), "the way to the light is 1 long");
        check(sun.fall.across >= 0 && sun.fall.down >= 0 && sun.from[0] < 0 && sun.from[1] < 0, "and shadows fall away from it");
    }
    // Lanterns and panes on that evening
    const auto lamp_of = [](RoomFire::Kind kind) {
        RoomFire fire;
        fire.kind = kind;
        return fire;
    };
    check(lamp_of(RoomFire::kLantern).weight() > lamp_of(RoomFire::kLitPane).weight() && lamp_of(RoomFire::kLitPane).weight() > lamp_of(RoomFire::kPane).weight(), "a lantern counts more than a window, and a lit one more than others");
    for (const RoomFire::Kind kind : {RoomFire::kLitPane, RoomFire::kLantern}) {
        const Lamp lamp = lamp_of(kind).lamp();
        check(lamp.colour.red > 2 * lamp.colour.blue && lamp_of(kind).shape().half == 0, "both are warm, and only their light is drawn");
        check(lamp_of(kind).burns() == Burning::kBehindGlass && lamp_of(kind).own() == Burning::own_of_home(0), "and they breathe as one of the few lamps that a shader knows");
    }
}

}  // namespace

int main() {
    test_cushions();
    test_hedges();
    test_awnings();
    test_houses();
    test_hut();
    test_fence_posts();
    test_stakes();
    test_ice();
    test_square();
    test_light();
    return result();
}
