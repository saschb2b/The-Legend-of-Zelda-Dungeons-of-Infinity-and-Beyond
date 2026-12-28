// The stones that the walls of dungeons are built of, with their cracks and the pillars before them: in a small room of every kind, one with
// a single floor and one with two.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iterator>
#include <map>
#include <set>
#include <string>

#include "draw/tiles.h"
#include "system_checks.h"
#include "view/all_around.h"
#include "view/carvings.h"
#include "view/made_pictures.h"
#include "view/modeller.h"
#include "view/pilasters.h"
#include "view/prop_builder.h"
#include "view/wall_courses.h"
#include "view/wall_cracks.h"
#include "view/wall_stones.h"
#include "view_test_halls.h"

using namespace beyond;

namespace {

constexpr int kSize = kHallSize, kRoof = kHallRoof, kDeep = kHallWall;
constexpr int kMiddle = 14;  // where something is on every wall

// Two by two tiles of the sheet, turned with the bits of a tile
void lay_crack(Room& room, Map map, int kind, int column, int row, uint32_t turned, int from = 94) {
    const bool mirrored = turned & kTileMirrored, flipped = turned & kTileFlipped, aside = turned & kTileTurned;
    for (int at = 0; at < 4; at++) {
        const int x = at % 2, y = at / 2, across = (aside ? y : x) ^ mirrored, down = (aside ? 1 - x : y) ^ flipped;
        room.at(map, column + x, row + y) = sheet_tile(from + across, top_of(kind) + 4 + down, turned);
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

// --- Walls -----------------------------------------------------------------------------------------------------------

// Whether all of its stones have one colour of their wall, and all else that shows a picture lies flat. Stones that are drawn with the tops have a
// colour of those, for nothing of the wall is in their picture.
bool has_only_stones(const Relief& relief) {
    for (const Relief::Part& part : relief.parts) {
        const bool on_top = part.pass == Relief::kRoof;
        if (part.layer != Relief::kSteep || (part.pass != Relief::kLower && part.pass != Relief::kUpper && !on_top)) continue;
        for (uint32_t i = part.first * 4; i < (part.first + part.count) * 4; i++) {
            const Corner& corner = relief.corners[i];
            const bool is_level = (corner.colour & 0xff) == 0x80 && (corner.colour >> 8 & 0xff) == 0x80;
            if (on_top ? corner.u >= WallCourses::kPlain && corner.u < WallCourses::kPlain + WallCourses::kRoof : !is_level && corner.u < WallCourses::kRoof) return false;
        }
    }
    return true;
}

// How far stones reach over the floor that lies before the wall
double find_reach(const Relief& relief, double floor, int deep) {
    constexpr double kHigher = 0.5;
    const double first = deep * kTile, last = (kSize - deep) * kTile;
    double reach = -100;
    for (const Relief::Part& part : relief.parts) {
        if (part.layer < Relief::kFoot) continue;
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
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!wall_style(kind, WallPart::kUpper).count) continue;
        for (const bool two : {false, true}) {
            if (two && kind == kLastWalls) continue;  // it has no lower ones
            const std::string name = "kind " + std::to_string(kind) + (two ? " with two floors" : "");
            const Room room = make_hall(kind, two);
            const BuiltHall built(room), again(room);
            const Relief& relief = built.relief;
            check(built.cells.grid.wall_kind == kind, name + ": its walls are known");
            check(count_astray(name, room, relief) == 0 && count_holes(name, room, built.cells.grid, relief) == 0, name + ": they have no holes");
            check(has_only_stones(relief), name + ": and are built of stones everywhere");
            const double reach = find_reach(relief, two ? static_cast<double>(kLowerFloor) : 0, kRoof + kDeep * (two ? 2 : 1));
            check(reach > -0.5 && reach < kMostReach, name + ": they reach " + std::to_string(reach) + " pixels over the floor");
            check(relief.corners.size() / 4 < kMostQuads, name + ": " + std::to_string(relief.corners.size() / 4) + " faces");
            check(relief.corners.size() == again.relief.corners.size() &&
                      std::memcmp(relief.corners.data(), again.relief.corners.data(), relief.corners.size() * sizeof(Corner)) == 0, name + ": the same room looks the same");
        }
    }
}

// --- Cracks ----------------------------------------------------------------------------------------------------------

// How many corners look away from the room, as those at the outer edge of its walls do
size_t count_turned_away(const Relief& relief) {
    const double middle = kSize * kTile / 2.0;
    size_t count = 0;
    for (const Relief::Part& part : relief.parts) {
        if (part.layer < Relief::kFoot) continue;
        for (uint32_t i = part.first * 4; i < (part.first + part.count) * 4; i++) {
            const Corner& corner = relief.corners[i];
            const double x = static_cast<double>(corner.x) - middle, y = static_cast<double>(corner.y) - middle;
            const double to_x = (corner.colour & 0xff) / 127.5 - 1, to_y = (corner.colour >> 8 & 0xff) / 127.5 - 1;
            count += (std::abs(x) > std::abs(y) ? to_x * x : to_y * y) / middle > 0.05;
        }
    }
    return count;
}

// How many corners the shader takes for those of a wall's pale edge (is_edge() in relief_shaders.h)
size_t count_edges(const Relief& relief) {
    return static_cast<size_t>(std::count_if(relief.corners.begin(), relief.corners.end(), [](const Corner& corner) {
        return corner.u >= WallCourses::kPlain && std::abs(static_cast<double>(corner.colour >> 24) / 255 - WallCourses::kOnEdge) < 0.05;
    }));
}

void test_cracks() {
    for (const int kind : {0, 4, 8, 10, 11}) {
        const std::string name = "cracks of kind " + std::to_string(kind);
        const Room plain = make_hall(kind, false);
        Room room = plain;
        add_cracks(room, kind);
        const BuiltHall before(plain), after(room);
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
        check(count_edges(after.relief) == count_edges(before.relief), name + ": and they are no pale edges, or nobody would find them");
        check(has_only_stones(after.relief), name + ": in whole stones");
        // Where a rock has given way to a crack its head over the edge is gone, too, and that falls away from the room a little.
        const size_t away = count_turned_away(after.relief), was = count_turned_away(before.relief);
        check(kind == 10 ? away <= was : away == was, name + ": and on their fronts only, " + std::to_string(away) + " corners look away and " + std::to_string(was) + " without them");
        check(count_holes(name, room, after.cells.grid, after.relief) == 0, name + ": through which one sees nothing");
    }
}

// South of a lower floor only a low wall is built. One that the drawing has on the high wall behind it lies on that, whole and at its place, and not in the air beside it.
void test_raised_cracks() {
    constexpr int kKind = 4, kLast = kSize - kRoof - kDeep;
    constexpr double kAround = 3, kMost = Walls::kLowRise + 0.5;
    const Room plain = make_hall(kKind, true);
    Room room = plain;
    lay_crack(room, Map::kDecor, kKind, kMiddle, kLast, kTileFlipped);
    const BuiltHall before(plain), after(room);
    const auto places_of = [](const Relief& relief) {
        std::vector<std::array<float, 3>> all;
        for (const Corner& corner : relief.corners) all.push_back({corner.x, corner.y, corner.z});
        std::sort(all.begin(), all.end());
        return all;
    };
    const std::vector<std::array<float, 3>> old = places_of(before.relief), all = places_of(after.relief);
    std::vector<std::array<float, 3>> crack;
    std::set_difference(all.begin(), all.end(), old.begin(), old.end(), std::back_inserter(crack));
    const bool there = std::all_of(crack.begin(), crack.end(), [&](const std::array<float, 3>& at) {
        const double x = static_cast<double>(at[0]) - kMiddle * kTile, up = static_cast<double>(at[2]) - kLowerFloor;
        return x > -kAround && x < 2 * kTile + kAround && up > -0.1 && up < kMost;
    });
    check(after.cells.grid.cracks.size() == 2 && crack.size() > 100 && there, "a crack over a lower floor lies on the low wall that is built there, with " + std::to_string(crack.size()) + " corners");
}

// Those that show where a bomb opens a wall have tiles of their own. They have to look like the others.
void test_secret_cracks() {
    constexpr int kKind = 2, kFirst = kRoof + 1, kLast = kSize - kRoof - kDeep;
    Room room = make_hall(kKind, false);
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
    check(!is_crack(sheet_tile(94, top_of(kKind) + 3)) && !is_crack(sheet_tile(102, top_of(kKind) + 4)) && !is_crack(0), "what lies beside them in the sheet is no crack");
}

// --- Pillars ---------------------------------------------------------------------------------------------------------

void lay(Room& room, Map map, int column, int row, int from, int line, int columns, int rows, bool mirrored = false) {
    for (int at = 0; at < columns * rows; at++) {
        const int across = at % columns, down = at / columns;
        room.at(map, column + across, row + down) = sheet_tile(from + (mirrored ? columns - 1 - across : across), line + down, mirrored ? kTileMirrored : 0);
    }
}

void test_pilasters() {
    constexpr int kKind = 6, kFar = kSize - kRoof - kDeep, kNear = kRoof + kDeep;
    const int top = top_of(kKind);
    Room room = make_hall(kKind, false);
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
    // An eye that goes around it sees the wall beside it, and from there a little of what is behind it.
    AllAround::set(true);
    const CellGrid around = read_cells(Sheet(), room.tiles()).grid;
    AllAround::set(false);
    const std::vector<uint8_t>& hung = around.hung[CellGrid::kUpper];
    check(around.walls[CellGrid::kUpper] == cells.grid.walls[CellGrid::kUpper], "the same stones for an eye that goes around");
    check(std::count(hung.begin(), hung.end(), 1) == 4 * 2 * kDeep, "and it is known where they are behind a pillar: on " + std::to_string(std::count(hung.begin(), hung.end(), 1)) + " tiles");
    const BuiltHall built(room);
    for (const Pilaster& pilaster : cells.pilasters) {
        if (pilaster.side == WallFrame::kSouth) continue;
        for (const bool carries : {false, true}) {
            Props props;
            PropBuilder builder(props);
            add_pilaster(builder, pilaster, built.relief, 0, 0, carries ? 1.23 : 1);
            builder.finish();
            double high = 0;
            for (const Corner& corner : props.corners) high = std::max(high, static_cast<double>(corner.z));
            check(high > kWallHeight + (carries ? 1.6 : 1) && high < kWallHeight + (carries ? 2.4 : 1.5), "its head is level with the crown, or a little above it for a column: " + std::to_string(high));
        }
    }
    room.at(Map::kWater, kMiddle, kNear) = 0;
    check(find_pilasters(room.tiles()).size() == 3, "one without its foot stays a picture");
}

// At some corners the game puts bricks of a lower wall on the map of the upper ones, which are plum or black, while the stones around them are light.
void test_strange_bricks() {
    constexpr int kKind = 6;
    Room room = make_hall(kKind, false);
    room.at(Map::kWalls, kMiddle, kRoof) = wall_tile(kKind, true, kMiddle, kRoof, 0);
    const RoomCells cells = read_cells(Sheet(), room.tiles());
    const auto mark = [&](int column) { return cells.grid.walls[CellGrid::kUpper][cells.grid.at(column + kRim, kRoof + kRim)]; };
    check(mark(kMiddle) == WallMark::kWall && mark(kMiddle + 1) >= WallMark::kStraight, "no stone of an upper wall takes its tones from them");
}

// The game draws curtains of roots over its walls, and a stone beside one would be as violet as they are.
void test_behind_roots() {
    constexpr int kFrom = 10, kWide = 4;
    const Room room = make_hall(7, false);
    RoomTiles tiles = room.tiles();
    tiles.roots.push_back({static_cast<float>(kFrom * kTile), static_cast<float>(kRoof * kTile), static_cast<float>((kFrom + kWide) * kTile), static_cast<float>((kRoof + kWide) * kTile)});
    const RoomCells cells = read_cells(Sheet(), tiles);
    int below = 0, beside = 0;
    for (int row = kRoof; row < kRoof + kDeep; row++) {
        const auto mark = [&](int column) { return cells.grid.walls[CellGrid::kUpper][cells.grid.at(column + kRim, row + kRim)]; };
        for (int column = kFrom; column < kFrom + kWide; column++) below += mark(column) == WallMark::kWall;
        beside += (mark(kFrom - 1) >= WallMark::kStraight) + (mark(kFrom + kWide) >= WallMark::kStraight);
    }
    check(below == kWide * kDeep && beside == 2 * kDeep, "nor from what lies below a curtain of roots");
}

// A lamp may shine on one of two walls that meet, so the last stones in a corner have the tones of their own one.
void test_tones_in_corners() {
    constexpr double kAside = 0.9, kSeam = 6;  // pixels on either side of the line where two walls meet: a thorn of one of them stands out so far
    const auto is_at_side = [](double x, double y, double size, double seam) { return std::min(x, size - x) + seam < std::min(y, size - y); };
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!wall_style(kind, WallPart::kUpper).count) continue;
        const BuiltHall built(make_hall(kind, false));
        int own = 0, strange = 0;
        for (const Corner& corner : built.relief.corners) {
            const double u = static_cast<double>(corner.u) - static_cast<double>(WallCourses::kPlain), v = std::fmod(static_cast<double>(corner.v), static_cast<double>(Relief::kMatter));
            if (std::abs((corner.colour & 0xff) / 127.5 - 1) < kAside || u < 0 || u >= static_cast<double>(WallCourses::kRoof)) continue;
            if (is_at_side(corner.x, corner.y, kSize * kTile, kSeam)) (is_at_side(std::floor(u / kTile), std::floor(v / kTile), kSize - 1, 0) ? own : strange)++;
        }
        check(own > 500 && strange == 0, "stones of kind " + std::to_string(kind) + " on side walls: " + std::to_string(own) + " corners have the tones of their wall, " + std::to_string(strange) + " others");
    }
}

