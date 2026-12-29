// What the view builds from many tiles at once, each on a piece of land that is just large enough: houses, hedges, bridges, tracks, counters. And what
// belongs to no tile.
#include <algorithm>
#include <cmath>
#include <utility>

#include "catalogue/gather.h"
#include "view/all_around.h"
#include "view/coal_pits.h"
#include "view/counters.h"
#include "view/crystals.h"
#include "view/logs.h"
#include "view/pieces.h"
#include "view/plants.h"
#include "view/village_models.h"
#include "view/young_wood.h"

namespace beyond {

namespace {

constexpr int kSeed = 1234;
using Land = std::shared_ptr<Plot>;

void add_houses(Bodies& to) {
    // Where the sheet has a roof and the front below it (houses.cpp). The game lays most houses 12 tiles wide and their roofs 8 deep, and repeats what is
    // between the corners: of a tiled roof one column and one row, of the others all that is there.
    constexpr int kWide = 12, kRoof = 8, kFront = 2, kDoor = kWide / 2 - 2;
    constexpr struct { int left, top, front_left, front_top, door_top; const char* key; } kTiled[] = {
        {0, 76, 0, 82, 78, "house 0"}, {7, 76, 0, 82, 78, "house 1"}, {18, 79, 0, 82, 78, "house 2"}, {0, 84, 0, 90, 86, "house 3"},
    };
    const auto decorate = [](Plot& land, int column, int from_column, int from_row, int columns) {
        for (int at = 0; at < columns * kFront; at++) land.decorate(column + at % columns, kRoof + at / columns, from_column + at % columns, from_row + at / columns);
    };
    for (const auto& kind : kTiled) {
        constexpr int kCorner = 3, kDrawn = 7, kEaves = 4;
        const Land land = std::make_shared<Plot>(kWide, kRoof + kFront);
        for (int at = 0; at < kWide * kRoof; at++) {
            const int column = at % kWide, row = at / kWide, last = column - (kWide - kDrawn);
            land->put(Props::kOver, column, row, kind.left + std::max(std::min(column, kCorner), last), kind.top + (row < 2 ? row : std::max(row - (kRoof - 2 - kEaves), 1)));
        }
        for (int at = 0; at < kWide * kFront; at++) {
            const int column = at % kWide;
            land->put(Props::kUpper, column, kRoof + at / kWide, kind.front_left + (column == 0 ? 0 : column == kWide - 1 ? kDrawn - 1 : 1 + (column - 1) % 2), kind.front_top + at / kWide);
        }
        decorate(*land, kDoor, 14, kind.door_top, 4);
        for (const int column : {kDoor - 3, kDoor + 4}) decorate(*land, column, 8, kind.front_top, 3);
        add_land(to, kind.key, "", land, true);
    }
    const Land boards = std::make_shared<Plot>(kWide, kRoof + kFront), leaves = std::make_shared<Plot>(kWide, kRoof + kFront);
    for (int at = 0; at < kWide * kRoof; at++) {
        const int column = at % kWide, row = at / kWide;
        const auto part = [](int place, int all, int drawn) { return place == 0 ? 0 : place == all - 1 ? drawn - 1 : 1 + (place - 1) % (drawn - 2); };
        boards->put(Props::kOver, column, row, 11 + part(column, kWide, 3), 82 + part(row, kRoof, 3));
        leaves->put(Props::kOver, column, row, 7 + part(column, kWide, 4), 84 + part(row, kRoof, 4));
    }
    for (int at = 0; at < kWide * kFront; at++) {
        constexpr int kStones[kWide] = {7, 8, 9, 10, 10, 11, 12, 7, 7, 8, 9, 10};  // with the door in the middle, which is one row further up on the sheet
        const int column = at % kWide, row = at / kWide, stone = kStones[column];
        boards->put(Props::kUpper, column, kRoof + row, column == 0 ? 11 : column == kWide - 1 ? 13 : 12, 85 + row);
        leaves->put(Props::kUpper, column, kRoof + row, stone, (stone == 11 || stone == 12 ? 87 : 88) + row);
    }
    decorate(*boards, kDoor, 14, 78, 4);
    for (int column = kDoor + 4; column < kWide - 1; column++) decorate(*boards, column, 13, 87, 1);  // tools and jars
    add_land(to, "house 4", "", boards, true);
    add_land(to, "house 5", "", leaves, true);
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
    // A hedge that ends in the east and in the south, and its corner: for each row, and within it for each tile, its row on the sheet from here on
    constexpr int kLeft = 40, kTop = 76;
    constexpr const char *kColumns[] = {"012224", "012224", "012224", "01", "01", "04", "04"}, *kRows[] = {"000000", "111114", "222225", "22", "22", "44", "55"};
    const Land hedge = std::make_shared<Plot>(6, static_cast<int>(std::size(kRows)));
    for (int row = 0; row < static_cast<int>(std::size(kRows)); row++) {
        for (int column = 0; kRows[row][column]; column++) hedge->put(Props::kUpper, column, row, kLeft + kColumns[row][column] - '0', kTop + kRows[row][column] - '0');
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

// These roots are visible only from behind the player. Use the same view for the catalogue.
void add_roots(Bodies& to) {
    Body roots;
    roots.key = "long roots";
    roots.build = [](bool fine, Built& built) {
        const bool around = AllAround::is_on();
        AllAround::set(true);
        Props props;
        props.width = 8;
        props.height = 10;
        props.x = 872;
        props.y = 656;
        props.cells.resize(static_cast<size_t>(props.width * props.height * Props::kPlanes));
        props.trunks.push_back({904, 719, 11, false, 1, false, true});
        PropBuilder builder(props, {true, fine});
        build_young_wood(builder, props, fine);
        builder.finish();
        AllAround::set(around);
        for (const Props::Kind kind : {Props::kPlants, Props::kWood}) {
            const Props::Range range = props.between(Props::kOnUpper, -1e6, 1e6, kind);
            const auto first = props.corners.begin() + 4 * range.first;
            for (auto it = first; it != first + 4 * range.count; ++it) {
                Corner c = *it;
                c.x -= static_cast<float>(props.x);
                c.y -= static_cast<float>(props.y);
                built.plants.push_back(c);
            }
        }
    };
    to.push_back(std::move(roots));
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
    // The one of the forge, and the one of the first room, which is twice as wide.
    for (const int wide : {4, 8}) {
        constexpr int kDeep = 6;
        std::vector<int> coals;
        for (int at = 0; at < wide * kDeep; at++) {
            // Its last two rows are its front, where two columns of the sheet take turns. Above them it has the coals in one column and in one row.
            const int column = at % wide, row = at / wide, ends = column == wide - 1;
            const bool is_front = row >= kDeep - 2;
            const int across = column == 0 ? 0 : is_front ? (ends ? 3 : 2 - column % 2) : 1 + ends;
            coals.push_back((76 + (is_front ? row - 2 : std::min(row, 1))) * Sheet::kColumns + 118 + across);
        }
        Body pit;
        pit.key = "coal pit";
        pit.state = wide > 4 ? "wide" : "";
        pit.drawing = drawing_of(std::move(coals), wide);
        pit.build = modelled([wide](Modeller& model) { add_coal_pit(model, wide * kTile, kDeep * kTile, kSeed); });
        to.push_back(std::move(pit));
    }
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
    add_roots(to);
    add_ways(to);
    add_counter(to);
    add_of_mines(to);
}

}  // namespace beyond
