// Walls that are built of stones (wall_courses.h): where the straight pieces are that they need, and which tile adds what of them.
#include <algorithm>
#include <cmath>

#include "view/wall_faces.h"

namespace beyond {

namespace {
constexpr double kCut = Walls::kCut;
constexpr double kPast = 64;     // pixels. A stone at the end of a wall may reach that far over its last tile
constexpr int kRising = Walls::kLowRows - 1;  // so many rows of a low wall rise, a course in each
}  // namespace

// --- High walls ------------------------------------------------------------------------------------------------------

// The face of the tile beside this one along the wall, if that goes on from this one.
bool WallFaces::find_next(int column, int row, Side way, int step, Face& face) const {
    const int next_column = column + (way == kSouth ? step : 0), next_row = row + (way == kSouth ? 0 : step);
    if (walls_.kind(next_column, next_row) != Walls::kHigh || height_of(next_column, next_row, way) != height_of(column, row, way) || walls_.slopes(next_column, next_row) != walls_.slopes(column, row)) return false;
    if (walls_.is_storey() && !walls_.tile(next_column, next_row).ledge && !ends_ledge(next_column, next_row)) return false;
    const Faces faces = find_faces(next_column, next_row);
    for (int i = 0; i < faces.count; i++) {
        if (faces.each[i].way != way) continue;
        face = faces.each[i];
        return true;
    }
    return false;
}

// All of the straight wall that this tile belongs to.
const WallFaces::Run& WallFaces::run_of(int column, int row, const Face& face, Rows rows) {
    const bool south = face.way == kSouth;
    const int along = south ? column : row;
    const double line = south ? room_y(row + 1) : room_x(face.way == kEast ? column + 1 : column), high = height_of(column, row, face.way);
    Run& run = runs_[static_cast<size_t>(face.way * walls_.width() + (south ? 0 : column))];
    if (along >= run.first && along <= run.last && run.wall.line == line && run.wall.deep == rows.first && run.wall.high == high) return run;
    // A corner that stands out may lie in the next tile.
    Stop first = face.from, last = face.to;
    run.first = run.last = along;
    Face next = face;
    while (first.way == 0 || (first.outer && first.foot < 0)) {
        if (!find_next(south ? run.first : column, south ? row : run.first, face.way, -1, next)) break;
        run.first--;
        first = next.from;
    }
    while (last.way == 0 || (last.outer && last.foot > 1)) {
        if (!find_next(south ? run.last : column, south ? row : run.last, face.way, 1, next)) break;
        run.last++;
        last = next.to;
    }
    // It ends with the wall's top, which is cut back.
    constexpr double kPart = kCut / kTile;
    const bool cut_first = !walls_.is_storey() && first.way == 0 && (south ? ends(run.first - 1, row) : ends(column, run.first - 1));
    const bool cut_last = !walls_.is_storey() && last.way == 0 && (south ? ends(run.last + 1, row) : ends(column, run.last + 1));
    const auto place = [&](int tile, double more) { return south ? room_x(tile + more) : room_y(tile + more); };
    const auto end_of = [](const Stop& stop) {
        return WallCourses::End{stop.way == 0 ? WallCourses::End::kUpright : stop.outer ? WallCourses::End::kOuter : WallCourses::End::kInner};
    };
    WallCourses::Run& wall = run.wall;
    wall = {};
    wall.cliff = walls_.is_cliff();
    wall.way = south ? WallCourses::kSouth : face.way == kEast ? WallCourses::kEast : WallCourses::kWest;
    wall.part = storey_ == CellGrid::kLower ? WallPart::kLower : WallPart::kUpper;
    wall.line = line;
    wall.from = place(run.first, first.foot + (cut_first ? kPart : 0));
    wall.to = place(run.last, last.foot - (cut_last ? kPart : 0));
    wall.first = end_of(first);
    wall.last = end_of(last);
    wall.last.cut = cut_last;
    wall.base = walls_.base();
    wall.high = high;
    const bool is_slope = walls_.slopes(column, row), leans = south || !meets_stairs(column + (face.way == kEast ? 1 : -1), row) || !walls_.is_storey();
    wall.lean = !leans ? 0 : kTile * (is_slope ? Walls::kDeep : south ? walls_.lean() : walls_.lean_aside());
    wall.other = kTile * (is_slope ? Walls::kDeep : south ? walls_.lean_aside() : walls_.lean());
    if (is_slope) wall.own = &bank_style();
    wall.far = walls_.is_storey() || rows.last < walls_.depth() ? 0 : Walls::kReach * kTile - kCut;
    wall.lower = walls_.part_of(rows.first);
    wall.upper = walls_.part_of(rows.last);
    wall.deep = rows.first;
    wall.storey = storey_;
    return run;
}

// The tiles of a wall around this one that are added at once, from the first to the last along it.
WallFaces::Stretch WallFaces::stretch_of(const Run& run, int column, int row, bool south) const {
    const int along = south ? column : row;
    // Some of them fade into a pit, and over a door at the side lies its beam instead of the top's stones.
    const auto sort_of = [&](int at) {
        const int x = south ? at : column, y = south ? row : at;
        return tops_ ? !south && has_beam(x, y) : is_over_pit(x, y);
    };
    const bool sort = sort_of(along);
    const auto goes_on = [&](int at) {
        return at >= run.first && at <= run.last && (*only_)[static_cast<size_t>((south ? row : at) * walls_.width() + (south ? at : column))] && sort_of(at) == sort &&
            (south || at / kPartRows == row / kPartRows);
    };
    Stretch stretch{!goes_on(along - 1), !goes_on(along + 1), along, along};
    while (goes_on(stretch.first - 1)) stretch.first--;
    while (goes_on(stretch.last + 1)) stretch.last++;
    return stretch;
}

// The first tile of a wall adds all of it, because what lies further to the south comes before it.
void WallFaces::add_stones(int column, int row, const Face& face, Rows rows) {
    const bool south = face.way == kSouth;
    const Run& run = run_of(column, row, face, rows);
    const Stretch stretch = stretch_of(run, column, row, south);
    if (!stretch.starts) return;
    WallCourses::Run wall = run.wall;
    wall.more = is_over_pit(column, row) ? kPit : 0;
    const auto place = [&](int tile) { return south ? room_x(tile) : room_y(tile); };
    const double from = place(stretch.first) - (stretch.first == run.first ? kPast : 0), to = place(stretch.last + 1) + (stretch.last == run.last ? kPast : 0);
    courses_->add_all(wall, from, to, steep_);
    courses_->add_cracks(wall, place(stretch.first), place(stretch.last + 1), steep_);
    // A low wall covers the lower part of its end.
    const bool covered = walls_.kind(column + (face.way == kEast ? 1 : -1), run.last) == Walls::kLow;
    if (!south && stretch.last == run.last && wall.last.cut) courses_->add_profile(wall, covered ? Walls::kLowRise - 2.4 : 0, steep_);
}

// Whether the beam of a door lies there instead of the stones on the wall's top.
bool WallFaces::has_beam(int column, int row) const { return walls_.tile(column, row).door && !walls_.tile(column, row).deep_door; }

// What the stones of a wall have on its top. The last tile adds it, over all the tops.
void WallFaces::add_crowns(int column, int row) {
    const Rows rows{walls_.is_lower() ? Walls::kDeep : 0, walls_.depth()};
    const Faces faces = find_faces(column, row);
    for (int i = 0; i < faces.count; i++) {
        const bool south = faces.each[i].way == kSouth;
        const Run& run = run_of(column, row, faces.each[i], rows);
        const Stretch stretch = stretch_of(run, column, row, south);
        if (!stretch.stops || (!south && has_beam(column, row))) continue;
        const auto place = [&](int tile) { return south ? room_x(tile) : room_y(tile); };
        // Beside a beam they end.
        WallCourses::Run wall = run.wall;
        int first = stretch.first, last = stretch.last;
        while (!south && first > run.first && !has_beam(column, first - 1)) first--;
        while (!south && last < run.last && !has_beam(column, last + 1)) last++;
        if (!south && first > run.first) wall.from = place(first), wall.first = {};
        if (!south && last < run.last) wall.to = place(last + 1), wall.last = {};
        const double from = place(stretch.first) - (stretch.first == run.first ? kPast : 0), to = place(stretch.last + 1) + (stretch.last == run.last ? kPast : 0);
        add_crown(wall, column, row, from, to);
    }
}

// The crown of a wall between two places along it. Before a ridge it has no pale edge.
void WallFaces::add_crown(const WallCourses::Run& wall, int column, int row, double from, double to) {
    const bool south = wall.way == WallCourses::kSouth;
    const int behind = (south ? row - 2 : column + (wall.way == WallCourses::kEast ? -2 : 2)) * WallRidges::kPieces + 1;
    const double origin = south ? walls_.x() : walls_.y();
    // Around a corner that stands out it is like where the crown of the other wall ends.
    constexpr double kFar = Walls::kReach * kTile - Walls::kCut, kWithin = 1;
    const double first = wall.first.kind == WallCourses::End::kOuter ? wall.from + kFar + kWithin : -HUGE_VAL, last = wall.last.kind == WallCourses::End::kOuter ? wall.to - kFar - kWithin : HUGE_VAL;
    const auto line = [&](int piece) { return origin + WallRidges::line_of(piece); };
    const auto meets = [&](int piece) {
        const int at = WallRidges::piece_at(std::max(std::min((line(piece) + line(piece + 1)) / 2, last), first) - origin);
        return south ? ridges_.is_there(at, behind) : ridges_.is_there(behind, at);
    };
    WallCourses::Run part = wall;
    double start = from;
    for (int piece = WallRidges::piece_at(from - origin); start < to; piece++) {
        const double stop = std::min(line(piece + 1), to);
        part.meets = meets(piece);
        if (stop < to && meets(piece + 1) == part.meets) continue;
        courses_->add_top(part, start, stop, steep_);
        start = stop;
    }
}

// --- Low walls -------------------------------------------------------------------------------------------------------

// Low walls whose form is simple: their foot is a straight line, and their ends are upright or turn around a corner.
void WallFaces::find_steps() {
    knows_steps_ = true;
    step_of_.assign(static_cast<size_t>(walls_.width() * walls_.height()), 0);
    const auto rows_of = [&](int column, int row) {
        int rows = 0;
        while (walls_.kind(column, row + rows) == Walls::kLow && walls_.tile(column, row + rows).depth == rows + 1) rows++;
        return rows;
    };
    const auto is_foot = [&](int column, int row) {
        const Walls::Tile& tile = walls_.tile(column, row);
        return tile.kind == Walls::kLow && tile.depth == 1 && !tile.way && !tile.door && walls_.kind(column, row - 1) == Walls::kOpen;
    };
    for (int row = 1; row < walls_.height(); row++) {
        for (int column = 0; column < walls_.width(); column++) {
            if (!is_foot(column, row)) continue;
            Steps steps;
            steps.row = row;
            steps.first = steps.last = column;
            steps.rows = rows_of(column, row);
            while (is_foot(steps.last + 1, row) && rows_of(steps.last + 1, row) == steps.rows) steps.last++;
            column = steps.last;
            WallCourses::Run& wall = steps.wall;
            wall.way = WallCourses::kNorth;
            wall.part = WallPart::kLow;
            wall.line = room_y(row);
            wall.from = room_x(steps.first);
            wall.to = room_x(steps.last + 1);
            wall.base = walls_.base();
            wall.high = Walls::kLowRise;
            wall.lean = wall.other = kRising * kTile;
            wall.far = steps.rows == Walls::kLowRows ? Walls::kLowRows * kTile - kCut : 0;
            wall.storey = walls_.is_lower() ? CellGrid::kLower : CellGrid::kUpper;
            if (!find_side(steps, -1) || !find_side(steps, 1) || steps_.size() >= 255) continue;
            steps.crown = wall;
            for (int i = 0; i < steps.side_count; i++) steps.turns[i] = !ends_crown(steps, steps.sides[i].way);
            steps_.push_back(steps);
            for (int y = 0; y < steps.rows; y++) {
                for (int x = steps.first; x <= steps.last; x++) step_of_[static_cast<size_t>((row + y) * walls_.width() + x)] = static_cast<uint8_t>(steps_.size());
            }
        }
    }
}

// What a low wall has at its western or at its eastern end. False if that is too difficult.
bool WallFaces::find_side(Steps& steps, int side) const {
    const int own = side < 0 ? steps.first : steps.last, next = own + side, row = steps.row;
    WallCourses::End& end = side < 0 ? steps.wall.first : steps.wall.last;
    double& at = side < 0 ? steps.wall.from : steps.wall.to;
    const Walls::Tile& beside = walls_.tile(next, row);
    // The next one may end where this one begins, and then a high one comes from its second row on.
    const bool ends_there = beside.kind == Walls::kLow && beside.depth == Walls::kLowRows && walls_.kind(next, row + 1) == Walls::kHigh;
    if (beside.kind == Walls::kHigh || ends_there) {
        // The face of that wall leans back.
        end.slant = kTile * (walls_.slopes(next, row + ends_there) ? Walls::kDeep : walls_.lean_aside()) / (walls_.is_storey() ? walls_.high() : walls_.tile(next, row + ends_there).height);
        return true;
    }
    if (beside.kind == Walls::kLow) {
        end.goes_on = beside.depth == 1 && !beside.door && !beside.way;
        return end.goes_on || beside.door || beside.way;
    }
    if (beside.kind != Walls::kOpen) {
        if (ends(next, row)) at -= side * kCut;
        return true;
    }
    int rows = 0;
    while (rows < steps.rows && walls_.kind(next, row + rows) == Walls::kOpen) rows++;
    const Walls::Tile& after = walls_.tile(next, row + rows);
    if (rows + 1 == steps.rows && after.kind == Walls::kLow && after.depth == 1 && walls_.kind(own, row + steps.rows) == Walls::kHigh) rows++;
    if (rows < steps.rows) return false;
    // Its rows turn around the corner, and all of them need a place. Where they have none it just ends.
    const int turning = std::min(steps.rows, kRising) * (steps.wall.first.kind == WallCourses::End::kOuter ? 2 : 1);
    if (steps.last + 1 - steps.first < turning) return true;
    end.kind = WallCourses::End::kOuter;
    WallCourses::Run& flank = steps.sides[steps.side_count++];
    flank = steps.wall;
    flank.way = side < 0 ? WallCourses::kWest : WallCourses::kEast;
    flank.line = room_x(side < 0 ? steps.first : steps.last + 1);
    flank.from = room_y(row);
    flank.to = room_y(row + rows) - (ends(own, row + rows) ? kCut : 0);
    flank.first = {WallCourses::End::kOuter};
    flank.last = {};
    return true;
}

// Where a high wall goes on from its corner, that has its outer side further in than a low one would have. So the crown does not turn there, or its end
// would stand out beside that wall: it goes straight on to it.
bool WallFaces::ends_crown(Steps& steps, WallCourses::Way way) const {
    const int side = way == WallCourses::kEast ? 1 : -1, row = steps.row + steps.rows, corner = side > 0 ? steps.last : steps.first;
    int beside = corner;
    while (walls_.kind(beside, row) == Walls::kHigh) beside -= side;
    const double at = side > 0 ? room_x(beside + 1) + kCut : room_x(beside) - kCut;
    if (beside == corner || !ends(beside, row) || at <= steps.crown.from || at >= steps.crown.to) return false;
    (side > 0 ? steps.crown.to : steps.crown.from) = at;
    (side > 0 ? steps.crown.last : steps.crown.first) = {};
    return true;
}

// The dark below their first stones, some of which have sunk back
void WallFaces::add_bed(int row, double from, double to) {
    constexpr double kDeep = 5, kDark = 0.1, kLit = 0.4;
    const WallStones::Spot colour = WallStones::colour(WallStones::kOfSides);
    const Brick::Place joint = Brick{}.at(0, 0);
    const double u = colour.x + joint.u + static_cast<double>(kRoof + WallCourses::kPlain), v = colour.y + joint.v;
    Corner quad[4];
    for (int i = 0; i < 4; i++) quad[i] = corner(i % 2 ? to : from, room_y(row) + i / 2 * kDeep, walls_.base(), 0, 0, kDark, kLit, u, v);
    add(steep_, quad);
}

// What a tile of a low wall adds of its stones: the first one of a row adds the courses there, or later what lies on the wall's top. False if
// that has none.
bool WallFaces::add_steps(int column, int row, bool top) {
    if (!has_stones_) return false;
    if (!knows_steps_) find_steps();
    const int number = step_of_[static_cast<size_t>(row * walls_.width() + column)];
    if (!number) return false;
    const Steps& steps = steps_[static_cast<size_t>(number - 1)];
    const auto counts = [&](int at) {
        return at >= steps.first && at <= steps.last && (*only_)[static_cast<size_t>(row * walls_.width() + at)] && (!top || lies_behind(at, row) != tops_);
    };
    if (counts(column - 1)) return true;
    int last = column;
    while (counts(last + 1)) last++;
    if (!top && row == steps.row) add_bed(row, std::max(room_x(column), steps.wall.from), std::min(room_x(last + 1), steps.wall.to));
    const auto add_run = [&](const WallCourses::Run& run, double from, double to) {
        if (top) courses_->add_top(run, from, to, steep_);
        else if (row - steps.row < kRising) courses_->add_part(run, row - steps.row, kRising, from, to, steep_);
        // Where it ends the next wall may have one, which has nothing to lie on here.
        if (!top && row - steps.row == kRising - 1) courses_->add_cracks(run, std::max(from, run.from), std::min(to, run.to), steep_);
    };
    add_run(top ? steps.crown : steps.wall, column == steps.first ? steps.wall.from - kPast : room_x(column), last == steps.last ? steps.wall.to + kPast : room_x(last + 1));
    for (int i = 0; i < steps.side_count; i++) {
        const WallCourses::Run& side = steps.sides[i];
        if (side.way == WallCourses::kWest ? column != steps.first : last != steps.last) continue;
        // Beside a high wall that goes on there, its highest course ends with the outer side of this one.
        const bool cut = !steps.turns[i] && row - steps.row == kRising - 1;
        if (!top || steps.turns[i]) add_run(side, side.from - kPast, cut ? steps.wall.line + steps.wall.far : side.to + kPast);
    }
    return true;
}

}  // namespace beyond
