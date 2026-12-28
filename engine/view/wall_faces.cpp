#include "view/wall_faces.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "view/wall_mass.h"

namespace beyond {

namespace {
constexpr double kCut = Walls::kCut;
constexpr double kBevel = 1.5;   // and how much of that edge is broken
constexpr double kSlab = 6;      // how thick the upper floor is where one sees below it
constexpr double kFloorHeight = -static_cast<double>(kLowerFloor);
constexpr double kInside = 0.04;  // of a tile: so far before its edge a piece of a picture ends where another one is next to it

uint32_t byte(double part) { return static_cast<uint32_t>(std::clamp(part, 0.0, 255.0) + 0.5); }
}  // namespace

Corner WallFaces::corner(double x, double y, double z, double across, double down, double open, double lit, double u, double v) {
    const uint32_t colour = byte(128 + 127 * across) | byte(128 + 127 * down) << 8 | byte(255 * open) << 16 | byte(255 * lit) << 24;
    return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), colour, static_cast<float>(u), static_cast<float>(v)};
}

// `quad` has the order of `Four`. Both triangles meet between its upper right corner and the lower left one.
void WallFaces::add(std::vector<Corner>& to, const Corner (&quad)[4]) {
    for (const int i : {1, 0, 2, 3}) to.push_back(quad[i]);
}

// --- What a tile is --------------------------------------------------------------------------------------------------

// Seen from the upper floor of a room that has both: whether the lower one is open here, or the wall around it ends here.
bool WallFaces::drops(int column, int row) const {
    const Walls* const below = walls_.below();
    return below && !below->tile(column, row).beneath && below->lies(column, row);
}

// Walls beside stairs are upright, so that no gap opens between them.
bool WallFaces::meets_stairs(int column, int row) const {
    return walls_.tile(column, row).steps || (walls_.below() && walls_.below()->tile(column, row).steps);
}

bool WallFaces::is_ledge(int column, int row) const {
    const Walls* const below = walls_.below();
    return below && below->tile(column, row).ledge && !below->lies(column, row);
}

// Beside the level part of a low wall the ledge ends with the model, and its face goes on that far.
bool WallFaces::ends_ledge(int column, int row) const {
    for (const int side : {-1, 1}) {
        const Walls::Tile& beside = walls_.tile(column + side, row);
        if (beside.kind == Walls::kLow && beside.depth == Walls::kLowRows && !beside.way) return true;
    }
    return false;
}

bool WallFaces::is_over_pit(int column, int row) const {
    for (int i = 0; i < 9 && walls_.is_storey(); i++) {
        if (walls_.tile(column + i % 3 - 1, row + i / 3 - 1).hole) return true;
    }
    return false;
}

bool WallFaces::is_upright(int column, int row) const {
    const Walls::Tile& tile = walls_.tile(column, row);
    return tile.kind == Walls::kHigh && !tile.ledge && !ends_ledge(column, row);
}

bool WallFaces::has_face(int column, int row) const {
    return walls_.lies(column, row + 1) || walls_.lies(column + 1, row) || walls_.lies(column - 1, row) ||
        walls_.lies(column + 1, row + 1) ||
           walls_.lies(column - 1, row + 1);
}

// Whether a high wall south of the top of a low one reaches over that, seen from the middle of the room.
bool WallFaces::lies_behind(int column, int row) const {
    constexpr int kReaches = 2;
    for (int beside = column - kReaches; beside <= column + kReaches; beside++) {
        if (walls_.kind(beside, row + 1) == Walls::kHigh) return true;
    }
    return false;
}

// Whether the top of a low wall has reached its height here.
bool WallFaces::is_level(int column, int row) const {
    for (int i = 0; i < 4; i++) {
        if (walls_.point(column + i % 2, row + i / 2).near < Walls::kDeep) return false;
    }
    return true;
}

// The same as in add_face for the ledge around a lower floor, at a height of the room.
double WallFaces::lean_of_ledge(double z) { return Walls::kLean * std::clamp((z - kLowerFloor) / (kFloorHeight - kBevel), 0.0, 1.0); }

// How far the face of a high wall at the side has leaned back at a height over its foot. What ends there reaches up to it.
double WallFaces::leaning(int column, int row, double z) const {
    const Walls::Tile& tile = walls_.tile(column, row);
    if (tile.kind != Walls::kHigh) return 0;
    const double high = walls_.is_storey() ? walls_.high() - (tile.depth ? 0 : kBevel) : tile.height;
    return kTile * (tile.depth ? Walls::kDeep : walls_.lean_aside()) * std::clamp(z / high, 0.0, 1.0);
}

