#include "view/doorways.h"

#include <algorithm>

#include "draw/tiles.h"
#include "view/all_around.h"
#include "view/carving_faces.h"
#include "view/door_frames.h"
#include "view/gate_arch.h"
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

// Where vines hang over a door the game puts their own tiles in place of its beam, and leaves them there when a sword has cut them. Then only its posts tell of
// which kind it is. From above it stays a picture on the wall, but an eye that goes through it behind the player needs the opening.
bool is_below_vines(const RoomTiles& tiles, const Doorway& doorway, int first_column, int first_row, int& kind) {
    constexpr int kVines = 121, kVinesEnd = 129, kPosts = 70, kPostsEnd = 74;
    const int above = static_cast<int>(tiles.at(Map::kHighest, first_column, first_row) & kTileNumber), above_column = above % Sheet::kColumns;
    if (!AllAround::is_on() || doorway.door.lower || doorway.door.veiled || above / Sheet::kColumns > 1 || above_column < kVines || above_column >= kVinesEnd) return false;
    for (int at = 0; at < doorway.columns() * doorway.rows(); at++) {
        const int number = static_cast<int>(tiles.at(Map::kDecor, doorway.column + at % doorway.columns(), doorway.row + at / doorway.columns()) & kTileNumber);
        const int column = number % Sheet::kColumns, row = number / Sheet::kColumns - kKindsTop;
        if (column < kPosts || column >= kPostsEnd || row < 0 || row >= kFloorKinds * kKindRows) continue;
        kind = row / kKindRows;
        return true;
    }
    return false;
}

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
        found.beam = Map::kHighest;
        bool is_seen = is_below_vines(tiles, found, first_column, first_row, found.kind);
        for (const Map map : {door.lower ? Map::kWalls : Map::kHighest, door.lower ? Map::kDecorLower : Map::kDecor}) {
            if (is_seen || !find_beam(tiles.at(map, first_column, first_row), side, found)) continue;
            found.beam = static_cast<uint8_t>(map);
            is_seen = true;
        }
        if (is_seen) doorways.push_back(found);
    }
    return doorways;
}

bool find_frame(const Door& door, const Relief& relief, WallFrame& frame) {
    constexpr double kPost = 4;  // the middle of one: between them there is no wall
    const Walls* const walls = relief.walls_of(door.lower);
    frame = {side_of(door), door.x, door.y, Door::kWide, Door::kDeep};
    return walls && frame.hang(*walls, kPost);
}

namespace {

// The line from the eye past that edge meets the floor before all others do. The eye is high over the south of a room: it looks far into a way to the north, and into one to the
// south over its lintel. Only what hangs over the middle counts, so that no single stone at the side covers up the end of a way.
Doorway::Edge find_edge(const std::vector<Corner>& lintel, const Doorway& doorway) {
    constexpr double kFirst = 11, kLast = Door::kWide - kFirst;
    const Door& door = doorway.door;
    const double goes = doorway.is_turned() ? 0.5 : doorway.frame.is_near() ? -0.4 : 0.9;  // on for every pixel down
    const auto along = [&](const Corner& corner) { return door.across ? static_cast<double>(corner.y) - door.y : static_cast<double>(corner.x) - door.x; };
    Doorway::Edge edge;
    double least = 1e9;
    for (size_t face = 0; face + 4 <= lintel.size(); face += 4) {
        const Corner* const at = &lintel[face];
        const auto [first, last] = std::minmax({along(at[0]), along(at[1]), along(at[2]), along(at[3])});
        if (last < kFirst || first > kLast) continue;
        for (int i = 0; i < 4; i++) {
            const double x = at[i].x, y = at[i].y, up = at[i].z, out = x * door.across + y * door.down;
            if (out + goes * up < least) least = out + goes * up, edge = {out, up};
        }
    }
    return edge;
}

}  // namespace

void add_doorway(PropBuilder& to, Doorway& doorway, const Relief& relief, bool is_dark) {
    constexpr double kDark = 0.5, kBesideThin = 0.35, kBesideDark = 0.25, kLowFoot = 22;
    const Door& door = doorway.door;
    doorway.on_wall = find_frame(door, relief, doorway.frame);
    if (!doorway.on_wall) return;
    const WallFrame::Side side = doorway.frame.side();
    const bool low = doorway.frame.is_low();
    const int group = door.lower ? Props::kHungLower : Props::kHungUpper;
    std::vector<Corner> corners;
    const DoorFrame frame{doorway.kind, doorway.look, door.lower, doorway.frame.looks(), is_dark};
    // The frame is so wide, and its shade lies around it. Beside a dark one there is less of that, or its edge would be lost in it.
    const bool thin = is_thin(frame);
    const double top = low ? 1 : thin ? 5 : 3, foot_row = low ? kLowFoot : 27, outer = thin ? -1 : -6, inner = thin ? 6 : 8, dark = has_dark_frame(frame) ? kBesideDark : thin ? kBesideThin : kDark;
    for (const WallShade& shade : {WallShade{outer, top, inner, foot_row, dark}, WallShade{Door::kWide - inner, top, Door::kWide - outer, foot_row, dark}}) add_wall_shade(shade, doorway.frame, corners);
    add_to_wall(to, group, doorway.frame, corners);
    corners.clear();
    ModelSpace space = space_before_wall(doorway.frame);
    space.u += static_cast<double>(Props::kOverhead);
    Modeller model(space, to.is_fine(), corners);
    build_door_piers(model, frame);
    if (door.gate) {
        // The two posts belong to the wall. Their common box includes the empty opening, so thinning it would expose the outside.
        enlarge_gate(space.place({16, 0, 0}), corners, door.scale());
        PropBuilder::Order order{group, to.row_of(doorway.frame.top())};
        order.stays = true;
        to.add_body(order, corners);
    } else {
        add_to_wall(to, group_on_wall(doorway.frame, relief, door.lower), doorway.frame, corners, true);
    }
    corners.clear();
    // One goes away under the beam. To the north it is hidden by the dark of the way, because who stands before such a door reaches up to its beam.
    build_door_lintel(model, frame);
    if (door.gate) enlarge_gate(space.place({16, 0, 0}), corners, door.scale());
    doorway.lintel = find_edge(corners, doorway);
    add_to_wall(to, side != WallFrame::kNorth && (!door.lower || relief.tall) ? Props::kOnWalls : group, doorway.frame, corners, true);
    if (low) return;
    const double pier = thin ? 3 : 4, around = thin ? 4 : 8;
    for (const double along : {pier, Door::kWide - pier}) {
        const double size = door.scale();
        const Vector foot = space.place({16 + (along - 16) * size, (thin ? 0.5 : 2) * size, 0});
        constexpr int kSoft = 110;
        to.add_foot(to.row_of(foot.y), foot.x, foot.y, foot.z, around, around, kSoft, true);
    }
}

}  // namespace beyond
