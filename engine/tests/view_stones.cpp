// The stones that the walls of dungeons are built of, with their cracks and the pillars before them: in a small room of every kind, one with
// a single floor and one with two.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <map>
#include <set>
#include <string>

#include "draw/tiles.h"
#include "system_checks.h"
#include "view/carvings.h"
#include "view/made_pictures.h"
#include "view/modeller.h"
#include "view/pilasters.h"
#include "view/wall_courses.h"
#include "view/wall_cracks.h"
#include "view/wall_stones.h"
#include "view_test_room.h"

using namespace beyond;

namespace {

constexpr int kSize = 32, kRoof = 2, kDeep = 3;  // tiles: a room, the ceiling at its edge, and a wall behind that
constexpr int kMiddle = 14;                      // where something is on every wall

uint32_t tile(int column, int row, uint32_t turned = 0) { return static_cast<uint32_t>(row * Sheet::kColumns + column) | turned; }
int top_of(int kind) { return 4 + 6 * kind; }

// The straight pieces of the walls of a kind, as the sheet has them, `deep` tiles from their outer edge
uint32_t wall_tile(int kind, bool lower, int column, int row, int deep) {
    const int top = top_of(kind), left = lower ? 17 : 0, last = kSize - 1;
    const int beside = std::min(column, last - column), above = std::min(row, last - row);
    if (above <= beside && row < kSize / 2) return tile(6 + left + column % 2, top + deep);
    if (above <= beside) return tile(9 + left + column % 2, top + 4 - deep);
    if (column < kSize / 2) return tile(6 + left + deep, top + 3 + row % 2);
    return tile(10 + left - deep, top + row % 2);
}

// Four walls around a floor, or around two of which the lower one is smaller
Room make_room(int kind, bool two) {
    Room room;
    room.begin(kSize, kSize);
    for (int row = 0; row < kSize; row++) {
        for (int column = 0; column < kSize; column++) {
            const int deep = std::min({column, row, kSize - 1 - column, kSize - 1 - row});
            const uint32_t floor = tile(44, top_of(kind));
            if (deep < kRoof) {
                room.at(Map::kCeiling, column, row) = tile(8, top_of(kind) + 2);
            } else if (deep < kRoof + kDeep) {
                room.at(Map::kWalls, column, row) = wall_tile(kind, false, column, row, deep - kRoof);
            }
            if (two && deep >= kRoof + kDeep && deep < kRoof + 2 * kDeep) room.at(Map::kWallsLower, column, row) = wall_tile(kind, true, column, row, deep - kRoof - kDeep);
            room.at(two ? Map::kFloorLower : Map::kFloor, column, row) = floor;
        }
    }
    return room;
}

// Two by two tiles of the sheet, turned with the bits of a tile
void lay_crack(Room& room, Map map, int kind, int column, int row, uint32_t turned, int from = 94) {
    const bool mirrored = turned & kTileMirrored, flipped = turned & kTileFlipped, aside = turned & kTileTurned;
    for (int at = 0; at < 4; at++) {
        const int x = at % 2, y = at / 2, across = (aside ? y : x) ^ mirrored, down = (aside ? 1 - x : y) ^ flipped;
        room.at(map, column + x, row + y) = tile(from + across, top_of(kind) + 4 + down, turned);
    }
}

// One on each wall: to the north and to the west as they are, mirrored on the others.
void add_cracks(Room& room, int kind) {
    constexpr int kFirst = kRoof + 1, kLast = kSize - kRoof - kDeep;
    lay_crack(room, Map::kDecor, kind, kMiddle, kFirst, 0);
    lay_crack(room, Map::kDecor, kind, kMiddle, kLast, kTileFlipped);
    lay_crack(room, Map::kDecor, kind, kFirst, kMiddle, kTileTurned | kTileFlipped | kTileMirrored);
    lay_crack(room, Map::kDecor, kind, kLast, kMiddle, kTileTurned | kTileMirrored);
}

struct Built {
    RoomCells cells;
    Relief relief;
    explicit Built(const Room& room) : cells(read_cells(Sheet(), room.tiles())), relief(build_relief(cells.grid, {}, false)) {}
};

// --- Walls -----------------------------------------------------------------------------------------------------------

// Whether all of its stones have one colour of their wall, and all else that shows a picture lies flat.
bool has_only_stones(const Relief& relief) {
    for (const Relief::Part& part : relief.parts) {
        if (part.layer != Relief::kSteep || (part.pass != Relief::kLower && part.pass != Relief::kUpper)) continue;
        for (uint32_t i = part.first * 4; i < (part.first + part.count) * 4; i++) {
            const Corner& corner = relief.corners[i];
            const bool is_level = (corner.colour & 0xff) == 0x80 && (corner.colour >> 8 & 0xff) == 0x80;
            if (!is_level && corner.u < WallCourses::kRoof) return false;
        }
    }
    return true;
}

// How far stones reach over the floor that lies before the wall
double find_reach(const Relief& relief, double floor, int deep) {
    constexpr double kHigher = 0.5;
    const double first = deep * kTile, last = (kSize - deep) * kTile;
    double reach = 0;
    for (const Relief::Part& part : relief.parts) {
        if (part.layer != Relief::kSteep) continue;
        for (uint32_t i = part.first * 4; i < (part.first + part.count) * 4; i++) {
            const Corner& corner = relief.corners[i];
            const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y), z = static_cast<double>(corner.z);
            if (z > floor + kHigher) reach = std::max(reach, std::min({x - first, last - x, y - first, last - y}));
        }
    }
    return reach;
}

