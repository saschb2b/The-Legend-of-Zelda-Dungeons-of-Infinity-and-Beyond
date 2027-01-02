// The model of a room (view/relief.h), built from small rooms that are drawn as text.
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/arcade_scenes.h"
#include "view/height_map.h"
#include "view/relief.h"
#include "view/relief_builder.h"
#include "view/things.h"
#include "view/wall_faces.h"
#include "view/wall_stones.h"
#include "world/world.h"

using namespace beyond;

namespace beyond {
struct Engine {};  // No calls to the library.
}  // namespace beyond

namespace {

using Rows = std::vector<std::string>;
using Tile = std::pair<int, int>;  // column and row in the room, without the rim

// '#' is a wall with a ceiling behind its picture, which is three tiles high, '^' one without a ceiling, '.' the upper floor, '_' the lower
// one and '%' a wall around that. '~' is a ragged edge of the upper floor, and beside it there is a pit where nothing is. The rim goes on with
// what the room has at its edge.
CellGrid read(const Rows& rows) {
    CellGrid grid;
    const int columns = static_cast<int>(rows[0].size()), lines = static_cast<int>(rows.size());
    const auto is_picture = [&](int column, int row) {
        for (int i = 0; i < 49; i++) {
            const int x = std::clamp(column + i % 7 - 3, 0, columns - 1), y = std::clamp(row + i / 7 - 3, 0, lines - 1);
            if (rows[static_cast<size_t>(y)][static_cast<size_t>(x)] != '#') return true;
        }
        return false;
    };
    grid.width = columns + 2 * kRim;
    grid.height = lines + 2 * kRim;
    for (int row = -kRim; row < lines + kRim; row++) {
        for (int column = -kRim; column < columns + kRim; column++) {
            const int across = std::clamp(column, 0, columns - 1), down = std::clamp(row, 0, lines - 1);
            const char kind = rows[static_cast<size_t>(down)][static_cast<size_t>(across)];
            unsigned cell = across == column && down == row ? kCellInner : 0;
            if (kind == '#' || kind == '^') cell |= kCellWall | kCellCover | kCellUnder;
            if (kind == '#' && !is_picture(across, down)) cell |= kCellRoof | kCellAbove;
            if (kind == '.') cell |= kCellCover;
            if (kind == '~') cell |= kCellRagged;
            if (kind == '_' || kind == '%') cell |= kCellBed;
            if (kind == '%') cell |= kCellUnder;
            grid.cells.push_back(static_cast<uint16_t>(cell));
        }
    }
    return grid;
}

void add(Rows& rows, int count, const std::string& row) { rows.insert(rows.end(), static_cast<size_t>(count), row); }
const std::string kSolid(32, '#');

// A hall of 20 x 16 tiles with six tiles of wall on each side.
Rows hall(char wall = '#', char floor = '.') {
    Rows rows;
    const std::string side(6, wall), solid(32, wall);
    add(rows, 6, solid);
    add(rows, 16, side + std::string(20, floor) + side);
    add(rows, 6, solid);
    return rows;
}

Relief build(const Rows& rows, std::vector<Stairs> stairs = {}, bool meadow = false) { return build_relief(read(rows), std::move(stairs), meadow); }

double pixels(double tiles) { return (tiles + kRim) * kTile; }
// At a point given in tiles of the room.
double height(const Relief& relief, double column, double row, bool deep = false) { return relief.height_at(pixels(column), pixels(row), deep); }
bool is_near(double a, double b, double far = 0.01) { return std::fabs(a - b) < far; }

// The corners of a quad are its upper right one, the upper left, the lower left and the lower right.
using Quad = std::array<Corner, 4>;
std::vector<Quad> quads(const Relief& relief, Relief::Pass pass, Relief::Layer layer) {
    std::vector<Quad> found;
    for (const Relief::Part& part : relief.parts) {
        if (part.pass != pass || part.layer != layer) continue;
        for (uint32_t i = part.first; i < part.first + part.count; i++) {
            const Corner* const at = &relief.corners[i * 4];
            found.push_back({at[0], at[1], at[2], at[3]});
        }
    }
    return found;
}

double part_of(uint32_t colour, int shift) { return (static_cast<double>(colour >> shift & 0xff) - 128) / 127; }
double across(const Quad& quad) { return part_of(quad[0].colour, 0); }  // the way it faces
double down(const Quad& quad) { return part_of(quad[0].colour, 8); }
int light(const Corner& corner) { return static_cast<int>(corner.colour >> 16 & 0xff); }  // from above
int all_light(const Corner& corner) { return static_cast<int>(corner.colour >> 24); }
bool shows_ceiling(const Quad& quad) { return quad[0].u >= WallFaces::kRoof / 2; }
std::pair<double, double> ends(const Quad& quad, float Corner::*number) {
    const auto [least, most] = std::minmax_element(quad.begin(), quad.end(), [&](const Corner& a, const Corner& b) { return a.*number < b.*number; });
    return {(*least).*number, (*most).*number};
}

// How often a pass shows each tile of a floor.
std::map<Tile, int> tiles(const Relief& relief, Relief::Pass pass) {
    std::map<Tile, int> shown;
    for (const Quad& quad : quads(relief, pass, Relief::kLevel)) {
        const int row = static_cast<int>(quad[0].y) / kTile - kRim;
        for (int column = static_cast<int>(quad[1].x) / kTile; column < static_cast<int>(quad[0].x) / kTile; column++) shown[{column - kRim, row}]++;
    }
    return shown;
}
std::map<Tile, int> once(int left, int top, int right, int bottom) {
    std::map<Tile, int> all;
    for (int row = top; row < bottom; row++) {
        for (int column = left; column < right; column++) all[{column, row}] = 1;
    }
    return all;
}

// --- Walls that stand straight ---------------------------------------------------------------------------------------

void test_walls() {
    const Relief relief = build(hall());
    check(relief.indoors && !relief.sky && !relief.tall && relief.walls && !relief.below, "a hall has straight walls");
    check(height(relief, 16, 14) == 0 && height(relief, 16, 6) == 0, "its floor is level up to them");
    check(is_near(height(relief, 16, 3), kWallHeight) && is_near(height(relief, 16, 4.5), kWallHeight / 2), "and their picture is laid on them");
    double front = 0;
    for (double row = 22; row < 28; row += 0.5) front = std::max(front, height(relief, 16, row));
    check(is_near(front, Walls::kLowRise), "the wall in front of the floor is low, so that it hides nothing");

    Walls::Place place{};
    check(!relief.find_place(pixels(16), pixels(14), false, place), "on a floor nothing is moved");
    check(relief.find_place(pixels(16), pixels(3), false, place) && is_near(place.y, pixels(5)), "three tiles of a picture stand on one of the room");
    check(relief.find_place(pixels(28.99), pixels(14), false, place) && is_near(place.x, pixels(26) + Walls::kAside, 0.1),
          "a wall at the side leans back more, so that it is seen");
    check(relief.walls->find_foot(pixels(16), pixels(4), place) && is_near(place.y, pixels(6)) && place.z == 0, "and one can ask where it stands");
}

// The nearest floor to every place in a wall, once more by asking all tiles around it. The walls themselves look only as far as they have to.
void test_nearest_floor() {
    constexpr int kFar = 9;
    constexpr double kSame = 1e-9;
    Rows rows = hall();
    for (size_t row = 10; row < 15; row++) rows[row].replace(14, 5, "#####");
    rows[12].replace(8, 2, "##");
    add(rows, 8, kSolid);
    const Relief relief = build(rows);
    const Walls& walls = *relief.walls;
    int found = 0, none = 0, wrong = 0;
    for (int i = 0; i < 4 * walls.width() * walls.height(); i++) {
        const double column = i / 4 % walls.width() + 0.25 * (i % 4) + 0.02 * (i % 11), row = i / 4 / walls.width() + 0.09 * (i % 7) + 0.03 * (i % 13);
        const auto beside = [](int tile, double at) { return tile > at ? tile - at : tile + 1 < at ? tile + 1 - at : 0; };
        const int here = static_cast<int>(column), there = static_cast<int>(row);
        const Walls::Tile& tile = walls.tile(here, there);
        double nearest = 99, side = 0, ahead = 0;
        for (int k = 0; k < (2 * kFar + 1) * (2 * kFar + 1) && tile.firm && !tile.door && !tile.beneath; k++) {
            const int a = here - kFar + k % (2 * kFar + 1), b = there - kFar + k / (2 * kFar + 1);
            if (!walls.has(a, b) || walls.tile(a, b).firm) continue;
            const double one = beside(a, column), other = beside(b, row), far = std::max(std::fabs(one), std::fabs(other)) + (std::fabs(one) + std::fabs(other)) * 0.001;
            if (far < nearest) nearest = far, side = one, ahead = other;
        }
        Walls::Place foot{};
        const double x = walls.x() + column * kTile, y = walls.y() + row * kTile;
        const bool is_there = walls.find_foot(x, y, foot);
        (is_there ? found : none)++;
        wrong += is_there != (nearest < 90) || (is_there && (std::fabs(foot.x - x - side * kTile) > kSame || std::fabs(foot.y - y - ahead * kTile) > kSame));
    }
    check(found > 1500 && none > 1000 && wrong == 0, "every place in a wall finds the floor that is nearest to it, or none if that is too far: " + std::to_string(wrong) + " of " + std::to_string(found) + " do not");
}

// An eye beside him sees how deep his picture stands in a wall, so he is drawn a little off it (RoomModels::stand_off).
void test_room_beside() {
    constexpr double kFar = 7;
    const Relief relief = build(hall());
    const auto off = [&](double x, double y, double to_x, double to_y) {
        Walls::Place place{x, y, 0};
        const bool is_other = relief.walls->find_room(x, y, kFar, place);
        return is_other == (x != to_x || y != to_y) && is_near(place.x, to_x) && is_near(place.y, to_y);
    };
    const double west = pixels(6), north = pixels(6), east = pixels(26), south = pixels(22), x = pixels(16), y = pixels(14);
    check(off(x, y, x, y) && off(west + kFar + 1, y, west + kFar + 1, y), "nobody is moved who has room around him");
    check(off(west + 3, y, west + kFar, y) && off(east - 1, y, east - kFar, y) && off(x, south - 2, x, south - kFar) && off(x, north + 5, x, north + kFar), "beside a wall he is drawn so far from it");
    check(off(west + 2, south - 1, west + kFar, south - kFar) && off(east - 4, north + 3, east - kFar, north + kFar), "and in a corner from both");
    check(off(west - 4, y, west + kFar, y), "also when he is in it");
}

void test_floor() {
    const Relief relief = build(hall());
    check(tiles(relief, Relief::kUpper) == once(6, 6, 26, 22), "every tile of the floor is drawn once, and nothing else is level");
    int most = 0, corner = 255;
    bool in_place = true;
    for (const Quad& quad : quads(relief, Relief::kUpper, Relief::kLevel)) {
        for (const Corner& at : quad) {
            in_place = in_place && at.z == 0 && at.u == at.x && at.v == at.y && all_light(at) == 255;
            most = std::max(most, light(at));
            if (at.x == pixels(6) && at.y == pixels(6)) corner = light(at);
        }
    }
    check(in_place, "with the picture that the flat one has there");
    check(most == 255 && corner < 200, "in its corners it gets less light from above");
}

// The part of a line at a height that the faces cover which look one way.
struct Stretch {
    double from, to;
};
std::vector<Stretch> cut(const std::vector<Quad>& faces, double high, bool south) {
    std::vector<Stretch> found;
    for (const Quad& quad : faces) {
        if (south ? down(quad) < 0.5 : std::fabs(across(quad)) < 0.5) continue;
        const double upper = quad[0].z, lower = quad[2].z;
        if (high < lower || high >= upper || shows_ceiling(quad)) continue;
        const double part = (high - lower) / (upper - lower);
        const auto at = [&](const Corner& over, const Corner& under) { return south ? under.x + (over.x - under.x) * part : under.y + (over.y - under.y) * part; };
        found.push_back(south ? Stretch{at(quad[1], quad[2]), at(quad[0], quad[3])} : Stretch{at(quad[1], quad[2]), at(quad[0], quad[3])});
        if (found.back().from > found.back().to) std::swap(found.back().from, found.back().to);
    }
    std::sort(found.begin(), found.end(), [](const Stretch& a, const Stretch& b) { return a.from < b.from; });
    return found;
}

void test_faces() {
    const Relief relief = build(hall());
    std::vector<Quad> north, sides;
    for (const Quad& quad : quads(relief, Relief::kUpper, Relief::kSteep)) {
        if (quad[2].z > Walls::kLowRise - 0.01 || quad[0].z > Walls::kLowRise + 0.01) (down(quad) > 0.5 ? north : sides).push_back(quad);
    }
    // At every height it goes from the one beside it to the other.
    bool closed = true;
    for (const double high : {0.5, 5.0, 12.0, 20.0, 33.0}) {
        double at = pixels(6) - Walls::kAside * high / kWallHeight;
        for (const Stretch& piece : cut(quads(relief, Relief::kUpper, Relief::kSteep), high, true)) {
            closed = closed && is_near(piece.from, at, 0.02);
            at = piece.to;
        }
        closed = closed && is_near(at, pixels(26) + Walls::kAside * high / kWallHeight, 0.02);
        const std::vector<Stretch> side = cut(sides, high, false);
        if (high > Walls::kLowRise) closed = closed && !side.empty() && is_near(side[0].from, pixels(6) - kTile * high / kWallHeight, 0.02);
    }
    check(closed, "walls meet in the corners of a room without a gap, however high");

    // Its picture on one column of tiles, but for a little at its upper end, where the picture goes on with something else
    std::vector<Stretch> rows;
    for (const Quad& quad : north) {
        const auto [left, right] = ends(quad, &Corner::u);
        const auto [top, bottom] = ends(quad, &Corner::v);
        if (is_near(left, pixels(16)) && is_near(right, pixels(17))) rows.push_back({top, bottom});
    }
    std::sort(rows.begin(), rows.end(), [](const Stretch& a, const Stretch& b) { return a.from < b.from; });
    bool whole = rows.size() == 3;
    for (size_t i = 0; i < rows.size(); i++) {
        const double from = pixels(3 + static_cast<double>(i));
        whole = whole && is_near(rows[i].from, from, i == 0 ? 0.5 : 0.01) && is_near(rows[i].to, from + kTile, 0.01);
    }
    check(whole, "a wall shows its whole picture, once");
}

void test_tops() {
    const Relief relief = build(hall());
    double left = 1e6, right = -1e6, top = 1e6, lowest = 0;
    bool ends_dark = true, level = true;
    for (const Relief::Pass pass : {Relief::kUpper, Relief::kUpperRim, Relief::kRoof}) {
        for (const Quad& quad : quads(relief, pass, Relief::kSteep)) {
            for (const Corner& corner : quad) {
                left = std::min<double>(left, corner.x);
                right = std::max<double>(right, corner.x);
                top = std::min<double>(top, corner.y);
                lowest = std::min<double>(lowest, corner.z);
                if (corner.z == static_cast<float>(Walls::kFall)) ends_dark = ends_dark && all_light(corner) == 0;
            }
            const bool is_top = pass == Relief::kRoof && across(quad) == 0 && down(quad) == 0 && quad[0].z > Walls::kLowRise;
            if (is_top) level = level && shows_ceiling(quad) && quad[0].z == quad[2].z && quad[1].z == quad[3].z;
        }
    }
    check(level, "the tops of walls are level and show the ceiling");
    check(left > pixels(2) && right < pixels(30) && top > pixels(2), "a room is a stage: behind its walls the ceiling ends");
    check(lowest == Walls::kFall && ends_dark, "and its outer sides go down into the dark");
}

// The way through a door leads to the next room, under the wall.
void test_doors() {
    Rows rows = hall();
    for (size_t row = 0; row < 6; row++) rows[row] = "##############....##############";
    for (size_t row = 12; row < 16; row++) rows[row] = "..........................######";
    const Relief relief = build(rows);
    const auto tile = [&](int column, int row) { return relief.walls->tile(column + kRim, row + kRim); };
    check(tile(15, 4).door && tile(15, 4).kind == Walls::kHigh, "a door is painted on the wall, so it stands as that does");
    check(tile(15, 1).kind == Walls::kLow && tile(15, -1).kind == Walls::kBeyond, "behind it a low way leads out of the room to the north");
    check(tile(1, 13).kind == Walls::kHigh && tile(-2, 13).way == Walls::kOutside && tile(-2, 13).kind == Walls::kHigh,
          "one to the west goes on under a top, even past the room");
    std::set<int> columns;
    for (const Quad& quad : quads(relief, Relief::kWays, Relief::kSteep)) {
        for (const Corner& corner : quad) columns.insert(static_cast<int>(std::floor(corner.x / kTile)) - kRim);
    }
    check(!columns.empty() && *columns.begin() >= -kRim && *columns.rbegin() <= 0, "which is there as long as the next room is not");
    Walls::Place place{};
    check(!relief.find_place(pixels(15.5), pixels(4.5), false, place), "whoever goes through it is on the floor");

    // A window that shows more than the game's picture does would see where it ends.
    CellGrid grid = read(rows);
    grid.is_seen_beside = true;
    const Relief seen = build_relief(grid, {}, false);
    int ends = 0, left = 0;
    for (const Relief::Layer layer : {Relief::kUnder, Relief::kLevel, Relief::kSteep}) {
        for (const Quad& quad : quads(seen, Relief::kWays, layer)) {
            for (const Corner& corner : quad) {
                if (corner.x <= 0) ends++, left += all_light(corner) > 0;
            }
        }
    }
    check(ends > 0 && left == 0, "in a wide window it goes on to the edge of the model and is gone there");
}

// --- Two floors ------------------------------------------------------------------------------------------------------

Rows two_floors() {
    Rows rows;
    add(rows, 6, kSolid);
    add(rows, 6, "######....................######");
    add(rows, 3, "######%%%%%%%%%%%%%%%%%%%%######");
    add(rows, 7, "######____________________######");
    add(rows, 6, kSolid);
    return rows;
}

void test_two_floors() {
    const Relief relief = build(two_floors());
    check(relief.below && !relief.tall && height(relief, 10, 9) == 0 && height(relief, 10, 18, true) == kLowerFloor, "two floors");
    check(is_near(height(relief, 16, 12, true), 0) && is_near(height(relief, 16, 15, true), kLowerFloor), "the wall between them ends level with the upper one");
    Walls::Place place{};
    check(relief.find_place(pixels(16), pixels(12), true, place) && is_near(place.y, pixels(15) - Walls::kLean), "and is nearly upright");
    check(tiles(relief, Relief::kLower) == once(6, 15, 26, 22), "where the lower floor begins");
    bool deep = true;
    for (const Quad& quad : quads(relief, Relief::kLower, Relief::kLevel)) deep = deep && quad[0].z == kLowerFloor;
    check(deep, "as deep as it lies");
}

// How high all of it rises, for the shadows of the room (height_map.h)
void test_heights() {
    const CellGrid grid = read(two_floors());
    RoomHeights heights;
    const auto side = [](double tiles) { return static_cast<float>(pixels(tiles)); };
    heights.begin(build_relief(grid, {}, false), grid, {side(0), side(0), side(32), side(28)});
    check(is_near(heights.lower.at(pixels(16), pixels(9)), -kLowerFloor) && heights.upper.at(pixels(16), pixels(9)) == 0, "the upper floor stands beside the lower one");
    check(heights.lower.at(pixels(16), pixels(18)) == 0, "which lies open where that has no picture");
    const auto [beside, over] = std::pair{heights.upper.at(pixels(5.5), pixels(9)), heights.lower.at(pixels(5.5), pixels(9))};
    check(beside > 10 && is_near(over, beside - kLowerFloor, 0.1), "and walls rise from both");
}

// The low wall south of a lower floor takes the place of the upper one. Where that floor goes on beside it the wall at its side stands as high as
// everywhere, for example around the tunnel of the mines, from which a cart comes.
void test_wall_behind_low_one() {
    Rows rows = two_floors();
    rows.resize(19);
    add(rows, 3, "######_____%%%%%%%%%%%%%%%######");
    add(rows, 10, "######_____%%%##################");
    add(rows, 3, "######%%%%%%%%##################");
    add(rows, 6, kSolid);
    const Relief relief = build(rows);
    const auto kind = [&](int column, int row) { return relief.walls->kind(kRim + column, kRim + row); };
    check(kind(15, 22) == Walls::kEmpty && kind(24, 22) == Walls::kEmpty && kind(24, 28) == Walls::kEmpty, "behind the low wall of a lower floor there is nothing");
    check(kind(14, 28) == Walls::kHigh && kind(16, 28) == Walls::kHigh, "but the wall beside that floor goes on to the south");
    check(kind(14, 22) == Walls::kEmpty && kind(14, 23) == Walls::kHigh && kind(16, 23) == Walls::kHigh && kind(17, 23) == Walls::kEmpty, "from right behind it on");
}

Relief with_stairs(bool outline = false) {
    Rows rows = two_floors();
    for (size_t row = 12; row < 15; row++) rows[row] = "######%%%%%%%%____%%%%%%%%######";
    const Stairs flight{14 * kTile, 12 * kTile, 4 * kTile, true};
    if (outline) return ReliefBuilder(read(rows), {flight}, false).outline();
    return build(rows, {flight});
}

void test_stairs() {
    const Relief relief = with_stairs(), outline = with_stairs(true);
    check(outline.corners.empty() && outline.walls && outline.below, "the software view keeps both sets of walls without a mesh");
    for (const bool deep : {false, true}) {
        for (int row = 0; row < 28 * kTile; ++row) {
            for (int column = 0; column < 32; ++column) {
                const double y = (row + 0.5) / kTile;
                check(height(relief, column + 0.5, y, deep) == height(outline, column + 0.5, y, deep), "same height at walls, steps and both floors");
            }
        }
    }
    for (const bool deep : {false, true}) {
        bool climbs = true;
        double last = height(relief, 16, 15.9, deep);
        check(last < kLowerFloor * 0.9, "stairs begin on the lower floor");
        for (const double row : {15.0, 14.0, 13.0, 12.0}) {
            climbs = climbs && height(relief, 16, row, deep) >= last;
            last = height(relief, 16, row, deep);
        }
        check(climbs && last > -0.001, "and lead up to the other, also for what still counts as being up there");
    }
}

// At the north-west corner, the nearest wall face changes in a single step.
void test_flight(bool lower) {
    Game game;
    game.objects.emplace_back().name = "oEnemy";
    Memory memory;
    Engine engine;
    Scripts scripts(memory, engine);
    Drawing drawing;
    World world(game, memory, scripts, drawing);
    scripts.load(game);
    scripts.set_instances(world);
    RoomModels rooms(world, drawing.graphics);
    auto room = std::make_unique<RoomModel>();
    room->left = room->top = pixels(0);
    room->right = pixels(32);
    room->bottom = pixels(28);
    room->relief = lower ? build(hall('#', '_')) : with_stairs();
    rooms.show(std::move(room));
    const ArcadeScenes games(game);
    Things things(world, rooms, games);
    Instance& enemy = world.create(0, 0, 0, 100.0f);  // ObjsHighest
    const Layer& layer = *world.layers.find(enemy.lies_on);
    const auto at = [&](double x, double foot) {
        enemy.x = x;
        enemy.y = foot - 12;
        enemy.set("y_base", foot);
        Stand stand;
        things.begin();
        check(things.find_stand(enemy, layer, stand) && stand.level == kLevelHighest, "the enemy is drawn above the room");
        return stand.spot;
    };
    const auto corner = [&](double along) { return at(pixels(4) + along, pixels(4) - along); };
    enemy.set("IgnoreWalls", 1);
    for (const double along : {-1.0, 0.0, 1.0, 0.0, -1.0}) {
        const Spot spot = corner(along);
        check(spot.aside == 0 && spot.y == spot.foot && spot.z == (lower ? kLowerFloor : 0), "a flying enemy keeps its course across the corner");
    }
    if (!lower) {
        const Spot over = at(pixels(16), pixels(14));
        check(over.z < 0 && over.z > kLowerFloor, "over stairs it still glides down towards the lower floor");
    }
    enemy.set("IgnoreWalls", 0);
    check(corner(-1).aside > 0 && corner(1).y > pixels(4), "the two faces still carry an enemy that follows the wall");
}

// Quads of a pass that show the top of something at a height, and how many of them show the slabs of a narrow ledge.
std::pair<int, int> count_tops(const Relief& relief, Relief::Pass pass, Relief::Layer layer, double z) {
    std::pair<int, int> found;
    for (const Quad& quad : quads(relief, pass, layer)) {
        if (across(quad) != 0 || down(quad) != 0 || !shows_ceiling(quad) || !is_near(quad[0].z, z)) continue;
        found.first++;
        found.second += ends(quad, &Corner::v).first >= WallStones::kLedge;
    }
    return found;
}

// The tops of the low walls around the lower floor lie below the upper one. What stands up there hides them, so they are drawn before it.
void test_lower_tops() {
    Rows rows = two_floors();
    for (size_t row = 22; row < 28; row++) rows[row] = "######%%%%%%%%%%%%%%%%%%%%######";
    const Relief relief = build(rows);
    constexpr double kTop = kLowerFloor + Walls::kLowRise;
    check(count_tops(relief, Relief::kUpper, Relief::kUnder, kTop).first == 20, "the low wall south of the lower floor has a top as long as it");
    check(count_tops(relief, Relief::kRoof, Relief::kSteep, kTop).first == 0, "which comes before what stands on the upper floor");
}

// Where a wall between two floors ends level with the upper one
void test_ledges() {
    Rows rows = two_floors();
    const std::pair<int, int> wide = count_tops(build(rows), Relief::kUpper, Relief::kSteep, 0);
    check(wide.first == 3 * 20 && wide.second == 0, "a ledge as deep as the picture of its wall is laid like the tops of others");
    for (size_t row = 10; row < 14; row++) rows[row] = kSolid;
    const std::pair<int, int> narrow = count_tops(build(rows), Relief::kUpper, Relief::kSteep, 0);
    check(narrow.first == 20 && narrow.second == 20, "and one before a wall has slabs along its edge");
}

void test_pits() {
    // Ten tiles across and eight down, with the edge
    const auto with = [](char edge, char inside) {
        Rows rows = hall();
        for (size_t row = 9; row < 17; row++) {
            for (size_t column = 10; column < 20; column++) rows[row][column] = row > 9 && row < 16 && column > 10 && column < 19 ? inside : edge;
        }
        return build(rows);
    };
    const Relief relief = with('~', ' ');
    check(relief.below && relief.below->tile(kRim + 15, kRim + 12).hole && relief.below->tile(kRim + 10, kRim + 9).hole, "a hole in the floor with its edge");
    check(tiles(relief, Relief::kLower) == once(10, 9, 20, 17), "one looks down there everywhere");
    bool deep = true;
    for (const Quad& quad : quads(relief, Relief::kLower, Relief::kLevel)) deep = deep && quad[0].z == static_cast<float>(-Walls::kShaft) && quad[0].u >= WallFaces::kPit;
    check(deep, "and sees nothing in the dark");
    double back = 0, sides = 0;
    bool reach = true;
    for (const Quad& quad : quads(relief, Relief::kLower, Relief::kSteep)) {
        const auto [low, high] = ends(quad, &Corner::z);
        reach = reach && is_near(high, 0) && is_near(low, -Walls::kShaft) && quad[0].u >= WallFaces::kPit;
        if (down(quad) > 0.9 && is_near(quad[0].y, pixels(9))) back += ends(quad, &Corner::x).second - ends(quad, &Corner::x).first;
        if (is_near(std::fabs(across(quad)), 1)) sides += ends(quad, &Corner::y).second - ends(quad, &Corner::y).first;
    }
    check(reach && is_near(back, 10 * kTile) && is_near(sides, 2 * 8 * kTile), "its sides go down from the floor until there is no light, without a gap");
    // A corner of the room is missing.
    Rows corner = hall();
    for (size_t row = 0; row < 12; row++) corner[row].replace(20, 12, 12, ' ');
    const Relief other = build(corner);
    check(!other.below || (quads(other, Relief::kLower, Relief::kLevel).empty() && !other.below->tile(kRim + 28, kRim + 4).hole), "where the room ends there is no pit");
}

// Where a room has only the lower floor, its walls rise from there.
void test_tall_room() {
    Rows rows;
    add(rows, 6, kSolid);
    add(rows, 3, "######%%%%%%%%%%%%%%%%%%%%######");
    add(rows, 10, "######%%%______________%%%######");
    add(rows, 3, "######%%%%%%%%%%%%%%%%%%%%######");
    add(rows, 6, kSolid);
    const Relief relief = build(rows);
    check(relief.tall && !relief.below && relief.walls_of(true) == relief.walls.get(), "a room with only the lower floor is tall");
    check(height(relief, 16, 12, true) == kLowerFloor && is_near(height(relief, 16, 3, true), kWallHeight), "its walls end where others do");
    check(is_near(height(relief, 16, 6, true), kLowerFloor + kWallHeight), "and doors in them keep their height");
    check(!quads(relief, Relief::kBetween, Relief::kFoot).empty(), "what the upper pictures have there is laid over them");
}

// Its low walls end below the height of the upper floor. They have the light of the lower one, whatever they are drawn with.
void test_feet() {
    const Relief tall = build(hall('#', '_')), plain = build(hall());
    size_t low = 0;
    bool apart = tall.tall, none = !plain.tall;
    for (int number = Relief::kBetween; number <= Relief::kWays; number++) {
        const Relief::Pass pass = static_cast<Relief::Pass>(number);
        const auto lowest = [](const Quad& quad) { return ends(quad, &Corner::z).first; };
        for (const Quad& quad : quads(tall, pass, Relief::kFoot)) apart = apart && lowest(quad) < 0, low++;
        for (const Quad& quad : quads(tall, pass, Relief::kSteep)) apart = apart && lowest(quad) > -0.02;
        none = none && quads(plain, pass, Relief::kFoot).empty();
    }
    check(apart && low > 0, std::to_string(low) + " faces of a room with only the lower floor lie below the upper one, and come before the rest of their pass");
    check(none, "other rooms have none");
    check(count_tops(tall, Relief::kRoof, Relief::kFoot, kLowerFloor + Walls::kLowRise).first > 0, "and the tops of low walls are among them");
}

// --- Ground that slopes ----------------------------------------------------------------------------------------------

void test_slopes() {
    const Relief relief = build(hall('^'));
    check(!relief.indoors && !relief.walls, "without a ceiling the ground slopes");
    check(height(relief, 16, 14) == 0 && height(relief, 16, 6) == 0 && height(relief, 16, 3) == kWallHeight, "from the floor to the height of a wall");
    bool climbs = true;
    for (int row = 6; row > 3; row--) climbs = climbs && height(relief, 16, row) <= height(relief, 16, row - 1);
    check(climbs, "and never lower further back");
    double front = 0;
    for (const double row : {22.0, 23.0, 24.0, 25.0}) front = std::max(front, height(relief, 16, row));
    check(front > 0 && front <= kWallHeight * 0.35 + 0.001, "in front of the floor it stays low");

    std::map<std::pair<float, float>, float> heights;
    bool closed = true;
    for (const Relief::Pass pass : {Relief::kUpper, Relief::kUpperRim}) {
        for (const Quad& quad : quads(relief, pass, Relief::kLevel)) {
            for (const Corner& corner : quad) closed = closed && heights.insert({{corner.x, corner.y}, corner.z}).first->second == corner.z;
        }
    }
    check(closed && heights.size() > 500, "where faces meet they are equally high");
}

void test_sky() {
    const Relief open = build(Rows(28, std::string(32, '.')));
    check(open.sky && !open.indoors, "without a wall at the back there is the sky");
    for (const Relief& relief : {build(hall()), build(hall('^'))}) {
        for (const Tile& at : {Tile{-500, 0}, Tile{0, -500}, Tile{500, 500}}) {
            check(height(relief, at.first, at.second) == 0 && height(relief, at.first, at.second, true) == kLowerFloor, "points outside of a room have a height, too");
        }
    }
}

// Water reaches the west edge of the room, the upper floor its east edge.
void test_lower_rim() {
    const Relief relief = build(Rows(28, "________________................"));
    bool found = false, outside = true, deep = true;
    for (const Quad& quad : quads(relief, Relief::kLowerRim, Relief::kLevel)) {
        const double left = quad[1].x / kTile - kRim, right = quad[0].x / kTile - kRim, row = quad[0].y / kTile - kRim;
        outside = outside && (right <= 0 || left >= 32 || row < 0 || row >= 28);
        if (row != 10 || right > 0) continue;
        found = true;
        for (const Corner& corner : quad) deep = deep && corner.z == kLowerFloor;
    }
    check(found && deep, "the lower floor goes on past the room");
    check(outside, "and only there");
    check(quads(build(Rows(28, std::string(32, '.'))), Relief::kLowerRim, Relief::kLevel).empty(), "where there is one");
}

// The cliffs of the village have walls that stand straight, but they are under the open sky.
void test_meadow() {
    const Relief relief = build(hall(), {}, true);
    check(relief.meadow && !relief.indoors && relief.walls, "cliffs are walls without a room");
    double top = 1e6;
    for (const Quad& quad : quads(relief, Relief::kRoof, Relief::kSteep)) top = std::min(top, ends(quad, &Corner::y).first);
    check(top < pixels(1), "and the land goes on behind them");
    CellGrid grid = read(hall());
    grid.is_seen_beside = true;
    const Relief seen = build_relief(grid, {}, true);
    const bool same = std::equal(seen.corners.begin(), seen.corners.end(), relief.corners.begin(), relief.corners.end(), [](const Corner& a, const Corner& b) { return a.colour == b.colour; });
    check(same, "so a window that shows more sees no end of them");
}

// --- What it is made of ----------------------------------------------------------------------------------------------

void test_matter() {
    CellGrid grid = read(hall());
    constexpr uint8_t kOne = 3, kOther = 7;
    grid.matters.assign(grid.cells.size() * CellGrid::kStoreys, kOne);
    for (int row = 0; row < grid.height; row++) {
        for (int column = kRim + 16; column < grid.width; column++) grid.matters[grid.cells.size() * CellGrid::kUpper + grid.at(column, row)] = kOther;
    }
    const Relief relief = build_relief(grid, {}, false);
    bool right = true;
    std::set<int> found;
    for (const Quad& quad : quads(relief, Relief::kUpper, Relief::kLevel)) {
        const int matter = static_cast<int>(std::floor(quad[2].v / Relief::kMatter));
        found.insert(matter);
        right = right && matter == (quad[1].x < pixels(16) ? kOne : kOther) && (quad[0].x <= pixels(16) || quad[1].x >= pixels(16));
        for (const Corner& corner : quad) right = right && is_near(corner.v - static_cast<double>(matter) * Relief::kMatter, corner.y);
    }
    check(right && found.size() == 2, "a floor is cut where it is made of something else");
}

#if defined(__3DS__)
void test_chunked_relief() {
    CellGrid grid = read(hall());
    ReliefBuilder flat_b(grid, {}, true), chunk_b(grid, {}, true);
    chunk_b.use_chunks();
    while (flat_b.step()) {}
    while (chunk_b.step()) {}
    const Relief flat = flat_b.take(), chunked = chunk_b.take();
    bool exact = chunked.chunked && chunked.corners.empty() && chunked.corner_count() == flat.corners.size() && flat.corners.size() > 0;
    for (size_t i = 0; exact && i < flat.corners.size(); i += 4) {
        const Corner* a = flat.quad_at(i);
        const Corner* b = chunked.quad_at(i);
        for (int c = 0; c < 4; ++c) {
            exact = exact && a[c].x == b[c].x && a[c].y == b[c].y && a[c].z == b[c].z &&
                    a[c].colour == b[c].colour && a[c].u == b[c].u && a[c].v == b[c].v;
        }
    }
    check(exact, "3DS Relief::CornerChunks matches contiguous relief corners quad-for-quad");
}
#endif

}  // namespace

int main() {
    test_walls();
    test_nearest_floor();
    test_room_beside();
    test_floor();
    test_faces();
    test_tops();
    test_doors();
    test_two_floors();
    test_heights();
    test_wall_behind_low_one();
    test_stairs();
    test_flight(false);
    test_flight(true);
    test_lower_tops();
    test_ledges();
    test_pits();
    test_tall_room();
    test_feet();
    test_slopes();
    test_sky();
    test_lower_rim();
    test_meadow();
    test_matter();
#if defined(__3DS__)
    test_chunked_relief();
#endif
    return result();
}