double WallFaces::low_rise(int column, int row) const {
    return Walls::kLowRise * std::min<int>(walls_.point(column, row).near, Walls::kDeep) / Walls::kDeep;
}

// --- A row of tiles --------------------------------------------------------------------------------------------------

void WallFaces::add_row(int row, Part part, const std::vector<uint8_t>& only) {
    const int width = walls_.width();
    const bool ways = part == kWays, tops = ways || part == kTops, between = part == kBetween, lower = walls_.is_lower(),
        storey = walls_.is_storey();
    const Rows rows{lower && part == kPlain ? Walls::kDeep : 0, part == kLowerPart || between ? Walls::kDeep : walls_.depth()};
    const auto counts = [&](int column) { return only[static_cast<size_t>(row * width + column)] != 0; };
    storey_ = part == kLowerPart ? CellGrid::kLower : CellGrid::kUpper;
    has_stones_ = courses_ && (part == kPlain || part == kLowerPart || part == kTops) && courses_->has(storey_);
    only_ = &only;
    tops_ = tops;
    // The outer sides come before the faces of all these rows, over which they would reach.
    if (part == (lower ? kLowerPart : kPlain) && row % kPartRows == 0) {
        for (int at = row; at < std::min(row + kPartRows, walls_.height()); at++) add_sides(at);
    }
    if (!tops && !between && !(lower && part == kPlain)) add_floors(row, part, only);
    if (walls_.is_around() && !walls_.is_cliff()) {
        // The rest of them is in closed_walls.h, but not the sides of pits.
        for (int column = 0; column < width && storey && part == kLowerPart; column++) {
            if (counts(column) && walls_.kind(column, row) == Walls::kHigh) add_sheers(column, row, kLowerFloor);
        }
        return;
    }
    if (drawing_ && part == kTops && !knows_beams_) {
        beams_.find(walls_);
        knows_beams_ = true;
    }
    for (int column = 0; column < width; column++) {
        const Walls::Tile& tile = walls_.tile(column, row);
        if (!counts(column)) continue;
        // A little of these can be seen beside a gap in the middle of the picture.
        if (walls_.below() && part == kPlain && tile.kind == Walls::kLow && !tile.way) {
            if (ends(column + 1, row)) add_low_side(column, row, kEast);
            if (ends(column - 1, row)) add_low_side(column, row, kWest);
        }
        if (ways && tile.kind == Walls::kHigh && ends(column, row + 1)) add_side(column, row, kSouth, tile.height);
    }
    for (int column = 0; column < width && !tops && row % kPartRows == 0; column++) {
        if (counts(column) && walls_.kind(column, row) == Walls::kHigh && has_face(column, row) && (!storey || walls_.tile(column, row).ledge || ends_ledge(column, row))) add_faces(column, row, rows, true);
    }
    for (int column = 0; column < width; column++) {
        const Walls::Tile& tile = walls_.tile(column, row);
        if (!counts(column) || tile.kind != Walls::kHigh) continue;
        if (storey) {
            // What is above is the upper storey's.
            const bool ledge = tile.ledge || ends_ledge(column, row);
            if (!tops && ledge && has_face(column, row)) add_faces(column, row, rows, false);
            else if (part == kLowerPart && !ledge) add_sheers(column, row, kLowerFloor);
            continue;
        }
        if (!tops && has_face(column, row)) add_faces(column, row, rows, false);
        else if (tops && !has_face(column, row) && !beams_.covers(column, row)) add_top(column, row);
    }
    for (int column = 0; column < width && part == kTops; column++) {
        if (counts(column)) add_beam(column, row);
    }
    // What their stones have on the tops lies over those.
    const bool crowns = has_stones_ && part == kTops && !storey;
    if (crowns && !knows_ridges_) {
        if (!walls_.is_cliff() && !courses_->is_rock(WallPart::kUpper)) ridges_.find(walls_, kind_);
        knows_ridges_ = true;
    }
    for (int column = 0; column < width && crowns; column++) {
        if (counts(column) && walls_.kind(column, row) == Walls::kHigh && has_face(column, row)) add_crowns(column, row);
    }
    if (crowns && ((row + 1) % kPartRows == 0 || row + 1 == walls_.height())) add_ridges(row / kPartRows * kPartRows, row);
    const bool first = part == kLowerPart || (part == kPlain && !lower), again = part == kBetween || part == kOver;
    for (int column = 0; column < width && (first || again); column++) {
        const Walls::Tile& tile = walls_.tile(column, row);
        if (!counts(column) || tile.kind != Walls::kLow || tile.way || add_steps(column, row, false)) continue;
        if (again && tile.depth == Walls::kLowRows && lies_behind(column, row)) continue;  // its top is there already
        add_low(column, row);
        add_low_edge(column, row, -1);
        add_low_edge(column, row, 1);
    }
    if (first || tops) add_low_tops(row, ways);
}

