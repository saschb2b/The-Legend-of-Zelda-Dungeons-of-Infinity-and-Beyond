#include "view/doorways.h"

#include <algorithm>

#include "draw/tiles.h"
#include "view/carving_faces.h"
#include "view/door_frames.h"
#include "view/hangings.h"
#include "view/pilasters.h"
#include "view/prop_builder.h"
#include "view/relief.h"
#include "view/room_cells.h"

namespace beyond {

namespace {

using Map = RoomTiles::Map;

// Where the sheet has beams of doors: for every kind of floor six rows, and in them these for one wall. That of a blown up one is ragged.
struct Beam {
    int column, line;
    DoorLook look;
};
constexpr int kKindsTop = 4, kKindRows = 6, kBeams = 5;
constexpr Beam kOver[4][kBeams] = {
    {{50, 0, DoorLook::kFramed}, {54, 0, DoorLook::kFramed}, {58, 0, DoorLook::kExit}, {62, 4, DoorLook::kBlown}, {66, 4, DoorLook::kBlown}},
    {{50, 1, DoorLook::kFramed}, {54, 1, DoorLook::kFramed}, {58, 0, DoorLook::kExit}, {62, 5, DoorLook::kBlown}, {66, 5, DoorLook::kBlown}},
    {{62, 0, DoorLook::kFramed}, {64, 0, DoorLook::kFramed}, {66, 0, DoorLook::kBlown}, {68, 0, DoorLook::kBlown}, {-1, 0, DoorLook::kBlown}},
    {{63, 0, DoorLook::kFramed}, {65, 0, DoorLook::kFramed}, {67, 0, DoorLook::kBlown}, {69, 0, DoorLook::kBlown}, {-1, 0, DoorLook::kBlown}},
};

WallFrame::Side side_of(const Door& door) {
    return door.across < 0 ? WallFrame::kWest : door.across > 0 ? WallFrame::kEast : door.down > 0 ? WallFrame::kSouth : WallFrame::kNorth;
}

constexpr int kBreach = Sheet::kColumns + 62;  // the first tile beside the hole in the castle's southern wall

bool find_beam(uint32_t tile, WallFrame::Side side, Doorway& to) {
    const int number = static_cast<int>(tile & kTileNumber), column = number % Sheet::kColumns, row = number / Sheet::kColumns - kKindsTop;
    if (row < 0 || row >= kFloorKinds * kKindRows) return false;
    const Beam* const found = std::find_if(kOver[side], kOver[side] + kBeams, [&](const Beam& beam) {
        return beam.column == column && beam.line == row % kKindRows;
    });
    if (found == kOver[side] + kBeams) return false;
    to.kind = row / kKindRows;
    to.look = found->look;
    return true;
}

}  // namespace

bool Doorway::is_beam(int across, int down) const {
    return door.across < 0 ? across == 0 : door.across > 0 ? across == kRows - 1 : door.down > 0 ? down == kRows - 1 : down == 0;
}

std::vector<Doorway> find_doorways(const RoomTiles& tiles) {
    std::vector<Doorway> doorways;
    for (const Door& door : tiles.doors) {
        const int column = static_cast<int>((door.x - tiles.x) / kTile), row = static_cast<int>((door.y - tiles.y) / kTile);
        const WallFrame::Side side = side_of(door);
        Doorway found{door, 0, DoorLook::kFramed, {}, column, row};
        if (door.x < tiles.x || door.y < tiles.y || column + found.columns() > tiles.columns || row + found.rows() > tiles.rows) continue;
        // The first tile of the beam is over the player, or on the wall itself where one never goes through.
        const int first_column = column + (door.across > 0 ? found.columns() - 1 : 0), first_row = row + (door.down > 0 ? found.rows() - 1 : 0);
        found.map = door.lower ? Map::kDecorLower : Map::kDecor;
        if (static_cast<int>(tiles.at(found.map, column, row) & kTileNumber) == kBreach) {
            found.look = DoorLook::kBreach;
            found.beam = Map::kHighest;
            doorways.push_back(found);
            continue;
        }
        for (const Map map : {door.lower ? Map::kWalls : Map::kHighest, door.lower ? Map::kDecorLower : Map::kDecor}) {
            if (!find_beam(tiles.at(map, first_column, first_row), side, found)) continue;
            found.beam = static_cast<uint8_t>(map);
            doorways.push_back(found);
            break;
        }
    }
    return doorways;
}

bool find_frame(const Door& door, const Relief& relief, WallFrame& frame) {
    constexpr double kPost = 4;  // the middle of one: between them there is no wall
    const Walls* const walls = relief.walls_of(door.lower);
    frame = {side_of(door), door.x, door.y, Door::kWide, Door::kDeep};
    return walls && frame.hang(*walls, kPost);
}

void add_doorway(PropBuilder& to, Doorway& doorway, const Relief& relief) {
    constexpr double kDark = 0.5, kPier = 4, kLowFoot = 22;
    const Door& door = doorway.door;
    doorway.on_wall = find_frame(door, relief, doorway.frame);
    if (!doorway.on_wall) return;
    const WallFrame::Side side = doorway.frame.side();
    const bool low = side == WallFrame::kSouth;
    const int group = door.lower ? Props::kHungLower : Props::kHungUpper;
    std::vector<Corner> corners;
    const double top = low ? 1 : 3, foot_row = low ? kLowFoot : 27;
    for (const WallShade& shade : {WallShade{-6, top, 8, foot_row, kDark}, WallShade{Door::kWide - 8, top, Door::kWide + 6, foot_row, kDark}}) add_wall_shade(shade, doorway.frame, corners);
    add_to_wall(to, group, doorway.frame, corners);
    corners.clear();
    ModelSpace space = space_before_wall(doorway.frame);
    space.u += static_cast<double>(Props::kOverhead);
    const DoorFrame frame{doorway.kind, doorway.look, door.lower, side};
    Modeller model(space, to.is_fine(), corners);
    build_door_piers(model, frame);
    add_to_wall(to, group_on_wall(doorway.frame, relief, door.lower), doorway.frame, corners, true);
    corners.clear();
    // One goes away under the beam. To the north it is hidden by the dark of the way, because who stands before such a door reaches up to its beam.
    build_door_lintel(model, frame);
    add_to_wall(to, side != WallFrame::kNorth && (!door.lower || relief.tall) ? Props::kOnWalls : group, doorway.frame, corners, true);
    if (low) return;
    for (const double along : {kPier, Door::kWide - kPier}) {
        const Vector foot = space.place({along, 2, 0});
        constexpr double kAround = 8;
        constexpr int kSoft = 110;
        to.add_foot(to.row_of(foot.y), foot.x, foot.y, foot.z, kAround, kAround, kSoft, true);
    }
}

}  // namespace beyond
