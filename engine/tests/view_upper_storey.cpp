// What rises over the walls of a hall (view/upper_storey.h): it closes every corner and stands behind the crown of the wall below. Its bays go by what is at that
// wall. And whatever the storey of a floor looks like, it hides nothing of a room and has no holes.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/hall.h"
#include "view/relief_builder.h"
#include "view/upper_storey.h"
#include "view/wall_courses.h"
#include "view/wall_mass.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

using Run = UpperStorey::Run;
using Mark = UpperStorey::Mark;

const Run* find(const std::vector<Run>& runs, WallFrame::Side side) {
    const auto at = std::find_if(runs.begin(), runs.end(), [side](const Run& run) { return run.side == side; });
    return at == runs.end() ? nullptr : &*at;
}

void check_a_hall() {
    const BuiltHall hall(make_hall(0, false));
    const std::vector<Run> runs = find_upper_runs(*hall.relief.walls);
    check(runs.size() == 3, "a hall has three walls that rise");
    const Run *north = find(runs, WallFrame::kNorth), *west = find(runs, WallFrame::kWest), *east = find(runs, WallFrame::kEast);
    check(north && west && east, "in the north, in the west and in the east");
    if (!north || !west || !east) return;
    check(north->from == west->at && north->to == east->at && west->from == north->at && east->from == north->at, "they meet in the corners");
    // The floor begins five tiles from the edge, and the crown of a wall lies 8 behind its foot, or 12 at a side.
    check(std::fabs(north->at - 29) < 0.01 && std::fabs(west->at - 25) < 0.01 && std::fabs(east->at - (kHallSize * kTile - 25)) < 0.01, "each stands behind the crown of its wall");
}

// A doorway is no floor of the room: the wall goes on over it, and over two that lie side by side.
void check_the_doors() {
    Room room = make_hall(0, false);
    for (int along = 14; along < 18; along++) {
        for (int deep = 0; deep < kHallRoof + kHallWall; deep++) {
            for (const auto& [column, row] : {std::pair{along, deep}, std::pair{along + 7, deep}, std::pair{deep, along}, std::pair{along, kHallSize - 1 - deep}}) room.at(Map::kWalls, column, row) = room.at(Map::kCeiling, column, row) = 0;
        }
        room.at(Map::kWalls, along + 4, 0) = room.at(Map::kCeiling, along + 4, 0) = 0;  // as the game has it, their sills are one
    }
    const BuiltHall hall(room), closed(make_hall(0, false));
    const std::vector<Run> runs = find_upper_runs(*hall.relief.walls), whole = find_upper_runs(*closed.relief.walls);
    check(hall.relief.walls->lies(15 + kRim, kRim) && !closed.relief.walls->lies(15 + kRim, kRim), "a doorway goes through the wall");
    check(runs.size() == whole.size(), "a door does not divide the wall over it");
    for (size_t i = 0; i < std::min(runs.size(), whole.size()); i++) check(runs[i].at == whole[i].at && runs[i].from == whole[i].from && runs[i].to == whole[i].to, "it is the same with a door and without");
}

// Behind a pier the wall goes on, so that no eye sees past the end of what rises on that into nothing. On a narrow one nothing rises.
void check_a_pier() {
    const auto runs_of = [](int wide, int tall) {
        Room room = make_hall(0, false);
        add_wall(room, 0, {wide, tall, InnerWall::kNorth});
        return find_upper_runs(*BuiltHall(room).relief.walls);
    };
    const std::vector<Run> whole = find_upper_runs(*BuiltHall(make_hall(0, false)).relief.walls), narrow = runs_of(5, 9);
    const auto same = [](const Run& a, const Run& b) { return a.side == b.side && a.at == b.at && a.from == b.from && a.to == b.to; };
    check(narrow.size() == whole.size() && std::equal(whole.begin(), whole.end(), narrow.begin(), same), "a narrow pier changes nothing");
    TiltedCamera camera;
    camera.aim(1);
    const double south = static_cast<double>(camera.eye().y);
    int past = 0;
    for (const auto& [wide, tall] : {std::pair{8, 5}, std::pair{8, 11}, std::pair{14, 8}}) {
        const std::vector<Run> runs = runs_of(wide, tall);
        const auto pier = std::find_if(runs.begin(), runs.end(), [&](const Run& run) { return run.side == WallFrame::kNorth && run.at > runs.front().at; });
        if (pier == runs.end()) return check(false, "something rises on a wide one");
        constexpr double kWidest = 200;  // from the middle of a window to its edge
        for (double aside = 0; aside <= kWidest; aside += 8) {
            for (const double end : {pier->from, pier->to}) {
                const double eye = end == pier->from ? end - aside : end + aside;  // Only from there one sees what lies beside it.
                const double x = eye + (end - eye) * (south - runs.front().at) / (south - pier->at);
                past += std::none_of(runs.begin(), pier, [&](const Run& run) { return x > run.from && x < run.to; });
            }
        }
    }
    // Where it reaches to the wall at the side a corner of the room is missing, and in the one that is there now another wall at the side closes it.
    const std::vector<Run> beside = runs_of(20, 11);
    check(beside.size() == 5 && beside[0].side == WallFrame::kNorth && beside[0].ends == 1 && beside[0].to == beside[3].at && beside[3].side == WallFrame::kEast, "the wall ends in the corner beside a wide pier");
    if (past) std::printf("from %d places one sees past it\n", past);
    check(past == 0, "the wall goes on behind a pier");
}

