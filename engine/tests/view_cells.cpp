// What the tiles of a room mean for the HD-2D view (view/room_cells.h).
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "draw/tiles.h"
#include "system_checks.h"
#include "view/growth.h"
#include "view/pieces.h"
#include "view/prop_builder.h"
#include "view/relief.h"
#include "view/room_cells.h"

using namespace beyond;

namespace {

using Map = RoomTiles::Map;

constexpr int kColumns = 24, kRows = 20;            // of the room
constexpr int kLeft = 6, kTop = 4;                  // its first tile in the level
constexpr int kLevelColumns = 40, kLevelRows = 30;  // the level around it
constexpr double kX = 512, kY = 256;                // the room's place

constexpr uint32_t tile(int column, int row) { return static_cast<uint32_t>(row * Sheet::kColumns + column); }
constexpr uint32_t kBricks = tile(10, 40), kGround = tile(42, 4), kCarpet = tile(46, 4), kSky = tile(8, 6);  // a wall, two floors and a ceiling
constexpr uint32_t kRagged = tile(102, 8), kCounter = tile(80, 80), kBlueWater = tile(87, 1), kGreenWater = tile(93, 1), kGlow = tile(126, 94);

// A level with a room in it. Places are counted from the room's corner.
class Level {
public:
    Level() {
        for (int map = 0; map < RoomTiles::kMaps; map++) {
            maps_[static_cast<size_t>(map)].assign(static_cast<size_t>(kLevelColumns * kLevelRows), 0);
            tiles.maps[map] = {maps_[static_cast<size_t>(map)].data(), kLevelColumns, kLevelRows};
        }
        tiles.column = kLeft;
        tiles.row = kTop;
        tiles.columns = kColumns;
        tiles.rows = kRows;
        tiles.x = kX;
        tiles.y = kY;
    }
    Level(const Level&) = delete;
    Level& operator=(const Level&) = delete;

    uint32_t& at(Map map, int column, int row) {
        return maps_[static_cast<size_t>(map)][static_cast<size_t>((kTop + row) * kLevelColumns + kLeft + column)];
    }
    void fill(Map map, int column, int row, int width, int height, uint32_t with) {
        for (int i = 0; i < width * height; i++) at(map, column + i % width, row + i / width) = with;
    }
    // A picture of the sheet, from its upper left tile on.
    void show(Map map, int column, int row, int width, int height, uint32_t first) {
        for (int i = 0; i < width * height; i++) {
            at(map, column + i % width, row + i / width) = first + static_cast<uint32_t>(i / width * Sheet::kColumns + i % width);
        }
    }
    // A floor with walls six tiles deep around it, two of them ceiling.
    void build_room() {
        fill(Map::kFloor, 0, 0, kColumns, kRows, kGround);
        for (int row = 0; row < kRows; row++) {
            for (int column = 0; column < kColumns; column++) {
                const int deep = std::min({column, row, kColumns - 1 - column, kRows - 1 - row});
                if (deep < 6) at(Map::kWalls, column, row) = kBricks;
                if (deep < 2) at(Map::kCeiling, column, row) = kSky;
            }
        }
    }

    RoomCells read() const { return read_cells(sheet, tiles); }