// Those of low walls and their outer sides. They go over whoever stands behind them, but a high wall that goes on south of one leans over its
// end, so there they come before the faces of that.
void WallFaces::add_low_tops(int row, bool ways) {
    const int width = walls_.width();
    const auto is_here = [&](int column) {
        const Walls::Tile& tile = walls_.tile(column, row);
        return (*only_)[static_cast<size_t>(row * width + column)] && tile.kind == Walls::kLow && !tile.way && (ways || lies_behind(column, row) != tops_) &&
               !(walls_.is_storey() && walls_.goes_under(column, row));
    };
    for (int column = 0; column < width; column++) {
        if (is_here(column) && walls_.tile(column, row).depth == Walls::kLowRows && is_level(column, row)) add_top(column, row);
    }
    // What their stones have on the tops lies over those.
    for (int column = 0; column < width && has_stones_; column++) {
        if (is_here(column) && walls_.tile(column, row).depth == Walls::kLowRows) add_steps(column, row, true);
    }
    for (int column = 0; column < width; column++) {
        if (is_here(column) && ends(column, row + 1)) add_side(column, row, kSouth, Walls::kLowRise);
    }
}

void WallFaces::stand_in_stone() {
    in_stone_ = true;
    if (!walls_.is_storey() && WallMass::lies_deep(walls_)) fill_ = std::make_unique<WallFill>(walls_, find_upper_runs(walls_));
}

// So it is with those outer sides of high walls that stand beside the slabs of that stone (back_walls).
bool WallFaces::is_backed(int column, int row, Side way) {
    if (!in_stone_) return false;
    const auto place = [&](int at, int line) { return static_cast<size_t>(line * walls_.width() + at); };
    if (backed_.empty()) {
        backed_.resize(place(0, walls_.height()));
        for (const WallMass::Back& back : WallMass(walls_).backs(find_upper_runs(walls_))) {
            for (int line = back.first; line <= back.last; line++) backed_[place(back.column, line)] |= static_cast<uint8_t>(1 << (back.east ? kEast : kWest));
        }
    }
    return backed_[place(column, row)] >> way & 1;
}

// Those of high walls, and of the low ones of a way, which lies behind the wall of the room south of it.
void WallFaces::add_sides(int row) {
    for (int column = 0; column < walls_.width(); column++) {
        const Walls::Tile& tile = walls_.tile(column, row);
        const bool high = tile.kind == Walls::kHigh && !walls_.is_storey(), way = tile.kind == Walls::kLow && tile.way;
        if (!(*only_)[static_cast<size_t>(row * walls_.width() + column)] || (!high && !way)) continue;
        const double rise = high ? tile.height : Walls::kLowRise;
        if (ends(column + 1, row) && !is_filled(column + 1, row) && !(high && is_backed(column, row, kEast))) add_side(column, row, kEast, rise);
        if (ends(column - 1, row) && !is_filled(column - 1, row) && !(high && is_backed(column, row, kWest))) add_side(column, row, kWest, rise);
        // Where it ends on solid stone one sees its own stones there, and they come with that (close_walls in wall_mass.h).
        if (high && ends(column, row + 1) && (!in_stone_ || tile.sunk)) add_side(column, row, kSouth, rise);
        if (way) add_top(column, row);
    }
}

// --- Floors and low walls --------------------------------------------------------------------------------------------

