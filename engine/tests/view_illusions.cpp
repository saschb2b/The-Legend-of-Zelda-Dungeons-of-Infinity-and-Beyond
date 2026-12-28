// Some walls are only an illusion: who walks against them gets through. The game does not say so, and neither does anything that this view builds. In
// a hall of every kind of dungeon such a wall is the same as in one without any door, to the last corner. That holds for the view from above and for the
// eye behind the player, which sees all four walls (all_around.h).
#include <cstring>
#include <string>

#include "system_checks.h"
#include "view/all_around.h"
#include "view_test_halls.h"

using namespace beyond;

namespace {

// Where it is in the hall, on one of its two floors
Door door_in(WallFrame::Side side, bool lower) {
    constexpr int kAlong = (kHallSize - Door::kWide / kTile) / 2;
    const int near = kHallRoof + (lower ? kHallWall : 0), far = kHallSize - near - kHallWall;
    Door door;
    door.x = (side == WallFrame::kWest ? near : side == WallFrame::kEast ? far : kAlong) * kTile;
    door.y = (side == WallFrame::kNorth ? near : side == WallFrame::kSouth ? far : kAlong) * kTile;
    door.across = side == WallFrame::kWest ? -1 : side == WallFrame::kEast ? 1 : 0;
    door.down = side == WallFrame::kNorth ? -1 : side == WallFrame::kSouth ? 1 : 0;
    door.lower = lower;
    door.status = Door::kFound;
    return door;
}

// The game closes the wall again, and has its outermost row once more over the player.
void add_illusion(Room& room, const Door& door) {
    const int column = static_cast<int>(door.x) / kTile + (door.across > 0 ? kHallWall - 1 : 0), row = static_cast<int>(door.y) / kTile + (door.down > 0 ? kHallWall - 1 : 0);
    for (int at = 0; at < Door::kWide / kTile; at++) {
        const int across = column + (door.across ? 0 : at), down = row + (door.across ? at : 0);
        const Map over = door.lower ? Map::kWalls : Map::kHighest;
        room.at(over, across, down) = room.at(door.lower ? Map::kWallsLower : Map::kWalls, across, down);
        check(room.tiles().at(over, across, down) == 0, "the view leaves out what lies there twice");
    }
    room.doors.push_back(door);
}

bool is_same(const Relief& one, const Relief& other) {
    return one.corners.size() == other.corners.size() && one.parts.size() == other.parts.size() &&
        std::memcmp(one.corners.data(), other.corners.data(), one.corners.size() * sizeof(Corner)) == 0;
}

void test_illusions(bool around) {
    AllAround::set(around);
    constexpr const char* kSides[] = {"north", "south", "west", "east"};
    for (int kind = 0; kind < kWallKinds; kind++) {
        for (const bool two : {false, true}) {
            const BuiltHall plain(make_hall(kind, two));
            for (const WallFrame::Side side : {WallFrame::kNorth, WallFrame::kSouth, WallFrame::kWest, WallFrame::kEast}) {
                Room room = make_hall(kind, two);
                Door door = door_in(side, two);
                door.secret = true;
                add_illusion(room, door);
                const BuiltHall built(room);
                const std::string name = (around ? "from behind him, kind " : "kind ") + std::to_string(kind) + (two ? ", the lower wall in the " : ", the wall in the ") + kSides[side];
                check(built.relief.closed == around, name + ": it has walls on all sides for that eye, and only for that one");
                check(built.cells.doorways.empty() && built.cells.grid.cells == plain.cells.grid.cells, name + ": it has no way through it");
                check(is_same(built.relief, plain.relief), name + ": it looks like the one without a door");
                // As it would be if the view took it for a door that is open
                room.doors[0].secret = false;
                check(!is_same(BuiltHall(room, {door}).relief, plain.relief), name + ": and this would find another one");
            }
        }
    }
}

// Whoever walks into an illusion is in the way through that wall. One that a bomb has not opened yet has none: an arrow would be darker in there.
void test_ways() {
    for (const WallFrame::Side side : {WallFrame::kNorth, WallFrame::kSouth, WallFrame::kWest, WallFrame::kEast}) {
        Door door = door_in(side, false);
        door.secret = true;
        const double x = door.x + (door.across ? Door::kDeep : Door::kWide) / 2, y = door.y + (door.across ? Door::kWide : Door::kDeep) / 2;
        check(door.inside(x, y) > 0, "an illusion is a way through the wall");
        door.status = Door::kSecret;
        check(door.inside(x, y) == 0, "and what nobody has found is not");
    }
}

}  // namespace

int main() {
    test_illusions(false);
    test_illusions(true);
    test_ways();
    return result();
}
