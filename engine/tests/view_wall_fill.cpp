// The solid stone between a wall that is as high as two floors and the one that rises beside it (view/wall_fill.h): it is level with their crown, hides no more of the room
// than the wall beside it, and one looks into no gap at its sides.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/hall.h"
#include "view/relief_builder.h"
#include "view/wall_fill.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

using Run = UpperStorey::Run;

constexpr int kKind = 1, kFirst = 12;  // the basement, and the first row of the corner that the hall lacks

// A hall with nothing but its lower floor, whose walls are as high as two, without its corner in the south-east from a column on
Room make_tall_hall(int from) {
    Room room = make_hall(kKind, true);
    const int left = left_of(kKind), line = top_of(kKind);
    for (int row = kFirst; row < kHallSize; row++) {
        for (int column = from; column < kHallSize; column++) {
            const int west = column - from, near = std::min(west, row - kFirst), deep = kHallWall - 1 - near % kHallWall, first = left + (near < kHallWall ? 17 : 0);
            for (const Map map : {Map::kWalls, Map::kWallsLower, Map::kCeiling}) room.at(map, column, row) = 0;
            if (near >= 2 * kHallWall) room.at(Map::kCeiling, column, row) = sheet_tile(left + 8, line + 2);
            else room.at(near < kHallWall ? Map::kWallsLower : Map::kWalls, column, row) = near == west ? sheet_tile(10 + first - deep, line + row % 2) : sheet_tile(9 + first + column % 2, line + 4 - deep);
        }
    }
    return room;
}

Relief build(const Room& room, bool in_stone) {
    const RoomCells cells = read_cells(Sheet(), room.tiles());
    ReliefBuilder builder(cells.grid, {}, false);
    if (in_stone) builder.stand_in_stone();
    while (builder.step()) {}
    return builder.take();
}

double east_of(const std::vector<Run>& runs) {
    return std::find_if(runs.begin(), runs.end(), [](const Run& run) { return run.side == WallFrame::kEast; })->at - UpperStorey::kBehind;
}

void check_where_it_lies(const Walls& walls, const std::vector<Run>& runs, int from) {
    const WallFill fill(walls, runs);
    check(walls.depth() > Walls::kDeep && fill.places().size() == 1, "between two high walls there is stone, all in one piece");
    if (fill.places().empty()) return;
    const WallFill::Place& place = fill.places().front();
    const double crown = (from + kHallWall) * kTile;  // The wall is as deep as one of a single floor, though it is drawn twice as deep.
    check(place.last_row - place.first_row > 5 && place.begins && place.ends, "it begins and ends in the open");
    check(std::fabs(place.left - crown + Walls::kCut) < 0.01 && std::fabs(place.right - east_of(runs)) < 0.01, "it goes from the one to the other, from " + std::to_string(place.left - crown + Walls::kCut) + " to " + std::to_string(place.right - east_of(runs)));
    for (int row = place.first_row; row <= place.last_row; row++) check(fill.at(place.first, row) == &place && !fill.at(place.first - 1, row) && walls.kind(place.first - 1, row) == Walls::kHigh, "it lies beside a high wall");
    check(!fill.at(place.first, place.first_row - 1) && !fill.at(place.first, place.last_row + 1), "and nowhere else");
    // The eye looks over a wall in the south of a floor from behind, so that is low for some rows, and only then it rises.
    int nearest = 99;
    for (int column = place.first; column <= place.last; column++) {
        for (int far = 1; far <= place.first_row; far++) {
            if (walls.kind(column, place.first_row - far) == Walls::kOpen) nearest = std::min(nearest, far);
        }
    }
    check(nearest > Walls::kLowRows && std::fabs(place.top - walls.y() - place.first_row * kTile) < 0.01, "it hides no more of the room than the wall beside it");
    const std::vector<WallMass::End> ends = WallMass(walls).ends();
    check(std::any_of(ends.begin(), ends.end(), [&](const WallMass::End& end) { return fill.goes_on(end.first, end.last, end.row); }), "a wall goes on in it");
}

// No side of the high wall stands in it, and at its end one looks at stones.
void check_its_edges(const Room& room) {
    const auto count = [&](bool in_stone) {
        const Relief relief = build(room, in_stone);
        const Walls& walls = *relief.walls;
        const WallFill fill(walls, find_upper_runs(walls));
        int sides = 0;
        for (size_t i = 0; i < relief.corners.size(); i += 4) {
            const Corner* const around = &relief.corners[i];
            const auto [left, right] = std::minmax({around[0].x, around[1].x, around[2].x, around[3].x});
            const auto [low, high] = std::minmax({around[0].z, around[1].z, around[2].z, around[3].z});
            const double y = static_cast<double>(around[0].y + around[1].y + around[2].y + around[3].y) / 4;
            if (right - left > 0.01f || high - low < 1) continue;
            const double x = static_cast<double>(left);
            sides += std::any_of(fill.places().begin(), fill.places().end(), [&](const WallFill::Place& place) { return y > place.top && y < place.bottom && std::fabs(x - place.left) < 0.6; });
        }
        return sides;
    };
    check(count(false) > 0 && count(true) == 0, "the high wall has no side in there");
}