// How far they stand out, and that their heads end where they should. Such a head is the ledge of the wall, which goes around a level field and is open at the back. So
// it has two tones, and never again three dark dots that look at the player like a face.
void test_forms() {
    constexpr double kMostOut = 9.5, kMostAside = 10.5, kHead = Pilaster::kHead, kLies = 0.5;
    struct Stand {
        PilasterPlace place;
        const char* name;
        double high;
    };
    for (int kind = 0; kind < kFloorKinds; kind++) {
        for (const Stand& stand : {Stand{{PilasterPlace::kLeaning, 0}, " before a wall", kHead + kLies}, {{PilasterPlace::kUpright, 12}, " on a side wall", kHead + kLies},
                                   {{PilasterPlace::kUpright, 24}, " on a slope", kHead + kLies}, {{PilasterPlace::kLying, 0}, " in a low wall", 18}}) {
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
            if (stand.place.stand == PilasterPlace::kLying) continue;
            std::set<std::array<float, 3>> tones;  // a colour and its light
            double back = 0, low = kHead;
            for (size_t i = 0; i < corners.size(); i += 4) {
                const bool is_top = std::all_of(&corners[i], &corners[i] + 4, [](const Corner& corner) { return static_cast<double>(corner.z) > kHead - 0.01; });
                for (size_t at = i; at < i + 4; at++) {
                    if (is_top) tones.insert({corners[at].u, corners[at].v, static_cast<float>(corners[at].colour >> 16 & 255)}), back = std::min(back, static_cast<double>(corners[at].y));
                    low = std::min(low, static_cast<double>(corners[at].z));
                }
            }
            check(tones.size() >= 2 && back < -stand.place.lean - 0.5, "the head of " + std::to_string(kind) + stand.name + " has " + std::to_string(tones.size()) + " tones, and its field goes " + std::to_string(-back) + " back");
            check((low > 1) == (stand.place.lean > 20), "only on a slope its foot is in the rock: " + std::to_string(low));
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

// A stone has one colour, however many the drawing has for the light on its edges and the shade below them. Joints stay as dark as they are.
void test_own_tones() {
    constexpr int kCaves = 5, kMines = 9, kPale = kTones - 1;
    for (int kind = 0; kind < kWallKinds; kind++) {
        const std::string name = "walls of kind " + std::to_string(kind);
        std::set<int> tones;
        for (int tone = 1; tone < kTones; tone++) tones.insert(own_tone(kind, tone));
        check(own_tone(kind, 0) == 0, name + " have dark joints");
        if (kind == kCaves) check(tones.size() == kTones - 1, name + " are rock, which has more than one colour");
        else if (kind == kMines) check(tones.size() == 2 && own_tone(kind, kPale) == kPale, name + " have a lip of another stone");
        else check(tones.size() == 1 && *tones.begin() < kPale, name + " are built of one stone, which is not the palest tone of the drawing");
    }
}

// Every corner knows where on its stone it is. No two stones of a row need to be of one length, but those that the game has drawn smooth are.
void test_places_on_stones() {
    for (const int kind : {0, 3, 6, 7, 11}) {
        const bool smooth = wall_roughness(kind) < 1;
        const BuiltHall built(make_hall(kind, false));
        bool good = true;
        const WallStyle style = wall_style(kind, WallPart::kUpper);
        std::map<int, std::set<int>> joints;  // tenths of pixels along the northern wall, by the number of their course
        for (const Relief::Part& part : built.relief.parts) {
            if (part.layer != Relief::kSteep || part.pass != Relief::kUpper) continue;
            for (uint32_t i = part.first * 4; i < (part.first + part.count) * 4; i++) {
                const Corner& corner = built.relief.corners[i];
                if (corner.u < WallCourses::kPlain) continue;
                const float across = corner.u - std::floor(corner.u), up = corner.v - std::floor(corner.v);
                good = good && across > 0.01f && across < 0.99f && up > 0.01f && up < 0.99f;
                const bool looks_south = (corner.colour >> 8 & 0xff) > 0xc0;
                if (!looks_south || corner.y > static_cast<float>((kRoof + kDeep + 1) * kTile) || across > 0.06f || up > 0.45f) continue;
                constexpr double kBit = 1.5;  // a stone may begin a little below its course
                int course = 0;
                while (course + 1 < style.count && style.courses[course].high * kWallHeight < static_cast<double>(corner.z) + kBit) course++;
                joints[course].insert(static_cast<int>(std::lround(corner.x * 10)));
            }
        }
        int least = 100000, most = 0;
        for (const auto& [course, row] : joints) {
            for (auto at = row.begin(); at != row.end() && std::next(at) != row.end(); ++at) {
                const int length = *std::next(at) - *at;
                if (length > 40) least = std::min(least, length), most = std::max(most, length);
            }
        }
        const std::string name = "stones of kind " + std::to_string(kind);
        check(good, name + ": every corner has its place on its own");
        check(smooth || most > least * 5 / 4, name + ": they are " + std::to_string(least / 10) + " to " + std::to_string(most / 10) + " pixels long");
    }
}

// Folds and thorns hang along the whole of a wall, and down to where their style has their points, but no lower. They have the colour of the stones behind them, so one
// knows them by how far they stand out from those.
void test_what_hangs() {
    constexpr double kHigh = kWallHeight, kFoot = (kRoof + kDeep) * kTile, kStandsOut = 0.3, kOverLedge = 0.2;
    for (const int kind : {8, 11}) {
        const std::string name = "what hangs on walls of kind " + std::to_string(kind);
        const WallStyle style = wall_style(kind, WallPart::kUpper);
        const WallCourse* const end = style.courses + style.count;
        const WallCourse* const hanging = std::find_if(style.courses, end, [](const WallCourse& course) { return hangs(course.cut.shape); });
        if (hanging == end) {
            check(false, name + ": there is nothing");
            continue;
        }
        double ledge = 0;  // the top of the courses below its points
        for (const WallCourse* course = style.courses; course != hanging; course++) {
            if (course->high <= hanging->low + 1e-6) ledge = std::max(ledge, course->high * kHigh);
        }
        std::map<int, double> lowest;  // by the tile
        const BuiltHall built(make_hall(kind, false));
        for (const Relief::Part& part : built.relief.parts) {
            if (part.layer != Relief::kSteep || part.pass != Relief::kUpper) continue;
            for (uint32_t i = part.first * 4; i < (part.first + part.count) * 4; i++) {
                const Corner& corner = built.relief.corners[i];
                const double x = static_cast<double>(corner.x), z = static_cast<double>(corner.z);
                if (corner.u < WallCourses::kPlain || corner.y > kFoot + kTile || x < kFoot || x > kSize * kTile - kFoot) continue;
                const double out = static_cast<double>(corner.y) - kFoot + kTile * z / kHigh;  // a wall leans back one tile
                if (z < ledge + kOverLedge || out < kStandsOut) continue;
                const auto [at, is_new] = lowest.try_emplace(static_cast<int>(x) / kTile, z);
                at->second = std::min(at->second, z);
            }
        }
        double point = kHigh;
        for (const auto& [tile, z] : lowest) point = std::min(point, z);
        check(lowest.size() >= kSize - 2 * (kRoof + kDeep), name + ": it is on " + std::to_string(lowest.size()) + " tiles");
        check(point / kHigh > hanging->low - 0.05 && point / kHigh < hanging->low + 0.1, name + ": its lowest point is " + std::to_string(point / kHigh) + " up the wall");
    }
}

// Corners of the northern wall between two heights that are on stones of the wall
template <typename Take>
void each_of_north(const Relief& relief, double low, double high, const Take& take, Relief::Pass pass = Relief::kUpper) {
    for (const Relief::Part& part : relief.parts) {
        if (part.layer != Relief::kSteep || part.pass != pass) continue;
        for (uint32_t i = part.first * 4; i < (part.first + part.count) * 4; i++) {
            const Corner& corner = relief.corners[i];
            if (corner.u >= WallCourses::kPlain && corner.y < (kRoof + kDeep + 1) * kTile && corner.z >= static_cast<float>(low) && corner.z <= static_cast<float>(high)) take(corner);
        }
    }
}

// Every block of the crown of the sewers and of the ruins has its eye in its middle, and the ledge above it is cut at the same places.
void test_eyes() {
    constexpr double kBlock = 16, kHigh = kWallHeight, kApart = 5;
    for (const int kind : {4, 7}) {
        const std::string name = "the crown of kind " + std::to_string(kind);
        const WallStyle style = wall_style(kind, WallPart::kUpper);
        const WallCourse* crown = std::find_if(style.courses, style.courses + style.count, [](const WallCourse& course) { return course.cut.shape == StoneCut::kEyed; });
        if (crown == style.courses + style.count) {
            check(false, name + " has no eyes");
            continue;
        }
        const BuiltHall built(make_hall(kind, false));
        const float light = static_cast<float>(kRoof * kTile + tone_place(kind, false, own_tone(kind, 3)).down);
        std::vector<double> eyes, borders, joints;
        each_of_north(built.relief, crown->low * kHigh, crown->high * kHigh + 1.5, [&](const Corner& corner) {
            const float across = corner.u - std::floor(corner.u);
            if (across > 0.3f && across < 0.7f && std::fmod(std::floor(corner.v), Relief::kMatter) == light) eyes.push_back(static_cast<double>(corner.x));
            if (across < 0.05f) borders.push_back(static_cast<double>(corner.x));
        });
        each_of_north(built.relief, crown->high * kHigh + 1.6, kHigh + 2, [&](const Corner& corner) {
            if (corner.u - std::floor(corner.u) < 0.05f && corner.x > kSize && corner.x < kSize * (kTile - 1)) joints.push_back(static_cast<double>(corner.x));
        });
        std::sort(eyes.begin(), eyes.end());
        std::vector<double> middles;
        double widest = 0;
        for (size_t first = 0, i = 1; i <= eyes.size() && !eyes.empty(); i++) {
            if (i < eyes.size() && eyes[i] - eyes[i - 1] < kApart) continue;
            middles.push_back((eyes[first] + eyes[i - 1]) / 2);
            widest = std::max(widest, eyes[i - 1] - eyes[first]);
            first = i;
        }
        double least = 1e9, most = 0;
        for (size_t i = 1; i < middles.size(); i++) least = std::min(least, middles[i] - middles[i - 1]), most = std::max(most, middles[i] - middles[i - 1]);
        check(static_cast<double>(middles.size()) >= (kSize - 2 * (kRoof + kDeep)) * kTile / kBlock && widest < 8, name + " has " + std::to_string(middles.size()) + " eyes up to " + std::to_string(widest) + " wide");
        check(least > kBlock * 0.85 && most < kBlock * 1.15, name + ": they are " + std::to_string(least) + " to " + std::to_string(most) + " apart");
        const bool meet = std::all_of(joints.begin(), joints.end(), [&](double joint) { return std::any_of(borders.begin(), borders.end(), [&](double border) { return std::abs(border - joint) < 1; }); });
        check(!joints.empty() && meet, name + ": the ledge above has its joints over those of the blocks");
    }
}

// Below the top of Moldorm's walls one rock follows the other. The light lies on the broad upper face of each, and that ends in a point which hangs over the room.
void test_peaks() {
    constexpr int kKind = 10;
    constexpr double kRock = 16, kHigh = kWallHeight, kFrom = (kRoof + kDeep + 1) * kTile, kTo = kSize * kTile - kFrom;  // those beside a corner are cut
    constexpr double kEdge = (kRoof + kDeep) * kTile - kTile, kBefore = 4, kBroad = 3;  // where the top of the wall begins, and pixels
    const BuiltHall built(make_hall(kKind, false));
    std::vector<double> tips, sides;
    each_of_north(built.relief, kHigh, kHigh + 3, [&](const Corner& corner) {
        const double x = static_cast<double>(corner.x), out = static_cast<double>(corner.y) - kEdge;
        if (x > kFrom && x < kTo && out > kBefore) tips.push_back(x);
        if (out < 1) sides.push_back(x);
    });
    std::sort(tips.begin(), tips.end());
    const auto is_broad = [&](double tip, double side) { return std::any_of(sides.begin(), sides.end(), [&](double end) { return (end - tip) * side > kBroad && (end - tip) * side < kRock / 2; }); };
    int rocks = 0, whole = 0;
    double before = -kRock, least = kRock, most = kRock;
    for (const double tip : tips) {
        if (tip - before > kRock / 4) {
            if (rocks) least = std::min(least, tip - before), most = std::max(most, tip - before);
            rocks++, whole += is_broad(tip, -1) && is_broad(tip, 1);
        }
        before = tip;
    }
    check(rocks > (kTo - kFrom) / kRock - 1 && whole == rocks, "the walls of Moldorm have " + std::to_string(rocks) + " rocks with a point over the room, " + std::to_string(whole) + " are broad behind it");
    check(least > kRock * 0.7 && most < kRock * 1.3, "they are " + std::to_string(least) + " to " + std::to_string(most) + " apart");
}

// An eye that goes around a pillar sees from its side what is behind it. So no rock has its point there, and those beside it stay.
void test_points_behind() {
    constexpr int kKind = 10;
    constexpr double kFrom = kMiddle * kTile, kTo = kFrom + 2 * kTile, kOver = (kRoof + kDeep) * kTile - 1.6;  // only points come so near to the foot of the wall
    Room room = make_hall(kKind, false);
    lay(room, Map::kDecor, kMiddle, kRoof, 152, top_of(kKind), 2, 3);
    lay(room, Map::kWater, kMiddle, kRoof + kDeep, 152, top_of(kKind) + 3, 2, 1);
    for (const bool around : {false, true}) {
        AllAround::set(around);
        const BuiltHall built(room);
        AllAround::set(false);
        int behind = 0, beside = 0;
        each_of_north(built.relief, kWallHeight, kWallHeight + 3, [&](const Corner& corner) {
            const double x = static_cast<double>(corner.x);
            if (static_cast<double>(corner.y) > kOver) (x > kFrom + 2 && x < kTo - 2 ? behind : beside)++;
        });
        const std::string found = " (" + std::to_string(behind) + " corners of points behind the pillar, " + std::to_string(beside) + " beside it)";
        check(built.cells.pilasters.size() == 1 && beside > 0 && (behind > 0) == !around, (around ? "an eye that goes around a pillar sees no rock stick out behind it" : "from above the rocks go on behind a pillar") + found);
    }
}

// A street of planks lies on the walls around the mines. So their tops are level at one height from the inner edge on, only the edges are worn, and nothing stands out above.
void test_level_tops() {
    constexpr int kKind = 9, kWide = kSize * kTile;
    constexpr double kHigh = kWallHeight + 1, kAbout = 0.3, kWorn = 1.7, kDeepest = 6, kUneven = 1;  // the last two: pixels, and so much of them has an edge of broken rock
    for (const bool two : {false, true}) {
        const BuiltHall built(make_hall(kKind, two));
        std::vector<uint8_t> level(static_cast<size_t>(kWide * kWide));
        double highest = 0;
        for (const Relief::Part& part : built.relief.parts) {
            for (uint32_t i = part.first * 4; i < (part.first + part.count) * 4; i += 4) {
                const Corner* const quad = &built.relief.corners[i];
                double from[2] = {1e9, 1e9}, to[2] = {-1e9, -1e9};
                bool is_level = true;
                for (int at = 0; at < 4; at++) {
                    const double z = static_cast<double>(quad[at].z), place[2] = {static_cast<double>(quad[at].x), static_cast<double>(quad[at].y)};
                    if (place[1] < kWide / 2) highest = std::max(highest, z);
                    is_level = is_level && z < kHigh + kAbout && z > kHigh - kWorn;
                    for (int way = 0; way < 2; way++) from[way] = std::min(from[way], place[way]), to[way] = std::max(to[way], place[way]);
                }
                if (!is_level) continue;
                for (int y = std::max(static_cast<int>(from[1]), 0); y < std::min(static_cast<int>(std::ceil(to[1])), kWide); y++) {
                    for (int x = std::max(static_cast<int>(from[0]), 0); x < std::min(static_cast<int>(std::ceil(to[0])), kWide); x++) {
                        int sides = 0;
                        for (int at = 0; at < 4; at++) {
                            const Corner &a = quad[at], &b = quad[(at + 1) % 4];
                            const double side = static_cast<double>(b.x - a.x) * (y + 0.5 - static_cast<double>(a.y)) - static_cast<double>(b.y - a.y) * (x + 0.5 - static_cast<double>(a.x));
                            sides |= side > 0.01 ? 1 : side < -0.01 ? 2 : 0;
                        }
                        if (sides != 3) level[static_cast<size_t>(y * kWide + x)] = 1;
                    }
                }
            }
        }
        int gaps = 0, ahead = 0, aside = 0;  // the last two: where the inner edges of the northern and the western wall are
        for (int at = 0; at < kWide / 2; at++) {
            if (level[static_cast<size_t>(at * kWide + kWide / 2)]) ahead = at + 1;
            if (level[static_cast<size_t>(kWide / 2 * kWide + at)]) aside = at + 1;
        }
        // Of the northern half, for the south is lower
        for (int y = 0; y < kWide / 2; y++) {
            for (int x = 0; x < kWide; x++) {
                const double out = std::max(aside - std::min(x + 0.5, kWide - x - 0.5), ahead - (y + 0.5));
                const bool is_gap = out > kUneven && out < kDeepest && !level[static_cast<size_t>(y * kWide + x)];
                if (is_gap && gaps++ < 3) std::printf("not level at %d, %d, %.1f behind the edge at %d and %d\n", x, y, out, aside, ahead);
            }
        }
        const std::string name = std::string("the walls of the mines") + (two ? " with two floors" : "");
        check(gaps == 0, name + ": " + std::to_string(gaps) + " pixels of the " + std::to_string(static_cast<int>(kDeepest)) + " behind their inner edge are not level");
        check(highest < kHigh + kAbout, name + ": the highest place is at " + std::to_string(highest));
    }
}

// Around a lower floor lumps of rock have grown together, in three rows. They look alike on all four sides of the room, those of a row stand shoulder to shoulder, and each
// row is darker than the one above it. A head hangs over the shank below it.
void test_lumps() {
    constexpr double kFloor = kLowerFloor, kFoot = (kRoof + 2 * kDeep) * kTile, kAll = kSize * kTile, kReach = 6, kFromCorner = 80, kEnd = 0.2;
    constexpr int kLumps = 3;
    constexpr const char* kSides[] = {"north", "west", "east", "south"};
    for (const int kind : {3, 9, 10}) {
        const BuiltHall built(make_hall(kind, true));
        const WallStyle style = wall_style(kind, WallPart::kLower);
        for (int side = 0; side < 4; side++) {
            const bool south = side == 3;
            const double high = south ? Walls::kLowRise : kWallHeight, behind = south ? 24 : Walls::kAside;
            const WallStyle own = south ? wall_style(kind, WallPart::kLow, true) : style;
            int rows = 0;
            while (rows < own.count && grows(own.courses[rows].cut.shape)) rows++;
            double light[kLumps] = {};
            int count[kLumps] = {};
            for (size_t i = 0; i + 3 < built.relief.corners.size(); i += 4) {
                const Corner* const quad = &built.relief.corners[i];
                if (quad->u < WallCourses::kPlain || quad->u > WallCourses::kPlain + WallCourses::kRoof) continue;
                for (int at = 0; at < 4; at++) {
                    const double x = quad[at].x, y = quad[at].y, z = quad[at].z - kFloor, across = quad[at].u - std::floor(quad[at].u);
                    const double deep = side == 0 ? y : side == 1 ? x : side == 2 ? kAll - x : kAll - y, along = side % 3 ? y : x;
                    if (z < 0 || deep < kFoot - behind || deep > kFoot + kReach || along < kFromCorner || along > kAll - kFromCorner || across < kEnd || across > 1 - kEnd) continue;
                    int row = 0;
                    while (row < rows && z > own.courses[row].high * high) row++;
                    if (row < rows) light[row] += (quad[at].colour >> 16 & 0xff) / 255.0, count[row]++;
                }
            }
            bool darker = rows > 1;
            std::string all;
            for (int row = 0; row < rows; row++) {
                light[row] /= std::max(count[row], 1);
                darker = darker && count[row] > 20 && (!row || light[row - 1] < 0.85 * light[row]);
                all += (row ? ", " : "") + std::to_string(light[row]);
            }
            check(darker && rows >= (south && kind == 10 ? 2 : kLumps), "lumps of kind " + std::to_string(kind) + " in the " + kSides[side] + " get darker towards the floor: " + all);
        }
    }
}

// The large stones of Lanmola's walls are round.
void test_boulders() {
    for (const int kind : {6}) {
        const BuiltHall built(make_hall(kind, false));
        double middle = 0, ends = 0;
        int middles = 0, last = 0;
        each_of_north(built.relief, 0.5 * kWallHeight, 0.72 * kWallHeight, [&](const Corner& corner) {
            const float across = corner.u - std::floor(corner.u);
            if (across > 0.35f && across < 0.65f) middle += static_cast<double>(corner.y), middles++;
            if (across < 0.05f) ends += static_cast<double>(corner.y), last++;
        });
        const double round = middles && last ? middle / middles - ends / last : 0;
        check(round > 1.5, "the middle of a stone of kind " + std::to_string(kind) + " stands out by " + std::to_string(round));
    }
}

// A thin pale line runs around the whole room, along the outer edge of its walls (WallCourses::kOnEdge). Where the drawing has none there is no piece of it.
void test_outline() {
    constexpr int kLit = static_cast<int>(WallCourses::kOnEdge * 255 + 0.5), kFrom = (kRoof + 1) * kTile, kTo = kSize * kTile - kFrom;  // within its corners
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!wall_style(kind, WallPart::kUpper).count) continue;
        const BuiltHall built(make_hall(kind, false));
        std::vector<uint8_t> found[4];
        for (std::vector<uint8_t>& side : found) side.resize(static_cast<size_t>(kSize * kTile));
        for (size_t i = 0; i + 3 < built.relief.corners.size(); i += 4) {
            const Corner* quad = &built.relief.corners[i];
            if (static_cast<int>(quad->colour >> 24) != kLit || quad->u < WallCourses::kPlain + WallCourses::kRoof) continue;
            float left = quad->x, right = left, upper = quad->y, lower = upper;
            for (int at = 1; at < 4; at++) left = std::min(left, quad[at].x), right = std::max(right, quad[at].x), upper = std::min(upper, quad[at].y), lower = std::max(lower, quad[at].y);
            const bool along = right - left > lower - upper;
            const int side = along ? (upper > kSize * kTile / 2.0f) : 2 + (left > kSize * kTile / 2.0f);
            const float first = along ? left : upper, last = along ? right : lower;
            for (int at = std::max(static_cast<int>(std::ceil(first - 0.5f)), 0); at < std::min(static_cast<int>(last + 0.5f), kSize * kTile); at++) found[side][static_cast<size_t>(at)] = 1;
        }
        int gaps = 0;
        for (const std::vector<uint8_t>& side : found) gaps += static_cast<int>(std::count(side.begin() + kFrom, side.begin() + kTo, 0));
        const int most = has_outer_line(kind) ? 0 : 4 * (kTo - kFrom);
        check(gaps == most, "the outline of a room of kind " + std::to_string(kind) + " has gaps of " + std::to_string(gaps) + " pixels, not " + std::to_string(most));
    }
}

// The crown of a wall begins where the pale ledge before it ends. Between them one would see the dark top of the wall as a broken line. Where all of the top is one plain field there is nothing to tell apart.
void test_crowns() {
    constexpr float kFrom = 12 * kTile, kTo = 20 * kTile;  // of the western wall
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!wall_style(kind, WallPart::kUpper).count || is_crag(kind) || has_plain_tops(kind)) continue;
        const BuiltHall built(make_hall(kind, false));
        float crown = 0, top = 0;
        for (const Relief::Part& part : built.relief.parts) {
            if (part.pass != Relief::kRoof || part.layer != Relief::kSteep) continue;
            for (uint32_t i = part.first * 4; i < (part.first + part.count) * 4; i++) {
                const Corner& corner = built.relief.corners[i];
                if (corner.y < kFrom || corner.y > kTo || corner.x > kFrom) continue;
                float& edge = (corner.colour & 0xffff) == 0x8080 ? top : crown;
                edge = std::max(edge, corner.x);
            }
        }
        check(top > 0 && crown >= top, "the crown of kind " + std::to_string(kind) + " begins at " + std::to_string(crown) + ", and the top below it at " + std::to_string(top));
    }
}

