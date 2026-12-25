// Rooms as the game builds them: every light on a wall, every curtain, decoration and door has its place there, and no other wall stands
// before it. A few rooms are written down here. With a folder in KEPT it takes whole floors from there, a file for each room as the command
// "keep" of the staged scripts prints it (engine/tools/stage).
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/wall_pictures.h"
#include "view_test_room.h"
#include "view_wall_faces.h"

using namespace beyond;

namespace {

const WallPicture& picture_of(const Thing& thing) {
    for (const WallPicture& picture : kWallPictureTable) {
        if (picture.side == thing.side && picture.kind == (thing.curtain ? WallPicture::kCurtain : WallPicture::kLit)) return picture;
    }
    return kWallPictureTable[0];
}

constexpr int kSlits = 1;  // so many holes a room may have, where stones meet the frame of a door

struct Result {
    int lights = 0, curtains = 0, hangings = 0, doors = 0, standing = 0, cut = 0, missing = 0, hidden = 0, astray = 0, holes = 0;
};

Result look_at(const std::string& name, const Room& room) {
    static const Sheet sheet;
    const RoomCells cells = read_cells(sheet, room.tiles());
    const Relief relief = build_relief(cells.grid, {}, room.outdoors);
    Result result;
    result.astray = count_astray(name, room, relief);
    if (!relief.indoors || !relief.walls || result.astray) return result;
    result.holes = count_holes(name, room, cells.grid, relief);
    const WallFaceMap faces(relief);
    const auto tell = [&](const char* what, const char* how, double x, double y) { printf("%s: %s at %.0f,%.0f %s\n", name.c_str(), what, x, y, how); };
    for (const Thing& thing : room.things) {
        const WallPicture& picture = picture_of(thing);
        const char* const what = thing.curtain ? "a curtain" : "a light";
        result.lights += !thing.curtain;
        result.curtains += thing.curtain;
        WallFrame frame;
        if (!picture.find_frame(*relief.walls_of(false), thing.x, thing.y, frame)) {
            tell(what, "has no wall", thing.x, thing.y);
            result.missing++;
            continue;
        }
        const bool burns = thing.curtain || (WallPicture::has_flame(frame, 0) && WallPicture::has_flame(frame, 1));
        if (frame.is_standing()) {
            result.standing++;
            const Vector at = WallPicture::flame(frame, 0);
            if (std::getenv("TELL")) printf("%s stands at %.1f,%.1f,%.1f\n", name.c_str(), at.x, at.y, at.z);
            if (!burns) tell(what, "stands there without its flames", thing.x, thing.y);
            result.hidden += !burns;
            continue;
        }
        std::vector<Corner> corners;
        picture.add_faces(frame, 0, true, corners);
        bool seen = burns;
        for (const Corner& corner : corners) seen = seen && faces.has({static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)});
        if (!seen) tell(what, burns ? "is not on its wall" : "has not both of its flames", thing.x, thing.y);
        result.hidden += !seen;
    }
    for (const Hanging& hanging : cells.hangings) {
        const Walls* const walls = relief.walls_of(hanging.lower);
        const double x = hanging.column * kTile, y = hanging.row * kTile;
        WallFrame frame(hanging.side, x, y, hanging.wide, hanging.tall);
        result.hangings++;
        if (walls && frame.hang(*walls, hanging.wide / 2.0, Walls::kDeep * kTile)) continue;
        // The wall south of a tall room is cut below it.
        if (relief.tall && hanging.side == WallFrame::kSouth) {
            result.cut++;
            continue;
        }
        tell("a decoration", "has no wall", x, y);
        result.missing++;
    }
    for (const Doorway& doorway : cells.doorways) {
        WallFrame frame;
        result.doors++;
        if (find_frame(doorway.door, relief, frame)) continue;
        tell("a door", "has no wall", doorway.door.x, doorway.door.y);
        result.missing++;
    }
    return result;
}