// Where a wall goes on in that stone it has neither an end nor a ledge along that, and the stone itself is closed.
void check_its_end(const Walls& walls) {
    const StoreySite site(walls, {}, 0);
    const WallFill fill(walls, site.runs);
    const WallFill::Place last = fill.places().back();
    std::vector<Corner> corners, ledges;
    close_walls(site, corners), edge_walls(site, ledges);
    const double low = walls.base() + Walls::kLowRise, high = walls.base() + walls.high() - 1.5;  // Its upper edge is broken.
    int open = 0, places = 0, beside = 0;
    for (double z = low + 0.5; z < high; z += 2.1) {
        for (double x = last.left + 0.5; x < last.right; x += 2.3) {
            bool is_there = false;
            for (size_t i = 0; i < corners.size() && !is_there; i += 4) {
                const Corner* const around = &corners[i];
                const auto [left, right] = std::minmax({around[0].x, around[1].x, around[2].x, around[3].x});
                const auto [lowest, highest] = std::minmax({around[0].z, around[1].z, around[2].z, around[3].z});
                is_there = std::fabs(static_cast<double>(around[0].y) - last.bottom) < 0.01 && x >= static_cast<double>(left) && x <= static_cast<double>(right) && z >= static_cast<double>(lowest) && z <= static_cast<double>(highest);
            }
            places++, open += !is_there;
        }
    }
    for (const WallMass::End& end : WallMass(walls).ends()) {
        if (!fill.goes_on(end.first, end.last, end.row)) continue;
        for (const std::vector<Corner>* const all : {&corners, &ledges}) beside += std::any_of(all->begin(), all->end(), [&](const Corner& corner) { return std::fabs(static_cast<double>(corner.y) - end.at) < 1 && static_cast<double>(corner.z) < high - 0.1 && static_cast<double>(corner.x) > end.left && static_cast<double>(corner.x) < end.right; });
    }
    check(places > 50 && open == 0, "where it ends one looks at stones, " + std::to_string(open) + " of " + std::to_string(places) + " places are open");
    check(beside == 0, "where a wall goes on in it that has no end");
}

// Whether something level lies there at about this height
bool is_covered(const std::vector<Corner>& corners, double x, double y, double z) {
    for (size_t i = 0; i < corners.size(); i += 4) {
        const Corner* const around = &corners[i];
        const auto [left, right] = std::minmax({around[0].x, around[1].x, around[2].x, around[3].x});
        const auto [first, last] = std::minmax({around[0].y, around[1].y, around[2].y, around[3].y});
        const auto [lowest, highest] = std::minmax({around[0].z, around[1].z, around[2].z, around[3].z});
        if (static_cast<double>(lowest) > z - 0.01 && static_cast<double>(highest) < z + 0.5 && x >= static_cast<double>(left) && x <= static_cast<double>(right) && y >= static_cast<double>(first) && y <= static_cast<double>(last)) return true;
    }
    return false;
}