void test_walls() {
    constexpr double kMostReach = 3.5;
    constexpr size_t kMostQuads = 9000;
    for (int kind = 0; kind < kFloorKinds; kind++) {
        if (!wall_style(kind, WallPart::kUpper).count) continue;
        for (const bool two : {false, true}) {
            const std::string name = "kind " + std::to_string(kind) + (two ? " with two floors" : "");
            const Room room = make_room(kind, two);
            const Built built(room), again(room);
            const Relief& relief = built.relief;
            check(built.cells.grid.wall_kind == kind, name + ": its walls are known");
            check(count_astray(name, room, relief) == 0 && count_holes(name, room, built.cells.grid, relief) == 0, name + ": they have no holes");
            check(has_only_stones(relief), name + ": and are built of stones everywhere");
            const double reach = find_reach(relief, two ? static_cast<double>(kLowerFloor) : 0, kRoof + kDeep * (two ? 2 : 1));
            check(reach > 0 && reach < kMostReach, name + ": they reach " + std::to_string(reach) + " pixels over the floor");
            check(relief.corners.size() / 4 < kMostQuads, name + ": " + std::to_string(relief.corners.size() / 4) + " faces");
            check(relief.corners.size() == again.relief.corners.size() &&
                      std::memcmp(relief.corners.data(), again.relief.corners.data(), relief.corners.size() * sizeof(Corner)) == 0, name + ": the same room looks the same");
        }
    }
}

// --- Cracks ----------------------------------------------------------------------------------------------------------

void test_cracks() {
    for (const int kind : {0, 4, 8, 10, 11}) {
        const std::string name = "cracks of kind " + std::to_string(kind);
        const Room plain = make_room(kind, false);
        Room room = plain;
        add_cracks(room, kind);
        const Built before(plain), after(room);
        const std::vector<WallCrack>& cracks = after.cells.grid.cracks;
        int halves[4] = {}, backwards = 0;
        for (const WallCrack& crack : cracks) {
            halves[crack.side] += crack.half ? 10 : 1;
            backwards += crack.backwards;
        }
        check(cracks.size() == 8 && std::all_of(std::begin(halves), std::end(halves), [](int half) { return half == 11; }), name + ": both halves on every wall");
        check(backwards == 4, name + ": as the game turned them");
        const size_t more = after.relief.corners.size() / 4 - before.relief.corners.size() / 4;
        check(more > 4 * 40 && more < 4 * 200, name + ": " + std::to_string(more) + " faces for four of them");
        check(has_only_stones(after.relief), name + ": in whole stones");
        check(count_holes(name, room, after.cells.grid, after.relief) == 0, name + ": through which one sees nothing");
    }
}

// Those that show where a bomb opens a wall have tiles of their own. They have to look like the others.
void test_secret_cracks() {
    constexpr int kKind = 2, kFirst = kRoof + 1, kLast = kSize - kRoof - kDeep;
    Room room = make_room(kKind, false);
    lay_crack(room, Map::kDecor, kKind, kMiddle, kLast, 0, 96);
    lay_crack(room, Map::kDecor, kKind, kFirst, kMiddle, 0, 98);
    lay_crack(room, Map::kDecor, kKind, kLast, kMiddle, 0, 100);
    const std::vector<WallCrack> cracks = find_cracks(room.tiles());
    const auto has = [&](int side, int half, bool backwards, int column, int row) {
        return std::any_of(cracks.begin(), cracks.end(), [&](const WallCrack& crack) {
            return crack.side == side && crack.half == half && crack.backwards == backwards && crack.column == column && crack.row == row && !crack.lower;
        });
    };
    check(cracks.size() == 6, "three of them have two halves each");
    check(has(WallMark::kSouth, 0, false, kMiddle, kLast) && has(WallMark::kSouth, 1, false, kMiddle + 1, kLast), "in the southern wall");
    check(has(WallMark::kWest, 1, true, kFirst + 1, kMiddle) && has(WallMark::kWest, 0, true, kFirst + 1, kMiddle + 1), "in the western wall");
    check(has(WallMark::kEast, 0, false, kLast, kMiddle) && has(WallMark::kEast, 1, false, kLast, kMiddle + 1), "in the eastern wall");
    check(!is_crack(tile(94, top_of(kKind) + 3)) && !is_crack(tile(102, top_of(kKind) + 4)) && !is_crack(0), "what lies beside them in the sheet is no crack");
}

