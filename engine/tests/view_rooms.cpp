// Rooms as the game builds them: every light on a wall, every curtain, decoration and door has its place there, and no other wall stands
// before it. A few rooms are written down here. With a folder in KEPT it takes whole floors from there, a file for each room as the command
// "keep" of the staged scripts prints it (engine/tools/stage).
#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/relief.h"
#include "view/room_cells.h"
#include "view/wall_pictures.h"
#include "view_wall_faces.h"

using namespace beyond;

namespace {

using Map = RoomTiles::Map;
enum { kTop = 1, kBottom, kLeft };  // the walls as the game counts them. The right one comes last

struct Thing {
    bool curtain = false;
    double x = 0, y = 0;
    WallFrame::Side side = WallFrame::kNorth;
};

struct Room {
    int columns = 0, rows = 0;
    bool outdoors = false;
    std::array<std::vector<uint32_t>, RoomTiles::kMaps> maps;
    std::vector<Door> doors;
    std::vector<Thing> things;

    void begin(int wide, int tall) {
        columns = wide;
        rows = tall;
        for (std::vector<uint32_t>& map : maps) map.assign(static_cast<size_t>(columns * rows), 0);
    }
    uint32_t& at(Map map, int column, int row) { return maps[map][static_cast<size_t>(row * columns + column)]; }
    RoomTiles tiles() const {
        RoomTiles all;
        for (size_t map = 0; map < maps.size(); map++) all.maps[map] = {maps[map].data(), columns, rows};
        all.columns = columns;
        all.rows = rows;
        all.is_outdoors = outdoors;
        all.doors = doors;
        return all;
    }
};

Door read_door(std::istringstream& words) {
    double left = 0, top = 0, right = 0;
    int level = 1, status = 0;
    Door door;
    words >> door.x >> door.y >> left >> top >> right >> level >> status;
    constexpr double kBeside = 20, kPast = 50;  // as in level.cpp
    if (left < -kBeside) door.across = -1;
    else if (right > kPast) door.across = 1;
    else door.down = top < -kBeside ? -1 : 1;
    door.lower = level != 1;
    door.status = static_cast<Door::Status>(status);
    door.secret = door.status == Door::kSecret;
    return door;
}

Thing read_thing(std::istringstream& words, bool curtain) {
    Thing thing;
    std::string side;
    words >> thing.x >> thing.y >> side;
    thing.curtain = curtain;
    const auto is = [&](const char* word, int number) { return side == word || side == std::to_string(number); };
    thing.side = is("Top", kTop) ? WallFrame::kNorth : is("Bottom", kBottom) ? WallFrame::kSouth : is("Left", kLeft) ? WallFrame::kWest : WallFrame::kEast;
    return thing;
}

bool read(const std::string& name, Room& room) {
    std::ifstream file(name);
    int columns = 0, rows = 0, kind = 0, sort = 0;
    std::string line;
    if (!std::getline(file, line) || !(std::istringstream(line) >> columns >> rows >> kind >> sort) || columns <= 0 || rows <= 0) return false;
    room.begin(columns, rows);
    constexpr int kVillage = 4;
    room.outdoors = kind == kVillage && sort == 0;
    size_t map = 0;
    while (std::getline(file, line)) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        if (what == "map" && map < room.maps.size()) {
            size_t at = 0;
            unsigned long tile = 0, count = 0;
            for (char star = 0; words >> tile >> star >> count;) {
                for (; count > 0 && at < room.maps[map].size(); count--) room.maps[map][at++] = static_cast<uint32_t>(tile);
            }
            map++;
        } else if (what == "door") {
            room.doors.push_back(read_door(words));
        } else if (what == "light" || what == "curtain") {
            room.things.push_back(read_thing(words, what == "curtain"));
        }
    }
    return map == room.maps.size();
}

const WallPicture& picture_of(const Thing& thing) {
    for (const WallPicture& picture : kWallPictureTable) {
        if (picture.side == thing.side && picture.kind == (thing.curtain ? WallPicture::kCurtain : WallPicture::kLit)) return picture;
    }
    return kWallPictureTable[0];
}

struct Result {
    int lights = 0, curtains = 0, hangings = 0, doors = 0, standing = 0, cut = 0, missing = 0, hidden = 0;
};

Result look_at(const std::string& name, const Room& room) {
    static const Sheet sheet;
    const RoomCells cells = read_cells(sheet, room.tiles());
    const Relief relief = build_relief(cells.grid, {}, room.outdoors);
    Result result;
    if (!relief.indoors || !relief.walls) return result;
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
        if (frame.is_standing()) {
            result.standing++;
            const WallFrame::Place at = WallPicture::flame(frame, 0);
            if (std::getenv("TELL")) printf("%s stands at %.1f,%.1f,%.1f\n", name.c_str(), at.x, at.y, at.z);
            continue;
        }
        const bool burns = thing.curtain || (WallPicture::has_flame(frame, 0) && WallPicture::has_flame(frame, 1));
        std::vector<Corner> corners;
        picture.add_faces(frame, 0, corners);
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
               all.cut + one.cut, all.missing + one.missing, all.hidden + one.hidden};
    }
    printf("%d rooms, %d lights (%d stand on a wall), %d curtains, %d decorations (%d were on a wall that is cut), %d doors: %d without a wall, %d hidden\n", rooms,
           all.lights, all.standing, all.curtains, all.hangings, all.cut, all.doors, all.missing, all.hidden);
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
    for (int row = 12; row < 18; row++) room.at(Map::kWalls, 5, row) = kLowerWall;
    const RoomCells cells = read_cells(Sheet(), room.tiles());
    check(!(cells.grid.cell(5 + kRim, 14 + kRim) & kCellWall), "lower bricks are no upper wall");
    const Result after = look_at("a room with a light over a door that was found", room);
    check(after.missing == 0 && after.hidden == 0, "a light over a door that was found hangs there as before");
}

}  // namespace

int main() {
    if (const char* const folder = std::getenv("KEPT")) return test_files(folder);
    test_found_door();
    return result();
}