    const Sheet sheet;
    RoomTiles tiles;

private:
    std::array<std::vector<uint32_t>, RoomTiles::kMaps> maps_;
};

uint16_t cell(const RoomCells& cells, int column, int row) { return cells.grid.cell(column + kRim, row + kRim); }
bool has(const RoomCells& cells, int column, int row, unsigned bits) { return (cell(cells, column, row) & bits) == bits; }
const PropCell& prop(const RoomCells& cells, int plane, int column, int row) {
    return cells.props[static_cast<size_t>((plane * kRows + row) * kColumns + column)];
}
int matter(const RoomCells& cells, CellGrid::Storey storey, int column, int row) {
    return cells.grid.matters[cells.grid.cells.size() * static_cast<size_t>(storey) + cells.grid.at(column + kRim, row + kRim)];
}

void test_walls() {
    Level level;
    level.build_room();
    // What lies beside the room in the level is not its own.
    level.fill(Map::kFloor, -3, 0, 3, kRows, kCarpet);
    const RoomCells cells = level.read();
    check(cells.grid.width == kColumns + 2 * kRim && cells.grid.height == kRows + 2 * kRim && cells.grid.x == kX - kRim * kTile && cells.grid.y == kY - kRim * kTile,
          "a room has a rim around it");
    check(cell(cells, 10, 0) == (kCellRoof | kCellWall | kCellAbove | kCellCover | kCellUnder | kCellInner), "the ceiling is known");
    check(cell(cells, 10, 4) == (kCellWall | kCellCover | kCellUnder | kCellInner), "so are walls");
    check(cell(cells, 10, 10) == (kCellCover | kCellInner), "and the floor");
    check(cell(cells, 10, -kRim) == (cell(cells, 10, 0) & ~kCellInner) && cell(cells, -1, 10) == (cell(cells, 0, 10) & ~kCellInner), "the rim goes on with the room's edge");
    check(matter(cells, CellGrid::kUpper, 10, 10) == Matter::kMarble && matter(cells, CellGrid::kUpper, -2, 10) == level.sheet.matter(kBricks), "and with what it is made of");
}

void test_two_floors() {
    Level level;
    level.fill(Map::kFloorLower, 0, 0, kColumns, kRows, kCarpet);
    level.fill(Map::kFloor, 0, 0, kColumns, 9, kGround);
    level.fill(Map::kFloor, 0, 9, kColumns, 1, kRagged);
    level.fill(Map::kWallsLower, 4, 9, 6, 5, kBricks);
    const RoomCells cells = level.read();
    check(has(cells, 12, 5, kCellCover | kCellBed) && !has(cells, 12, 12, kCellCover) && has(cells, 12, 12, kCellBed), "the upper floor covers a part of the lower one");
    check(!has(cells, 12, 9, kCellCover) && prop(cells, Props::kUpper, 12, 9).cover, "a ragged edge is a tile of it but does not cover what is below");
    check(has(cells, 6, 11, kCellUnder) && !has(cells, 6, 11, kCellWall), "walls of the lower floor end at the upper one");
    check(matter(cells, CellGrid::kLower, 12, 12) == Matter::kCloth && matter(cells, CellGrid::kUpper, 12, 5) == Matter::kMarble, "both are made of something");
}

void test_borders() {
    // Behind the wall in the north the level has nothing.
    for (const bool outdoors : {false, true}) {
        Level level;
        level.tiles.is_outdoors = outdoors;
        level.fill(Map::kFloor, 0, 2, kColumns, kRows - 2, kGround);
        level.fill(Map::kWalls, 0, 2, kColumns, 4, kBricks);
        const RoomCells cells = level.read();
        if (outdoors) {
            check(!has(cells, 10, 0, kCellWall), "but not under the open sky");
        } else {
            check(has(cells, 10, 0, kCellWall | kCellAbove | kCellCover | kCellUnder) && has(cells, 10, -3, kCellWall) && !has(cells, 0, 10, kCellWall),
                  "the ceiling closes a room behind its walls");
        }
    }
    Level level;
    level.tiles.is_outdoors = true;
    level.fill(Map::kFloorLower, 0, 0, kColumns, kRows, kCarpet);
    level.tiles.rooms.push_back({kX + kColumns * kTile, kY, kX + kColumns * kTile + 200, kY + 100});
    const RoomCells cells = level.read();
    check(has(cells, kColumns, 5, kCellBed) && !has(cells, -1, 5, kCellBed) && !has(cells, kColumns, 15, kCellBed), "a meadow ends in the dark, and goes on where another room begins");
}

void test_scenery() {
    Level level;
    level.build_room();
    level.show(Map::kDecor, 8, 8, 2, 3, tile(45, 76));     // a bush, a tree whose crown is over the player, and crystals
    level.show(Map::kHigher, 13, 7, 8, 9, tile(93, 76));
    level.show(Map::kWalls, 13, 16, 8, 1, tile(93, 85));
    level.at(Map::kDecor, 8, 12) = tile(119, 80);
    level.at(Map::kDecor, 8, 4) = tile(119, 80);
    level.show(Map::kDecorLower, 11, 8, 2, 3, tile(45, 76));
    level.at(Map::kHigher, 7, 12) = kBricks;
    const RoomCells cells = level.read();
    const PropCell& bush = prop(cells, Props::kUpper, 8, 8);
    check(bush.prop.stands() && bush.prop.rows == 3 && bush.first == Map::kDecor && bush.shows_prop(Map::kDecor) && !bush.shows_prop(Map::kWalls), "a bush stands on the floor");
    check(prop(cells, Props::kOver, 14, 8).prop.stands() && prop(cells, Props::kUpper, 14, 16).prop.stands() && prop(cells, Props::kUpper, 14, 8).prop.shape == Prop::kFlat,
          "a tree has its foot there and its crown over the player");
    check(!has(cells, 14, 16, kCellWall) && !has(cells, 14, 8, kCellAbove), "neither is a part of the walls");
    check(has(cells, 7, 12, kCellAbove | kCellHigher), "but what else lies over the player is");
    check(prop(cells, Props::kUpper, 8, 12).prop.shape == Prop::kSmall && prop(cells, Props::kUpper, 8, 4).prop.shape == Prop::kFlat, "crystals grow out of the floor, and those in a wall stay in it");
    check(prop(cells, Props::kLower, 11, 8).prop.shape == Prop::kFlat, "nobody sees what is below the floor");
    check(matter(cells, CellGrid::kUpper, 8, 8) == Matter::kMarble, "and the floor below a bush is still a floor");

    // The front of a pillar has the place of the floor on its map.
    Level hall;
    hall.build_room();
    hall.show(Map::kFloor, 10, 10, 2, 2, tile(138, 8));
    check(matter(hall.read(), CellGrid::kUpper, 10, 10) == Matter::kMarble && matter(hall.read(), CellGrid::kUpper, 11, 11) == Matter::kMarble, "what stands instead of a floor stands on the one beside it");
}

// One that is cut off and one under the floor stay pictures.
void test_plates() {
    constexpr uint32_t kPlate = tile(1, 2), kStand = tile(9, 2);
    Level level;
    level.build_room();
    level.show(Map::kWater, 8, 8, 2, 2, kPlate);
    level.show(Map::kWater, 12, 8, 2, 1, kPlate);
    level.show(Map::kWaterLower, 16, 8, 2, 2, kPlate);
    level.show(Map::kDecor, 12, 12, 2, 2, kStand);  // it lies on another map than a plate
    const RoomCells cells = level.read();
    const PropCell& last = prop(cells, Props::kUpper, 9, 9);
    check(last.prop.stands() && last.prop.piece && last.prop.at == 3 && last.first == Map::kWater, "a plate under a pot is a body");
    check(prop(cells, Props::kUpper, 12, 8).prop.shape == Prop::kFlat, "but not a part of one");
    check(prop(cells, Props::kLower, 16, 8).prop.shape == Prop::kFlat && prop(cells, Props::kUpper, 16, 8).prop.shape == Prop::kFlat, "and none that the floor covers");
    check(matter(cells, CellGrid::kUpper, 8, 8) == level.sheet.matter(kPlate), "and what one walks on is made of it there");
    const PropCell& stand = prop(cells, Props::kUpper, 13, 13);
    check(stand.prop.stands() && stand.prop.at == 3 && stand.first == Map::kDecor, "the stand of a globe with snow is one as well");
}

void test_counter() {
    Level level;
    level.build_room();
    level.fill(Map::kWalls, 9, 6, 1, 1, kBricks);
    level.fill(Map::kWalls, 13, 6, 1, 1, kBricks);
    level.fill(Map::kDecor, 10, 6, 3, 1, kCounter);
    level.fill(Map::kDecor, 16, 6, 1, 1, kCounter);
    const RoomCells cells = level.read();
    check(has(cells, 10, 6, kCellWall) && has(cells, 12, 6, kCellWall) && prop(cells, Props::kUpper, 11, 6).prop.is_top(), "the wall goes on behind a counter that ends at it");
    check(!has(cells, 16, 6, kCellWall), "but not behind one that stands free");
}

void test_bars() {
    Level level;
    level.build_room();
    for (int column = 4; column < 12; column++) level.show(Map::kDecor, column, 6, 1, 4, tile(57, 0));
    level.fill(Map::kWalls, 0, 6, 8, 5, kBricks);
    const RoomCells cells = level.read();
    check(prop(cells, Props::kUpper, 9, 7).prop.shape == Prop::kBars && prop(cells, Props::kUpper, 9, 7).matter == Matter::kIron, "a prison has bars of iron");
    check(prop(cells, Props::kUpper, 5, 8).inside && !prop(cells, Props::kUpper, 7, 8).inside && !prop(cells, Props::kUpper, 9, 8).inside,
          "which nobody sees inside of the walls that hold them");
    const std::vector<uint8_t>& marks = cells.grid.walls[CellGrid::kUpper];
    check(marks[cells.grid.at(7 + kRim, 8 + kRim)] != WallMark::kElse && marks[cells.grid.at(7 + kRim, 8 + kRim)] == marks[cells.grid.at(1 + kRim, 8 + kRim)], "and the wall goes on up to them");
}

void test_doors() {
    Level level;
    level.build_room();
    const auto door = [&](int column, int row, int across, int down, bool secret) {
        level.tiles.doors.push_back({kX + column * kTile, kY + row * kTile, across, down, false, secret});
    };
    door(10, 3, 0, -1, false);
    door(kColumns - 6, 8, 1, 0, false);
    door(16, 3, 0, -1, true);
    const RoomCells cells = level.read();
    int north = 0, east = 0, all = 0;
    for (int row = 0; row < kRows; row++) {
        for (int column = 0; column < kColumns; column++) {
            if (!has(cells, column, row, kCellWay)) continue;
            all++;
            north += (column == 11 || column == 12) && row < 6;
            east += (row == 9 || row == 10) && column >= kColumns - 6;
        }
    }
    check(north == 4 && east == 4 && all == 8, "the middle of a door is open, but nobody sees a secret one");
}

void test_liquids() {
    Level level;
    level.build_room();
    level.fill(Map::kWater, 8, 8, 4, 4, kBlueWater);
    level.fill(Map::kLava, 14, 9, 3, 2, kGlow);
    level.tiles.falls.push_back({static_cast<float>(kX + 8 * kTile), static_cast<float>(kY + 6 * kTile), static_cast<float>(kX + 10 * kTile), static_cast<float>(kY + 8 * kTile)});
    const RoomCells cells = level.read();
    check(cells.liquids[1] == Liquid::kBlue && cells.liquids[0] == Liquid::kNone, "it is known which liquid lies on which floor");
    const Rectangle& lava = cells.lava;
    check(lava.left == kX + 13 * kTile && lava.right == kX + 18 * kTile && lava.top == kY + 8 * kTile && lava.bottom == kY + 12 * kTile, "and where lava is, also below the edge around it");
    check(has(cells, 9, 7, kCellWall) && !has(cells, 10, 7, kCellWall), "behind a waterfall the wall goes on");

    // Stakes across a river, and a fall that ends in their middle.
    Level river;
    river.fill(Map::kFloorLower, 0, 0, kColumns, kRows, kCarpet);
    river.fill(Map::kWaterLower, 8, 8, 6, 4, kBlueWater);
    river.fill(Map::kWallsLower, 8, 10, 6, 1, tile(113, 36));
    river.tiles.curtains.push_back({static_cast<float>(kX + 9 * kTile), static_cast<float>(kY + 6 * kTile), static_cast<float>(kX + 12 * kTile), static_cast<float>(kY + 10 * kTile + 6)});
    const RoomCells behind = river.read();
    const auto stake = [&](int column) { return prop(behind, Props::kLower, column, 10); };
    check(stake(8).prop.shape == Prop::kBuilt && !stake(8).inside && !stake(12).inside && stake(9).inside && stake(11).inside && stake(10).shows_prop(Map::kWallsLower),
          "nobody sees what the game has hidden behind falling water, not even as a picture on the floor");

    Level sewers;
    sewers.fill(Map::kFloorLower, 0, 0, kColumns, kRows, kCarpet);
    sewers.fill(Map::kWaterLower, 8, 8, 4, 4, kGreenWater);
    check(sewers.read().liquids[0] == Liquid::kGreen && sewers.read().lava.right <= sewers.read().lava.left, "in the sewers it is green, without lava");

    Level castle;
    castle.fill(Map::kFloor, 0, 0, kColumns, kRows, kGround);
    castle.fill(Map::kWalls, 0, 4, kColumns, 1, tile(93, 87));
    castle.show(Map::kWalls, 4, 8, 4, 7, tile(88, 87));
    const RoomCells outside = castle.read();
    check(outside.liquids[1] == Liquid::kBlue, "the castle has a moat");
    check(prop(outside, Props::kUpper, 5, 9).rampart && prop(outside, Props::kUpper, 5, 9).prop.is_top() && !has(outside, 5, 9, kCellWall), "and a wall that stands like a house");
}

void test_small_things() {
    Level level;
    level.build_room();
    uint32_t bottle = 0;
    for (uint32_t number = 1; number < static_cast<uint32_t>(Sheet::kColumns * Sheet::kRows) && !bottle; number++) {
        if (level.sheet.shows_upon(number)) bottle = number;
    }
    level.at(Map::kDecor, 9, 9) = bottle;
    const RoomCells cells = level.read();
    const PropCell& there = prop(cells, Props::kUpper, 9, 9);
    check(bottle && there.upon == bottle && there.shows_upon(Map::kDecor) && !there.shows_upon(Map::kWalls), "what is small keeps its tile");
}

// Below every bush lies its stump, which the view plants. The ground that is left there has to be the same as around it.
void test_bushes() {
    constexpr uint32_t kLawn = tile(94, 86), kStumps[] = {tile(7, 0), tile(7, 2)};
    Level level;
    level.build_room();
    level.show(Map::kFloor, 8, 8, 6, 4, kLawn);
    for (int i = 0; i < 2; i++) level.show(Map::kWater, 9 + 2 * i, 9, 2, 2, kStumps[i]);
    const RoomCells cells = level.read();
    int grass = 0, other = 0, wrong = 0;
    for (int at = 0; at < 6 * 4; at++) (matter(cells, CellGrid::kUpper, 8 + at % 6, 8 + at / 6) == Matter::kGrass ? grass : other)++;
    check(grass == 24 && other == 0, "a lawn goes on below its bushes");
    for (int row = 0; row < 100; row++) {
        for (int column = 0; column < Sheet::kColumns; column++) wrong += column + row > 0 && !ground_below(tile(column, row)) && level.sheet.matter(tile(column, row)) != Matter::kNone;
    }
    check(wrong == 0, "no tile that is only what grows there says what the ground is made of: " + std::to_string(wrong));
}

// Most changes of tiles are far away or change no shape, so whether anything has changed at all is found out first.
void test_marks() {
    Level level;
    level.build_room();
    level.tiles.doors = {{kX, kY + 8 * kTile, -1, 0, false, false}, {kX + 10 * kTile, kY, 0, -1, false, true}};
    const uint64_t before = mark_of(level.tiles);
    level.at(Map::kFloor, kColumns + 9, 5) = kCarpet;
    std::swap(level.tiles.doors[0], level.tiles.doors[1]);
    level.tiles.doors[0].status = Door::kClosed;
    check(mark_of(level.tiles) == before, "a tile far away, the order of the doors and a closed one change nothing");
    level.at(Map::kDecor, 9, 9) = kCarpet;
    const uint64_t after = mark_of(level.tiles);
    check(after != before, "a tile of the room does");
    level.tiles.doors[0].secret = false;
    check(mark_of(level.tiles) != after, "and so does a secret door that is found");
}

}  // namespace

