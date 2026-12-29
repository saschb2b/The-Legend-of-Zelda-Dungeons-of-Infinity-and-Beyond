#include "view/upper_storey.h"

#include "view/closed_walls.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <tuple>
#include <utility>

#include "draw/tiles.h"
#include "view/all_around.h"
#include "view/corner_light.h"
#include "view/floor_edges.h"
#include "view/hall.h"
#include "view/room_cells.h"
#include "view/sheet.h"
#include "view/solids.h"
#include "view/wall_mass.h"

namespace beyond {

using Run = UpperStorey::Run;
using Bay = UpperStorey::Bay;
using Mark = UpperStorey::Mark;

StoreySite::StoreySite(const Walls& given, std::vector<Mark> what, int wall_kind) : walls(given), runs(find_upper_runs(given)), marks(std::move(what)), kind(wall_kind) {}

namespace {

// Below a pot the game lays a plate, on the map of the water. It stays there when the pot is gone, so nothing up here changes with that.
bool is_plate(uint32_t tile) {
    constexpr int kColumn = 1, kRow = 2, kWide = 2;  // on the sheet
    const int number = static_cast<int>(tile & kTileNumber), column = number % Sheet::kColumns - kColumn, row = number / Sheet::kColumns - kRow;
    return column >= 0 && column < kWide && row >= 0 && row < kWide;
}

}  // namespace

double StoreySite::foot_of(const Run& run) const {
    return run.at + run.out() * ((run.is_across() ? walls.lean() : walls.lean_aside()) * kTile + UpperStorey::kBehind);
}

const Run* StoreySite::find_same(const StoreySite& other, const Run& run) const {
    const double foot = other.foot_of(run);
    const Run* same = nullptr;
    double most = 0;
    for (const Run& each : runs) {
        const double shared = std::min(each.to, run.to) - std::max(each.from, run.from);
        if (each.side == run.side && std::fabs(foot_of(each) - foot) < 1 && shared > most) same = &each, most = shared;
    }
    return same;
}

void StoreySite::find_taken(const RoomTiles& tiles) {
    constexpr int kBefore = 2;  // so many rows of the floor lie right before the wall
    using Map = RoomTiles::Map;
    const auto is_in = [](const Rectangle& part, double x, double y) { return x >= static_cast<double>(part.left) && x < static_cast<double>(part.right) && y >= static_cast<double>(part.top) && y < static_cast<double>(part.bottom); };
    const auto tile_at = [&](Map map, double x, double y) { return tiles.at(map, static_cast<int>(std::floor((x - tiles.x) / kTile)), static_cast<int>(std::floor((y - tiles.y) / kTile))); };
    const auto is_taken = [&](double x, double y) {
        for (const Map map : {Map::kStairs, Map::kStairsDecor, Map::kDecor, Map::kHigher, Map::kHighest}) {
            if (tile_at(map, x, y)) return true;
        }
        if (walls.is_lower() && tile_at(Map::kDecorLower, x, y)) return true;
        // Barrels and tables are on the map of the walls, where there is none.
        const bool is_floor = walls.kind(static_cast<int>(std::floor((x - walls.x()) / kTile)), static_cast<int>(std::floor((y - walls.y()) / kTile))) == Walls::kOpen;
        if (is_floor && tile_at(walls.is_lower() ? Map::kWallsLower : Map::kWalls, x, y)) return true;
        const auto has = [&](const std::vector<Rectangle>& all) { return std::any_of(all.begin(), all.end(), [&](const Rectangle& part) { return is_in(part, x, y); }); };
        return has(tiles.hung) || has(tiles.falls) || has(tiles.standing) || is_plate(tile_at(walls.is_lower() ? Map::kWaterLower : Map::kWater, x, y)) || std::any_of(tiles.doors.begin(), tiles.doors.end(), [&](const Door& door) { return x >= door.x && x < door.x + Door::kWide && y >= door.y && y < door.y + Door::kWide; });
    };
    for (const Run& run : runs) {
        const bool north = run.side == WallFrame::kNorth;
        const double out = run.side == WallFrame::kEast ? -1 : 1, foot = foot_of(run);
        for (double at = (std::floor(run.from / kTile) + 0.5) * kTile; at < run.to; at += kTile) {
            for (int deep = -kBefore; deep < walls.depth(); deep++) {
                const double across = foot - out * (deep + 0.5) * kTile;
                if (!is_taken(north ? at : across, north ? across : at)) continue;
                taken.push_back({run.side, at, run.at, Mark::kNothing});
                break;
            }
        }
    }
}

bool StoreySite::is_bare(const Run& run, double from, double to) const {
    return std::none_of(taken.begin(), taken.end(), [&](const Mark& mark) { return mark.side == run.side && mark.across == run.at && mark.at + kTile / 2.0 > from && mark.at - kTile / 2.0 < to; });
}

std::vector<double> StoreySite::draw_lots(const Run& run, const std::vector<double>& places, int count, double apart) const {
    std::vector<double> drawn;
    const double part = (run.to - run.from) / count;
    for (int i = 0; i < count; i++) {
        std::vector<double> here;
        for (const double place : places) {
            if (place >= run.from + part * i && place < run.from + part * (i + 1) && (drawn.empty() || place - drawn.back() >= apart)) here.push_back(place);
        }
        if (here.empty()) continue;
        const uint32_t lot = (dice + static_cast<uint32_t>(i) * 2654435761u) * 1540483477u;
        drawn.push_back(here[(lot >> 15) % here.size()]);
    }
    return drawn;
}

// In every column the first row on which somebody can stand has the wall behind it. Behind a pier that juts into the room the wall goes on, because one sees more of it
// past the end of what rises on that. At each side only the outermost edge rises, except where a pier separates two recesses in the north.
namespace {

// One that begins further south stands before the others, at a side as well. In a corner that in the north comes first.
std::vector<Run> in_order(std::vector<Run> runs) {
    const auto begins = [](const Run& run) { return run.is_across() ? run.at : run.from + 0.5; };
    std::stable_sort(runs.begin(), runs.end(), [&](const Run& a, const Run& b) { return begins(a) < begins(b); });
    return runs;
}

}  // namespace

std::vector<Run> find_upper_runs(const Walls& walls) {
    const FloorEdges edges(walls);
    constexpr int kNone = FloorEdges::kNone;
    const int width = walls.width(), last = edges.last;
    const double back = walls.lean() * kTile + UpperStorey::kBehind, aside = walls.lean_aside() * kTile + UpperStorey::kBehind;
    const auto x_of = [&](int column) { return walls.x() + column * kTile; };
    const auto y_of = [&](int row) { return walls.y() + row * kTile; };
    const auto first_of = [&](int column) { return column < 0 || column >= width ? kNone : edges.north[static_cast<size_t>(column)]; };
    // So many columns it goes on behind those from this one on that stand further in. Where no floor follows behind these a wall at the side closes it.
    const auto behind = [&](int column, int step, int row) {
        constexpr double kPast = 0.75;  // of how much further in they stand. No eye sees more of it
        const size_t line = static_cast<size_t>(row);
        if (step > 0 ? width - edges.east[line] <= column : edges.west[line] > column) return 0;
        int count = 0;
        for (double needed = 0;; count++) {
            const int next = first_of(column + step * count);
            if (next == kNone || next <= row) break;
            needed = std::max(needed, aside + kPast * (next - row) * kTile);
            if (count * kTile >= needed) break;
        }
        return count;
    };
    struct Stretch {
        int row, from, to;
        double begins, ends;
    };
    std::vector<Stretch> stretches;
    for (int column = 0; column < width;) {
        const int begin = column, row = first_of(column);
        while (column < width && first_of(column) == row) column++;
        if (row == kNone) continue;
        const int west = behind(begin - 1, -1, row), east = behind(column, 1, row);
        // In a corner it goes on to the wall at the side, and around one it ends before that.
        const auto end_at = [&](int beside, bool is_behind) { return first_of(beside) < row ? -1.0 : is_behind && first_of(beside) != kNone ? 0.0 : 1.0; };
        const Stretch here{row, begin - west, column + east, end_at(begin - west - 1, west > 0), end_at(column + east, east > 0)};
        // Two that meet behind one are one.
        const auto same = std::find_if(stretches.begin(), stretches.end(), [&](const Stretch& other) { return other.row == row && other.to >= here.from; });
        if (same == stretches.end()) stretches.push_back(here);
        else same->to = here.to, same->ends = here.ends;
    }
    std::vector<Run> runs;
    for (const Stretch& stretch : stretches) {
        const Run run{WallFrame::kNorth, y_of(stretch.row) - back, x_of(stretch.from) - stretch.begins * aside, x_of(stretch.to) + stretch.ends * aside, stretch.begins, stretch.ends};
        if (run.to - run.from <= UpperStorey::kNarrowest) continue;
        runs.push_back(run);
        // Where the floor goes on behind this corner on both sides, the outer edge of the room below misses the side of the pier.
        if (stretch.begins < 0) {
            const int row = first_of(stretch.from - 1);
            if (width - edges.east[static_cast<size_t>(row)] > stretch.from) runs.push_back({WallFrame::kEast, run.from, y_of(row) - back, run.at, 1, -1, true});
        }
        if (stretch.ends < 0) {
            const int row = first_of(stretch.to);
            if (edges.west[static_cast<size_t>(row)] < stretch.to) runs.push_back({WallFrame::kWest, run.to, y_of(row) - back, run.at, 1, -1, true});
        }
    }
    for (const bool east : {false, true}) {
        int now = kNone;
        for (int row = 0; row <= last; row++) {
            const int edge = (east ? edges.east : edges.west)[static_cast<size_t>(row)];
            if (edge >= now) continue;
            const double from = y_of(row) - back;
            if (now != kNone) runs.back().to = from, runs.back().ends = -1;
            now = edge;
            runs.push_back({east ? WallFrame::kEast : WallFrame::kWest, east ? x_of(width - edge) + aside : x_of(edge) - aside, from, y_of(last + 1) + UpperStorey::kFades, 1, 0});
        }
    }
    return in_order(std::move(runs));
}

std::vector<Run> find_runs_around(const Walls& walls) {
    const auto is_solid = [&](int column, int row) { return !walls.tile(column, row).inner || walls.tile(column, row).firm; };
    std::vector<Run> runs;
    for (const WallFrame::Side side : {WallFrame::kNorth, WallFrame::kWest, WallFrame::kEast, WallFrame::kSouth}) {
        Run run;
        run.side = side;
        const bool across = run.is_across();
        const int out = run.out(), lines = across ? walls.height() : walls.width(), length = across ? walls.width() : walls.height();
        const double first_line = across ? walls.y() : walls.x(), start = across ? walls.x() : walls.y();
        const double back = (across ? walls.lean() : walls.lean_aside()) * kTile + UpperStorey::kBehind, aside = (across ? walls.lean_aside() : walls.lean()) * kTile + UpperStorey::kBehind;
        const auto stands = [&](int line, int at) { return across ? is_solid(at, line) : is_solid(line, at); };
        const auto has_face = [&](int line, int at) { return stands(line, at) && !stands(line + out, at); };
        for (int line = 0; line < lines; line++) {
            for (int at = 0; at < length; at++) {
                if (!has_face(line, at)) continue;
                run.begins = stands(line, at - 1) ? 1 : -1;
                run.from = start + at * kTile - run.begins * aside;
                run.between = false;
                for (; at < length && has_face(line, at); at++) {
                    for (int behind = line - out; behind >= 0 && behind < lines && !run.between; behind -= out) run.between = !stands(behind, at);
                }
                run.ends = stands(line, at) ? 1 : -1;
                run.to = start + at * kTile + run.ends * aside;
                run.at = first_line + (line + (out > 0 ? 1 : 0)) * kTile - out * back;
                runs.push_back(run);
            }
        }
    }
    return in_order(std::move(runs));
}

// What hangs at a wall has something over it even where it is close to its neighbour or to a corner: that is as narrow as it has to be, and two of them share what
// stands between them. A window keeps its width.
static bool make_room(Bay& bay, std::vector<Bay>& taken, const Run& run, double least) {
    constexpr double kNarrow = 27;
    if (run.to - run.from < least) return false;
    const auto middle_of = [&](const Bay& one) { return std::clamp(one.middle, run.from + least / 2, run.to - least / 2); };
    const double middle = middle_of(bay), half = (bay.to - bay.from) / 2;
    Bay *before = nullptr, *after = nullptr;
    for (Bay& other : taken) {
        if (other.to > other.from && other.middle < bay.middle && (!before || other.middle > before->middle)) before = &other;
        if (other.to > other.from && other.middle > bay.middle && (!after || other.middle < after->middle)) after = &other;
    }
    bay.from = std::max(middle - half, run.from), bay.to = std::min(middle + half, run.to);
    const auto share = [&](const Bay& other, double edge) { return other.over == Mark::kWindow ? edge : (middle + middle_of(other)) / 2; };
    const bool joins = before && bay.from - before->to < least, meets = after && after->from - bay.to < least;
    if (joins) bay.from = share(*before, before->to);
    if (meets) bay.to = share(*after, after->from);
    if (bay.to - bay.from < kNarrow || (joins && bay.from - before->from < kNarrow) || (meets && after->to - bay.to < kNarrow)) return false;
    if (joins) before->to = bay.from;
    if (meets) after->from = bay.to;
    return true;
}

std::vector<Bay> lay_bays(const Run& run, const std::vector<Mark>& marks, const UpperStorey::Rhythm& rhythm) {
    constexpr double kNear = 30, kHung = 45, kCorner = 7;  // What hangs there begins at the crown, and that of a tall wall is further away from its foot.
    constexpr double kMoves = 9;  // so far from where it would be a column goes to stand on a pilaster beside a window or a door
    const auto is_there = [&](const Mark& mark) {
        const double corner = mark.what == Mark::kCurtain ? 0 : kCorner;
        return mark.at > run.from + corner && mark.at < run.to - corner;
    };
    std::vector<Mark> on;
    for (const Mark& mark : marks) {
        if ((mark.what == Mark::kLamp && !rhythm.over_lamps) || (mark.what == Mark::kCurtain && !rhythm.over_curtains)) continue;
        if (mark.side == run.side && std::fabs(mark.across - run.at) < (mark.what == Mark::kCurtain ? kHung : kNear) && is_there(mark)) on.push_back(mark);
    }
    const WallFrame::Side opposite = run.side == WallFrame::kSouth ? WallFrame::kNorth : run.side == WallFrame::kWest ? WallFrame::kEast : WallFrame::kWest;
    if (run.side != WallFrame::kNorth && on.empty()) {
        for (const Mark& mark : marks) {
            if (mark.side == opposite && mark.what == Mark::kPillar && is_there(mark)) on.push_back(mark);
        }
    }
    if (on.empty()) on.push_back({run.side, (run.from + run.to) / 2, run.at, Mark::kNothing});
    // The more important ones first. One that is too close to them has nothing over it.
    std::stable_sort(on.begin(), on.end(), [](const Mark& a, const Mark& b) { return a.what > b.what; });
    std::vector<Bay> taken;
    for (const Mark& mark : on) {
        const bool pillar = mark.what == Mark::kPillar;
        const double half = pillar ? 0 : (mark.what == Mark::kWindow ? rhythm.window : rhythm.wide) / 2;
        std::optional<double> near;
        for (const Bay& bay : taken) {
            const bool has_room = pillar && bay.to > bay.from && std::fabs(bay.middle - mark.at) > (bay.over == Mark::kWindow ? rhythm.pane : rhythm.niche) + rhythm.pier;
            for (const double edge : {bay.from, bay.to}) {
                if (has_room && std::fabs(edge - mark.at) < kMoves) near = edge;
            }
        }
        for (Bay& bay : taken) {
            for (double* const edge : {&bay.from, &bay.to}) {
                if (near && std::fabs(*edge - *near) < 0.5) *edge = mark.at;
            }
        }
        if (near) continue;
        Bay bay{mark.at - half, mark.at + half, mark.at, mark.what};
        const bool is_free = mark.what == Mark::kCurtain ? make_room(bay, taken, run, rhythm.least) : std::all_of(taken.begin(), taken.end(), [&](const Bay& other) { return bay.from >= other.to + rhythm.least || bay.to <= other.from - rhythm.least || std::fabs(bay.from - other.to) < 0.5 || std::fabs(bay.to - other.from) < 0.5; });
        if (is_free) taken.push_back(bay);
    }
    std::sort(taken.begin(), taken.end(), [](const Bay& a, const Bay& b) { return a.from < b.from; });
    const auto plain = [](double from, double to) { return Bay{from, to, (from + to) / 2, Mark::kNothing}; };
    std::vector<Bay> bays;
    for (double at = taken.front().from; at - rhythm.wide > run.from + kCorner; at -= rhythm.wide) bays.insert(bays.begin(), plain(at - rhythm.wide, at));
    for (size_t i = 0; i < taken.size(); i++) {
        if (taken[i].to > taken[i].from) bays.push_back(taken[i]);
        if (i + 1 == taken.size()) break;
        // Between two pilasters the others halve the distance, once or twice.
        const double from = taken[i].to, way = taken[i + 1].from - from, parts = std::max(way / rhythm.wide, 1.0);
        const bool are_pillars = taken[i].to == taken[i].from && taken[i + 1].to == taken[i + 1].from;
        const int count = way < 0.5 ? 0 : are_pillars ? 1 << std::lround(std::log2(parts)) : static_cast<int>(std::lround(parts));
        for (int j = 0; j < count; j++) bays.push_back(plain(from + way * j / count, from + way * (j + 1) / count));
    }
    for (double at = taken.back().to; at + rhythm.wide < run.to - kCorner; at += rhythm.wide) bays.push_back(plain(at, at + rhythm.wide));
    return bays;
}

std::vector<Bay> fill_with_bays(const Run& run, const std::vector<Mark>& marks, UpperStorey::Rhythm rhythm, double corner, double narrow) {
    constexpr double kLess = 0.85, kMore = 1.18;
    const double first = run.from + corner, last = run.to - corner, count = std::max(std::round((last - first) / rhythm.wide), 1.0);
    if (last <= first) return {};
    rhythm.wide = rhythm.window = std::clamp((last - first) / count, kLess * rhythm.wide, kMore * rhythm.wide);
    std::vector<Bay> bays;
    for (Bay bay : lay_bays(run, marks, rhythm)) {
        bay.from = std::max(bay.from, first), bay.to = std::min(bay.to, last);
        if (bay.to > bay.from) bays.push_back(bay);
    }
    const auto plain = [](double from, double to) { return Bay{from, to, (from + to) / 2, Mark::kNothing}; };
    if (bays.empty()) return {plain(first, last)};
    if (bays.front().from - first >= narrow) bays.insert(bays.begin(), plain(first, bays.front().from));
    if (last - bays.back().to >= narrow) bays.push_back(plain(bays.back().to, last));
    return bays;
}

namespace {

// Takes what lies right behind the low walls in the south out of the faces from this corner on: it comes after the rest (WallMass::last_part).
void put_aside_seam(const Walls& walls, std::vector<Corner>& corners, size_t from, std::vector<Corner>& seam) {
    const auto is_seam = [&](const Corner* around) {
        const double x = static_cast<double>(around[0].x + around[3].x) / 2 - walls.x(), y = static_cast<double>(around[0].y + around[3].y) / 2 - walls.y();
        const int column = static_cast<int>(std::floor(x / kTile));
        // It begins below the outer edge of the wall, which is cut back a little.
        for (const double more : {0.0, static_cast<double>(Walls::kCut)}) {
            const auto [begins, ends] = WallMass::last_part(walls, column, static_cast<int>(std::floor((y + more) / kTile)));
            if (x - column * kTile >= begins && x - column * kTile < ends) return true;
        }
        return false;
    };
    size_t kept = from;
    for (size_t i = from; i < corners.size(); i += 4) {
        const bool last = is_seam(&corners[i]);
        for (size_t j = i; j < i + 4; j++) {
            if (last) seam.push_back(corners[j]);
            else corners[kept++] = corners[j];
        }
    }
    corners.resize(kept);
}

// To the nearest of all runs, as far as it matters: a face stands on the line of its own one, or a little before or behind that. Ledges go on around a corner that stands out,
// but never further past the end of their own wall than they stand out before it. So the way past an end counts more.
size_t run_near(const std::vector<Run>& runs, double x, double y, double half = 0) {
    constexpr double kPast = 2;
    const auto way_to = [&](const Run& run) {
        const bool across = run.is_across();
        const double along = across ? x : y;
        // A ledge across the back of a recess can have its middle right on the side of a pier. Measure to its far edge there, or it vanishes with that side.
        const double away = std::fabs((across ? y : x) - run.at) + (!across && run.between ? half : 0);
        return away + kPast * std::max({run.from - along, along - run.to, 0.0});
    };
    return static_cast<size_t>(std::min_element(runs.begin(), runs.end(), [&](const Run& a, const Run& b) { return way_to(a) < way_to(b); }) - runs.begin());
}
size_t run_of(const std::vector<Run>& runs, const Corner* around) {
    double x = 0, y = 0;
    for (int i = 0; i < 4; i++) x += static_cast<double>(around[i].x) / 4, y += static_cast<double>(around[i].y) / 4;
    const auto [west, east] = std::minmax({around[0].x, around[1].x, around[2].x, around[3].x});
    return run_near(runs, x, y, (east - west) / 2);
}

// Whether a face is nothing but soft light that lies on another one (Modeller::gleam)
bool is_soft_light(const Corner* around) {
    const uint32_t matter = around->colour >> 24;
    return (matter & kGleams) && (matter & ~static_cast<uint32_t>(kGleams)) == static_cast<uint32_t>(Matter::kShade);
}

// That of each face from this one on. Soft light goes with what was built before it.
std::vector<size_t> nearest_runs(const UpperStorey& storey, int from) {
    std::vector<size_t> runs;
    for (size_t i = static_cast<size_t>(from) * 4; i < storey.corners.size() && !storey.runs.empty(); i += 4) {
        const Corner* const face = &storey.corners[i];
        runs.push_back(!runs.empty() && is_soft_light(face) ? runs.back() : run_of(storey.runs, face));
    }
    return runs;
}

// Puts as many faces from this one on in the order of the runs that they belong to, and says which these are.
void part_by_run(const std::vector<Run>& runs, std::vector<Corner>& corners, int from, const std::vector<size_t>& of_face, std::vector<UpperStorey::Part>& parts) {
    if (runs.empty()) return;
    const auto begin = corners.begin() + static_cast<std::ptrdiff_t>(from) * 4, end = begin + static_cast<std::ptrdiff_t>(of_face.size()) * 4;
    const bool is_in_order = std::is_sorted(of_face.begin(), of_face.end());
    const std::vector<Corner> all(is_in_order ? end : begin, end);
    int at = from;
    for (size_t run = 0; run < runs.size(); run++) {
        const int first = at;
        if (is_in_order) at += static_cast<int>(std::count(of_face.begin(), of_face.end(), run));
        for (size_t i = 0; i < of_face.size() && !is_in_order; i++) {
            if (of_face[i] == run) std::copy_n(all.begin() + static_cast<std::ptrdiff_t>(i) * 4, 4, corners.begin() + at++ * 4);
        }
        if (at > first) parts.push_back({first, at, run});
    }
}
void part_by_run(UpperStorey& storey, int from, const std::vector<size_t>& of_face) { part_by_run(storey.runs, storey.corners, from, of_face, storey.parts); }

// Beside solid stone a wall goes down below the crown of the others (StoreyMason::foot). Where another wall goes on south of that stone one looks over it into a recess, and
// it hides the lower part of that. So of the faces from this one on, such a foot comes to the front, to what lies around the room. The one at the end of the wall in the south
// is in no recess. The stones on its rough face stay with it. And the beginning of a long one stays where it is: right behind it ends the wall north of that stone, and the outer side of that would lie over it. What
// hangs before the walls of the room stays as well, like roots. Says how many come to the front.
int sink(UpperStorey& storey, int from, std::vector<size_t>& of_face) {
    constexpr float kLevel = 0.1f, kDeep = 4, kTouches = 1;
    const float crown = static_cast<float>(storey.crown);
    struct Foot {
        size_t run;
        float north, south;
    };
    const auto face = [&](size_t i) { return &storey.corners[(static_cast<size_t>(from) + i) * 4]; };
    const auto part = [&](size_t i) {
        const Corner* const around = face(i);
        const auto [north, south] = std::minmax({around[0].y, around[1].y, around[2].y, around[3].y});
        return Foot{of_face[i], north, south};
    };
    const auto goes_down = [&](size_t i) {
        const Corner* const around = face(i);
        const auto [lowest, highest] = std::minmax({around[0].z, around[1].z, around[2].z, around[3].z});
        const Run& run = storey.runs[of_face[i]];
        if (highest > crown + kLevel || lowest > crown - kDeep || run.is_across()) return false;
        const double middle = static_cast<double>(around[0].x + around[1].x + around[2].x + around[3].x) / 4, inside = run.side == WallFrame::kWest ? middle - run.at : run.at - middle;
        return inside <= UpperStorey::kBehind + 0.1;
    };
    std::vector<Foot> feet;
    for (size_t i = 0; i < of_face.size(); i++) {
        if (goes_down(i)) feet.push_back(part(i));
    }
    if (feet.empty()) return 0;
    std::sort(feet.begin(), feet.end(), [](const Foot& a, const Foot& b) { return std::tie(a.run, a.north) < std::tie(b.run, b.north); });
    size_t last = 0;
    for (const Foot& foot : feet) {
        if (foot.run == feet[last].run && foot.north < feet[last].south + kTouches) feet[last].south = std::max(feet[last].south, foot.south);
        else feet[++last] = foot;
    }
    feet.erase(feet.begin() + static_cast<std::ptrdiff_t>(last) + 1, feet.end());
    const auto comes_first = [&](const Foot& piece) {
        const auto whole = std::find_if(feet.begin(), feet.end(), [&](const Foot& foot) { return foot.run == piece.run && foot.north <= piece.north && foot.south >= piece.south; });
        if (whole == feet.end() || static_cast<double>(whole->south) > storey.runs[piece.run].to - 1) return false;
        return !UpperStorey::is_long(static_cast<double>(whole->south - whole->north)) ||
               static_cast<double>(piece.north + piece.south) / 2 >= static_cast<double>(whole->north) + UpperStorey::kBegins;
    };
    std::vector<Corner> below, rises;
    std::vector<size_t> of_below, of_rises;
    for (size_t i = 0; i < of_face.size(); i++) {
        const bool is_below = goes_down(i) && comes_first(part(i));
        std::vector<Corner>& to = is_below ? below : rises;
        to.insert(to.end(), face(i), face(i) + 4);
        (is_below ? of_below : of_rises).push_back(of_face[i]);
    }
    storey.corners.resize(static_cast<size_t>(from) * 4);
    storey.corners.insert(storey.corners.begin() + storey.mass * 4, below.begin(), below.end());
    storey.corners.insert(storey.corners.end(), rises.begin(), rises.end());
    of_face = std::move(of_rises);
    part_by_run(storey, storey.mass, of_below);
    const int count = static_cast<int>(of_below.size());
    storey.mass += count;
    return count;
}

// In each part they come after the others.
void put_soft_last(UpperStorey& storey) {
    std::vector<Corner> soft;
    const auto put_last = [&](int first, int last) {
        const auto at = [&](int quad) { return storey.corners.begin() + static_cast<std::ptrdiff_t>(quad) * 4; };
        soft.clear();
        auto to = at(first);
        for (auto face = to; face != at(last); face += 4) {
            if (is_soft(*face)) soft.insert(soft.end(), face, face + 4);
            else to = to == face ? to + 4 : std::copy_n(face, 4, to);
        }
        std::copy(soft.begin(), soft.end(), to);
        if (!soft.empty()) storey.soft.push_back({last - static_cast<int>(soft.size() / 4), last});
    };
    int from = storey.mass;
    for (const int end : {storey.walls, storey.rear, storey.frame, storey.quads}) {
        for (const UpperStorey::Part& part : storey.parts) {
            if (part.first < from || part.last > end) continue;
            put_last(from, part.first);
            put_last(part.first, part.last);
            from = part.last;
        }
        put_last(from, end);
        from = end;
    }
}

// Each is as wide at its top as anywhere above its foot, and that is the half of its corners which counts here.
void find_pillars(UpperStorey& storey) {
    for (const UpperStorey::Part& part : storey.parts) {
        if (part.first < storey.frame) continue;
        const auto first = storey.corners.begin() + static_cast<std::ptrdiff_t>(part.first) * 4, last = storey.corners.begin() + static_cast<std::ptrdiff_t>(part.last) * 4;
        const auto [lowest, highest] = std::minmax_element(first, last, [](const Corner& a, const Corner& b) { return a.z < b.z; });
        const float half = (lowest->z + highest->z) / 2;
        UpperStorey::Pillar pillar{1e9, -1e9, 0, static_cast<double>(lowest->z), static_cast<double>(highest->z), part.run};
        int count = 0;
        for (auto corner = first; corner != last; ++corner) {
            if (corner->z < half) continue;
            pillar.left = std::min(pillar.left, static_cast<double>(corner->x));
            pillar.right = std::max(pillar.right, static_cast<double>(corner->x));
            pillar.y += static_cast<double>(corner->y);
            count++;
        }
        pillar.y /= std::max(count, 1);
        storey.pillars.push_back(pillar);
    }
}

}  // namespace

// The walls at the sides go on a little behind the low one in the south. But where they end in a corner with another one there is no dark.
void StoreyBuilder::lose_in_the_dark(size_t from) {
    if (std::any_of(storey_.runs.begin(), storey_.runs.end(), [](const Run& run) { return run.side == WallFrame::kSouth; })) return;
    const double south = WallMass(site_.walls).south();
    darken(storey_.corners, from, [&](const Corner& corner) { return 1 - eased((corner.y - south) / UpperStorey::kFades); });
}

// And says to which walls it belongs
void StoreyBuilder::add(Hall::Build build) {
    const int first = count();
    if (build) build(site_, storey_.corners);
    part_by_run(storey_, first, nearest_runs(storey_, first));
}

// Where it stands
void StoreyBuilder::plan() {
    storey_.runs = site_.runs;
    if (hall_.stands) {
        UpperStorey::Stand own = hall_.stands(site_);
        storey_.runs = std::move(own.runs), of_part_ = std::move(own.of_part), of_before_ = std::move(own.of_before);
    }
    storey_.crown = site_.walls.base() + site_.walls.high();
    storey_.marks = site_.marks, storey_.kind = site_.kind;
    if (hall_.opens) storey_.openings = hall_.opens(site_);
}

std::vector<Lamp> UpperStorey::lights_of(size_t run) const {
    const Run& there = runs[run];
    std::vector<Lamp> own;
    for (size_t i = 0; i < of_light.size(); i++) {
        const Run& wall = runs[of_light[i]];
        if (wall.side == there.side && std::fabs(wall.at - there.at) + std::fabs(wall.from - there.from) < 0.01) own.push_back(lights[i]);
    }
    return own;
}

bool StoreyBuilder::step() {
    std::vector<Corner>& corners = storey_.corners;
    const size_t from = corners.size();
    const auto find_runs = [&](const std::vector<size_t>& of_part) {  // those that the faces of this part belong to
        const size_t part = static_cast<size_t>(part_++);
        if (part < of_part.size()) return of_face_.resize(static_cast<size_t>(count() - first_), of_part[part]);
        const std::vector<size_t> runs = nearest_runs(storey_, static_cast<int>(from / 4));
        of_face_.insert(of_face_.end(), runs.begin(), runs.end());
    };
    switch (stage_) {
        case kMass: {
            if (part_ == 0) plan();
            const bool goes_on = hall_.surround && hall_.surround(site_, part_++, corners);
            put_aside_seam(site_.walls, corners, from, seam_);
            if (goes_on) break;
            if (hall_.surround) (hall_.outside ? hall_.outside : back_walls)(site_, corners);
            storey_.mass = count();
            if (hall_.surround) (hall_.close ? hall_.close : close_walls)(site_, corners);
            corners.insert(corners.end(), seam_.begin(), seam_.end());
            first_ = count();
            part_ = 0;
            stage_ = hall_.raise ? kWalls : kEdges;
            break;
        }
        case kWalls:
            if (!hall_.raise(site_, part_, corners)) stage_ = kEdges;
            if (site_.walls.is_around() && static_cast<size_t>(part_) < site_.runs.size()) ClosedWalls::open_gates(site_, site_.runs[static_cast<size_t>(part_)], from, corners);
            find_runs(of_part_);
            lose_in_the_dark(from);
            break;
        case kEdges:  // Now all of what rises is there, and a face near a corner may belong to the wall behind the one that was built with it.
            first_ += sink(storey_, first_, of_face_);
            part_by_run(storey_, first_, of_face_);
            of_face_.clear();
            storey_.walls = count();
            if (hall_.surround) add(hall_.edges ? hall_.edges : edge_walls);
            lose_in_the_dark(from);
            storey_.rear = first_ = count();
            part_ = 0;
            stage_ = hall_.before ? kBefore : kFrame;
            break;
        case kBefore:
            if (!hall_.before(site_, part_, corners)) stage_ = kFrame;
            find_runs(of_before_);
            lose_in_the_dark(from);
            break;
        case kFrame:
            part_by_run(storey_, first_, of_face_);
            storey_.frame = count();
            add(hall_.frame);
            storey_.quads = storey_.moving = storey_.over = count();
            find_pillars(storey_);
            if (hall_.seams) storey_.seams = hall_.seams(site_);
            stage_ = kLooks;
            break;
        case kLooks:  // how it is drawn
            if (hall_.stands_free && AllAround::is_on()) put_soft_last(storey_);
            storey_.pieces.measure(storey_.corners, static_cast<size_t>(storey_.quads));
            if (hall_.lights) storey_.lights = hall_.lights(site_);
            for (size_t i = 0; i < storey_.lights.size() && hall_.lights_each; i++) {
                storey_.of_light.push_back(run_near(storey_.runs, static_cast<double>(storey_.lights[i].x), static_cast<double>(storey_.lights[i].y)));
            }
            stage_ = hall_.moment.body || hall_.bury ? kBody : kPours;
            break;
        case kBody:
            if (hall_.moment.body) hall_.moment.body(site_.fine, corners);
            storey_.moving = count();
            if (hall_.bury) hall_.bury(site_, corners);
            storey_.over = count();
            stage_ = kPours;
            break;
        case kPours: {
            std::vector<Corner>& water = storey_.water;
            if (hall_.pours) hall_.pours(site_, water);
            storey_.drops = static_cast<int>(water.size() / 4);
            std::vector<size_t> of_face;
            for (size_t i = 0; i < water.size() && !storey_.runs.empty(); i += 4) of_face.push_back(run_of(storey_.runs, &water[i]));
            part_by_run(storey_.runs, water, 0, of_face, storey_.pours);
            stage_ = kDone;
            break;
        }
        case kDone: return false;
    }
    for (size_t i = from; i + 3 < corners.size(); i += 4) std::swap(corners[i + 2], corners[i + 3]);  // around the face
    return stage_ != kDone;
}

UpperStorey build_upper_storey(const StoreySite& site, const Hall& hall) {
    StoreyBuilder builder(site, hall);
    while (builder.step()) {}
    return builder.take();
}

}  // namespace beyond