// Whether something of what the room is cut out of is at a place
bool lies_at(const UpperStorey& storey, double x, double y) {
    for (size_t i = 0; i < static_cast<size_t>(storey.rear) * 4; i += 4) {
        const Corner* const around = &storey.corners[i];
        if (static_cast<double>(around[0].z) >= storey.crown) continue;  // a part of it comes with what rises
        const auto [left, right] = std::minmax({around[0].x, around[1].x, around[2].x, around[3].x});
        const auto [top, bottom] = std::minmax({around[0].y, around[1].y, around[2].y, around[3].y});
        if (x >= static_cast<double>(left) && x <= static_cast<double>(right) && y >= static_cast<double>(top) && y <= static_cast<double>(bottom)) return true;
    }
    return false;
}

// Where a corner is missing one looks down onto what the room is cut out of, as far as the wall at the side.
void check_a_missing_corner(int floor, const Hall& hall) {
    const BuiltHall built(make_corner_hall(false));
    const StoreySite site(*built.relief.walls, {}, 0);
    const Run* const east = find(site.runs, WallFrame::kEast);
    check(site.runs.size() == 3 && east, "the wall at the side goes on beside it");
    if (!east) return;
    const UpperStorey storey = build_upper_storey(site, hall);
    int open = 0, places = 0;
    for (int row = 22; row < kHallSize - 3; row++) {
        for (double x = 24 * kTile; x < east->at - UpperStorey::kBehind; x += 3) {  // up to its foot
            places++, open += !lies_at(storey, x, (row + 0.5) * kTile);
        }
    }
    check(!hall.surround || (places > 50 && open == 0), "floor " + std::to_string(floor) + ": what it is cut out of is all over it");

    // From some places one looks at the outer side of a wall from behind. The stones in its end are before that, so they come later. Nothing of what lies there reaches behind
    // the foot of the wall at the side: that would hide its lower edge.
    int early = 0, ends = 0, behind = 0;
    for (int i = 0; i < first_that_rises(storey); i++) {
        const Corner* const around = &storey.corners[static_cast<size_t>(i) * 4];
        const auto [north, south] = std::minmax({around[0].y, around[1].y, around[2].y, around[3].y});  // The stones on the outer side come before the walls (check_the_backs).
        const bool rises = south - north < 0.01f && static_cast<double>(std::max({around[0].z, around[1].z, around[2].z, around[3].z})) > WallMass(site.walls).top() + 0.1;
        early += i < storey.mass && rises, ends += i >= storey.mass && rises;
        behind += static_cast<double>(std::max({around[0].x, around[1].x, around[2].x, around[3].x})) > east->at - UpperStorey::kBehind + 0.01;
    }
    if (!hall.surround) return;
    check(early == 0 && ends > 0, "floor " + std::to_string(floor) + ": the end of a wall comes after the wall");
    check(behind == 0, "floor " + std::to_string(floor) + ": what lies there ends at the foot of the wall at the side");
}

// An eye that stands behind the wall at a side looks over it onto what the room is cut out of. That is there as far as the picture goes, and ends in the dark.
void check_behind_a_wall(int floor, const Hall& hall) {
    const std::string name = "floor " + std::to_string(floor) + ": ";
    const BuiltHall built(make_half_hall());
    const StoreySite site(*built.relief.walls, {}, 0);
    const Run* const east = find(site.runs, WallFrame::kEast);
    constexpr double kMiddle = kHallSize * kTile / 2.0;
    check(east && east->at < kMiddle, name + "half a hall has its eye behind a wall");
    if (!hall.surround || !east) return;
    const UpperStorey storey = build_upper_storey(site, hall);
    int open = 0, places = 0;
    for (double y = 2; y < kHallSize * kTile; y += 6) {
        for (double x = kMiddle; x < kHallSize * kTile; x += 5) places++, open += !lies_at(storey, x, y);
    }
    check(places > 500 && open == 0, name + "beyond that is what it is cut out of");
    double end = 0, lit = 0;
    const std::vector<WallMass::Place> all = WallMass(site.walls).places(site.runs);
    for (const WallMass::Place& place : all) end = std::max(end, place.right);
    for (const WallMass::Place& place : all) lit = std::max(lit, place.right == end ? std::max(place.light[1], place.light[3]) : 0);
    check(end > kHallSize * kTile && lit < 0.01, name + "and it ends in the dark");
}