void WallFaces::add_floors(int row, Part part, const std::vector<uint8_t>& only) {
    const int width = walls_.width();
    const Walls* const below = walls_.below();
    const auto is_floor = [&](int column) { return only[static_cast<size_t>(row * width + column)] && walls_.kind(column, row) == Walls::kOpen &&
                                           (!walls_.tile(column, row).pit || walls_.tile(column, row).shaft); };
    const auto open = [&](int column, int down) { return walls_.point(column, row + down).open; };
    for (int column = 0; column < width; column++) {
        if (!is_floor(column)) continue;
        if (part == kPlain && is_ledge(column, row)) {
            if (!slopes(column, row)) add_top(column, row);
            continue;
        }
        if (walls_.tile(column, row).shaft) {
            int stop = column + 1;
            while (stop < width && is_floor(stop) && walls_.tile(stop, row).shaft && walls_.tile(stop, row).hole == walls_.tile(column, row).hole) stop++;
            if (part == kLowerPart && walls_.tile(column, row).hole) add_dark(column, stop, row);
            column = stop - 1;
            continue;
        }
        if (part == kPlain && walls_.tile(column, row).ragged) add_ragged(column, row);
        // What the picture has over a low wall belongs to a door in it.
        if (part == kPlain && below && below->kind(column, row) == Walls::kLow) continue;
        if (part == kPlain && below && !drops(column, row)) add_sheers(column, row, -kSlab);
        // Evenly lit floor goes into long strips.
        const float here = open(column, 0);
        const auto is_even = [&](int point) { return open(point, 0) == here && open(point, 1) == here; };
        int stop = column + 1;
        if (!below && is_even(column) && is_even(stop)) {
            while (stop < width && is_floor(stop) && is_even(stop + 1)) stop++;
        }
        add_floor(column, stop, row);
        column = stop - 1;
    }
    // Lumps reach over the ground of the next row, so they come after that.
    for (int column = 0; column < width && part == kPlain && has_bricks() && has_lumps(kind_) && row > 0; column++) {
        if (only[static_cast<size_t>((row - 1) * width + column)] && walls_.kind(column, row - 1) == Walls::kOpen && is_ledge(column, row - 1) && !slopes(column, row - 1)) add_boulder(column, row - 1);
    }
}

// Level floor from one tile to another.
void WallFaces::add_floor(int from, int to, int row) {
    Corner quad[4];
    for (int i = 0; i < 4; i++) {
        const int column = i % 2 ? to : from, line = row + i / 2;
        const double x = room_x(column), y = room_y(line);
        quad[i] = corner(x, y, walls_.base(), 0, 0, walls_.point(column, line).open, 1, x, y);
    }
    add(level_, quad);
}

// What one sees of the bottom of a pit, from one tile to another: nothing but the dark.
void WallFaces::add_dark(int from, int to, int row) {
    Corner quad[4];
    for (int i = 0; i < 4; i++) quad[i] = corner(room_x(i % 2 ? to : from), room_y(row + i / 2), -Walls::kShaft, 0, 0, 0, 1, kRoof + kPit, WallStones::side(0).y);
    add(level_, quad);
}

// The ragged edge of a floor is as thick as its slabs: its picture lies there three times, one below the other.
void WallFaces::add_ragged(int column, int row) {
    for (const double z : {-3.2, -1.6}) {
        Corner quad[4];
        for (int i = 0; i < 4; i++) {
            const double x = room_x(column + i % 2), y = room_y(row + i / 2);
            quad[i] = corner(x, y, z, 0, 0, 0.7 + z * 0.1, 0.6 + z * 0.1, x, y);
        }
        add(under_, quad);
    }
}

void WallFaces::add_low(int column, int row) {
    double z[4];
    for (int i = 0; i < 4; i++) z[i] = low_rise(column + i % 2, row + i / 2);
    const double across = ((z[0] + z[2]) - (z[1] + z[3])) / (2 * kTile), down = ((z[0] + z[1]) - (z[2] + z[3])) / (2 * kTile);
    const double length = std::sqrt(across * across + down * down + 1);
    Corner quad[4];
    for (int i = 0; i < 4; i++) {
        // Its level part ends with the top on it, which is cut back.
        const int side = i % 2 ? 1 : -1;
        const double x = room_x(column + i % 2) - (ends(column + side, row) ? side * kCut : 0);
        const double y = room_y(row + i / 2) - (i / 2 && ends(column, row + 1) ? kCut : 0);
        quad[i] = corner(x, y, walls_.base() + z[i], across / length, down / length, 0.62 + 0.38 * z[i] / Walls::kLowRise, 1, x, y);
    }
    add(steep_, quad);
}

