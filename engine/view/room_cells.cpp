#include "view/room_cells.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "draw/tiles.h"
#include "view/all_around.h"
#include "view/ground_reader.h"
#include "view/growth.h"
#include "view/lava_banks.h"
#include "view/pieces.h"
#include "view/tracks.h"
#include "view/wall_cracks.h"
#include "view/wall_styles.h"

namespace beyond {

namespace {

struct Kind {
    Props::Plane plane;
    Sheet::Use use;
};
constexpr Kind kKinds[RoomTiles::kMaps] = {
    {Props::kLower, Sheet::kFloor}, {Props::kLower, Sheet::kWall},    {Props::kLower, Sheet::kWall},    {Props::kUpper, Sheet::kFloor},
    {Props::kUpper, Sheet::kWall},  {Props::kUpper, Sheet::kWall},    {Props::kUpper, Sheet::kWall},    {Props::kUpper, Sheet::kWall},
    {Props::kOver, Sheet::kOverhead}, {Props::kOver, Sheet::kOverhead}, {Props::kOver, Sheet::kOverhead},
    {Props::kLower, Sheet::kFloor}, {Props::kUpper, Sheet::kFloor}, {Props::kLower, Sheet::kFloor},
};

class Reader {
public:
    Reader(const Sheet& sheet, const RoomTiles& tiles) : sheet_(sheet), tiles_(tiles) {}
    RoomCells read();

private:
    using Map = RoomTiles::Map;
    PropCell& prop(int plane, int column, int row) {
        return cells_.props[static_cast<size_t>((plane * tiles_.rows + row) * tiles_.columns + column)];
    }
    // Tiles of the room in the grid, which has a rim.
    size_t at(int column, int row) const { return cells_.grid.at(column + kRim, row + kRim); }

    // The game closes a wall over a door of the lower floor with bricks on both maps, and a corner of a lower wall in the mines has the same piece of
    // an upper one over it. They are no part of the upper walls.
    uint32_t upper_wall(int column, int row) const {
        constexpr uint32_t kToLower = 17;  // columns of the sheet
        const uint32_t tile = tiles_.at(Map::kWalls, column, row);
        const bool is_twice = tile && tiles_.at(Map::kWallsLower, column, row) == tile + kToLower;
        return is_twice || (Sheet::is_lower_wall(tile) && !tiles_.at(Map::kFloor, column, row)) ? 0 : tile;
    }
    void read_scenery();
    bool is_behind_water(int column, int row) const;
    bool has_slab(int column, int row, bool upper) const;
    void put(PropCell& cell, const Prop& found, int map, uint32_t tile) const;
    void put_before_counters();
    void read_plates();
    void read_tracks();
    void read_crystals();
    void read_hangings();
    void read_pilasters();
    bool can_hang(int map, int column, int row, int columns, int rows);
    bool hang(int map, int column, int row, int columns, int rows);
    void read_doorways();
    void read_grid();
    bool is_on_wall(int map, int column, int row) const;
    void read_matters();
    void read_walls();
    void find_liquids();
    void close_borders();
    void close_behind_counters();
    void end_bars();
    void end_cliffs();
    void darken_rim(const Door& door);
    void close_beside_doors();
    void open_ways();