// The mines have both: a track lies on the maps of paths, and crystals grow in the walls.
void test_mines() {
    Level level;
    level.build_room();
    level.fill(Map::kFloorLower, 0, 0, kColumns, kRows, kGround);
    for (int row = 6; row < 12; row++) level.show(Map::kWater, 8, row, 2, 1, tile(122, 76));
    level.show(Map::kDecor, 12, 3, 2, 2, tile(122, 80));
    for (int i = 0; i < 4; i++) level.at(Map::kDecor, 17 - i % 2, 3 + i / 2) = tile(122 + i % 2, 80 + i / 2) | kTileMirrored;
    level.show(Map::kDecor, 12, 8, 2, 2, tile(122, 80));
    const RoomCells cells = level.read();
    const PropCell& rail = prop(cells, Props::kUpper, 9, 8);
    check(rail.prop.shape == Prop::kBuilt && rail.tile == tile(123, 76) && rail.first == Map::kWater && rail.matter == Matter::kIron, "a track is scenery");
    check(prop(cells, Props::kLower, 9, 8).prop.shape == Prop::kFlat, "but not of the floor below it");
    check_same(static_cast<int>(cells.crystals.size()), 4, "crystals in the walls");
    for (int i = 0; i < 4; i++) {
        check(prop(cells, Props::kUpper, 12 + i % 2, 3 + i / 2).hung == Map::kDecor + 1 && prop(cells, Props::kUpper, 16 + i % 2, 3 + i / 2).hung == Map::kDecor + 1, "nothing of them stays in the wall's picture");
        check(prop(cells, Props::kUpper, 12 + i % 2, 8 + i / 2).hung == 0, "those on the floor are others");
    }
    check(prop(cells, Props::kUpper, 13, 8).prop.shape == Prop::kSmall || prop(cells, Props::kUpper, 12, 9).prop.shape == Prop::kSmall, "which stand there");
    check_same(static_cast<int>(std::count_if(cells.crystals.begin(), cells.crystals.end(), [](const RockCrystal& crystal) { return crystal.mirrored && !crystal.lower; })), 2, "mirrored ones");

    const Relief relief = build_relief(cells.grid, {}, false);
    for (const bool fine : {true, false}) {
        Props props;
        props.width = kColumns;
        props.height = kRows;
        props.x = kX;
        props.y = kY;
        props.cells = cells.props;
        PropBuilder builder(props, fine);
        add_rock_crystals(builder, cells.crystals, relief, kX, kY);
        while (builder.step()) {}
        builder.finish();
        const Props::Range range = props.between(Props::kHungUpper, -1e6, 1e6);
        check(range.count > 0, "they have bodies");
        for (size_t at = range.first * 4; at < (range.first + range.count) * 4; at++) {
            const Corner& corner = props.corners[at];
            if ((corner.colour >> 24 & 31) == Matter::kShade) continue;  // Their light falls on what is around them.
            // Its foot is on the wall north of the floor, which is as high as one sees it there.
            const double seen = corner.y - corner.z * 0.674;
            check(corner.x > kX + 12 * kTile - 8 && corner.x < kX + 18 * kTile + 8 && corner.y < kY + 6 * kTile + 2 && corner.z > 0 && seen > kY + 2 * kTile - 4 && seen < kY + 5 * kTile + 6, "that grow where the level has them");
        }
    }
}