// Where a room is narrower for a while one looks over the wall south of that into a recess. The wall at the side goes down there, and the one in the south hides the lower part
// of its foot. So this comes before the walls of the room, but it is only seen as long as its own wall is.
void check_a_recess(int floor, const Hall& hall) {
    const std::string name = "floor " + std::to_string(floor) + ": ";
    const BuiltHall built(make_recess_hall());
    const StoreySite site(*built.relief.walls, {}, 0);
    const UpperStorey storey = build_upper_storey(site, hall);
    const Run *const west = find(site.runs, WallFrame::kWest), *const east = find(site.runs, WallFrame::kEast);
    if (!west || !east || !hall.surround) return check(west && east, name + "a hall with a recess has both walls at its sides");
    int feet = 0, late = 0, seen = 0, from_behind = 0;
    const auto is_there = [&](int face) {
        const Corner* const around = &storey.corners[static_cast<size_t>(face) * 4];
        return is_foot(site, around) && static_cast<double>(std::max({around[0].y, around[1].y, around[2].y, around[3].y})) < east->to - 1;
    };
    for (int i = 0; i < storey.quads; i++) feet += is_there(i), late += i >= storey.mass && is_there(i);
    const auto count = [&](double eye, int& of) {
        storey.each_seen(0, storey.quads, eye, false, [&](int first, int last) {
            for (int i = first; i < last; i++) of += is_there(i);
        });
    };
    count((west->at + east->at) / 2, seen), count(east->at + 50, from_behind);
    // It goes as far as the stone does that lies there, up to the walls at both ends.
    double from = 1e9, to = -1e9, first = 1e9, last = -1e9;
    for (int i = 0; i < storey.quads * 4; i++) {
        if (is_there(i / 4)) from = std::min(from, static_cast<double>(storey.corners[static_cast<size_t>(i)].y)), to = std::max(to, static_cast<double>(storey.corners[static_cast<size_t>(i)].y));
    }
    for (const WallMass::Place& place : WallMass(site.walls).places(site.runs)) {
        if (std::fabs(place.right - WallMass::between(site.runs, place.top).second) < 0.01 && place.meets_top) first = std::min(first, place.top);
        if (std::fabs(place.right - WallMass::between(site.runs, place.top).second) < 0.01 && place.meets_bottom) last = std::max(last, place.bottom);
    }
    check(feet == 0 || (std::fabs(from - first) < 0.01 && std::fabs(to - last) < 0.01), name + "it goes from the wall in the north of that to the one in the south");
    check((feet > 0 || floor != 1) && late == 0, name + "the foot of a wall in a recess comes before the walls of the room");
    check(seen == feet && from_behind == 0, name + "and goes with its own");
}

// A slab lies under the next one and the dark over that. Where nothing comes next a line of it would be left over.
void check_the_dark() {
    const BuiltHall built(make_corner_hall(false));
    const std::vector<Run> runs = find_upper_runs(*built.relief.walls);
    const std::vector<WallMass::Place> places = WallMass(*built.relief.walls).places(runs);
    int under = 0, alone = 0;
    for (const WallMass::Place& place : places) {
        const double x = (place.left + place.right) / 2, y = (place.top + place.bottom) / 2;
        const auto look = [&](double so_far, double across, double below) {
            const bool is_there = std::any_of(places.begin(), places.end(), [&](const WallMass::Place& other) { return across > other.left && across < other.right && below > other.top && below < other.bottom; });
            under += so_far > 0, alone += so_far > 0 && !is_there;
        };
        look(place.under_left, place.left - 1, y), look(place.under_right, place.right + 1, y);
        look(place.under_top, x, place.top - 1), look(place.under_bottom, x, place.bottom + 1);
    }
    if (alone) std::printf("%d of %d sides of slabs reach out into the dark\n", alone, under);
    check(under > 50 && alone == 0, "no slab lies under one that is not there");
}

// The one without a corner, with solid stone around it or without
Relief hall_in_stone(bool in_stone) {
    const RoomCells cells = read_cells(Sheet(), make_corner_hall(false).tiles());
    ReliefBuilder builder(cells.grid, {}, false);
    if (in_stone) builder.stand_in_stone();
    while (builder.step()) {}
    return builder.take();
}

