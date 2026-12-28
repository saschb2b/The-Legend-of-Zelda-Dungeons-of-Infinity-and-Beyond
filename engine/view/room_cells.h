// What each tile of a room is, for the relief with its rim and for the scenery. The game puts the tiles of a whole floor on a few maps, and
// this reads them.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/cells.h"
#include "view/crystals.h"
#include "view/door.h"
#include "view/doorways.h"
#include "view/hangings.h"
#include "view/outlets.h"
#include "view/pilasters.h"
#include "view/props.h"
#include "view/sheet.h"
#include "view/trophies.h"

namespace beyond {

struct RoomTiles {
    // The maps that shape a room. Those that may hold scenery come first from the back to the front, and of them those over the player
    // last.
    enum Map {
        kFloorLower, kWallsLower, kDecorLower, kFloor, kStairs, kStairsDecor, kWalls, kDecor, kHigher, kHighest, kCeiling,
        kWaterLower, kWater,  // water, paths and grass, right on the floors
        kLava,                // below the lower floor, which is open there
        kMaps
    };
    static constexpr int kPropMaps = kCeiling, kFirstOverhead = kHigher;
    static Props::Plane plane_of(int map);
    static Sheet::Use use_of(int map);

    struct Source {
        const uint32_t* tiles = nullptr;
        int columns = 0, rows = 0;
    };
    Source maps[kMaps];
    int column = 0, row = 0;       // of the room's first tile on them
    int columns = 0, rows = 0;     // its size
    double x = 0, y = 0;           // where it lies in the engine's room
    bool is_outdoors = false;
    bool is_arcade = false;        // a house whose walls stay as they are drawn, behind its signs of light
    bool has_bed = false;          // its water runs or stands in a bed of its own (LiquidLook::ground), and none of it on the floor
    // And what else is there, in the engine's room.
    std::vector<Door> doors;
    std::vector<Rectangle> falls;  // waterfalls: the ceiling above them,
    std::vector<Rectangle> curtains;  // and all that is behind their water, down to the end of the foam at their foot
    std::vector<Rectangle> hung;   // lights and curtains on its walls, and never less than what their pictures cover
    std::vector<Rectangle> roots;  // only those curtains: behind them nobody sees which colour the game gave the wall
    std::vector<Rectangle> rooms;  // others that have a ceiling
    std::vector<Rectangle> chests;   // that one sees,
    std::vector<Rectangle> standing;  // and all that never leaves its place on a floor (Level::standing)

    // Beside doors, and all along a wall that is only an illusion, the game has some tiles of a wall once more on the next map, over whoever goes in
    // there. They are no wall of their own and belong into no picture. `under` says what another map has at the same place.
    template <typename Under>
    static bool is_second(int map, uint32_t tile, Under&& under) {
        return tile && ((map == kHighest && tile == under(kWalls)) || (map == kWalls && tile == under(kWallsLower)));
    }
    // Counted from the room's corner. 0 for none, and for those.
    uint32_t at(int map, int across, int down) const {
        const uint32_t tile = on(map, across, down);
        return is_second(map, tile, [&](int other) { return on(other, across, down); }) ? 0 : tile;
    }

private:
    uint32_t on(int map, int across, int down) const {
        const Source& from = maps[map];
        const int x_there = column + across, y_there = row + down;
        if (x_there < 0 || y_there < 0 || x_there >= from.columns || y_there >= from.rows) return 0;
        return from.tiles[static_cast<size_t>(y_there) * static_cast<size_t>(from.columns) + static_cast<size_t>(x_there)];
    }
};

// So many rows below a waterfall the game draws the foam at its foot.
constexpr double kFallFoam = 12;

struct RoomCells {
    CellGrid grid;
    std::vector<PropCell> props;  // the planes of Props one after another
    std::vector<Hanging> hangings;
    std::vector<Pilaster> pilasters;
    std::vector<Doorway> doorways;
    std::vector<RockCrystal> crystals;
    std::vector<Trophy> trophies;
    std::vector<Outlet> outlets;
    Liquid liquids[2] = {};       // that lie on the lower floor and on the upper one
    Rectangle lava;               // around all of it, in the engine's room. Empty for none
};
RoomCells read_cells(const Sheet& sheet, const RoomTiles& tiles);
// The floor beside scenery goes on below it. Two tiles at a time keep to its pattern, and the nearer side comes first. `tile(far)` gives the one
// that lies so many columns to the east in the same map. 0 if there is no bare one.
template <typename Tile>
uint32_t find_bare_floor(const Sheet& sheet, Tile&& tile) {
    const auto is_prop = [&](uint32_t other) { return sheet.prop(other, Sheet::kFloor).shape != Prop::kFlat; };
    const int near = is_prop(tile(-1)) ? 1 : -1;
    for (int far = 2; far <= 8; far += 2) {
        for (const int side : {near, -near}) {
            const uint32_t beside = tile(side * far);
            if (beside && !is_prop(beside)) return beside;
        }
    }
    return 0;
}
// Another number as soon as a tile has changed that read_cells() looks at, or a door. That is found out much sooner than the cells.
uint64_t mark_of(const RoomTiles& tiles);

}  // namespace beyond