// Between a low wall and the face of a high one beside it, which leans back.
void WallFaces::add_low_edge(int column, int row, int side) {
    if (walls_.kind(column + side, row) != Walls::kHigh) return;
    const int edge = column + (side > 0);
    Corner quad[4];
    for (int i = 0; i < 4; i++) {
        const int down = i / 2;
        const bool far = i % 2 == (side > 0);
        const double z = low_rise(edge, row + down), aside = far ? leaning(column + side, row, z) : 0;
        // It meets the edge of the low wall over the corner.
        const bool meets = far && walls_.kind(column + side, row + (down ? 1 : -1)) == Walls::kLow;
        const double more = meets ? (low_rise(edge + side, row + down) - z) * aside / kTile : 0;
        const double x = room_x(edge) + side * aside, y = room_y(row + down) - (down && ends(column, row + 1) ? kCut : 0);
        quad[i] = corner(x, y, walls_.base() + z + more, 0, 0, 0.62 + 0.38 * z / Walls::kLowRise, 1, x, y);
    }
    add(steep_, quad);
}

// --- Faces -----------------------------------------------------------------------------------------------------------

// Whether this tile shows a straight piece of the wall whose floor is `depth` + 1 tiles away in this direction.
bool WallFaces::is_straight(int column, int row, int across, int down, int depth) const {
    const Walls::Tile& tile = walls_.tile(column, row);
    if (!tile.inner || (walls_.is_storey() && !tile.painted)) return false;
    bool found = false;
    const int far = depth + 1;
    for (int b = -far; b <= far; b++) {
        for (int a = -far; a <= far; a++) {
            if (!walls_.has(column + a, row + b) || walls_.tile(column + a, row + b).firm) continue;
            if (a * across + b * down != far) return false;
            if (std::abs(a * down) + std::abs(b * across) < far) found = true;
        }
    }
    return found;
}

// How far along a wall its picture is taken from, so that corners have straight courses too. Where a short wall has none in this row,
// the next one below it has to do. The upper half of a tall wall is in another picture.
int WallFaces::find_picture(int column, int row, int across, int down, int& depth) const {
    constexpr int kSteps = 12;
    const int side_x = down ? 1 : 0, side_y = across ? 1 : 0, last = depth >= Walls::kDeep ? Walls::kDeep : 0;
    for (int deep = depth; deep >= last; deep--) {
        for (int step = 0; step <= kSteps; step++) {
            for (const int side : {1, -1}) {
                // The pattern repeats every two tiles. In a short wall any piece has to do.
                const int far = side * (step <= kSteps / 2 ? step * 2 : (step - kSteps / 2 - 1) * 2 + 1);
                if (!is_straight(column - across * deep + side_x * far, row - down * deep + side_y * far, across, down, deep)) continue;
                depth = deep;
                return far;
            }
        }
    }
    return 0;
}

// Whether the wall ends near there, at a corner that stands out.
bool WallFaces::ends_near(int column, int row, Side way) const {
    for (int step = -Walls::kDeep; step <= Walls::kDeep; step++) {
        if (walls_.kind(way == kSouth ? column + step : column, way == kSouth ? row : row + step) == Walls::kOpen) return true;
    }
    return false;
}

// In a house a corner and a short wall take what they do not have themselves from the nearest wall that looks the same way, but nothing that stands
// before that.
WallFaces::Piece WallFaces::find_piece(int column, int row, Side way, int deep) const {
    const int across = way == kEast ? 1 : way == kWest ? -1 : 0, down = way == kSouth ? 1 : 0;
    const WallMark::Side side = way == kSouth ? WallMark::kNorth : way == kEast ? WallMark::kWest : WallMark::kEast;
    const WallDrawing::Place own{column - across * deep, row - down * deep};
    WallDrawing::Place at = own;
    Piece piece;
    piece.row = deep;
    const auto is_own = [&] { return is_straight(own.column, own.row, across, down, deep) && !(drawing_->is_corner(own) && ends_near(column, row, way)); };
    if (drawing_ && (is_own() || drawing_->find(side, deep, at))) {
        piece.across = (at.column - own.column) * kTile;
        piece.down = (at.row - own.row) * kTile;
        const bool is_drawn = drawing_->has(side, deep, at);
        piece.before = is_drawn && drawing_->has(side, deep - 1, {at.column + across, at.row + down});
        piece.behind = is_drawn && drawing_->has(side, deep + 1, {at.column - across, at.row - down});
        return piece;
    }
    (way == kSouth ? piece.across : piece.down) = find_picture(column, row, across, down, piece.row) * kTile;
    return piece;
}