    const Sheet& sheet_;
    const RoomTiles& tiles_;
    RoomCells cells_;
};

RoomCells Reader::read() {
    read_scenery();
    put_before_counters();
    read_plates();
    read_tracks();
    read_crystals();
    read_hangings();
    read_pilasters();
    read_doorways();
    read_grid();
    if (!tiles_.is_outdoors) close_borders();
    close_beside_doors();
    close_behind_counters();
    end_bars();
    if (tiles_.is_outdoors) end_cliffs();
    open_ways();
    read_matters();
    read_walls();
    find_liquids();
    cells_.outlets = open_outlets(tiles_, cells_.props);
    return std::move(cells_);
}

void Reader::read_scenery() {
    cells_.props.assign(static_cast<size_t>(tiles_.columns * tiles_.rows * Props::kPlanes), {});
    for (int row = 0; row < tiles_.rows; row++) {
        for (int column = 0; column < tiles_.columns; column++) {
            const bool cover = tiles_.at(Map::kFloor, column, row) || upper_wall(column, row) || tiles_.at(Map::kCeiling, column, row);
            for (int plane = 0; plane < Props::kPlanes; plane++) prop(plane, column, row).cover = cover;
            const uint32_t wall = tiles_.at(Map::kWalls, column, row);
            if (has_slab(column, row, cover)) {
                prop(cover ? Props::kUpper : Props::kLower, column, row).grows = kGrowsPart;
            } else if (!cover) {
                prop(Props::kLower, column, row).grows = growth_of(tiles_.at(Map::kWaterLower, column, row));
            } else if (!Sheet::is_rampart(wall) && !Sheet::is_rampart(tiles_.at(Map::kHigher, column, row)) && Sheet::liquid(wall) == Liquid::kNone) {
                prop(Props::kUpper, column, row).grows = growth_of(tiles_.at(Map::kWater, column, row));
            }
            for (int map = 0; map < RoomTiles::kPropMaps; map++) {
                const auto [plane, use] = kKinds[map];
                if (cover && plane == Props::kLower) continue;
                const uint32_t tile = tiles_.at(map, column, row);
                PropCell& cell = prop(plane, column, row);
                if (plane != Props::kOver && sheet_.shows_upon(tile)) {
                    cell.upon = static_cast<uint16_t>((tile & kTileNumber) | (tile & kTileMirrored ? PropCell::kMirrored : 0u));
                    cell.layer = static_cast<uint8_t>(map);
                }
                if (cell.prop.shape != Prop::kFlat) {
                    if (tile) cell.decor = static_cast<uint16_t>(tile & kTileNumber), cell.over = static_cast<uint8_t>(map + 1);
                    continue;
                }
                const Prop found = sheet_.prop(tile, use);
                if (found.shape == Prop::kFlat) continue;
                // Those in a wall come later.
                if (found.shape == Prop::kSmall &&
                    Sheet::is_wall(tiles_.at(plane == Props::kLower ? Map::kWallsLower : Map::kWalls, column, row))) continue;
                put(cell, found, map, tile);
            }
            if (is_behind_water(column, row)) prop(Props::kLower, column, row).inside = prop(Props::kUpper, column, row).inside = true;
        }
    }
}

// Nothing grows on a stone that lies alone in the soil.
bool Reader::has_slab(int column, int row, bool upper) const {
    for (const Map map : {upper ? Map::kWalls : Map::kWallsLower, upper ? Map::kDecor : Map::kDecorLower, upper ? Map::kWater : Map::kWaterLower}) {
        if (is_part_of_ground(tiles_.at(map, column, row))) return true;
    }
    return false;
}

// The game has stakes there that nobody sees, or what somebody has hidden would lie behind a fence.
bool Reader::is_behind_water(int column, int row) const {
    const float x = static_cast<float>(tiles_.x + (column + 0.5) * kTile), y = static_cast<float>(tiles_.y + (row + 0.5) * kTile);
    return std::any_of(tiles_.curtains.begin(), tiles_.curtains.end(), [&](const Rectangle& curtain) {
        return x > curtain.left && x < curtain.right && y > curtain.top && y < curtain.bottom;
    });
}

void Reader::put(PropCell& cell, const Prop& found, int map, uint32_t tile) const {
    cell.prop = found;
    cell.tile = static_cast<uint16_t>(tile & kTileNumber);
    cell.rampart = Sheet::is_rampart(tile);
    cell.first = static_cast<uint8_t>(map);
    const Matter::Kind matter = sheet_.matter(tile);
    cell.matter = matter == Matter::kNone ? Matter::kStone : matter;
}

// A hearth or a cupboard that is drawn over a part of a counter stands before it, and is as whole as others.
void Reader::put_before_counters() {
    constexpr int kMap = Map::kDecor, kPlane = Props::kUpper;
    const auto find = [&](int column, int row) { return sheet_.prop(tiles_.at(kMap, column, row), kKinds[kMap].use); };
    const auto is_counter = [](const PropCell& cell) { return cell.first == Map::kWalls && (cell.prop.shape == Prop::kTop || cell.prop.shape == Prop::kFront); };
    for (int row = 0; row < tiles_.rows; row++) {
        for (int column = 0; column < tiles_.columns; column++) {
            if (!is_counter(prop(kPlane, column, row))) continue;
            const Prop first = find(column, row);
            if (first.shape != Prop::kStand || !first.piece || first.at != 0) continue;
            const Piece& piece = kPieceTable[first.piece - 1];
            if (piece.parts[0].body != Solid::kBox || column + piece.width > tiles_.columns || row + piece.height > tiles_.rows) continue;
            bool whole = true;
            for (int at = 0; at < piece.width * piece.height; at++) {
                const int across = column + at % piece.width, down = row + at / piece.width;
                const Prop found = find(across, down);
                const PropCell& cell = prop(kPlane, across, down);
                whole = whole && found.piece == first.piece && found.at == at && (cell.prop == found || is_counter(cell));
            }
            for (int at = 0; whole && at < piece.width * piece.height; at++) {
                const int across = column + at % piece.width, down = row + at / piece.width;
                put(prop(kPlane, across, down), find(across, down), kMap, tiles_.at(kMap, across, down));
            }
        }
    }
}

// Those under pots lie on the maps of water and paths. One that is cut off stays a picture.
void Reader::read_plates() {
    constexpr int kSide = 2;
    for (const Map map : {Map::kWaterLower, Map::kWater}) {
        const int plane = kKinds[map].plane;
        for (int row = 0; row + kSide <= tiles_.rows; row++) {
            for (int column = 0; column + kSide <= tiles_.columns; column++) {
                const auto find = [&](int at) { return sheet_.prop(tiles_.at(map, column + at % kSide, row + at / kSide), Sheet::kFloor); };
                const auto cell = [&](int at) -> PropCell& { return prop(plane, column + at % kSide, row + at / kSide); };
                const auto is_part = [&](int at) {
                    const Prop found = find(at);
                    return found.shape == Prop::kStand && found.at == at && cell(at).prop.shape == Prop::kFlat && cell(at).cover == (map == Map::kWater);
                };
                if (!is_part(0) || !is_part(1) || !is_part(2) || !is_part(3)) continue;
                for (int at = 0; at < kSide * kSide; at++) {
                    cell(at).prop = find(at);
                    cell(at).first = static_cast<uint8_t>(map);
                }
            }
        }
    }
}

// They lie on the same maps, also where there is no floor below them (tracks.h).
void Reader::read_tracks() {
    for (const Map map : {Map::kWaterLower, Map::kWater}) {
        for (int row = 0; row < tiles_.rows; row++) {
            for (int column = 0; column < tiles_.columns; column++) {
                const uint32_t tile = tiles_.at(map, column, row) & kTileNumber;
                PropCell& cell = prop(kKinds[map].plane, column, row);
                if (cell.prop.shape != Prop::kFlat || track_of(static_cast<int>(tile) % Sheet::kColumns, static_cast<int>(tile) / Sheet::kColumns).kind == Track::kNone) continue;
                cell.prop.shape = Prop::kBuilt;
                cell.tile = static_cast<uint16_t>(tile);
                cell.first = static_cast<uint8_t>(map);
                cell.matter = Matter::kIron;
            }
        }
    }
}

// Of those that grow in a wall, pictures of two by two tiles, no part stays in its picture.
void Reader::read_crystals() {
    for (const auto& [map, walls] : {std::pair(Map::kDecorLower, Map::kWallsLower), std::pair(Map::kDecor, Map::kWalls)}) {
        for (int row = 0; row < tiles_.rows; row++) {
            for (int column = 0; column < tiles_.columns; column++) {
                const uint32_t tile = tiles_.at(map, column, row);
                if (!Small::is_crystal(tile & kTileNumber) || !Sheet::is_wall(tiles_.at(walls, column, row)) || !hang(map, column, row, 1, 1)) continue;
                for (const Small& small : kSmallTable) {
                    if (small.tile() == static_cast<int>(tile & kTileNumber)) cells_.crystals.push_back({&small, column, row, map == Map::kDecorLower, (tile & kTileMirrored) != 0});
                }
            }
        }
    }
}

// What stands in front of one keeps its place in the picture that both would share. Then it stays flat.
bool Reader::can_hang(int map, int column, int row, int columns, int rows) {
    const int plane = kKinds[map].plane;
    for (int at = 0; at < columns * rows; at++) {
        const int across = column + at % columns, down = row + at / columns;
        if (prop(plane, across, down).prop.shape != Prop::kFlat || prop(Props::kOver, across, down).prop.shape != Prop::kFlat) return false;
    }
    return true;
}

// Takes some tiles of a map out of the picture of its wall. False if scenery stands before them.
bool Reader::hang(int map, int column, int row, int columns, int rows) {
    if (!can_hang(map, column, row, columns, rows)) return false;
    const int plane = kKinds[map].plane;
    for (int at = 0; at < columns * rows; at++) prop(plane, column + at % columns, row + at / columns).hung = static_cast<uint8_t>(map + 1);
    return true;
}

void Reader::read_hangings() {
    for (const Hanging& hanging : find_hangings(tiles_)) {
        if (hang(hanging.map, hanging.column, hanging.row, hanging.columns(), hanging.rows())) cells_.hangings.push_back(hanging);
    }
    for (const Trophy& trophy : find_trophies(tiles_)) {
        if (hang(Map::kDecor, trophy.column, trophy.row, Trophy::kColumns, Trophy::kRows)) cells_.trophies.push_back(trophy);
    }
}

// Their feet lie on the maps of water and paths.
void Reader::read_pilasters() {
    for (const Pilaster& pilaster : find_pilasters(tiles_)) {
        const int across = pilaster.is_turned() ? 1 : Pilaster::kAlong, down = pilaster.is_turned() ? Pilaster::kAlong : 1;
        if (!can_hang(pilaster.ground, pilaster.foot_column, pilaster.foot_row, across, down)) continue;
        if (!hang(pilaster.map, pilaster.column, pilaster.row, pilaster.columns(), pilaster.rows())) continue;
        hang(pilaster.ground, pilaster.foot_column, pilaster.foot_row, across, down);
        cells_.pilasters.push_back(pilaster);
    }
}

void Reader::read_doorways() {
    for (const Doorway& doorway : find_doorways(tiles_)) {
        const int columns = doorway.columns(), rows = doorway.rows();
        if (!hang(doorway.map, doorway.column, doorway.row, columns, rows)) continue;
        for (int at = 0; at < columns * rows; at++) {
            if (doorway.is_beam(at % columns, at / columns)) hang(doorway.beam, doorway.column + at % columns, doorway.row + at / columns, 1, 1);
        }
        cells_.doorways.push_back(doorway);
    }
}

void Reader::read_grid() {
    CellGrid& grid = cells_.grid;
    grid.width = tiles_.columns + 2 * kRim;
    grid.height = tiles_.rows + 2 * kRim;
    grid.x = tiles_.x - kRim * kTile;
    grid.y = tiles_.y - kRim * kTile;
    grid.cells.reserve(static_cast<size_t>(grid.width * grid.height));
    for (int row = -kRim; row < tiles_.rows + kRim; row++) {
        for (int column = -kRim; column < tiles_.columns + kRim; column++) {
            // The rim goes on with the tiles of the room's edge.
            const int across = std::clamp(column, 0, tiles_.columns - 1), down = std::clamp(row, 0, tiles_.rows - 1);
            const auto tile = [&](Map map) { return tiles_.at(map, across, down); };
            const PropCell& over = prop(Props::kOver, across, down);
            const float x = static_cast<float>(tiles_.x + across * kTile), y = static_cast<float>(tiles_.y + down * kTile);
            // The game cuts two rows out of the ceiling above a waterfall. The wall still goes on behind the water.
            const bool falls = std::any_of(tiles_.falls.begin(), tiles_.falls.end(), [&](const Rectangle& fall) {
                return x >= fall.left && x < fall.right && y >= fall.top && y < fall.bottom;
            });
            const bool hidden = Sheet::is_rampart(tile(Map::kHigher));
            const bool roof = tile(Map::kCeiling) != 0, wall = roof || falls || (!hidden && Sheet::is_wall(upper_wall(across, down)));
            const bool flat = over.prop.shape == Prop::kFlat && !over.hung;
            unsigned cell = 0;
            if (roof) cell |= kCellRoof;
            if (wall) cell |= kCellWall;
            if (roof || (flat && (tile(Map::kHighest) || tile(Map::kHigher)))) cell |= kCellAbove;
            if (flat && tile(Map::kHigher)) cell |= kCellHigher;
            const bool ragged = !wall && Sheet::is_broken(tile(Map::kFloor));
            if (ragged) cell |= kCellRagged;
            if (over.cover && !ragged) cell |= kCellCover;
            if (wall || Sheet::is_wall(tile(Map::kWallsLower)) || Sheet::is_doorway(tile(Map::kDecorLower))) cell |= kCellUnder;
            if (across == column && down == row) cell |= kCellInner;
            for (const Map map : {Map::kFloorLower, Map::kWallsLower, Map::kDecorLower, Map::kWaterLower, Map::kLava}) {
                if (tile(map)) cell |= kCellBed;
            }
            for (const Map map : {Map::kWaterLower, Map::kWater, Map::kWalls}) {
                if (Sheet::liquid(tile(map)) != Liquid::kNone) cell |= kCellWater;
            }
            grid.cells.push_back(static_cast<uint16_t>(cell));
        }
    }
}

// The outer two rows of a room belong to its ceiling, also where the level has none of its tiles behind a wall.
void Reader::close_borders() {
    constexpr int kBorder = 2;
    for (int row = -kRim; row < tiles_.rows + kRim; row++) {
        for (int column = -kRim; column < tiles_.columns + kRim; column++) {
            const int across = std::clamp(column, 0, tiles_.columns - 1), down = std::clamp(row, 0, tiles_.rows - 1);
            const int inner_x = std::clamp(across, kBorder, tiles_.columns - 1 - kBorder),
                inner_y = std::clamp(down, kBorder, tiles_.rows - 1 - kBorder);
            if (inner_x == across && inner_y == down) continue;
            uint16_t& cell = cells_.grid.cells[at(column, row)];
            if (cells_.grid.cells[at(inner_x, inner_y)] & kCellWall) cell =
                static_cast<uint16_t>(cell | (cell & kCellWall ? 0 : kCellWall | kCellAbove | kCellCover | kCellUnder));
        }
    }
}

// The gate of the last floor has no wall behind its posts.
void Reader::close_beside_doors() {
    for (const Doorway& doorway : cells_.doorways) {
        if (doorway.door.lower) continue;
        for (int at = 0; at < doorway.columns() * doorway.rows(); at++) {
            uint16_t& cell = cells_.grid.cells[this->at(doorway.column + at % doorway.columns(), doorway.row + at / doorway.columns())];
            cell = static_cast<uint16_t>(cell | kCellWall | kCellCover | kCellUnder);
        }
    }
}

// A counter that ends at a wall takes the place of its lowest tiles. The wall goes on behind it.
void Reader::close_behind_counters() {
    constexpr int kLongest = 4;  // tiles
    constexpr uint16_t kAny = kCellWall | kCellUnder;
    std::vector<uint16_t>& cells = cells_.grid.cells;
    for (int row = 0; row < tiles_.rows; row++) {
        for (int column = 0; column < tiles_.columns; column++) {
            const auto wall = [&](int across, int down) { return static_cast<uint16_t>(cells[at(column + across, row + down)] & kAny); };
            if (wall(0, 0) || !wall(0, -1)) continue;
            const int plane = cells[at(column, row)] & kCellCover ? Props::kUpper : Props::kLower;
            const auto reach = [&](int way) {
                int steps = 0;
                while (steps < kLongest && !wall(way * steps, 0) && column + way * steps >= 0 && column + way * steps < tiles_.columns &&
                       prop(plane, column + way * steps, row).prop.shape != Prop::kFlat) steps++;
                return steps;
            };
            const int left = reach(-1), right = reach(1);
            if (!wall(-left, 0) || !wall(right, 0) || left + right > kLongest) continue;
            const uint16_t above = wall(0, -1);
            for (int across = 1 - left; across < right; across++) {
                uint16_t& cell = cells[at(column + across, row)];
                cell = static_cast<uint16_t>(cell | above);
            }
        }
    }
}

// The bars of a prison go on inside the walls that hold them.
void Reader::end_bars() {
    for (int plane = 0; plane < Props::kPlanes; plane++) {
        for (int row = 0; row < tiles_.rows; row++) {
            for (int column = 0; column < tiles_.columns; column++) {
                PropCell& cell = prop(plane, column, row);
                if (!cell.prop.stands() || cell.prop.piece || cell.matter != Matter::kIron) continue;
                const int foot = std::clamp(row + cell.prop.rows - 1, 0, tiles_.rows - 1);
                const uint16_t* const there = &cells_.grid.cells[at(column, foot)];
                cell.inside = (there[-1] & there[0] & there[1] & (plane == Props::kLower ? kCellUnder : kCellWall)) != 0;
            }
        }
    }
}

// Those of a room under the open sky end where a room with a ceiling begins.
void Reader::end_cliffs() {
    CellGrid& grid = cells_.grid;
    for (int row = 0; row < grid.height; row++) {
        for (int column = 0; column < grid.width; column++) {
            uint16_t& cell = grid.cell(column, row);
            if (cell & kCellInner) continue;
            const float x = static_cast<float>(grid.x + column * kTile), y = static_cast<float>(grid.y + row * kTile);
            const bool other = std::any_of(tiles_.rooms.begin(), tiles_.rooms.end(), [&](const Rectangle& room) {
                return x >= room.left && x < room.right && y >= room.top && y < room.bottom;
            });
            cell = static_cast<uint16_t>(other ? cell | kCellBed : cell & ~kCellBed);
        }
    }
    for (const Door& door : tiles_.doors) {
        if (!door.secret) darken_rim(door);
    }
}

// On the way into a room with a ceiling one sees the land end before the dark around that. It loses itself in there instead (WallFaces::left_of_day).
void Reader::darken_rim(const Door& door) {
    constexpr double kNext = 140;  // pixels from a door to a place in the next room
    constexpr int kSeen = 28;      // tiles to both sides of it that may be in the picture
    constexpr int kDark = 3;       // and so many from the room's end that are not in the full light
    CellGrid& grid = cells_.grid;
    const double x = door.x + (door.across ? Door::kDeep : Door::kWide) / 2, y = door.y + (door.across ? Door::kWide : Door::kDeep) / 2;
    const int column = static_cast<int>(std::floor((x - grid.x) / kTile)), row = static_cast<int>(std::floor((y - grid.y) / kTile));
    if (!grid.has(column, row) || !(grid.cell(column, row) & kCellInner)) return;
    const double next_x = x + door.across * kNext, next_y = y + door.down * kNext;
    if (std::none_of(tiles_.rooms.begin(), tiles_.rooms.end(), [&](const Rectangle& room) { return next_x >= room.left && next_x < room.right && next_y >= room.top && next_y < room.bottom; })) return;
    for (int along = -kSeen; along <= kSeen; along++) {
        for (int deep = 0; deep < kRim + kDark; deep++) {
            const int there_x = door.across < 0 ? deep : door.across > 0 ? grid.width - 1 - deep : column + along;
            const int there_y = door.down < 0 ? deep : door.down > 0 ? grid.height - 1 - deep : row + along;
            if (grid.has(there_x, there_y)) grid.cell(there_x, there_y) = static_cast<uint16_t>(grid.cell(there_x, there_y) | kCellDusk);
        }
    }
}

void Reader::open_ways() {
    for (const Door& door : tiles_.doors) {
        // Two by two tiles in the middle of the frame, on its outer side
        const int left = static_cast<int>((door.x - tiles_.x) / kTile) + (door.across > 0 ? 0 : 1);
        const int top = static_cast<int>((door.y - tiles_.y) / kTile) + (door.down > 0 ? 0 : 1);
        if (door.secret || left < 0 || top < 0 || left + 2 > tiles_.columns || top + 2 > tiles_.rows) continue;
        for (const size_t way : {at(left, top), at(left + 1, top), at(left, top + 1), at(left + 1, top + 1)}) {
            cells_.grid.cells[way] = static_cast<uint16_t>(cells_.grid.cells[way] | kCellWay);
        }
    }
}

void Reader::find_liquids() {
    Rectangle& lava = cells_.lava;
    for (int row = 0; row < tiles_.rows; row++) {
        for (int column = 0; column < tiles_.columns; column++) {
            // The castle's moat lies between its walls.
            for (const Map map : {Map::kWaterLower, Map::kWater, Map::kWalls}) {
                Liquid& liquid = cells_.liquids[map == Map::kWaterLower ? 0 : 1];
                if (liquid == Liquid::kNone) liquid = Sheet::liquid(tiles_.at(map, column, row));
            }
            if (!tiles_.at(Map::kLava, column, row)) continue;
            const float x = static_cast<float>(tiles_.x + column * kTile), y = static_cast<float>(tiles_.y + row * kTile);
            if (lava.right <= lava.left) lava = {x, y, x, y};
            lava = {std::min(lava.left, x), lava.top, std::max(lava.right, x + kTile), y + kTile};
        }
    }
    cells_.grid.pits = find_lava_pits(tiles_, cells_.grid);
    // It goes on below the broken edge of the floor around it (RoomModels::is_over_lava).
    if (lava.right > lava.left) lava = {lava.left - kTile, lava.top - kTile, lava.right + kTile, lava.bottom + kTile};
}

// Pictures, shelves and skulls. Their tiles show the wall as well, and it is the same one as beside them.
bool Reader::is_on_wall(int map, int column, int row) const {
    if (map != Map::kDecor && map != Map::kDecorLower) return false;
    const uint32_t wall = tiles_.at(map == Map::kDecor ? Map::kWalls : Map::kWallsLower, column, row);
    return Sheet::is_wall(wall) && sheet_.matter(wall) != Matter::kNone;
}

// What the uppermost tile shows that is part of the relief, for its lower floor, its upper one and its tops.
void Reader::read_matters() {
    constexpr int kMost = 6;
    constexpr int kOrder[CellGrid::kStoreys][kMost] = {
        {Map::kDecorLower, Map::kWallsLower, Map::kWaterLower, Map::kFloorLower, -1, -1},
        {Map::kDecor, Map::kWalls, Map::kStairsDecor, Map::kStairs, Map::kWater, Map::kFloor},
        {Map::kCeiling, Map::kHighest, Map::kHigher, Map::kDecor, Map::kWalls, Map::kFloor},
    };
    CellGrid& grid = cells_.grid;
    grid.matters.assign(grid.cells.size() * CellGrid::kStoreys, Matter::kStone);
    for (int storey = 0; storey < CellGrid::kStoreys; storey++) {
        for (int row = 0; row < grid.height; row++) {
            for (int column = 0; column < grid.width; column++) {
                const int across = std::clamp(column - kRim, 0, tiles_.columns - 1), down = std::clamp(row - kRim, 0, tiles_.rows - 1);
                for (const int map : kOrder[storey]) {
                    if (map < 0) break;
                    uint32_t tile = tiles_.at(map, across, down);
                    if (!tile || is_on_wall(map, across, down)) continue;
                    if (map < RoomTiles::kPropMaps) {
                        // What stands on the floor says nothing about it, but the floor beside it does.
                        const PropCell& cell = prop(kKinds[map].plane, across, down);
                        const bool is_hidden = cell.shows_upon(map) || cell.shows_prop(map);
                        if (is_hidden && kKinds[map].use != Sheet::kFloor) continue;
                        if (is_hidden) tile = find_bare_floor(sheet_, [&](int far) { return tiles_.at(map, across + far, down); });
                    }
                    const Matter::Kind matter = sheet_.matter(tile);
                    if (matter == Matter::kNone) continue;
                    grid.matters[grid.cells.size() * static_cast<size_t>(storey) + grid.at(column, row)] = matter;
                    break;
                }
            }
        }
    }
}

// What the pictures show of the walls themselves, and which kind of dungeon has the most of them. What hangs there as a body of its own is
// no part of the picture any more, and neither is the front of a cell that ends on it. The game draws a curtain of roots over its wall, so there no stone finds its colour.
void Reader::read_walls() {
    CellGrid& grid = cells_.grid;
    int found[kAllWalls] = {};
    const auto is_behind_roots = [&](int across, int down) {
        const double x = tiles_.x + (across + 0.5) * kTile, y = tiles_.y + (down + 0.5) * kTile;
        return std::any_of(tiles_.roots.begin(), tiles_.roots.end(), [&](const Rectangle& roots) {
            return x > static_cast<double>(roots.left) && x < static_cast<double>(roots.right) && y > static_cast<double>(roots.top) && y < static_cast<double>(roots.bottom);
        });
    };
    for (const bool upper : {false, true}) {
        const Map walls = upper ? Map::kWalls : Map::kWallsLower, over = upper ? Map::kDecor : Map::kDecorLower;
        std::vector<uint8_t>& marks = grid.walls[upper];
        marks.assign(grid.cells.size(), WallMark::kNone);
        if (AllAround::is_on()) grid.hung[upper].assign(grid.cells.size(), 0);
        for (int row = 0; row < grid.height; row++) {
            for (int column = 0; column < grid.width; column++) {
                const int across = std::clamp(column - kRim, 0, tiles_.columns - 1), down = std::clamp(row - kRim, 0, tiles_.rows - 1);
                const PropCell& there = prop(kKinds[over].plane, across, down);
                const uint32_t tile = Sheet::cooled(tiles_.at(walls, across, down));  // the light of lava is no part of the wall
                const uint8_t mark = Sheet::wall_mark(tile, !upper);
                const int kind = tiles_.is_arcade ? Sheet::kNoKind : Sheet::wall_kind(tile);
                // Furniture stands before the wall of a house as a body, with what is on it, and the wall goes on behind them.
                const bool is_before = is_house_kind(kind) && ((there.prop.shape == Prop::kStand && there.prop.piece) || there.shows_upon(over));
                // So does a counter that ends there, but the map has that instead of the foot of the wall.
                const bool ends_there = there.prop.shape == Prop::kTop && !tiles_.is_arcade && down > 0 && is_house_kind(Sheet::wall_kind(tiles_.at(walls, across, down - 1)));
                const bool hung = there.hung == over + 1 || there.prop.shape == Prop::kBars || is_before || ends_there;
                uint8_t& own = marks[grid.at(column, row)];
                const uint32_t on_it = tiles_.at(over, across, down);
                if ((on_it && !hung && !is_crack(on_it)) || (tile && mark == WallMark::kNone && !ends_there)) {
                    own = WallMark::kElse;
                    continue;
                }
                // An eye that goes around the player sees from the side what hangs there. The wall is built behind it all the same, but no rock of it has its point there (WallCourses::has_hung).
                own = hung ? std::max<uint8_t>(mark, WallMark::kWall) : mark;
                if (AllAround::is_on()) grid.hung[upper][grid.at(column, row)] = hung;
                if (own > WallMark::kWall && is_behind_roots(column - kRim, row - kRim)) own = WallMark::kWall;
                if (mark == WallMark::kNone) continue;
                if (kind != Sheet::kNoKind) found[kind]++;
                else if (!grid.beam) grid.beam = Sheet::beam_of(tile);
            }
        }
    }
    const int* const most = std::max_element(std::begin(found), std::end(found));
    if (*most > 0) grid.wall_kind = static_cast<int>(most - found);
    grid.cracks = find_cracks(tiles_);
    for (WallCrack& crack : grid.cracks) {
        crack.column += kRim;
        crack.row += kRim;
    }
}

}  // namespace

Props::Plane RoomTiles::plane_of(int map) { return kKinds[map].plane; }
Sheet::Use RoomTiles::use_of(int map) { return kKinds[map].use; }

RoomCells read_cells(const Sheet& sheet, const RoomTiles& tiles) { return Reader(sheet, tiles).read(); }

uint64_t mark_of(const RoomTiles& tiles) {
    constexpr int kAround = 8;  // tiles past the room. The reader does not look further
    constexpr uint64_t kFactor = 0x100000001b3;
    const auto join = [](uint64_t mark, int64_t value) { return (mark ^ static_cast<uint64_t>(value)) * kFactor; };
    uint64_t mark = 0;
    for (const RoomTiles::Source& map : tiles.maps) {
        const int left = std::max(tiles.column - kAround, 0), right = std::min(tiles.column + tiles.columns + kAround, map.columns);
        const int bottom = std::min(tiles.row + tiles.rows + kAround, map.rows);
        for (int row = std::max(tiles.row - kAround, 0); row < bottom; row++) {
            const uint32_t* const at = map.tiles + static_cast<size_t>(row) * static_cast<size_t>(map.columns);
            for (int column = left; column < right; column++) mark = join(mark, at[column]);
        }
    }
    // Their order is that in which the game has woken their rooms, so it does not count.
    for (const Door& door : tiles.doors) {
        uint64_t own = join(join(1, static_cast<int64_t>(door.x)), static_cast<int64_t>(door.y));
        own = join(join(own, door.across * 4 + door.down), door.veiled * 4 + door.lower * 2 + door.secret);
        mark += own * kFactor;
    }
    return mark;
}

}  // namespace beyond