// Where the solid stone around a room meets a wall no slab of it ends as a splinter.
void check_the_slabs() {
    constexpr float kLeast = 3.5f, kSame = 0.01f, kOver = 0.15f;  // the last: a little further it may reach
    int beside = 0, thin = 0;
    for (const int from : {16, 17, 18, 19}) {
        const BuiltHall built(make_corner_hall(false, from));
        const StoreySite site(*built.relief.walls, {}, 0);
        std::vector<Corner> corners;
        lay_slabs(site, corners);
        for (const WallMass::Place& place : WallMass(site.walls).places(site.runs)) {
            const float west = static_cast<float>(place.left), north = static_cast<float>(place.top), east = static_cast<float>(place.right), south = static_cast<float>(place.bottom);
            for (size_t i = 0; i < corners.size(); i += 4) {
                const Corner* const around = &corners[i];
                const auto [left, right] = std::minmax({around[0].x, around[1].x, around[2].x, around[3].x});
                const auto [top, bottom] = std::minmax({around[0].y, around[1].y, around[2].y, around[3].y});
                if (left < west - kSame || right > east + kOver || top < north - kSame || bottom > south + kOver) continue;
                const bool aside = (place.meets_left && left < west + kSame) || (place.meets_right && right > east - kSame);
                const bool below = (place.meets_top && top < north + kSame) || (place.meets_bottom && bottom > south - kSame);
                beside += aside || below;
                thin += (aside && right - left < kLeast) || (below && bottom - top < kLeast);
            }
        }
    }
    if (thin) std::printf("%d of %d slabs beside a wall are splinters\n", thin, beside);
    check(beside > 50 && thin == 0, "no slab beside a wall is a splinter");
}

// Behind the outer edge of a low wall that stone goes on as high as the wall. So no side of the wall stands there: from above it is a black line in the stone.
void check_the_edges() {
    const auto count = [](bool in_stone) {
        const Relief relief = hall_in_stone(in_stone);
        const Walls& walls = *relief.walls;
        int there = 0;
        for (size_t i = 0; i < relief.corners.size(); i += 4) {
            const Corner* const around = &relief.corners[i];
            const auto [left, right] = std::minmax({around[0].x, around[1].x, around[2].x, around[3].x});
            const float south = std::max({around[0].y, around[1].y, around[2].y, around[3].y}), high = std::max({around[0].z, around[1].z, around[2].z, around[3].z});
            if (right - left > 0.01f || std::fabs(static_cast<double>(high) - WallMass(walls).top()) > 0.01) continue;
            // The stone on either side reaches up to the edge of the wall, which is cut back.
            const auto is_stone = [&](double beside) {
                const int column = static_cast<int>(std::floor((static_cast<double>(left) + beside - walls.x()) / kTile));
                return !WallMass::is_built(walls, column, static_cast<int>(std::floor((static_cast<double>(south) - 0.1 + Walls::kCut - walls.y()) / kTile)));
            };
            there += is_stone(-0.5) || is_stone(0.5);
        }
        return there;
    };
    const int as_ever = count(false), in_stone = count(true);
    if (in_stone) std::printf("%d of %d sides of low walls stand in the stone\n", in_stone, as_ever);
    check(as_ever > 0 && in_stone == 0, "no side of a low wall stands in the solid stone");
}