// --- Pillars ---------------------------------------------------------------------------------------------------------

void lay(Room& room, Map map, int column, int row, int from, int line, int columns, int rows, bool mirrored = false) {
    for (int at = 0; at < columns * rows; at++) {
        const int across = at % columns, down = at / columns;
        room.at(map, column + across, row + down) = tile(from + (mirrored ? columns - 1 - across : across), line + down, mirrored ? kTileMirrored : 0);
    }
}

void test_pilasters() {
    constexpr int kKind = 6, kFar = kSize - kRoof - kDeep, kNear = kRoof + kDeep;
    const int top = top_of(kKind);
    Room room = make_room(kKind, false);
    lay(room, Map::kDecor, kMiddle, kRoof, 152, top, 2, 3);
    lay(room, Map::kWater, kMiddle, kNear, 152, top + 3, 2, 1);
    lay(room, Map::kDecor, kMiddle, kFar, 154, top + 1, 2, 3, true);
    lay(room, Map::kWater, kMiddle, kFar - 1, 154, top, 2, 1, true);
    lay(room, Map::kDecor, kRoof, kMiddle, 152, top + 4, 3, 2);
    lay(room, Map::kWater, kNear, kMiddle, 155, top + 4, 1, 2);
    lay(room, Map::kDecor, kFar, kMiddle, 149, top + 4, 3, 2);
    lay(room, Map::kWater, kFar - 1, kMiddle, 148, top + 4, 1, 2);
    check(find_pilasters(room.tiles()).size() == 4, "a pillar stands before every wall");
    const RoomCells cells = read_cells(Sheet(), room.tiles());
    check(cells.pilasters.size() == 4, "and each gets a body");
    check(std::all_of(cells.grid.walls[CellGrid::kUpper].begin(), cells.grid.walls[CellGrid::kUpper].end(), [](uint8_t mark) { return mark != WallMark::kElse; }),
          "with whole stones behind it");
    room.at(Map::kWater, kMiddle, kNear) = 0;
    check(find_pilasters(room.tiles()).size() == 3, "one without its foot stays a picture");
}

// How far they stand out, and that they end below what lies on the wall's top. Those on side walls carry a piece of that.
void test_forms() {
    constexpr double kMostOut = 9.5, kMostAside = 10.5;
    struct Stand {
        PilasterPlace place;
        const char* name;
        double high;
    };
    for (int kind = 0; kind < kFloorKinds; kind++) {
        for (const Stand& stand : {Stand{{PilasterPlace::kLeaning, 0}, " before a wall", 30.5}, {{PilasterPlace::kUpright, 12}, " on a side wall", 35.5}, {{PilasterPlace::kPost, 0}, " in a low wall", 18}}) {
            ModelSpace space;
            space.corner = {0, 0, 0};
            space.right = {1, 0, 0};
            space.down = {0, 1, 0};
            space.out = {0, 0, 1};
            std::vector<Corner> corners;
            Modeller model(space, true, corners);
            build_pilaster(model, kind, stand.place);
            double out = 0, aside = 0, high = 0;
            bool good = !corners.empty() && corners.size() % 4 == 0;
            for (const Corner& corner : corners) {
                good = good && std::isfinite(corner.x + corner.y + corner.z);
                out = std::max(out, static_cast<double>(corner.y));
                aside = std::max(aside, std::abs(static_cast<double>(corner.x) - 8));
                high = std::max(high, static_cast<double>(corner.z));
            }
            check(good && out < kMostOut && aside < kMostAside && high < stand.high,
                  "pillar " + std::to_string(kind) + stand.name + ": " + std::to_string(out) + " out, " + std::to_string(aside) + " aside, " + std::to_string(high) + " high");
        }
    }
}