// Beside a ledge, whose face leans back, the edge of the upper floor is upright. This is the side that shows between them.
void WallFaces::add_end(int column, int row, Side way, int side) {
    const bool south = way == kSouth, is_slope = walls_.slopes(column, row);
    if (is_slope) return add_cheek(column, row, way, side);
    constexpr double kBack = Walls::kLean + kBevel;
    const double x = room_x(south ? column + (side > 0) : column + (way == kEast)), y = room_y(row + south);
    const WallStones::Spot stones = WallStones::side(south ? row : column);
    const double u = stones.x - (south ? room_y(row) : room_x(column)) + kRoof + (is_over_pit(column, row) ? kPit : 0);
    const double inner = south ? y - kBack : x + (way == kEast ? -kBack : kBack), across = south ? -side : 0, down = south ? 0 : 1;
    const Corner edge = corner(x, y, 0, across, down, 0.55, 1, (south ? y : x) + u, stones.y);
    const Corner away = corner(south ? x : inner, south ? inner : y, 0, across, down, 0.45, 1, inner + u, stones.y);
    const Corner foot = corner(x, y, kLowerFloor, across, down, 0.30, 1, (south ? y : x) + u, stones.y + kFloorHeight);
    if (south ? side < 0 : way == kEast) add(steep_, {away, edge, foot, foot});
    else add(steep_, {edge, away, foot, foot});
}

// Beside a door the wall stands upright, so there one sees the side of what the rock beside it slopes away from.
void WallFaces::add_cheek(int column, int row, Side way, int side) {
    constexpr double kBack = Walls::kDeep * kTile, kEdge = Walls::kLean + kBevel;
    const bool south = way == kSouth, ledge = !is_upright(column + (south ? side : 0), row + (south ? 0 : side));
    const double x = room_x(south ? column + (side > 0) : column + (way == kEast)), y = room_y(row + south), before = ledge ? kEdge : 0;
    const WallStones::Spot colour = WallStones::colour(WallStones::kOfSides);
    const Brick::Place on = Brick{}.at(0.5, 0.5);
    const double u = colour.x + on.u + static_cast<double>(kRoof + WallCourses::kPlain), v = colour.y + on.v, into = south ? -1 : way == kEast ? -1 : 1, across = south ? -side : 0, down = south ? 0 : 1;
    const auto at = [&](double back, double z, double open) { return corner(south ? x : x + into * back, south ? y + into * back : y, z, across, down, open, WallCourses::kLeastOfBricks, u, v); };
    const Corner foot = at(0, kLowerFloor, 0.2), edge = at(before, 0, 0.6), away = at(kBack, 0, 0.5);
    if (south ? side < 0 : way == kEast) add(steep_, {away, edge, foot, foot});
    else add(steep_, {edge, away, foot, foot});
}

// How high the face of a wall is on one tile. A ledge has a broken edge, but not beside stairs.
double WallFaces::height_of(int column, int row, Side way) const {
    const int across = way == kEast ? 1 : way == kWest ? -1 : 0;
    if (!walls_.is_storey()) return walls_.tile(column, row).height;
    return walls_.high() - (walls_.slopes(column, row) || (across && meets_stairs(column + across, row)) ? 0 : kBevel);
}