int test_files(const char* folder) {
    Result all;
    int rooms = 0;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        Room room;
        if (!read(entry.path().string(), room)) {
            check(false, entry.path().string() + " is no room");
            continue;
        }
        const Result one = look_at(entry.path().stem().string(), room);
        rooms++;
        all = {all.lights + one.lights, all.curtains + one.curtains, all.hangings + one.hangings, all.doors + one.doors, all.standing + one.standing,
               all.cut + one.cut, all.missing + one.missing, all.hidden + one.hidden, all.astray + one.astray, all.holes + one.holes};
    }
    printf("%d rooms, %d lights (%d stand on a wall), %d curtains, %d decorations (%d were on a wall that is cut), %d doors: %d without a wall, %d hidden\n", rooms,
           all.lights, all.standing, all.curtains, all.hangings, all.cut, all.doors, all.missing, all.hidden);
    check(all.astray == 0, "all walls lie in their rooms");
    check(all.holes <= kSlits * rooms, "and one sees nowhere through them");
    check(all.missing == 0, "everything has its wall");
    check(all.hidden == 0, "and no other wall stands before it");
    return result();
}

// --- Rooms of our own ------------------------------------------------------------------------------------------------

constexpr uint32_t tile(int column, int row) { return static_cast<uint32_t>(row * Sheet::kColumns + column); }
constexpr uint32_t kUpperWall = tile(6, 28), kLowerWall = tile(23, 28), kGround = tile(44, 28), kSky = tile(8, 30);

// Two storeys without a way between them: the lower wall begins right at the foot of the upper one.
Room deep_room() {
    constexpr int kSize = 32, kUpper = 5, kLower = 8, kRoof = 2;
    Room room;
    room.begin(kSize, kSize);
    for (int row = 0; row < kSize; row++) {
        for (int column = 0; column < kSize; column++) {
            const int deep = std::min({column, row, kSize - 1 - column, kSize - 1 - row});
            room.at(Map::kFloorLower, column, row) = kGround;
            if (deep < kUpper) room.at(Map::kWalls, column, row) = kUpperWall;
            else if (deep < kLower) room.at(Map::kWallsLower, column, row) = kLowerWall;
            if (deep < kRoof) room.at(Map::kCeiling, column, row) = kSky;
        }
    }
    return room;
}

// Where the game closes the wall over a door that somebody has found it lays the lower bricks on the map of the upper walls, too.
void test_found_door() {
    Room room = deep_room();
    room.things.push_back({false, 24, 112, WallFrame::kWest});
    const Result before = look_at("a room with a light", room);
    check(before.lights == 1 && before.missing == 0 && before.hidden == 0, "a light hangs on its wall");
    check(before.holes == 0 && before.astray == 0, "whose stones leave no hole");
    for (int row = 12; row < 18; row++) room.at(Map::kWalls, 5, row) = kLowerWall;
    const RoomCells cells = read_cells(Sheet(), room.tiles());
    check(!(cells.grid.cell(5 + kRim, 14 + kRim) & kCellWall), "lower bricks are no upper wall");
    const Result after = look_at("a room with a light over a door that was found", room);
    check(after.missing == 0 && after.hidden == 0, "a light over a door that was found hangs there as before");
}

// A corner of a lower wall in the mines has the same piece of an upper one on the other map.
void test_doubled_corner() {
    Room room = deep_room();
    room.at(Map::kWallsLower, 12, 12) = kLowerWall;
    room.at(Map::kWalls, 12, 12) = kUpperWall;
    check(!(read_cells(Sheet(), room.tiles()).grid.cell(12 + kRim, 12 + kRim) & (kCellWall | kCellCover)), "what both maps have belongs to the lower wall");
}

// The wall south of a lower floor is cut below its lights, so they stand on it, even where the upper floor and its own wall are near.
void test_light_over_low_wall() {
    Room room = deep_room();
    for (int row = 5; row < 27; row++) {
        for (int column = 20; column < 27; column++) {
            const bool is_floor = column >= 23;
            room.at(Map::kWallsLower, column, row) = is_floor ? 0 : kLowerWall;
            room.at(Map::kFloor, column, row) = is_floor ? kGround : 0;
        }
    }
    Door door;
    door.x = 112, door.y = 192, door.down = 1, door.lower = true;
    room.doors.push_back(door);
    room.things.push_back({false, 112, 216, WallFrame::kSouth});
    const Result result = look_at("a room with two floors", room);
    check(result.lights == 1 && result.standing == 1 && result.missing == 0, "a light over a low wall stands on that, although a higher one is near");
    check(result.hidden == 0, "and burns there");
}

}  // namespace

int main() {
    if (const char* const folder = std::getenv("KEPT")) return test_files(folder);
    test_found_door();
    test_doubled_corner();
    test_light_over_low_wall();
    return result();
}
