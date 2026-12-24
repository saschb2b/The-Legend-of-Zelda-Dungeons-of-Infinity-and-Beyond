#include "view/doorways.h"

#include <algorithm>

#include "draw/tiles.h"
#include "view/carving_faces.h"
#include "view/hangings.h"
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

WallFrame Doorway::frame_of(Part part) const {
    constexpr double kBeamEnds = kBeamRows * Carving::kCell, kHigher = 2, kBehind = 3;
    if (!is_turned()) return part == kLeaf ? frame.leaning({kBeamEnds, kBeamEnds, -kBehind}, {Door::kDeep, Door::kDeep, -kBehind}) : frame;
    constexpr double kUpper = kBeamEnds - kHigher;
    if (part == kBeam) return frame.leaning({0, -kHigher, 0}, {kBeamEnds, kUpper, 0});
    return frame.leaning({kBeamEnds, kUpper, part == kLeaf ? -2.0 : 0.0}, {Door::kDeep, Door::kDeep, part == kLeaf ? 3.0 : 0.0});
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

void add_doorways(PropBuilder& to, std::vector<Doorway>& doorways, const Relief& relief) {
    constexpr double kBeamTall = kBeamRows * Carving::kCell, kDark = 0.5;
    for (Doorway& doorway : doorways) {
        doorway.on_wall = find_frame(doorway.door, relief, doorway.frame);
        if (!doorway.on_wall) continue;
        const bool south = doorway.door.down > 0;
        const int group = doorway.door.lower ? Props::kHungLower : Props::kHungUpper;
        std::vector<Corner> corners;
        for (const WallShade& shade : {WallShade{-6, 3, 8, 27, kDark}, WallShade{Door::kWide - 8, 3, Door::kWide + 6, 27, kDark}}) {
            add_wall_shade(shade, doorway.frame, corners);
        }
        add_to_wall(to, group, doorway.frame, corners);
        corners.clear();
        const WallFrame posts = doorway.frame_of(Doorway::kPosts), beam = doorway.frame_of(Doorway::kBeam);
        add_carving(door_posts(doorway.kind, doorway.look), posts, {0, kBeamTall}, static_cast<double>(Props::kOverhead), corners);
        add_to_wall(to, group, doorway.frame, corners);
        corners.clear();
        // To the south one goes away under the beam. It must not hide the way there.
        const double stretch = south ? 0.45 : doorway.is_turned() ? 0.4 : 0.85;
        // What is left over the breach is only as wide as the hole.
        const bool narrow = doorway.look == DoorLook::kBreach;
        const CarvingSpot over{0, 0, 0, stretch, narrow ? 4 : 0, narrow ? 11 : 15};
        add_carving(door_beam(doorway.kind, doorway.look), beam, over, static_cast<double>(Props::kOverhead), corners);
        add_to_wall(to, south && (!doorway.door.lower || relief.tall) ? Props::kOnWalls : group, doorway.frame, corners);
    }
}

}  // namespace beyond