// Where a high wall ends on it one looks at the stones in that wall, between the pale edges on its two sides and up to its crown. The walls themselves have nothing there.
void check_the_ends() {
    const Relief relief = hall_in_stone(true);
    const Walls& walls = *relief.walls;
    const StoreySite site(walls, {}, 0);
    const std::vector<WallMass::End> ends = WallMass(walls).ends();
    std::vector<Corner> corners;
    close_walls(site, corners);
    check(!ends.empty() && std::any_of(ends.begin(), ends.end(), [](const WallMass::End& end) { return end.leans_left && !end.leans_right; }), "the wall of the missing corner ends on the solid stone");
    int open = 0, places = 0, others = 0, over = 0;
    constexpr double kBroken = 1.5, kSame = 0.01;  // The edge of the crown is broken, and shows that much less of them.
    const double low = walls.base() + Walls::kLowRise, high = walls.base() + walls.high(), lean = kTile * walls.lean_aside() / walls.high();
    for (const WallMass::End& end : ends) {
        // They end below the pale ledge, and where another wall rises before them.
        const std::pair<double, double> sides = WallMass::between(site.runs, end.at);
        const auto side_at = [&](bool is_right, double z) {
            const double back = (is_right ? end.leans_right : end.leans_left) ? lean * (z - walls.base()) : 0;
            return std::clamp(is_right ? end.right - back : end.left + back, sides.first, sides.second);
        };
        for (double z = low + 0.3; z < high - kBroken; z += 1.9) {
            const double left = side_at(false, z), right = side_at(true, z);
            for (double x = left + 0.1; x < right; x += 2.3) {
                bool is_there = false;
                for (size_t i = 0; i < corners.size() && !is_there; i += 4) {
                    const Corner* const around = &corners[i];  // upper left, upper right, lower left, lower right
                    const double top = static_cast<double>(around[0].z), bottom = static_cast<double>(around[2].z);
                    if (std::fabs(static_cast<double>(around[0].y) - end.at) > 0.01 || z > top || z < bottom) continue;
                    const double down = (top - z) / (top - bottom);
                    const auto side = [&](size_t upper) { return static_cast<double>(around[upper].x) * (1 - down) + static_cast<double>(around[upper + 2].x) * down; };
                    is_there = x >= side(0) && x <= side(1);
                }
                places++, open += !is_there;
            }
        }
        for (const Corner& corner : corners) {
            const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y), z = static_cast<double>(corner.z);
            const bool is_its_own = std::fabs(y - end.at) < kSame && x > end.left - 4 && x < end.right + 4;
            over += is_its_own && (z > high - kBroken + kSame || x < side_at(false, z) - kSame || x > side_at(true, z) + kSame);
        }
        for (size_t i = 0; i < relief.corners.size(); i += 4) {
            const Corner* const around = &relief.corners[i];
            others += std::all_of(around, around + 4, [&](const Corner& corner) {
                const double x = static_cast<double>(corner.x);
                return std::fabs(static_cast<double>(corner.y) - end.at) < 0.01 && x > end.left - 1 && x < end.right + 1;
            });
        }
    }
    if (open || others) std::printf("%d of %d places are open, %d faces of the walls lie there\n", open, places, others);
    check(places > 50 && open == 0 && others == 0, "nothing but its stones closes it");
    check(over == 0, "and they go neither over the edge of the crown nor out below the foot of its ledge");

    // Its ledge goes down from the crown to that of the low wall, and is as broad. The wall has none of its own.
    const WallMass::End& end = ends.front();
    std::vector<Corner> ledge;
    edge_walls(site, ledge);
    const auto span = [&](const std::vector<Corner>& all, float Corner::* way, bool at_its_foot) {
        std::pair<double, double> found{1e9, -1e9};
        for (const Corner& corner : all) {
            const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y), z = static_cast<double>(corner.z), here = static_cast<double>(corner.*way);
            if (at_its_foot && (z < low + 0.25 || z > low + 2 || std::fabs(y - end.at) > 8 || x < end.left - 20 || (&all != &ledge && x > end.left - 1))) continue;
            found = {std::min(found.first, here), std::max(found.second, here)};
        }
        return found;
    };
    const auto [top, front] = span(ledge, &Corner::y, true);
    const auto [low_top, low_front] = span(relief.corners, &Corner::y, true);
    const auto [bottom, crown] = span(ledge, &Corner::z, false);
    if (std::fabs(top - low_top) > 0.6 || std::fabs(front - low_front) > 0.6) std::printf("it lies from %.1f to %.1f, and that of the low wall from %.1f to %.1f\n", top, front, low_top, low_front);
    check(std::fabs(top - low_top) <= 0.6 && std::fabs(front - low_front) <= 0.6, "its ledge ends as broad as that of the low wall, and beside it");
    check(bottom < low + 0.2 && crown > high && crown < high + 2, "and goes up to its crown");
    int strips = 0;
    for (size_t i = 0; i < relief.corners.size(); i += 4) {
        const Corner* const around = &relief.corners[i];
        const auto [lowest, highest] = std::minmax({around[0].z, around[1].z, around[2].z, around[3].z});
        strips += highest - lowest > 10 && std::all_of(around, around + 4, [&](const Corner& corner) { return std::fabs(static_cast<double>(corner.y) - end.at) < 2; });
    }
    check(strips == 0, "which the wall leaves to it");
}

