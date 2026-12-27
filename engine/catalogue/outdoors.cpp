// What the view builds from many tiles at once, each on a piece of land that is just large enough: houses, hedges, bridges, tracks, counters. And what
// belongs to no tile.
#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

#include "catalogue/gather.h"
#include "view/coal_pits.h"
#include "view/counters.h"
#include "view/crystals.h"
#include "view/logs.h"
#include "view/pieces.h"
#include "view/plants.h"
#include "view/village_models.h"

namespace beyond {

namespace {

constexpr int kSeed = 1234;
using Land = std::shared_ptr<Plot>;

void add_land(Bodies& to, const char* key, const char* state, const Land& land, bool snows = false) {
    Body body;
    body.key = key;
    body.state = state;
    body.drawing = land->drawing();
    body.build = [land](bool fine, Built& built) { land->build(fine, built); };
    to.push_back(body);
    if (!snows) return;
    body.state = *state ? std::string(state) + ", in winter" : "in winter";
    body.build = [land](bool fine, Built& built) { land->build(fine, built, true); };
    to.push_back(std::move(body));
}

void add_houses(Bodies& to) {
    // Where the sheet has a roof, how large that is, and the front below it: its first tile and how wide it is (houses.cpp)
    constexpr struct { int left, top, wide, high, front_left, front_top, front_wide, wall_wide, wall_high; const char* key; } kKinds[] = {
        {0, 76, 7, 6, 0, 82, 7, 12, 8, "house 0"}, {7, 76, 7, 6, 0, 82, 7, 12, 8, "house 1"},    {18, 79, 7, 6, 0, 82, 7, 12, 8, "house 2"},
        {0, 84, 7, 6, 0, 90, 7, 12, 8, "house 3"}, {11, 82, 3, 3, 11, 85, 3, 8, 6, "house 4"}, {7, 84, 4, 4, 7, 88, 4, 10, 7, "house 5"},
    };
    for (const auto& kind : kKinds) {
        const Land land = std::make_shared<Plot>(kind.wall_wide, kind.wall_high + 2);
        for (int at = 0; at < kind.wall_wide * (kind.wall_high + 2); at++) {
            const int column = at % kind.wall_wide, row = at / kind.wall_wide;
            // The first and the last column of a drawing are its ends.
            const auto part = [](int place, int all, int drawn) { return place == 0 ? 0 : place == all - 1 ? drawn - 1 : 1 + (place - 1) % std::max(drawn - 2, 1); };
            if (row < kind.wall_high) land->put(Props::kOver, column, row, kind.left + part(column, kind.wall_wide, kind.wide), kind.top + part(row, kind.wall_high, kind.high));
            else land->put(Props::kUpper, column, row, kind.front_left + part(column, kind.wall_wide, kind.front_wide), kind.front_top + row - kind.wall_high);
        }
        const bool golden = kind.front_top == 90;
        if (kind.front_top == 82 || golden) {
            land->decorate(kind.wall_wide / 2 - 2, kind.wall_high, 14, golden ? 86 : 78);
            for (const int across : {1, kind.wall_wide - 4}) land->decorate(across, kind.wall_high, 8, golden ? 90 : 82);
        }
        add_land(to, kind.key, "", land, true);
    }
}

void add_hut(Bodies& to) {
    const Land land = std::make_shared<Plot>(10, 9);
    const auto mat = [&](int plane, int across, int down, int from_column, int from_row) { land->put(plane, across, down, from_column, from_row); };
    for (int i = 0; i < 40; i++) mat(Props::kOver, i % 10, i / 10, i % 10 == 0 ? 18 : i % 10 == 9 ? 20 : 19, i < 10 ? 89 : 90);
    for (int i = 0; i < 12; i++) mat(Props::kOver, 3 + i % 4, 4 + i / 4, 19, i < 8 ? 90 : 91);
    for (const int across : {0, 1, 8, 9}) mat(Props::kUpper, across, 4, across == 0 ? 18 : across == 9 ? 20 : 19, 91);
    mat(Props::kUpper, 2, 4, 17, 90);
    mat(Props::kUpper, 7, 4, 17, 89);
    for (const int across : {2, 7}) {
        mat(Props::kUpper, across, 5, across == 2 ? 18 : 20, 90);
        mat(Props::kUpper, across, 6, across == 2 ? 18 : 20, 91);
    }
    for (int i = 0; i < 6; i++) {
        for (const int across : {0, 8}) mat(Props::kUpper, across + i % 2, 5 + i / 2, 15 + i % 2, 89 + i / 2);
        for (const int across : {2, 6}) {
            if (7 + i / 2 < 9) mat(Props::kUpper, across + i % 2, 7 + i / 2, 15 + i % 2, 89 + i / 2);
        }
    }
    for (const int across : {4, 5}) mat(Props::kUpper, across, 7, 11 + across, 86), mat(Props::kUpper, across, 8, 17, 91);
    add_land(to, "hut", "", land, true);
}

void add_growing(Bodies& to) {
    // A hedge of five tiles by three, and the stones below it
    const Land hedge = std::make_shared<Plot>(6, 4);
    for (int at = 0; at < 6 * 4; at++) {
        const int column = at % 6, row = at / 6, from = column == 0 ? 0 : column == 5 ? 4 : 1 + (column - 1) % 3;
        hedge->put(Props::kUpper, column, row, 40 + from, row == 3 ? 81 : 76 + (row == 0 ? 0 : row == 2 ? 4 : 2));
    }
    add_land(to, "hedge", "", hedge, true);
}

void add_ways(Bodies& to) {
    const Land across = std::make_shared<Plot>(12, 8), along = std::make_shared<Plot>(8, 10);
    for (int at = 0; at < 12 * 8; at++) {
        const int column = at % 12, row = at / 12;
        across->put(Props::kUpper, column, row, column == 0 ? 26 : column == 11 ? 29 : 27 + column % 2, 76 + (row < 2 ? row : row < 6 ? 2 : row - 3));
    }
    for (int at = 0; at < 8 * 10; at++) {
        const int column = at % 8, row = at / 8;
        along->put(Props::kUpper, column, row, 30 + (column < 2 ? column : column < 6 ? 2 : column - 3), row == 0 ? 76 : row == 9 ? 79 : 77 + row % 2);
    }
    add_land(to, "bridge", "from west to east", across, true);
    add_land(to, "bridge", "from north to south", along, true);
    const Land bank = std::make_shared<Plot>(2, 2);
    bank->put(Props::kUpper, 1, 0, 113, 36);
    bank->put(Props::kUpper, 0, 0, 113, 34);
    bank->put(Props::kUpper, 0, 1, 113, 35);
    add_land(to, "bank stakes", "", bank);
    const Land stakes = std::make_shared<Plot>(5, 3);
    for (int column = 0; column < 5; column++) {
        for (int row = 0; row < 3; row++) stakes->put(row == 2 ? Props::kUpper : Props::kOver, column, row, 18, 76 + row);
    }
    add_land(to, "palisade", "", stakes, true);

    // A track that comes from the south, turns to the east, and leaves the floor there. `carried`: beams hold it.
    const auto lay = [](Plot& land, int column, int row, int from_column, int from_row, bool carried) {
        PropCell& cell = land.at(Props::kUpper, column, row);
        cell.prop.shape = Prop::kBuilt;
        cell.tile = static_cast<uint16_t>(from_row * Sheet::kColumns + from_column);
        cell.cover = !carried;
    };
    const Land track = std::make_shared<Plot>(12, 8);
    for (int at = 0; at < 4; at++) lay(*track, at % 2, at / 2, 124 + at % 2, 76 + at / 2, false);
    for (int at = 0; at < 2 * 6; at++) lay(*track, at % 2, 2 + at / 2, 122 + at % 2, 76, false);
    for (int at = 0; at < 10 * 2; at++) lay(*track, 2 + at % 10, at / 10, 122, 77 + at / 10, at % 10 >= 4);
    add_land(to, "track", "", track);
}

void add_counter(Bodies& to) {
    const Land land = std::make_shared<Plot>(5, 5);
    constexpr struct { int column, row, from_column, from_row; } kTiles[] = {
        {0, 0, 2, 0}, {1, 0, 4, 0}, {0, 1, 1, 1}, {1, 1, 0, 1}, {0, 2, 1, 1}, {1, 2, 0, 2}, {2, 2, 3, 0}, {3, 2, 3, 0}, {4, 2, 4, 0}, {0, 3, 2, 1}, {1, 3, 3, 1},
        {2, 3, 3, 1}, {3, 3, 3, 1}, {4, 3, 4, 1}, {0, 4, 2, 2}, {1, 4, 3, 2}, {2, 4, 3, 2}, {3, 4, 3, 2}, {4, 4, 4, 2},
    };
    for (const auto& tile : kTiles) land->put(Props::kUpper, tile.column, tile.row, 80 + tile.from_column, 80 + tile.from_row);
    add_land(to, "counter", "around a corner", land);
}

void add_of_mines(Bodies& to) {
    Body pit;
    pit.key = "coal pit";
    pit.drawing = drawing_of(118, 76, 4, 4);
    pit.build = modelled([](Modeller& model) { add_coal_pit(model, 4 * kTile, 4 * kTile, kSeed); });
    to.push_back(std::move(pit));
    for (const bool across : {true, false}) {
        Body log;
        log.key = "log";
        log.state = across ? "from west to east" : "from north to south";
        log.drawing = across ? drawing_of(130, 98, 4, 1) : drawing_of(134, 94, 1, 4);
        log.build = modelled([across](Modeller& model) { add_bridge_log(model, 4 * kTile, across, kSeed); });
        to.push_back(std::move(log));
    }
    for (const Small& small : kSmallTable) {
        if (small.is_mushroom()) continue;  // which the meadow has
        Body crystal;
        crystal.key = at("crystal", small.column, small.row);
        if (std::any_of(to.begin(), to.end(), [&](const Body& other) { return other.key == crystal.key; })) crystal.key += " too";
        const auto tile_at = [](int pixel) { return static_cast<int>(std::floor(static_cast<double>(pixel) / kTile)); };
        const int left = tile_at(small.left), top = tile_at(small.top);  // Some reach into the tiles beside their own.
        crystal.drawing = drawing_of(small.column + left, small.row + top, tile_at(small.right - 1) - left + 1, tile_at(small.bottom - 1) - top + 1);
        crystal.drawing.x = left * kTile - (small.left + small.right) / 2.0;
        crystal.drawing.y = top * kTile - small.bottom;
        crystal.build = modelled([&small](Modeller& model) { add_small_crystal(model, small, kSeed); });
        to.push_back(crystal);
        crystal.state = "grown out of a wall";
        crystal.place = Body::kHangs;
        crystal.build = [&small](bool fine, Built& built) {
            Modeller modeller(space_on_floor(0, 0, 0, 0, 0), fine, built.seen);
            add_grown_crystals(modeller, small, {1, 0, 0}, {0, 1, 0}, kSeed);
            built.ground = {{0, 0, 0}, {1, 0, 0}, {0, 0, -1}};
        };
        to.push_back(std::move(crystal));
    }
}

}  // namespace

void add_outdoors(Bodies& to) {
    add_houses(to);
    add_hut(to);
    add_growing(to);
    add_ways(to);
    add_counter(to);
    add_of_mines(to);
}

}  // namespace beyond