// From the crown to the wall that rises beside it all is level, and no storey goes down there.
void check_what_is_beside_it(const Walls& walls) {
    const StoreySite site(walls, {}, 0);
    const WallFill fill(walls, site.runs);
    const double crown = walls.base() + walls.high();
    int below = 0, bare = 0;
    for (const WallMass::Place& place : WallMass(walls).places(site.runs)) {
        if (!fill.at(static_cast<int>(std::floor(((place.left + place.right) / 2 - walls.x()) / kTile)), static_cast<int>(std::floor(((place.top + place.bottom) / 2 - walls.y()) / kTile)))) continue;
        if (below++ == 0) std::printf("low stone from %.1f %.1f to %.1f %.1f, the high one from %.1f %.1f to %.1f %.1f\n", place.left, place.top, place.right, place.bottom, fill.places()[0].left, fill.places()[0].top, fill.places()[0].right, fill.places()[0].bottom);
    }
    std::vector<Corner> field;
    fill.lay(site, field);
    for (const WallFill::Place& place : fill.places()) {
        for (double y = place.top + 0.3; y < place.bottom; y += 1.7) {
            for (double x = place.left + 0.3; x < place.right; x += 1.9) bare += !is_covered(field, x, y, crown);
        }
    }
    check(below == 0, "no low stone lies below it");
    check(!field.empty() && bare == 0, "it lies as high as the crown and leaves no gap, " + std::to_string(bare) + " places are bare");
    // Of what lies there one sees the last
    const auto is_joint = [&](double x, double y) {
        bool dark = true;
        for (size_t i = 0; i < field.size(); i += 4) {
            if (is_covered({field.begin() + static_cast<std::ptrdiff_t>(i), field.begin() + static_cast<std::ptrdiff_t>(i) + 4}, x, y, crown)) dark = (field[i].colour >> 16 & 255) < 100;
        }
        return dark;
    };
    const WallFill::Place& widest = fill.places().front();
    int joints = 0, all = 0;
    for (double y = widest.top + 0.05; y < widest.bottom; y += 0.11) all++, joints += is_joint(widest.left + 1.3, y);
    check(joints > 0 && joints < 0.05 * all, "it is of large slabs with narrow joints, " + std::to_string(joints) + " of " + std::to_string(all));
    for (const int floor : {1, 2}) {
        const std::string name = "floor " + std::to_string(floor);
        const UpperStorey storey = build_upper_storey(site, *Hall::of(floor, false, false));
        int down = 0, open = 0, places = 0;
        for (const WallFill::Place& place : fill.places()) {
            for (double y = place.top - WallFill::kBefore + 0.4; y < place.bottom - Walls::kCut; y += 2.3) places++, open += !is_covered(storey.corners, place.right + UpperStorey::kBehind / 2.0, y, crown);
            for (size_t i = 0; i < storey.corners.size(); i += 4) {
                const Corner* const around = &storey.corners[i];
                const auto [left, right] = std::minmax({around[0].x, around[1].x, around[2].x, around[3].x});
                const float y = (around[0].y + around[1].y + around[2].y + around[3].y) / 4, lowest = std::min({around[0].z, around[1].z, around[2].z, around[3].z});
                down += right - left < 0.01f && std::fabs(static_cast<double>(left) - place.right) < 0.01 && static_cast<double>(lowest) < crown - 1 && static_cast<double>(y) > place.top && static_cast<double>(y) < place.bottom - Walls::kCut;
            }
        }
        check(places > 20 && open == 0, name + ": a narrow ledge lies before the wall that rises, " + std::to_string(open) + " of " + std::to_string(places) + " places are open");
        check(down == 0, name + ": its foot goes no further down there");
        StoreyChecks(name + ", beside a gap between high walls", site, *Hall::of(floor, false, false)).all();
    }
}

void check_mountain(const Walls& walls) {
    StoreySite site(walls, {}, 10);
    const WallFill fill(walls, site.runs);
    const WallFill::Place& place = fill.places().front();
    const double top = walls.base() + walls.high();
    const auto lay = [&](bool fine) {
        site.fine = fine;
        std::vector<Corner> rock;
        fill.lay(site, rock);
        double low = 0, high = 0, edge = 0;
        int over = 0, peaks = 0;
        for (const Corner& corner : rock) {
            const double rise = static_cast<double>(corner.z) - top;
            if (corner.x < place.left - 7 || corner.x > place.right + 7 || corner.y <= place.top || corner.y >= place.bottom) edge = std::max(edge, std::abs(rise));
            over += corner.x < place.left - 1 || corner.x > place.right + 1;
            peaks += rise > 2.5;
            low = std::min(low, rise);
            high = std::max(high, rise);
        }
        check(edge < 0.01 && low == 0 && high > 2.5 && high <= 4, "broken plates rise up to four pixels above the crown");
        check(over > 8 && peaks > 8, "the lips of several plates reach into the backs of the teeth");
        return rock.size();
    };
    check(lay(true) > lay(false), "on Low there are fewer faces beside the split");
}

// Even where the two sides meet without any fill between them, the mountain breaks through the ridge.
void check_narrow_wall() {
    Room room = make_hall(10, false);
    add_wall(room, 10, {6, 12, InnerWall::kNorth});
    const Relief relief = build(room, true);
    for (const int kind : {1, 10}) {
        const StoreySite site(*relief.walls, {}, kind);
        const WallFill fill(*relief.walls, site.runs);
        std::vector<Corner> rock;
        fill.lay(site, rock);
        check(fill.places().empty() && rock.empty() == (kind != 10), "only the mountain has broken plates between the crowns of a narrow wall");
    }
}

}  // namespace

int main() {
    check_narrow_wall();
    for (const int from : {18, 19, 20}) {
        const Relief relief = build(make_tall_hall(from), true);
        const std::vector<Run> runs = find_upper_runs(*relief.walls);
        check_where_it_lies(*relief.walls, runs, from);
    }
    const Relief relief = build(make_tall_hall(18), true);
    if (WallFill(*relief.walls, find_upper_runs(*relief.walls)).places().empty()) return result();
    check_its_edges(make_tall_hall(18));
    check_its_end(*relief.walls);
    check_mountain(*relief.walls);
    check_what_is_beside_it(*relief.walls);
    // What is wide stays low, and so does everything beside walls of one floor.
    const Relief wide = build(make_tall_hall(12), true), low = build(make_corner_hall(false), true);
    check(WallFill(*wide.walls, find_upper_runs(*wide.walls)).places().empty(), "a wide place is no gap");
    check(WallFill(*low.walls, find_upper_runs(*low.walls)).places().empty(), "and between walls of one floor nothing changes");
    return result();
}