// So it is with the outer sides of walls beside that stone, at which one looks on the way to another room. Its stones cover all that the walls have there without it.
void check_the_backs() {
    const Relief as_ever = hall_in_stone(false), relief = hall_in_stone(true);
    const StoreySite site(*relief.walls, {}, 0);
    const WallMass mass(site.walls);
    std::vector<Corner> corners;
    back_walls(site, corners);
    const std::vector<WallMass::Back> backs = mass.backs(site.runs);
    check(backs.size() == 1 && backs.front().east, "beside the missing corner a wall has its back to the solid stone");
    if (backs.empty()) return;
    double north = 1e9;
    for (const WallMass::Place& place : mass.places(site.runs)) {
        if (std::fabs(place.left - backs.front().at) < 0.01) north = std::min(north, place.top);
    }
    if (std::fabs(north - backs.front().from) >= 0.01) std::printf("it begins at %.1f, and the stone at %.1f\n", backs.front().from, north);
    check(std::fabs(north - backs.front().from) < 0.01, "and begins where that does");
    const auto sides_of = [&](const std::vector<Corner>& all) {
        std::vector<const Corner*> sides;
        for (size_t i = 0; i < all.size(); i += 4) {
            const auto [left, right] = std::minmax({all[i].x, all[i + 1].x, all[i + 2].x, all[i + 3].x});
            const float high = std::max({all[i].z, all[i + 1].z, all[i + 2].z, all[i + 3].z});
            const double y = static_cast<double>(all[i].y + all[i + 1].y + all[i + 2].y + all[i + 3].y) / 4;
            const bool is_there = std::fabs(static_cast<double>(left) - backs.front().at) < 0.01 && y > backs.front().from && y < backs.front().to;
            if (is_there && right - left < 0.01f && static_cast<double>(high) > mass.top() + 0.5) sides.push_back(&all[i]);
        }
        return sides;
    };
    const std::vector<const Corner*> stones = sides_of(corners);
    const auto is_covered = [&](double y, double z) {
        return std::any_of(stones.begin(), stones.end(), [&](const Corner* around) {  // from one end to the other, and below that the same
            const double top = static_cast<double>(around[0].z), bottom = static_cast<double>(around[2].z), down = (top - z) / (top - bottom);
            const auto end = [&](int at) { return static_cast<double>(around[at].y) * (1 - down) + static_cast<double>(around[at + 2].y) * down; };
            return z <= top && z >= bottom && y >= std::min(end(0), end(1)) && y <= std::max(end(0), end(1));
        });
    };
    int places = 0, open = 0;
    for (const Corner* const around : sides_of(as_ever.corners)) {
        const double y = static_cast<double>(around[0].y + around[1].y + around[2].y + around[3].y) / 4;
        const auto [bottom, top] = std::minmax({around[0].z, around[1].z, around[2].z, around[3].z});
        for (double z = std::max(static_cast<double>(bottom), mass.top()) + 0.2; z < static_cast<double>(top); z += 1.9) places++, open += !is_covered(y, z);
    }
    if (open) std::printf("%d of %d places on the outer side of a wall are open\n", open, places);
    check(places > 50 && open == 0 && sides_of(relief.corners).empty(), "it has the stones of that, and the wall leaves it to them");
}

// And the tops of high walls are as light as that stone, so none of them is one of the dark tops (`is_top` in relief_shaders.h).
void check_the_tops() {
    const auto dark_ones = [](bool in_stone) {
        const Relief relief = hall_in_stone(in_stone);
        return std::count_if(relief.corners.begin(), relief.corners.end(), [](const Corner& corner) {
            const double lit = static_cast<double>(corner.colour >> 24) / 255;
            const bool is_roof = static_cast<int>(corner.u / WallCourses::kRoof) % 2 == 1;
            return is_roof && corner.z > 2 * Walls::kLowRise && std::fabs(lit - WallCourses::kOnEdge) > 0.05;
        });
    };
    const std::ptrdiff_t as_ever = dark_ones(false), in_stone = dark_ones(true);
    if (in_stone) std::printf("%d of %d corners of tops are dark\n", static_cast<int>(in_stone), static_cast<int>(as_ever));
    check(as_ever > 100 && in_stone == 0, "in solid stone no top of a high wall is dark");
}