// The face of a high wall on one tile, from its foot to its top.
void WallFaces::add_face(int column, int row, const Face& face, Rows rows) {
    const Side way = face.way;
    const int across = way == kEast ? 1 : way == kWest ? -1 : 0, down = way == kSouth ? 1 : 0;
    const bool storey = walls_.is_storey();
    // How far it leans, and how far that does which it meets at a corner
    const bool is_slope = walls_.slopes(column, row);
    const double lean = is_slope ? Walls::kDeep : across ? walls_.lean_aside() : walls_.lean(), other = is_slope ? Walls::kDeep : across ? walls_.lean() : walls_.lean_aside();
    const double leans = across && meets_stairs(column + across, row) ? 0 : 1;
    const double high = height_of(column, row, way), deeper = kTile * lean;
    const double steep = high / std::sqrt(high * high + deeper * deeper), pit = is_over_pit(column, row) ? kPit : 0;
    if (storey && leans > 0) {
        for (const int side : {-1, 1}) {
            if (across && side > 0) break;
            const int beside = column + (down ? side : 0), behind = row + (down ? 0 : side);
            if (is_upright(beside, behind) || (is_slope && walls_.kind(beside, behind) == Walls::kHigh && !walls_.slopes(beside, behind)) ||
                (across && meets_stairs(column + across, row - 1))) add_end(column, row, way, side);
        }
    }
    if (has_stones_) {
        add_stones(column, row, face, rows);
        return;
    }
    // It ends with the wall's top, which is cut back. A ledge has the upper floor over its end.
    constexpr double kPart = kCut / kTile;
    const double first = !storey && ends(column - down, row - (across != 0)) ? kPart : 0;
    const double last = !storey && ends(column + down, row + (across != 0)) ? 1 - kPart : 1;
    const auto place_of = [&](const Stop& end, double up) {
        const double at = end.foot + end.way * up * other;
        return end.outer ? std::clamp(at, first, last) : end.way ? at : std::clamp(at, first, last);
    };
    Piece below, piece = find_piece(column, row, way, rows.first), above;
    for (int deep = rows.first; deep < rows.last; deep++) {
        // What is next to it in the picture may not be what is next to it on the wall, and no pixel may be mixed with that. The two halves
        // of a tall wall are in two pictures.
        const bool highest = deep + 1 == rows.last;
        if (!highest) above = find_piece(column, row, way, deep + 1);
        const bool follows = deep > rows.first ? below.is_under(piece) : deep == 0, goes_on = !highest && piece.is_under(above);
        const double start = piece.row + (follows ? 0 : kInside), stop = piece.row + (goes_on ? 1 : 1 - kInside);
        // It is cut where the edge of an outer corner leaves the tile.
        const double lower = walls_.part_of(deep), upper = walls_.part_of(deep + 1), leaves = 1 / other;
        const bool cut = (face.from.outer || face.to.outer) && leaves > lower + 0.01 && leaves < upper - 0.01;
        const double stops[] = {lower, cut ? leaves : upper, upper};
        for (int part = 0; part < (cut ? 2 : 1); part++) {
            Corner quad[4];
            for (int i = 0; i < 4; i++) {
                const double up = stops[part + (i < 2)], back = up * lean, line = start + (stop - start) * (up - lower) / (upper - lower);
                const double along = place_of(i % 2 ? face.to : face.from, up);
                const double open = 0.50 + 0.50 * std::sqrt(up), z = walls_.base() + high * up;
                if (way == kSouth) {
                    const double x = room_x(column + along), y = room_y(row + 1 - back);
                    quad[i] = corner(x, y, z, 0, steep, open, 1, x + piece.across + pit, room_y(row + 1 - line) + piece.down);
                } else {
                    const double x = room_x(across > 0 ? column + 1 - back * leans : column + back * leans), y = room_y(row + along);
                    quad[i] = corner(x, y, z, across * steep, 0, open, 1, room_x(across > 0 ? column + 1 - line : column + line) + piece.across + pit,
                                     y + piece.down);
                }
            }
            add(steep_, quad);
        }
        below = piece;
        piece = above;
    }
}

// Those that a tile of a wall has: one, or two at a corner.
WallFaces::Faces WallFaces::find_faces(int column, int row) const {
    const bool south = walls_.lies(column, row + 1), east = walls_.lies(column + 1, row), west = walls_.lies(column - 1, row);
    constexpr Stop kStart{0}, kStop{1};
    if (south) {
        // The one that looks to the side leans further than a tile, so the next tile ends there too.
        const auto turns = [&](int side) {
            const auto is_corner = [&](int at) { return walls_.lies(at + side, row) && !meets_stairs(at + side, row); };
            const int next = column + side;
            return is_corner(column) ? 1 : walls_.kind(next, row) == Walls::kHigh && walls_.lies(next, row + 1) && is_corner(next) ? 2 : 0;
        };
        const int before = turns(-1), after = turns(1);
        const Face first{kSouth, before ? Stop{1.0 - before, 1, true} : kStart, after ? Stop{static_cast<double>(after), -1, true} : kStop};
        if (east && !west) return {{first, {kEast, kStart, {1, -1, true}}}, 2};
        if (west && !east) return {{first, {kWest, kStart, {1, -1, true}}}, 2};
        return {{first, first}, 1};
    }
    if (east || west) {
        const Face only{east ? kEast : kWest, kStart, kStop};
        return {{only, only}, 1};
    }
    if (walls_.lies(column + 1, row + 1)) return {{{kSouth, {1, -1}, kStop}, {kEast, {1, -1}, kStop}}, 2};
    if (walls_.lies(column - 1, row + 1)) return {{{kSouth, kStart, {0, 1}}, {kWest, {1, -1}, kStop}}, 2};
    return {{{kSouth, kStart, kStop}, {kSouth, kStart, kStop}}, 0};
}