// Rows of cut stones begin anew in every piece of a top. Rock has no rows, so all of it goes on.
void test_pieces() {
    constexpr int kMines = 9, kPieces = 12, kTiles = WallStones::kSide / kTile;
    const auto count_moved = [&](int kind) {
        int moved = 0;
        for (int piece = 0; piece < kPieces * kPieces; piece++) {
            const int column = piece % kPieces * kTiles, row = piece / kPieces * kTiles;
            const WallStones::Spot first = WallStones::top(kind, column, row), last = WallStones::top(kind, column + kTiles - 1, row + kTiles - 1);
            check(first.x == 0 && last.x == WallStones::kSide - kTile && (last.y + kTile) % WallStones::kSide == first.y, "a piece shows all of its picture");
            moved += first.y != 0;
        }
        return moved;
    };
    check(count_moved(0) > kPieces && count_moved(kMines) == 0, "only stones that somebody has cut are moved");
    check(!paint_wall_stones(kMines, 1).rgba.empty(), "and the mines have a picture of their own");
}

// --- What is finer than faces ----------------------------------------------------------------------------------------

// Every corner knows where on its stone it is, and no two stones of a row need to be of one length.
void test_places_on_stones() {
    for (const int kind : {0, 3, 7, 10, 11}) {
        const Built built(make_room(kind, false));
        bool good = true;
        std::map<int, std::set<int>> joints;  // tenths of pixels along the northern wall, by the height of their row
        for (const Relief::Part& part : built.relief.parts) {
            if (part.layer != Relief::kSteep || part.pass != Relief::kUpper) continue;
            for (uint32_t i = part.first * 4; i < (part.first + part.count) * 4; i++) {
                const Corner& corner = built.relief.corners[i];
                if (corner.u < WallCourses::kPlain) continue;
                const float across = corner.u - std::floor(corner.u), up = corner.v - std::floor(corner.v);
                good = good && across > 0.01f && across < 0.99f && up > 0.01f && up < 0.99f;
                const bool looks_south = (corner.colour >> 8 & 0xff) > 0xc0;
                if (looks_south && corner.y < static_cast<float>((kRoof + kDeep + 1) * kTile) && across < 0.06f && up < 0.06f) {
                    joints[static_cast<int>(std::lround(corner.z))].insert(static_cast<int>(std::lround(corner.x * 10)));
                }
            }
        }
        int least = 100000, most = 0;
        for (const auto& [height, row] : joints) {
            for (auto at = row.begin(); at != row.end() && std::next(at) != row.end(); ++at) {
                const int length = *std::next(at) - *at;
                if (length > 40) least = std::min(least, length), most = std::max(most, length);
            }
        }
        const std::string name = "stones of kind " + std::to_string(kind);
        check(good, name + ": every corner has its place on its own");
        check(most > least * 5 / 4, name + ": they are " + std::to_string(least / 10) + " to " + std::to_string(most / 10) + " pixels long");
    }
}

// The pattern on them goes on at its other side, and makes them neither lighter nor darker on the whole (view/made_pictures.h).
void test_worked_stone() {
    const Pixels grain = make_grain();
    const auto at = [&](int column, int row, int channel) {
        return static_cast<int>(grain.rgba[static_cast<size_t>((row % kPatternSide * grain.width + 3 * kPatternSide + column % kPatternSide) * 4 + channel)]);
    };
    double sums[4] = {}, inside = 0, over = 0;
    for (int i = 0; i < kPatternSide * kPatternSide; i++) {
        for (int channel = 0; channel < 4; channel++) sums[channel] += at(i % kPatternSide, i / kPatternSide, channel);
    }
    for (int i = 0; i < kPatternSide; i++) {
        inside += std::abs(at(100, i, 2) - at(101, i, 2)) + std::abs(at(i, 100, 2) - at(i, 101, 2));
        over += std::abs(at(kPatternSide - 1, i, 2) - at(kPatternSide, i, 2)) + std::abs(at(i, kPatternSide - 1, 2) - at(i, kPatternSide, 2));
    }
    constexpr double kAll = kPatternSide * kPatternSide, kMiddleTone = 127.5;
    check(std::fabs(sums[0] / kAll - kMiddleTone) < 6 && std::fabs(sums[1] / kAll - kMiddleTone) < 6, "a worked stone falls to all sides alike");
    check(std::fabs(sums[2] / kAll - kMiddleTone) < 10, "and is " + std::to_string(sums[2] / kAll) + " light on the whole");
    check(over < inside * 2 + kPatternSide, "its pattern goes on at the other side");
}

}  // namespace

int main() {
    test_walls();
    test_pieces();
    test_cracks();
    test_secret_cracks();
    test_pilasters();
    test_forms();
    test_places_on_stones();
    test_worked_stone();
    return result();
}