// Each wall that rises is one part of it, so that nobody has to see one from behind.
void check_the_parts(int floor, const Hall& hall) {
    const std::string name = "floor " + std::to_string(floor) + ": ";
    const BuiltHall built(make_corner_hall(false));
    const StoreySite site(*built.relief.walls, {}, 0);
    const UpperStorey storey = build_upper_storey(site, hall);
    const Run *const west = find(site.runs, WallFrame::kWest), *const east = find(site.runs, WallFrame::kEast);
    if (!west || !east || storey.parts.empty()) return check(false, name + "it has parts");
    const int begin = first_that_rises(storey);
    int at = begin;
    bool follow = storey.mass <= at && at <= storey.walls && storey.walls <= storey.rear && storey.rear <= storey.quads;
    for (const UpperStorey::Part& part : storey.parts) {
        if (part.last > storey.mass) follow = follow && part.first == at && part.last > part.first && part.run < site.runs.size(), at = part.last;
    }
    check(follow && at == storey.quads, name + "every face of what rises belongs to one wall");
    const auto seen_from = [&](double eye, bool passes) {
        int calls = 0, count = 0;
        double left = 1e9, right = -1e9;
        storey.each_seen(begin, storey.quads, eye, passes, [&](int first, int last) {
            calls++, count += last - first;
            for (size_t i = static_cast<size_t>(first) * 4; i < static_cast<size_t>(last) * 4; i++) {
                if (static_cast<double>(storey.corners[i].y) < site.runs.front().at + 20) continue;  // the wall in the north
                left = std::min(left, static_cast<double>(storey.corners[i].x)), right = std::max(right, static_cast<double>(storey.corners[i].x));
            }
        });
        return std::tuple{calls, count, left, right};
    };
    const auto [calls, all, from, to] = seen_from((west->at + east->at) / 2, true);
    check(calls == 1 && all == storey.quads - begin, name + "in the middle of the room one sees all of it at once");
    const auto [some, less, inner, outer] = seen_from(west->at - 50, true);
    check(some > 0 && less < all && inner > west->at + 60 && outer >= east->at, name + "from beyond the western wall one does not see that from behind");
    const auto [others, fewer, first, last] = seen_from(east->at + 50, true);
    check(others > 0 && fewer < all && first <= west->at && last < east->at - 60, name + "nor the eastern one from there");
    const double over = east->at - UpperStorey::kOver / 2;
    check(std::get<1>(seen_from(over, false)) == all && std::get<1>(seen_from(over, true)) == fewer, name + "nor on the way to another hall right over it, where one would look along it");
    constexpr double kHeads = 8;  // those of the pilasters stand before the crown
    TiltedCamera camera;
    camera.aim(1);
    const double high = static_cast<double>(camera.eye().z), eye = west->at + UpperStorey::kOver;
    const auto shown = [&](double x, double z) { return eye + (x - eye) * high / (high - z); };
    double furthest = -1e9;
    for (const UpperStorey::Part& part : storey.parts) {
        if (site.runs[part.run].side != WallFrame::kWest) continue;
        for (size_t i = static_cast<size_t>(part.first) * 4; i < static_cast<size_t>(part.last) * 4; i++) {
            const Corner& corner = storey.corners[i];
            if (static_cast<double>(corner.z) > storey.crown + kHeads) furthest = std::max(furthest, shown(static_cast<double>(corner.x), static_cast<double>(corner.z)));
        }
    }
    const double crown = shown(west->at + UpperStorey::kBehind, storey.crown);
    if (furthest > crown) std::printf("%sit reaches %.1f pixels over the crown\n", name.c_str(), furthest - crown);
    check(furthest < crown, name + "and as long as one sees it there it does not hide the wall below");
}

// It is built while the game goes on, so none of its parts may be large.
void check_the_parts(const std::string& what, const StoreySite& site, const Hall& hall) {
    constexpr size_t kMost = 3000;  // faces
    std::vector<Corner> corners;
    size_t largest = 0;
    int parts = 0;
    for (bool goes_on = true; goes_on; parts++) {
        const size_t before = corners.size();
        goes_on = hall.raise(site, parts, corners);
        largest = std::max(largest, (corners.size() - before) / 4);
    }
    check(parts > 1 && largest < kMost, what + ": it comes in parts, of which none is large: " + std::to_string(largest) + " faces");
}

// Every floor that has one, in halls with low walls and with those of the basement, in both levels of detail, lit and dark
void check_every_floor() {
    const BuiltHall whole(make_hall(0, false)), in_north(make_corner_hall(true)), in_south(make_corner_hall(false)), tall(make_hall(0, true));
    check(tall.relief.tall && tall.relief.walls->high() > whole.relief.walls->high() + 20, "a room with nothing but its lower floor has higher walls");
    const std::vector<Mark> marks{{WallFrame::kNorth, 96, 34, Mark::kPillar}, {WallFrame::kNorth, 128, 34, Mark::kOpening}, {WallFrame::kNorth, 160, 34, Mark::kPillar}, {WallFrame::kNorth, 192, 34, Mark::kLamp},
                                  {WallFrame::kWest, 100, 30, Mark::kPillar}, {WallFrame::kEast, 150, 226, Mark::kOpening}};
    Room jutting = make_hall(0, false);
    add_wall(jutting, 0, {9, 8, InnerWall::kNorth});
    const BuiltHall pier(jutting);
    int halls = 0;
    for (int floor = 0; floor < 14; floor++) {
        const Hall* const hall = Hall::of(floor, false, false);
        if (!hall) continue;
        halls++;
        const auto look = [&](const char* what, const BuiltHall& built, const std::vector<Mark>& has, bool fine, bool is_dark) {
            StoreySite site(*built.relief.walls, has, 0);
            site.fine = fine;
            site.is_dark = is_dark;
            site.dice = 12345;
            StoreyChecks("floor " + std::to_string(floor) + ", " + what, site, *hall).all();
            check_the_parts("floor " + std::to_string(floor) + ", " + what, site, *hall);
        };
        look("a hall", whole, {}, true, false);
        look("a hall with pilasters, doors and a lamp", whole, marks, true, false);
        look("the same from fewer faces", whole, marks, false, false);
        look("the same in the dark", whole, marks, true, true);
        look("without its corner in the north", in_north, {}, true, false);
        look("without its corner in the south", in_south, {}, true, false);
        look("with a pier in the north", pier, {}, true, false);
        look("high walls", tall, {}, true, false);
        check_a_missing_corner(floor, *hall);
        check_a_recess(floor, *hall);
        check_behind_a_wall(floor, *hall);
        check_the_parts(floor, *hall);
    }
    check(halls > 0 && !Hall::of(1, true, false) && !Hall::of(1, false, true) && !Hall::of(-1, false, false) && !Hall::of(14, false, false), "some floors have one, and nothing in the open and no house does");
}