// But not around the ways to other rooms, where it would look like a frame of wire.
void test_ways() {
    constexpr int kLit = static_cast<int>(WallCourses::kOnEdge * 255 + 0.5), kWide = 4;
    for (const int kind : {0, 4, 9}) {
        Room room = make_hall(kind, false);
        for (int along = kMiddle; along < kMiddle + kWide; along++) {
            for (int deep = 0; deep < kRoof + kDeep; deep++) {
                for (const Map map : {Map::kCeiling, Map::kWalls}) room.at(map, along, deep) = room.at(map, deep, along) = 0;
            }
        }
        const BuiltHall built(room);
        const Walls& walls = *built.relief.walls;
        int ways = 0, pale = 0;
        for (int row = 0; row < walls.height(); row++) {
            for (int column = 0; column < walls.width(); column++) ways += walls.tile(column, row).way != Walls::kNoWay;
        }
        for (size_t i = 0; i + 3 < built.relief.corners.size(); i += 4) {
            const Corner* quad = &built.relief.corners[i];
            if (static_cast<int>(quad->colour >> 24) != kLit || quad->u < WallCourses::kPlain + WallCourses::kRoof) continue;
            const float x = (quad[0].x + quad[1].x + quad[2].x + quad[3].x) / 4, y = (quad[0].y + quad[1].y + quad[2].y + quad[3].y) / 4;
            pale += walls.tile(static_cast<int>(std::floor(x / kTile)) + kRim, static_cast<int>(std::floor(y / kTile)) + kRim).way != Walls::kNoWay;
        }
        check(ways > 2 * kWide, "a room of kind " + std::to_string(kind) + " has two ways out, on " + std::to_string(ways) + " tiles");
        check(pale == 0, "and " + std::to_string(pale) + " pale edges along them");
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

// A crack in a wall says that a bomb opens it. So only the game has any: no dark mark of ours is longer than a hole.
void test_no_cracks() {
    constexpr int kDark = 74, kHole = 16;  // as blue, and pixels of the pattern, four for one of the game
    const Pixels grain = make_grain();
    const auto is_dark = [&](int column, int row) { return grain.rgba[static_cast<size_t>((row * grain.width + 3 * kPatternSide + column) * 4 + 2)] < kDark; };
    std::vector<uint8_t> seen(static_cast<size_t>(kPatternSide * kPatternSide));
    int longest = 0, marks = 0;
    for (int first = 0; first < kPatternSide * kPatternSide; first++) {
        int left = kPatternSide, right = 0, top = kPatternSide, bottom = 0;
        std::vector<int> open{first};
        while (!open.empty()) {
            const int at = open.back(), column = at % kPatternSide, row = at / kPatternSide;
            open.pop_back();
            if (seen[static_cast<size_t>(at)] || !is_dark(column, row)) continue;
            seen[static_cast<size_t>(at)] = 1;
            left = std::min(left, column), right = std::max(right, column), top = std::min(top, row), bottom = std::max(bottom, row);
            for (int y = std::max(row - 1, 0); y <= std::min(row + 1, kPatternSide - 1); y++) {
                for (int x = std::max(column - 1, 0); x <= std::min(column + 1, kPatternSide - 1); x++) open.push_back(y * kPatternSide + x);
            }
        }
        if (right < left) continue;
        marks++;
        longest = std::max({longest, right - left + 1, bottom - top + 1});
    }
    check(marks > 50 && longest <= kHole, "of " + std::to_string(marks) + " dark marks on worked stone the longest has " + std::to_string(longest) + " pixels");
}

// The shader knows bricks by their light (kOnStone in stone_shaders.h): those of the wall around a lower floor, and those that lie on its top.
void test_bricks_and_stones() {
    constexpr float kLeast = 0.53f, kMost = 0.71f;
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!wall_style(kind, WallPart::kUpper).count) continue;
        const BuiltHall built(make_hall(kind, true));
        int stones = 0, wrong = 0, bricks = 0, walls = 0;
        for (const Corner& corner : built.relief.corners) {
            if (corner.u < WallCourses::kPlain) continue;
            const float lit = static_cast<float>(corner.colour >> 24) / 255;
            const bool is_brick = lit > kLeast && lit < kMost, on_tops = corner.u - WallCourses::kPlain >= WallCourses::kRoof, is_lower = corner.z < kLowerFloor + kWallHeight + 0.1f;
            (!is_brick ? stones : on_tops ? bricks : is_lower ? walls : wrong)++;
        }
        const bool laid = kind != kLastWalls && wall_style(kind, WallPart::kLower).courses[0].cut.shape == StoneCut::kBrick;  // that floor has no lower one
        check(stones > 1000 && wrong == 0 && bricks > 400 && (laid ? walls > 2000 : !walls), "of kind " + std::to_string(kind) + " " + std::to_string(wrong) + " corners look like those of bricks, " +
              std::to_string(bricks) + " on tops and " + std::to_string(walls) + " on walls are");
    }
}

}  // namespace

int main() {
    test_walls();
    test_pieces();
    test_cracks();
    test_raised_cracks();
    test_secret_cracks();
    test_pilasters();
    test_strange_bricks();
    test_behind_roots();
    test_tones_in_corners();
    test_forms();
    test_places_on_stones();
    test_own_tones();
    test_what_hangs();
    test_eyes();
    test_peaks();
    test_points_behind();
    test_level_tops();
    test_boulders();
    test_lumps();
    test_outline();
    test_crowns();
    test_ways();
    test_worked_stone();
    test_no_cracks();
    test_bricks_and_stones();
    return result();
}