// At a corner that stands out the wall at the side goes on behind the other one. An earlier row has added all of it, but where a part begins with that corner only its end is left, and
// that would lie over the other wall.
void WallFaces::add_faces(int column, int row, Rows rows, bool behind) {
    const Faces faces = find_faces(column, row);
    for (int i = 0; i < faces.count; i++) {
        if ((row % kPartRows == 0 && faces.each[i].way != kSouth && faces.each[i].to.outer) != behind) continue;
        const int across = faces.each[i].way == kEast ? 1 : faces.each[i].way == kWest ? -1 : 0;
        // The boulders of a flight of stairs lie on the slope beside them.
        if (across && walls_.slopes(column, row) && walls_.tile(column + across, row).steps) continue;
        add_face(column, row, faces.each[i], rows);
    }
}

// A side of the upper floor that has no picture, from its edge down. That of a pit is a picture of stones, which ends in the dark.
void WallFaces::add_sheer(int column, int row, Side way, double low, bool pit, bool hidden) {
    constexpr double kCourse = 7.5;
    const bool south = way == kSouth || way == kNorth, turned = way == kEast || way == kNorth, bricks = !pit && has_bricks();
    const int along = south ? column : row, courses = bricks ? std::max(static_cast<int>(std::lround(-low / kCourse)), 1) : 1;
    const WallStones::Spot stones = bricks ? WallStones::colour(WallStones::kOfSides) : WallStones::side(along);
    const double u = static_cast<double>(stones.x) + kRoof + (pit ? kPit : 0) + (bricks ? WallCourses::kPlain : 0);
    for (int course = 0; course < courses; course++) {
        const Brick brick = half_a_brick(along, course, way * 13 + (south ? row : column));
        Corner quad[4];
        for (int i = 0; i < 4; i++) {
            const double z = low * (course + i / 2) / courses, open = std::max(1 + z / 40, 0.3) * (hidden ? 0.6 : 1);
            const int side = turned && walls_.is_around() ? 1 - i % 2 : i % 2;  // Seen from before it all of them go around their corners the same way.
            const double x = room_x(way == kEast ? column + 1 : way == kWest ? column : column + side), y = room_y(way == kSouth ? row + 1 : way == kNorth ? row : row + side);
            const Brick::Place on = bricks ? brick.at(i % 2, i / 2) : Brick::Place{static_cast<double>(i % 2 * kTile), -z};
            quad[i] = corner(x, y, z, way == kEast ? 1 : way == kWest ? -1 : 0, way == kSouth ? 1 : way == kNorth ? -1 : 0, open, bricks ? brick.lit : 1, u + on.u, stones.y + on.v);
        }
        add(walls_.is_storey() ? steep_ : under_, quad);
    }
}

// All of them that this tile has, over the lower floor or over a pit.
void WallFaces::add_sheers(int column, int row, double low) {
    const bool storey = walls_.is_storey();
    const Walls& lower = storey ? walls_ : *walls_.below();
    for (const Side way : {kWest, kEast, kSouth, kNorth}) {
        if (way == kNorth && !walls_.is_around()) continue;
        const int x = column + (way == kEast) - (way == kWest), y = row + (way == kSouth) - (way == kNorth);
        const Walls::Tile& beside = lower.tile(x, y);
        if (!lower.lies(x, y) || (beside.beneath && !storey) || ((way == kSouth || way == kNorth) && beside.steps)) continue;
        if (beside.shaft) {
            if (storey && beside.hole) add_sheer(column, row, way, -Walls::kShaft, true, false);
            continue;
        }
        if (storey && walls_.is_around()) continue;
        // Where all below is solid, the lower storey has the whole side, also below the upper floor.
        if (storey || beside.pit || lower.tile(column, row).beneath) add_sheer(column, row, way, low, false, beside.beneath != Walls::kNotBeneath);
    }
}

}  // namespace beyond
