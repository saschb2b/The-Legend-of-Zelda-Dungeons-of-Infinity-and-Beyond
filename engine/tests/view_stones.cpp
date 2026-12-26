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
        if (part.layer != Relief::kSteep) continue;
        for (uint32_t i = part.first * 4; i < (part.first + part.count) * 4; i++) {
            const Corner& corner = relief.corners[i];
            const double x = static_cast<double>(corner.x) - middle, y = static_cast<double>(corner.y) - middle;
            const double to_x = (corner.colour & 0xff) / 127.5 - 1, to_y = (corner.colour >> 8 & 0xff) / 127.5 - 1;
            count += (std::abs(x) > std::abs(y) ? to_x * x : to_y * y) / middle > 0.05;
        }
    }
    return count;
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
        check(has_only_stones(after.relief), name + ": in whole stones");
        check(count_turned_away(after.relief) == count_turned_away(before.relief), name + ": and on their fronts only");
        check(count_holes(name, room, after.cells.grid, after.relief) == 0, name + ": through which one sees nothing");
    }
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

// A lamp may shine on one of two walls that meet, so the last stones in a corner have the tones of their own one.
void test_tones_in_corners() {
    constexpr double kAside = 0.9, kSeam = 4;  // pixels on either side of the line where two walls meet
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

// How far they stand out, and that they end below what lies on the wall's top. Those on side walls carry a piece of that.
void test_forms() {
    constexpr double kMostOut = 9.5, kMostAside = 10.5;
    struct Stand {
        PilasterPlace place;
        const char* name;
        double high;
    };
    for (int kind = 0; kind < kFloorKinds; kind++) {
        for (const Stand& stand : {Stand{{PilasterPlace::kLeaning, 0}, " before a wall", 30.5}, {{PilasterPlace::kUpright, 12}, " on a side wall", 35.5}, {{PilasterPlace::kLying, 0}, " in a low wall", 18}}) {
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

// Every corner knows where on its stone it is. No two stones of a row need to be of one length, but those that the game has drawn smooth are.
void test_places_on_stones() {
    for (const int kind : {0, 3, 7, 10, 11}) {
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

// Folds and thorns hang along the whole of a wall, and down to where their style has their points, but no lower.
void test_what_hangs() {
    for (const int kind : {8, 11}) {
        const std::string name = "what hangs on walls of kind " + std::to_string(kind);
        const WallStyle style = wall_style(kind, WallPart::kUpper);
        const WallCourse* hanging = std::find_if(style.courses, style.courses + style.count, [](const WallCourse& course) { return hangs(course.cut.shape); });
        if (hanging == style.courses + style.count) {
            check(false, name + ": there is nothing");
            continue;
        }
        // They have the pixels of its tone in the northern wall, and no joints (StoneCut::seamless).
        const float row = static_cast<float>(kRoof * kTile + tone_place(kind, false, hanging->front).down);
        std::map<int, double> lowest;  // by the tile
        const BuiltHall built(make_hall(kind, false));
        for (const Relief::Part& part : built.relief.parts) {
            if (part.layer != Relief::kSteep || part.pass != Relief::kUpper) continue;
            for (uint32_t i = part.first * 4; i < (part.first + part.count) * 4; i++) {
                const Corner& corner = built.relief.corners[i];
                if (corner.u < WallCourses::kPlain || corner.colour >> 24 != 0xff || std::fmod(std::floor(corner.v), Relief::kMatter) != row || corner.y > (kRoof + kDeep + 1) * kTile) continue;
                const auto [at, is_new] = lowest.try_emplace(static_cast<int>(corner.x) / kTile, corner.z);
                at->second = std::min(at->second, static_cast<double>(corner.z));
            }
        }
        const double point = std::min_element(lowest.begin(), lowest.end(), [](const auto& one, const auto& other) { return one.second < other.second; })->second / static_cast<double>(kWallHeight);
        check(lowest.size() >= kSize - 2 * kRoof - kDeep, name + ": it is on " + std::to_string(lowest.size()) + " tiles");
        check(point > hanging->low - 0.05 && point < hanging->low + 0.1, name + ": its lowest point is " + std::to_string(point) + " up the wall");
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
        const float light = static_cast<float>(kRoof * kTile + tone_place(kind, false, 3).down);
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
        check(static_cast<double>(middles.size()) >= (kSize - 2 * (kRoof + kDeep)) * kTile / kBlock && widest < 7, name + " has " + std::to_string(middles.size()) + " eyes up to " + std::to_string(widest) + " wide");
        check(least > kBlock * 0.85 && most < kBlock * 1.15, name + ": they are " + std::to_string(least) + " to " + std::to_string(most) + " apart");
        const bool meet = std::all_of(joints.begin(), joints.end(), [&](double joint) { return std::any_of(borders.begin(), borders.end(), [&](double border) { return std::abs(border - joint) < 1; }); });
        check(!joints.empty() && meet, name + ": the ledge above has its joints over those of the blocks");
    }
}

// In the crown of Moldorm's walls one rock follows the other. The light face of each lies on the wall's top, and its point hangs over the room.
void test_peaks() {
    constexpr int kKind = 10;
    constexpr double kRock = 16, kHigh = kWallHeight, kFrom = (kRoof + kDeep + 1) * kTile, kTo = kSize * kTile - kFrom;  // those beside a corner are cut
    constexpr int kLit = static_cast<int>(WallCourses::kOnEdge * 255 + 0.5);
    const BuiltHall built(make_hall(kKind, false));
    const float pale = static_cast<float>(kRoof * kTile + tone_place(kKind, false, 4).down);
    std::vector<double> points, faces;
    each_of_north(built.relief, kHigh, kHigh + 3, [&](const Corner& corner) {
        const double x = static_cast<double>(corner.x);
        if (x > kFrom && x < kTo && std::fmod(std::floor(corner.v), Relief::kMatter) == pale) points.push_back(x);
    });
    each_of_north(built.relief, kHigh + 1.5, kHigh + 3, [&](const Corner& corner) {
        if (static_cast<int>(corner.colour >> 24) == kLit && corner.u - std::floor(corner.u) > 0.05f) faces.push_back(static_cast<double>(corner.x));
    }, Relief::kRoof);
    std::sort(points.begin(), points.end());
    const auto is_beside = [&](double point, double side) { return std::any_of(faces.begin(), faces.end(), [&](double end) { return (end - point) * side > 3 && (end - point) * side < kRock * 0.7; }); };
    int rocks = 0, whole = 0;
    double before = -kRock;
    for (const double point : points) {
        if (point - before > kRock / 4) rocks++, whole += is_beside(point, -1) && is_beside(point, 1);
        before = point;
    }
    check(rocks > (kTo - kFrom) / kRock - 1 && whole == rocks, "the crown of Moldorm has " + std::to_string(rocks) + " rocks with a point, " + std::to_string(whole) + " have a light face on the wall's top");
}

// Pebbles are as round above as below, so their upper faces fall away towards their ends.
void test_pebbles() {
    for (const int kind : {3, 9, 10}) {
        const BuiltHall built(make_hall(kind, true));
        double middle = 0, ends = 0;
        int middles = 0, last = 0;
        for (const Relief::Part& part : built.relief.parts) {
            if (part.layer != Relief::kSteep || part.pass != Relief::kLower) continue;
            for (uint32_t i = part.first * 4; i < (part.first + part.count) * 4; i++) {
                const Corner& corner = built.relief.corners[i];
                const float across = corner.u - std::floor(corner.u), up = corner.v - std::floor(corner.v);
                if (corner.u < WallCourses::kPlain || up < 0.49f) continue;
                if (across < 0.05f) ends += static_cast<double>(corner.z), last++;
                else if (across < 0.95f) middle += static_cast<double>(corner.z), middles++;
            }
        }
        const double falls = middles && last ? middle / middles - ends / last : 0;
        check(falls > 0.8, "the upper face of a pebble of kind " + std::to_string(kind) + " falls by " + std::to_string(falls));
    }
}

// The large stones of the catacombs and of Lanmola's walls are round.
void test_boulders() {
    for (const int kind : {3, 6}) {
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

// A thin pale line runs around the whole room, along the outer edge of its walls (WallCourses::kOnEdge).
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
        check(gaps == 0, "the outline of a room of kind " + std::to_string(kind) + " has gaps of " + std::to_string(gaps) + " pixels");
    }
}

// The crown of a wall begins where the pale ledge before it ends. Between them one would see the dark top of the wall as a broken line.
void test_crowns() {
    constexpr float kFrom = 12 * kTile, kTo = 20 * kTile;  // of the western wall
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!wall_style(kind, WallPart::kUpper).count || is_crag(kind)) continue;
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

// The shader knows the bricks and pebbles that lie around a lower floor by their light (kOnStone in stone_shaders.h).
void test_bricks_and_stones() {
    constexpr float kLeast = 0.53f, kMost = 0.71f;
    for (int kind = 0; kind < kWallKinds; kind++) {
        if (!wall_style(kind, WallPart::kUpper).count) continue;
        const BuiltHall built(make_hall(kind, true));
        int stones = 0, wrong = 0, bricks = 0;
        for (const Corner& corner : built.relief.corners) {
            if (corner.u < WallCourses::kPlain) continue;
            const float lit = static_cast<float>(corner.colour >> 24) / 255;
            const bool is_brick = lit > kLeast && lit < kMost, on_tops = corner.u - WallCourses::kPlain >= WallCourses::kRoof;
            (is_brick ? on_tops ? bricks : wrong : stones)++;
        }
        check(stones > 1000 && bricks > 400 && wrong == 0, "of kind " + std::to_string(kind) + " " + std::to_string(wrong) + " corners look like those of bricks, " + std::to_string(bricks) + " are");
    }
}

}  // namespace

int main() {
    test_walls();
    test_pieces();
    test_cracks();
    test_secret_cracks();
    test_pilasters();
    test_strange_bricks();
    test_tones_in_corners();
    test_forms();
    test_places_on_stones();
    test_what_hangs();
    test_eyes();
    test_peaks();
    test_boulders();
    test_pebbles();
    test_outline();
    test_crowns();
    test_ways();
    test_worked_stone();
    test_no_cracks();
    test_bricks_and_stones();
    return result();
}
