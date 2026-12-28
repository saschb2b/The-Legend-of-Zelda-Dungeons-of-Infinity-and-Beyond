#include "view/wall_cracks.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "draw/tiles.h"
#include "view/carvings.h"
#include "view/chance.h"
#include "view/room_cells.h"
#include "view/sheet.h"
#include "view/wall_courses.h"

namespace beyond {

namespace {

// --- Where they are --------------------------------------------------------------------------------------------------

// The sheet has one crack for every kind of dungeon, two by two tiles, which the game turns to all four walls. Beside it are three that
// were drawn for the southern, the western and the eastern one.
constexpr int kKindsTop = 4, kKindRows = 6, kRow = 4, kTurned = 94, kSouthern = 96, kWestern = 98, kEastern = 100, kRight = 102;

struct Found {
    WallCrack crack;
    bool at_foot = false;  // else it is the one further up on the wall
};

bool find_piece(uint32_t tile, Found& piece) {
    const int number = static_cast<int>(tile & kTileNumber), column = number % Sheet::kColumns, line = number / Sheet::kColumns - kKindsTop;
    if (column < kTurned || column >= kRight || line < 0 || line >= kFloorKinds * kKindRows || line % kKindRows < kRow) return false;
    const int across = column % 2, down = line % kKindRows - kRow;
    const bool mirrored = tile & kTileMirrored;
    WallCrack& crack = piece.crack;
    if (column < kSouthern) {
        crack.side = tile & kTileTurned ? (tile & kTileFlipped ? WallMark::kWest : WallMark::kEast) : tile & kTileFlipped ? WallMark::kSouth : WallMark::kNorth;
        crack.half = static_cast<uint8_t>(across);
        crack.backwards = mirrored;
        piece.at_foot = down == 1;
    } else if (column < kWestern) {
        crack.side = WallMark::kSouth;
        crack.half = static_cast<uint8_t>(across);
        piece.at_foot = down == 0;
    } else {
        const bool west = column < kEastern;
        crack.side = west ? WallMark::kWest : WallMark::kEast;
        crack.half = static_cast<uint8_t>(west ? 1 - down : down);
        crack.backwards = west;
        piece.at_foot = across == west;
    }
    return true;
}

}  // namespace

bool is_crack(uint32_t tile) {
    Found piece;
    return tile && find_piece(tile, piece);
}

std::vector<WallCrack> find_cracks(const RoomTiles& tiles) {
    std::vector<WallCrack> found;
    for (const int map : {RoomTiles::kDecorLower, RoomTiles::kDecor}) {
        for (int row = 0; row < tiles.rows; row++) {
            for (int column = 0; column < tiles.columns; column++) {
                const uint32_t tile = tiles.at(map, column, row);
                Found piece;
                if (!tile || !find_piece(tile, piece) || !piece.at_foot) continue;
                piece.crack.lower = map == RoomTiles::kDecorLower;
                piece.crack.column = column;
                piece.crack.row = row;
                found.push_back(piece.crack);
            }
        }
    }
    return found;
}

// --- Their form ------------------------------------------------------------------------------------------------------

namespace {

constexpr double kSize = 16, kDeep = 24;  // pixels of the drawing: a whole crack, and all of the wall

// Down from the upper end of a crack, as one looks at the wall
struct Point { double along, down, wide; };
struct Line { Point from, to; };
constexpr Line kLines[] = {
    {{8.3, 0.6, 0.4}, {10, 5.2, 1.4}},  {{10, 5.2, 1.4}, {9.6, 7.4, 2.4}},                                       // its stem
    {{9.4, 6.9, 1.9}, {6.2, 9.4, 1.5}}, {{6.2, 9.4, 1.5}, {1.8, 12.8, 1.5}},                                     // to the left
    {{9.7, 6.9, 1.9}, {12.8, 9.6, 1.5}}, {{12.8, 9.6, 1.5}, {14, 12.5, 1.4}},                                    // and to the right
    {{1.8, 12.8, 1.2}, {7.4, 12.6, 0.9}}, {{7.4, 12.6, 0.9}, {14, 12.4, 1.1}},                                   // between them
    {{2, 12.8, 1.3}, {3.3, 15.8, 0.4}}, {{10.4, 12.7, 1.3}, {10.7, 15.8, 0.4}}, {{6.4, 9.4, 1}, {3.6, 8, 0.3}},  // and out of them
};

// Stone breaks along crooked lines, and never twice in the same way.
std::vector<Line> break_lines(int seed) {
    std::vector<Line> lines;
    int number = 0;
    const auto any = [&]() { return chance(number++, seed, 71) * 2 - 1; };
    for (const Line& line : kLines) {
        const double along = line.to.along - line.from.along, down = line.to.down - line.from.down, part = 0.5 + any() * 0.15, aside = any() * 0.17;
        const Point middle{line.from.along + along * part - down * aside, line.from.down + down * part + along * aside, (line.from.wide + line.to.wide) * (0.5 + any() * 0.15)};
        lines.push_back({line.from, middle});
        lines.push_back({middle, line.to});
    }
    return lines;
}

}  // namespace

// What of a shape lies on one side of a line, across the wall or along it.
WallCourses::Patch WallCourses::cut(const Patch& patch, double Mark::*at, double limit, double side) {
    Patch kept;
    for (size_t i = 0; i < patch.size(); i++) {
        const Mark &here = patch[i], &next = patch[(i + 1) % patch.size()];
        const double own = (here.*at - limit) * side, other = (next.*at - limit) * side;
        if (own >= 0) kept.push_back(here);
        if ((own > 0 && other < 0) || (own < 0 && other > 0)) {
            const double part = own / (own - other);
            kept.push_back({here.along + (next.along - here.along) * part, here.way + (next.way - here.way) * part});
        }
    }
    return kept;
}

// Whether rock slopes down there to a lower floor (Walls::slope_down)
bool WallCourses::is_slope(const Run& run) { return run.part == WallPart::kLower && run.lean > 0.6 * run.high; }

// The wall's outline from its foot up: the fronts of the courses and their ledges. Of steps that lead down to the north one sees only
// these, so there they alone count.
std::vector<WallCourses::Knot> WallCourses::outline(const Run& run) const {
    constexpr double kOnHeads = 0.7;  // of what they stand out: over lumps of rock it goes from head to head
    const WallStyle style = style_of(run);
    const bool steps = run.is_unseen();
    std::vector<Knot> knots;
    if (is_slope(run)) {
        // Over a slope it is as long as it is drawn.
        constexpr double kOver = 1.6;
        const double slope = std::hypot(run.lean, run.high);
        for (const double part : {0.04, 1.0}) knots.push_back({part * run.lean, run.lean * part - kOver * run.high / slope, run.high * part + kOver * run.lean / slope});
        return knots;
    }
    const auto add_knot = [&](double back, double part) {
        const double z = run.high * part;
        double way = steps ? back : 0;
        if (!knots.empty()) way = knots.back().way + (steps ? std::max(back - knots.back().back, 0.0) : std::hypot(back - knots.back().back, z - knots.back().z));
        knots.push_back({way, back, z});
    };
    for (int number = 0; number < style.count; number++) {
        const WallCourse& course = style.courses[number];
        // Of two that begin at the same height the second one stands before the first.
        const bool covered = number + 1 < style.count && style.courses[number + 1].low == course.low;
        if (hangs(course.cut.shape) || covered || course.high <= course.low) continue;
        // Nor does one see of a course what is behind the one below it.
        const bool grown = grows(course.cut.shape);
        const double lower = std::max(run.risen(course.low), knots.empty() ? 0.0 : knots.back().z / run.high), upper = run.risen(course.high), out = course.out + (grown ? kOnHeads * course.cut.bulge : 0);
        if (upper <= lower) continue;
        const double edge = run.lean * (upper - (grown ? 0 : course.ledge * (upper - lower))) - out;
        if (!steps) add_knot(run.lean * lower - out, lower);
        else if (!knots.empty()) add_knot(edge, lower);
        add_knot(edge, upper);
        add_knot(run.lean * upper, upper);
    }
    return knots;
}

// Lays a flat shape over the wall.
void WallCourses::add_patch(const Run& run, const std::vector<Knot>& knots, const Patch& patch, const Stone& stone, double open, std::vector<Corner>& corners) const {
    for (size_t i = 0; i + 1 < knots.size() && patch.size() > 2; i++) {
        const Knot &low = knots[i], &high = knots[i + 1];
        const double far = high.way - low.way;
        if (far < 1e-3) continue;
        const Patch part = cut(cut(patch, &Mark::way, low.way, 1), &Mark::way, high.way, -1);
        const Vector normal = run.is_unseen() ? Vector{0, 0, 1} : Vector{0, (high.z - low.z) / far, (high.back - low.back) / far};
        const auto add_corner = [&](size_t at) {
            const Mark& mark = part[std::min(at, part.size() - 1)];
            const double risen = (mark.way - low.way) / far;
            const Node node{mark.along, low.back + (high.back - low.back) * risen, low.z + (high.z - low.z) * risen, normal, open};
            corners.push_back(corner(run, stone.front, stone.lit, node, true));
        };
        for (size_t at = 1; at + 1 < part.size(); at += 2) {
            for (const size_t which : {size_t{0}, at, at + 1, at + 2}) add_corner(which);
        }
    }
}

// Of the walls south of a lower floor, which are drawn as high as two, only the foot is built (Walls::kLowRise). What the drawing has on the upper one lies on that.
bool WallCourses::is_raised(const Run& run, const WallCrack& crack) { return run.way == kNorth && run.part == WallPart::kLow && run.storey == CellGrid::kLower && !crack.lower; }

// Whether one is in this wall, and if so, where it begins along it.
bool WallCourses::is_in(const Run& run, const WallCrack& crack, double& begins) const {
    const bool raised = is_raised(run, crack);
    if (crack.side != side_of(run.way) || (crack.lower != (run.storey == CellGrid::kLower) && !raised)) return false;
    const bool aside = run.way == kEast || run.way == kWest;
    const int into = run.way == kSouth || run.way == kEast ? -1 : 1;
    const double x = grid_.x + crack.column * kTile, y = grid_.y + crack.row * kTile, foot = (aside ? x : y) + (into < 0 ? kTile : 0);
    begins = aside ? y : x;
    return std::abs(foot - into * (run.deep + (raised ? Walls::kDeep : 0)) * kTile - run.line) < 0.5;
}

bool WallCourses::is_cracked(const Run& run, double from, double to) const {
    double begins = 0;
    return std::any_of(grid_.cracks.begin(), grid_.cracks.end(), [&](const WallCrack& crack) { return is_in(run, crack, begins) && begins < to && begins + kTile > from; });
}

// Grooves in the stones: black inside, and beside that in the shade. The drawing has no light on them, and with a pale edge they would look like chalk.
void WallCourses::add_cracks(const Run& run, double from, double to, std::vector<Corner>& corners) const {
    std::vector<Knot> knots;
    double begins = 0;
    for (const WallCrack& crack : grid_.cracks) {
        if (!is_in(run, crack, begins) || begins < from - 0.5 || begins + 0.5 > to) continue;
        if (knots.empty()) knots = outline(run);
        // Both halves count from the same place, so that they fit together.
        const double way = crack.backwards ? -1 : 1, start = begins + (crack.backwards ? kTile * (1 + crack.half) : -kTile * crack.half);
        constexpr double kFirst = 8.5;  // Nearly as tall as it is drawn it ends where such a wall does.
        const double tall = (run.is_unseen() ? kDeep : knots.back().way) / kDeep, up = is_raised(run, crack) ? kFirst : 0;
        const std::vector<Line> lines = break_lines(static_cast<int>(std::lround(start + run.line * 64)));
        const auto add_lines = [&](double wider, double lower, const Stone& stone, double open) {
            for (const Line& line : lines) {
                const double along = line.to.along - line.from.along, down = line.to.down - line.from.down, half = wider / 2 / std::max(std::hypot(along, down), 1e-6);
                Patch patch;
                for (const auto& [point, side] : {std::pair{&line.from, -1.0}, {&line.to, -1.0}, {&line.to, 1.0}, {&line.from, 1.0}}) {
                    const double wide = point->wide * half * side;
                    patch.push_back({start + way * (point->along - down * wide), up + (kSize - point->down - along * wide - lower) * tall});
                }
                add_patch(run, knots, cut(cut(patch, &Mark::along, begins, 1), &Mark::along, begins + kTile, -1), stone, open, corners);
            }
        };
        constexpr double kShade = 0.55, kBlack = 0.38;  // darker than any stone of a wall (WallCourses::lit)
        // On a slope one looks straight at it. The drawing hides it there among dark gaps between the lumps, so it is thin, and not quite as black.
        const bool on_slope = is_slope(run);
        Stone edge, groove;
        edge.front = colour_of(run, begins + kTile / 2.0, 1);
        groove.front = colour_of(run, begins + kTile / 2.0, on_slope);
        edge.lit = kShade, groove.lit = kBlack;
        if (!on_slope) add_lines(0.9, -0.3, edge, 0.6);
        add_lines(on_slope ? 0.55 : 0.85, 0, groove, 0.3);
    }
}

}  // namespace beyond