// What hangs on the walls of the houses
void test_trophies() {
    Level level;
    level.build_room();
    for (int kind = 0; kind < Trophy::kKinds; kind++) level.show(Map::kDecor, kind < 3 ? 7 + kind * 4 : 8 + (kind - 3) * 6, kind < 3 ? 3 : 8, 4, 2, static_cast<uint32_t>(Trophy::tile(kind, 0)));
    const RoomCells cells = level.read();
    check_same(static_cast<int>(cells.trophies.size()), 3, "trophies on the wall, but none on the floor");
    level.at(Map::kDecor, 8, 4) = 0;
    check_same(static_cast<int>(level.read().trophies.size()), 2, "and only whole ones");
    const Relief relief = build_relief(cells.grid, {}, false);
    for (const Trophy& trophy : cells.trophies) {
        size_t faces[2] = {};
        for (const bool fine : {true, false}) {
            Props props;
            props.width = kColumns;
            props.height = kRows;
            props.x = kX;
            props.y = kY;
            props.cells = cells.props;
            PropBuilder builder(props, fine);
            add_trophies(builder, {trophy}, relief, kX, kY);
            builder.finish();
            const Props::Range range = props.between(Props::kHungUpper, -1e6, 1e6);
            faces[fine] = range.count;
            for (size_t at = range.first * 4; at < (range.first + range.count) * 4; at++) {
                const Corner& corner = props.corners[at];
                if ((corner.colour >> 24 & 31) == Matter::kShade) continue;
                // As high as the flat picture has it
                const double seen = corner.y - corner.z * 0.674, left = kX + trophy.column * kTile, top = kY + trophy.row * kTile;
                check(corner.x > left - 2 && corner.x < left + 34 && seen > top - 9 && seen < top + 20 && corner.z > 4, "each has the place of its picture");
            }
        }
        check(faces[false] > 5 && faces[true] > faces[false], "and fewer faces for the lighter qualities");
    }
}

int main() {
    test_walls();
    test_two_floors();
    test_borders();
    test_scenery();
    test_plates();
    test_counter();
    test_bars();
    test_doors();
    test_liquids();
    test_small_things();
    test_bushes();
    test_marks();
    test_mines();
    test_trophies();
    return result();
}