void check_the_bays() {
    const UpperStorey::Rhythm rhythm;
    const Run run{WallFrame::kNorth, 29, 25, 231, 1, 1};
    const std::vector<UpperStorey::Bay> bays = lay_bays(run, {{WallFrame::kNorth, 77, 34, Mark::kWindow}, {WallFrame::kNorth, 179, 34, Mark::kWindow}, {WallFrame::kWest, 60, 30, Mark::kPillar}}, rhythm);
    int with_window = 0;
    for (size_t i = 0; i < bays.size(); i++) {
        const bool window = bays[i].over == Mark::kWindow;
        with_window += window;
        if (window) check(std::fabs(bays[i].middle - 77) < 0.01 || std::fabs(bays[i].middle - 179) < 0.01, "a window is in the middle of its niche");
        if (i) check(bays[i].from == bays[i - 1].to, "one niche stands beside the next");
        check(bays[i].to - bays[i].from > 18 && bays[i].to - bays[i].from < 39, "all are about as wide");
    }
    check(with_window == 2, "every window of this wall has one");
    const std::vector<UpperStorey::Bay> beside = lay_bays(run, {{WallFrame::kNorth, 88, 34, Mark::kPillar}, {WallFrame::kNorth, 128, 34, Mark::kOpening}, {WallFrame::kNorth, 168, 34, Mark::kPillar}}, rhythm);
    const auto has_pillar = [](const std::vector<UpperStorey::Bay>& among, double at) { return std::any_of(among.begin(), among.end(), [at](const UpperStorey::Bay& bay) { return std::fabs(bay.from - at) < 0.01 || std::fabs(bay.to - at) < 0.01; }); };
    check(has_pillar(beside, 88) && has_pillar(beside, 168) && !has_pillar(beside, 128), "a pillar stands over a pillar, and none over a door");
    const std::vector<UpperStorey::Bay> snug = lay_bays(run, {{WallFrame::kNorth, 64, 34, Mark::kWindow}, {WallFrame::kNorth, 88, 34, Mark::kPillar}}, rhythm);
    const auto window = std::find_if(snug.begin(), snug.end(), [](const UpperStorey::Bay& bay) { return bay.over == Mark::kWindow; });
    check(window != snug.end() && window->to == 88 && window->middle == 64, "the one beside a window goes to stand on a pillar that is near");
    const std::vector<UpperStorey::Bay> halved = lay_bays({WallFrame::kWest, 25, 29, 270, 1, 0}, {{WallFrame::kWest, 80, 30, Mark::kPillar}, {WallFrame::kWest, 128, 30, Mark::kPillar}}, rhythm);
    check(std::any_of(halved.begin(), halved.end(), [](const UpperStorey::Bay& bay) { return std::fabs(bay.from - 80) < 0.01 && std::fabs(bay.to - 104) < 0.01; }), "one more halves the way between two");

    // Another floor has wider ones, and each lamp has its own.
    UpperStorey::Rhythm wide{44, 30, 44, 14, 14, 4, true};
    const std::vector<Mark> lamps{{WallFrame::kNorth, 70, 34, Mark::kLamp}, {WallFrame::kNorth, 180, 34, Mark::kLamp}};
    const auto over_lamps = [&](const std::vector<UpperStorey::Bay>& among) { return std::count_if(among.begin(), among.end(), [](const UpperStorey::Bay& bay) { return bay.over == Mark::kLamp && (bay.middle == 70 || bay.middle == 180); }); };
    const std::vector<UpperStorey::Bay> lit = lay_bays(run, lamps, wide);
    check(over_lamps(lit) == 2 && std::all_of(lit.begin(), lit.end(), [&](const UpperStorey::Bay& bay) { return bay.to - bay.from >= wide.least; }), "every lamp is below the middle of a bay");
    wide.over_lamps = false;
    check(over_lamps(lay_bays(run, lamps, wide)) == 0, "where nobody wants that a lamp changes nothing");
}

}  // namespace

int main() {
    check_a_hall();
    check_the_doors();
    check_a_pier();
    check_the_bays();
    check_the_slabs();
    check_the_dark();
    check_the_edges();
    check_the_ends();
    check_the_backs();
    check_the_tops();
    check_every_floor();
    return result();
}
