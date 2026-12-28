// What rises over the walls of the catacombs (view/storey_catacombs.h), besides what holds for every floor (view_test_storeys.h): it says nothing about the doors below
// it, has no gap where two walls meet, goes around a corner that stands out, ends in the dark, and does not become more than a small device can draw. And the heads
// on it have the form that they are drawn from.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <tuple>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/hall.h"
#include "view/matter.h"
#include "view/paint_box.h"
#include "view/skull_form.h"
#include "view/storey_catacombs.h"
#include "view/wall_mass.h"
#include "view_test_halls.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

using Run = UpperStorey::Run;

StoreySite site_in(const BuiltHall& hall, bool fine, uint32_t room = 7) {
    StoreySite site(*hall.relief.walls, {}, 3);
    site.fine = fine;
    site.dice = room;
    return site;
}
UpperStorey raise(const BuiltHall& hall, bool fine, uint32_t room = 7) { return build_upper_storey(site_in(hall, fine, room), hall_of_the_catacombs()); }
int light_of(const Corner& corner) { return static_cast<int>(corner.colour >> 16 & 255); }
bool is_shade(const Corner& corner) { return corner.colour >> 24 == Matter::kShade; }  // whose light is how much of it that swallows

// Walls that stand into the room, where the shelves go around corners
void check_with_walls_inside() {
    for (const InnerWall& wall : {InnerWall{13, 5, InnerWall::kNorth}, InnerWall{9, 7, InnerWall::kWest}}) {
        Room room = make_hall(3, false);
        add_wall(room, 3, wall);
        const BuiltHall hall(room);
        for (const bool fine : {false, true}) StoreyChecks(wall.from == InnerWall::kNorth ? "with a wall from the north" : "with a wall from the west", site_in(hall, fine), hall_of_the_catacombs()).all();
    }
}

// A door changes nothing up there, and neither does whatever else is at the wall.
void check_that_it_tells_nothing() {
    Room room = make_hall(3, false);
    for (int along = 14; along < 18; along++) {
        for (int deep = 0; deep < kHallRoof + kHallWall; deep++) {
            for (const auto& [column, row] : {std::pair{along, deep}, std::pair{deep, along}}) room.at(Map::kWalls, column, row) = room.at(Map::kCeiling, column, row) = 0;
        }
    }
    const BuiltHall with(room), without(make_hall(3, false));
    const UpperStorey one = raise(with, true), other = raise(without, true);
    const size_t first = static_cast<size_t>(one.mass) * 4, second = static_cast<size_t>(other.mass) * 4;
    check(one.corners.size() - first == other.corners.size() - second && std::memcmp(&one.corners[first], &other.corners[second], (one.corners.size() - first) * sizeof(Corner)) == 0,
          "it is the same with a door and without");
    const UpperStorey again = raise(without, true), beside = raise(without, true, 8);
    check(again.corners.size() == other.corners.size() && std::memcmp(again.corners.data(), other.corners.data(), other.corners.size() * sizeof(Corner)) == 0, "a room always has the same heads");
    check(beside.corners.size() != other.corners.size() || std::memcmp(beside.corners.data(), other.corners.data(), other.corners.size() * sizeof(Corner)) != 0, "and another room has others");
}

// Whether some of its faces has a corner there.
bool has_corner(const std::vector<Corner>& corners, double x, double y, double z) {
    return std::any_of(corners.begin(), corners.end(), [&](const Corner& corner) {
        return std::fabs(static_cast<double>(corner.x) - x) < 0.02 && std::fabs(static_cast<double>(corner.y) - y) < 0.02 && std::fabs(static_cast<double>(corner.z) - z) < 0.02;
    });
}

// In a corner the stones of two walls lean on each other, in one line all the way up: so many corners there belong to both, from one height to another.
int count_shared(const std::vector<Corner>& one, const std::vector<Corner>& other, const Run& north, bool east, double low, double high) {
    return static_cast<int>(std::count_if(one.begin(), one.end(), [&](const Corner& corner) {
        const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y), z = static_cast<double>(corner.z), back = north.at - y;
        return z > low && z < high && std::fabs((east ? x - north.to : north.from - x) - back) < 0.01 && has_corner(other, x, y, z);
    }));
}

void check_the_corners() {
    const std::vector<Run> runs{{WallFrame::kNorth, 29, 25, 231, 1, 1}, {WallFrame::kWest, 25, 29, 270, 1, 0}, {WallFrame::kEast, 231, 29, 270, 1, 0}};
    const BuiltHall hall(make_hall(3, false));
    for (const bool fine : {false, true}) {
        StoreySite site = site_in(hall, fine);
        site.runs = runs;
        const Catacombs place(site);
        std::vector<Corner> north, sides;
        constexpr double kCrown = 29 + UpperStorey::kBehind, kWest = 25 + UpperStorey::kBehind, kEast = 231 - UpperStorey::kBehind;
        for (int i = 0; i < place.pieces(); i++) {
            std::vector<Corner>& all = i < 3 ? north : sides;
            const size_t before = all.size();
            place.build(i, all);
            check(all.size() > before && all.size() % 4 == 0, "each piece has something");
        }
        double out = 0;  // the furthest that anything stands before the crown of the wall below
        for (const Corner& corner : north) out = std::max(out, static_cast<double>(corner.y) - kCrown);
        for (const Corner& corner : sides) out = std::max(out, std::min(static_cast<double>(corner.x) - kWest, kEast - static_cast<double>(corner.x)));
        check(out < 0.01, "nothing stands before the crown of the wall below: " + std::to_string(out));
        for (int which = 0; which < (fine ? CatacombRow::kRows : CatacombRow::kFewer); which++) {
            const CatacombRow row = CatacombRow::number(which), next = CatacombRow::number(which + 1);
            check(next.front > row.front && next.foot > row.foot && next.size < row.size, "each row lies further back, higher, and is smaller");
            for (const bool east : {false, true}) {
                const int shared = count_shared(north, sides, runs.front(), east, 34 + row.foot, 34 + next.foot);
                check(shared >= (fine ? 6 : 2), "two walls meet in one line: " + std::to_string(shared));
            }
        }
    }
}

// Upright stones stand along the north and in both of its corners, one upon the other. At the sides one would see them from above and take them for planks that lie across the shelves.
void check_the_upright_stones() {
    const BuiltHall hall(make_hall(3, false));
    for (const bool fine : {false, true}) {
        StoreySite site = site_in(hall, fine);
        site.runs = {{WallFrame::kNorth, 29, 25, 231, 1, 1}, {WallFrame::kWest, 25, 29, 270, 1, 0}, {WallFrame::kEast, 231, 29, 270, 1, 0}};
        const Catacombs place(site);
        std::vector<Corner> corners;
        for (int i = 0; i < place.pieces(); i++) place.build(i, corners);
        const double low = 34 + CatacombRow::number(1).foot, high = 34 + CatacombRow::number(2).foot;
        int north = 0, in_corners = 0, sides = 0;
        for (size_t i = 0; i < corners.size(); i += 4) {
            if (is_shade(corners[i])) continue;
            const auto [least, most] = std::minmax_element(&corners[i], &corners[i] + 4, [](const Corner& a, const Corner& b) { return a.z < b.z; });
            constexpr double kWorn = 1.5;  // Only such a stone reaches from one shelf to the next, but for the edges that are worn off.
            if (std::fabs(static_cast<double>(least->z) - low) > kWorn || std::fabs(static_cast<double>(most->z) - high) > kWorn) continue;
            const double x = static_cast<double>(least->x), y = static_cast<double>(least->y);
            const bool is_aside = x < 45 || x > 211;
            north += !is_aside, in_corners += is_aside && y < 45, sides += is_aside && y >= 45;
        }
        check(north >= 6 && in_corners >= 8 && sides == 0, "upright stones carry the shelves in the north and in the corners, and none lies across those at the sides: " + std::to_string(sides));
    }
}

// Where the shelves go: around a corner that stands out up to the wall behind it, along the front of a wide pier, and on no narrow one.
void check_the_ways() {
    constexpr WallFrame::Side kNorth = WallFrame::kNorth, kWest = WallFrame::kWest, kEast = WallFrame::kEast;
    const auto are = [](const std::vector<Run>& runs, const std::vector<Catacombs::Way>& wanted, const char* what) {
        const std::vector<Catacombs::Way> ways = Catacombs::ways(runs);
        const auto same = [](const Catacombs::Way& a, const Catacombs::Way& b) {
            return a.run.side == b.run.side && a.is_pier == b.is_pier && std::fabs(a.run.at - b.run.at) + std::fabs(a.run.from - b.run.from) + std::fabs(a.run.to - b.run.to) + std::fabs(a.run.begins - b.run.begins) + std::fabs(a.run.ends - b.run.ends) < 0.01;
        };
        check(ways.size() == wanted.size() && std::equal(ways.begin(), ways.end(), wanted.begin(), same), std::string("the shelves go along ") + what);
        for (const Catacombs::Way& way : ways) {
            if (ways.size() != wanted.size() || !std::any_of(wanted.begin(), wanted.end(), [&](const Catacombs::Way& other) { return same(way, other); })) {
                std::printf("  side %d at %.1f from %.1f to %.1f, %.0f %.0f%s\n", way.run.side, way.run.at, way.run.from, way.run.to, way.run.begins, way.run.ends, way.is_pier ? ", a pier" : "");
            }
        }
    };
    const Run west{kWest, 25, 29, 270, 1, 0}, east{kEast, 231, 29, 270, 1, 0};
    const CatacombRow last = CatacombRow::number(CatacombRow::kRows);
    const double past = last.front + last.deep() + 1;  // So far the wall behind a corner goes on.
    are({{kNorth, 29, 25, 231, 1, 1}, west, east}, {{{kNorth, 29, 25, 231, 1, 1}}, {west}, {east}}, "the walls of a plain room");
    // Behind a pier those of a storey go on only as far as one sees past it.
    are({{kNorth, 29, 25, 95, 1, 0}, {kNorth, 29, 145, 231, 0, 1}, {kNorth, 79, 80, 160, -1, -1}, west, east},
        {{{kNorth, 29, 25, 80 + past, 1, 0}}, {{kNorth, 29, 160 - past, 231, 0, 1}}, {{kNorth, 79, 80, 160, 0, 0}, true}, {west}, {east}}, "a wide pier and the wall behind it");
    are({{kNorth, 29, 25, 231, 1, 1}, {kNorth, 79, 80, 160, -1, -1}, west, east}, {{{kNorth, 29, 25, 80 + past, 1, 0}}, {{kNorth, 29, 160 - past, 231, 0, 1}}, {{kNorth, 79, 80, 160, 0, 0}, true}, {west}, {east}},
        "a wide pier and all of the wall behind it");
    are({{kNorth, 29, 25, 231, 1, 1}, {kNorth, 79, 100, 140, -1, -1}, west, east}, {{{kNorth, 29, 25, 231, 1, 1}}, {west}, {east}}, "the wall behind a narrow pier");
    // Both sides of it are not equally far back.
    are({{kNorth, 29, 25, 95, 1, 0}, {kNorth, 53, 145, 231, 0, 1}, {kNorth, 79, 80, 160, -1, -1}, west, east},
        {{{kNorth, 29, 25, 80 + past, 1, 0}}, {{kNorth, 53, 160 - past, 231, 0, 1}}, {{kNorth, 79, 80, 160, 0, 0}, true}, {west}, {east}},
        "a pier between two walls");
    are({{kNorth, 29, 25, 95, 1, 0}, {kNorth, 53, 105, 231, 0, 1}, {kNorth, 79, 80, 120, -1, -1}, west, east},
        {{{kNorth, 29, 25, 80 + past, 1, 0}}, {{kEast, 80, 29, 53, 1, -1}}, {{kNorth, 53, 80, 231, -1, 1}}, {west}, {east}}, "the nearer one of two walls beside a narrow pier");
    // The storey has a wall at the side there itself, which is drawn only for whoever sees its face.
    const Run inner{kEast, 150, 29, 79, 1, -1}, outer{kEast, 231, 79, 270, 1, 0};
    are({{kNorth, 29, 25, 165, 1, 0}, {kNorth, 79, 150, 231, -1, 1}, west, inner, outer}, {{{kNorth, 29, 25, 150 + past, 1, 0}}, {inner}, {{kNorth, 79, 150, 231, -1, 1}}, {west}, {outer}}, "a corner of the room that is walled up");
}

void check_a_pier() {
    const BuiltHall hall(make_hall(3, false));
    const auto count = [&](const Run& pier, float left, float right, float top, float bottom) {
        StoreySite site = site_in(hall, true);
        site.runs = {{WallFrame::kNorth, 29, 25, 231, 1, 1}, pier};
        const Catacombs place(site);
        std::vector<Corner> corners;
        for (int i = 0; i < place.pieces(); i++) place.build(i, corners);
        return std::count_if(corners.begin(), corners.end(), [&](const Corner& corner) { return corner.x > left && corner.x < right && corner.y > top && corner.y < bottom && light_of(corner) > 40; });
    };
    const Run wide{WallFrame::kNorth, 79, 80, 160, -1, -1}, narrow{WallFrame::kNorth, 79, 100, 140, -1, -1};
    check(count(wide, 88, 152, 60, 83) > 400, "rows stand on the front of a wide pier");
    check(count(wide, 40, 79.9f, 34, 83) == 0 && count(wide, 160.1f, 210, 34, 83) == 0, "and nothing at its sides, where they end at an upright stone");
    check(count(narrow, 90, 150, 33, 83) == 0, "but nothing stands on a narrow one");
    check(count(narrow, 100, 140, 5, 32) > 400, "behind which the rows go on");
}

// In the south it is lost in the dark like the walls, and nothing of it is brighter than all the light there is.
void check_the_dark() {
    const BuiltHall hall(make_hall(3, false));
    const Walls& walls = *hall.relief.walls;
    const UpperStorey storey = raise(hall, true);
    const double south = WallMass(walls).south();
    int lit = 0, brightest = 0, heads = 0;
    for (size_t i = static_cast<size_t>(storey.mass) * 4; i < storey.corners.size(); i++) {
        const Corner& corner = storey.corners[i];
        lit += static_cast<double>(corner.y) > south + UpperStorey::kFades && light_of(corner) != (is_shade(corner) ? 255 : 0);
        brightest = std::max(brightest, light_of(corner)), heads++;
    }
    check(heads > 4000 && lit == 0, "south of the room it is dark");
    check(brightest <= 255, "it has no light of its own");
}

// In a room with light of its own one sees both sides at once. There are fewer heads than a lamp finds in the dark, and what lies higher up is swallowed: by faces that go from one end
// of such a wall to the other over all that lies there. The north is the same, but the ledge is as pale as its edge there, along every wall: one sees it between the heads.
void check_the_sides_in_the_light() {
    const BuiltHall hall(make_hall(3, false));
    const double crown = hall.relief.walls->base() + hall.relief.walls->high();
    struct Seen {
        std::vector<Corner> north;
        int heads = 0, over = 0, late = 0;  // at the sides: corners of heads and bones, of what swallows their light, and of heads that come after that
        double swallowed[CatacombRow::kFewer + 1] = {};  // at the foot of each row, on average
        double from = 1e6, to = -1e6;                    // how far that goes along the walls,
        Run west{};                                      // one of which this is
        bool is_black = true;  // at the top
    };
    const auto look = [&](bool fine, bool is_dark) {
        StoreySite site = site_in(hall, fine);
        site.is_dark = is_dark;
        const Catacombs place(site);
        const UpperStorey::Stand stand = place.stand();
        Seen seen;
        seen.west = *std::find_if(stand.runs.begin(), stand.runs.end(), [](const Run& run) { return run.side == WallFrame::kWest; });
        int corners_at[CatacombRow::kFewer + 1] = {};
        for (int i = 0, begun = -1; i < place.pieces(); i++) {
            const int run = static_cast<int>(stand.of_part[static_cast<size_t>(i)]);
            const bool is_north = stand.runs[static_cast<size_t>(run)].side == WallFrame::kNorth;
            std::vector<Corner> corners;
            place.build(i, is_north ? seen.north : corners);
            for (size_t k = 0; k + 3 < corners.size(); k += 4) {
                const Corner* const face = &corners[k];
                const auto [first, last] = std::minmax({face[0].y, face[1].y, face[2].y, face[3].y});
                if (is_shade(face[0]) && last - first > 12) {  // A socket is smaller, and so is what lies around the foot of a head.
                    begun = run;
                    for (int n = 0; n < 4; n++) {
                        const double up = static_cast<double>(face[n].z) - crown;
                        seen.over++, seen.from = std::min(seen.from, static_cast<double>(first)), seen.to = std::max(seen.to, static_cast<double>(last));
                        seen.is_black = seen.is_black && (up < UpperStorey::kHigh - crown - 1 || light_of(face[n]) == 255);
                        for (int row = 0; row <= CatacombRow::kFewer; row++) {
                            if (std::fabs(up - CatacombRow::number(row).foot) < 0.05) seen.swallowed[row] += light_of(face[n]) / 255.0, corners_at[row]++;
                        }
                    }
                } else if ((face[0].colour >> 24 & 63) == Matter::kBone) {
                    seen.heads += 4, seen.late += begun == run ? 4 : 0;
                }
            }
        }
        for (int row = 0; row <= CatacombRow::kFewer; row++) seen.swallowed[row] /= std::max(corners_at[row], 1);
        return seen;
    };
    for (const bool fine : {false, true}) {
        const Seen dark = look(fine, true), lit = look(fine, false);
        const double ledge = CatacombRow::number(0).foot;
        size_t same = 0, paler = 0;
        for (size_t i = 0; i < std::min(dark.north.size(), lit.north.size()); i++) {
            Corner corner = dark.north[i];
            const Corner& there = lit.north[i];
            if (std::fabs(static_cast<double>(corner.z) - crown - ledge) < 1 && corner.u != there.u) corner.u = there.u, corner.v = there.v, paler++;
            same += std::memcmp(&corner, &there, sizeof(Corner)) == 0;
        }
        check(same == dark.north.size() && same == lit.north.size() && paler > 0, "the north is the same in the dark and in the light, but for the ledge");
        check(lit.heads > dark.heads * 3 / 10 && lit.heads < dark.heads * 8 / 10, "at the sides of a room with light there are fewer: " + std::to_string(lit.heads) + " corners of " + std::to_string(dark.heads));
        check(dark.over == 0 && lit.over > 0 && lit.late == 0, "and something lies over all of them, which is not there in the dark");
        check(lit.from < lit.west.from + 0.1 && lit.to > lit.west.to - 0.1, "from one end of the wall to the other");
        check(lit.swallowed[1] < 0.45 && lit.swallowed[2] > 0.3 && lit.swallowed[2] < 0.6 && lit.swallowed[3] > 0.6 && lit.swallowed[4] > 0.85 && lit.is_black,
              "so the lowest two rows are seen, the third is a hint, and it ends in the dark");
    }
}

// Where such a wall ends at a corner that stands out, what swallows its light has faded: the heads around that are seen as in the north, and some of them reach over it.
void check_a_corner_in_the_light() {
    const BuiltHall hall(make_hall(3, false));
    for (const bool fine : {false, true}) {
        for (const double deep : {16.0, 90.0}) {  // shorter than what it needs for that, and longer
            StoreySite site = site_in(hall, fine);
            site.is_dark = false;
            site.runs = {{WallFrame::kNorth, 29, 25, 165, 1, 0}, {WallFrame::kNorth, 29 + deep, 150, 231, -1, 1}, {WallFrame::kWest, 25, 29, 270, 1, 0}, {WallFrame::kEast, 231, 29 + deep, 270, 1, 0}};
            const Catacombs place(site);
            const UpperStorey::Stand stand = place.stand();
            double at_corner = 0, before = 0;
            for (int i = 0; i < place.pieces(); i++) {
                const Run& run = stand.runs[stand.of_part[static_cast<size_t>(i)]];
                if (run.side == WallFrame::kNorth || run.ends >= 0) continue;
                std::vector<Corner> corners;
                place.build(i, corners);
                for (size_t k = 0; k + 3 < corners.size(); k += 4) {
                    const auto [first, last] = std::minmax({corners[k].y, corners[k + 1].y, corners[k + 2].y, corners[k + 3].y});
                    if (!is_shade(corners[k]) || last - first < 10) continue;
                    for (int n = 0; n < 4; n++) {
                        const Corner& corner = corners[k + static_cast<size_t>(n)];
                        const double to_corner = run.to - std::fabs(static_cast<double>(corner.x) - run.at) - static_cast<double>(corner.y), swallows = light_of(corner) / 255.0;
                        if (std::fabs(to_corner) < 0.1) at_corner = std::max(at_corner, swallows);
                        else before = std::max(before, swallows);
                    }
                }
            }
            check(at_corner == 0 && before > (deep > 50 ? 0.9 : 0.1), "at a corner that stands out nothing is swallowed: " + std::to_string(at_corner) + ", and before it " + std::to_string(before));
        }
    }
}

// Behind the heads a wall goes up from each shelf. The dark below its blocks begins at the foot of that, or the blocks themselves reach it without a gap, or one would look out
// between them, along the whole wall.
void check_behind_the_heads() {
    const BuiltHall hall(make_hall(3, false));
    const double crown = hall.relief.walls->base() + hall.relief.walls->high();
    for (const bool fine : {false, true}) {
        StoreySite site = site_in(hall, fine);
        site.is_dark = false;
        const Catacombs place(site);
        const UpperStorey::Stand stand = place.stand();
        int walls = 0, open = 0;
        for (int i = 0; i < place.pieces(); i++) {
            std::vector<Corner> corners;
            place.build(i, corners);
            const Run& run = stand.runs[stand.of_part[static_cast<size_t>(i)]];
            const bool is_north = run.side == WallFrame::kNorth;
            const auto along = [&](const Corner& corner) { return static_cast<double>(is_north ? corner.x : corner.y); };
            const auto lies = [&](const Corner& corner, double back, double up) {
                return std::fabs(std::fabs(static_cast<double>(is_north ? corner.y : corner.x) - run.at) - back) < 0.01 && std::fabs(static_cast<double>(corner.z) - crown - up) < 0.01;
            };
            for (int which = 0; which < (fine ? CatacombRow::kRows : CatacombRow::kFewer); which++) {
                const double foot = CatacombRow::number(which).foot, back = CatacombRow::number(which + 1).front + 1.1;
                for (size_t k = 0; k + 3 < corners.size(); k += 4) {
                    if (!lies(corners[k + 2], back, foot) || !lies(corners[k + 3], back, foot) || static_cast<double>(corners[k].z) - crown < foot + 1) continue;
                    constexpr double kLater = 0.3;  // The dark of one piece begins a little later than its wall, where that of the piece before still goes on.
                    std::vector<std::pair<double, double>> behind;
                    for (size_t n = 0; n + 3 < corners.size(); n += 4) {
                        if (lies(corners[n], back, foot) && lies(corners[n + 1], back, foot)) behind.emplace_back(along(corners[n]), along(corners[n + 1]));
                    }
                    std::sort(behind.begin(), behind.end());
                    double closed_to = along(corners[k + 2]) + kLater;
                    for (const auto& [from, to] : behind) closed_to = from < closed_to + 0.01 ? std::max(closed_to, to) : closed_to;
                    walls++, open += closed_to < along(corners[k + 3]) - kLater;
                }
            }
        }
        check(walls >= (fine ? 30 : 24) && open == 0, "nobody looks out behind the heads: " + std::to_string(open) + " of " + std::to_string(walls) + " walls are open at their foot");
    }
}

// The pieces of a wall at a side come one after the other. Seen from above and from the south the shelves of the next one lie over what stands below them and a little further north.
void check_that_no_head_is_cut_off() {
    const BuiltHall hall(make_hall(3, false));
    const double crown = hall.relief.walls->base() + hall.relief.walls->high();
    int seen = 0, cut = 0;
    double most = 0;
    for (const uint32_t lot : {5u, 6u, 77u, 410u, 1203u, 2222u, 3001u, 4000u}) {
        for (const int how : {0, 1, 2, 3}) {
            StoreySite site = site_in(hall, how % 2 == 0);
            site.is_dark = how > 1;
            site.dice = lot;
            const Catacombs place(site);
            const UpperStorey::Stand stand = place.stand();
            std::vector<std::vector<Corner>> pieces(static_cast<size_t>(place.pieces()));
            for (size_t i = 0; i < pieces.size(); i++) place.build(static_cast<int>(i), pieces[i]);
            for (size_t i = 0; i + 1 < pieces.size(); i++) {
                const Run& run = stand.runs[stand.of_part[i]];
                if (stand.of_part[i] != stand.of_part[i + 1] || run.side == WallFrame::kNorth) continue;
                double next = 1e6;
                for (const Corner& corner : pieces[i + 1]) {
                    if (corner.colour >> 24 != Matter::kBone && !is_shade(corner)) next = std::min(next, static_cast<double>(corner.y));
                }
                for (const Corner& corner : pieces[i]) {
                    if (corner.colour >> 24 != Matter::kBone) continue;
                    const double back = std::fabs(static_cast<double>(corner.x) - run.at), up = static_cast<double>(corner.z) - crown;
                    int row = 0;
                    while (row < CatacombRow::kRows && CatacombRow::number(row + 1).foot < up + 1) row++;
                    constexpr double kNorthwards = 0.559 / 0.829;  // goes the way of an eye as it goes down
                    const CatacombRow above = CatacombRow::number(row + 1);
                    const double over = static_cast<double>(corner.y) + (above.foot - up) * kNorthwards - next;
                    seen++;
                    if (back > above.front - 1 && over > 0.3) cut++, most = std::max(most, over);
                }
            }
        }
    }
    if (cut) std::printf("%d of %d corners of heads lie up to %.2f behind the shelves of the next piece\n", cut, seen, most);
    check(seen > 1000 && cut == 0, "no head is cut off where the next piece of its wall begins");
}

// The flames of a lamp burn below the ledge. There it looks out of the wall as the worn stones below it do, or none of their light would fall on it.
void check_the_ledge_beside_a_lamp() {
    const BuiltHall hall(make_hall(3, false));
    const double crown = hall.relief.walls->base() + hall.relief.walls->high();
    for (const bool fine : {true, false}) {
        StoreySite site = site_in(hall, fine);
        site.is_dark = true;
        site.marks.clear();
        const Run north = *std::find_if(site.runs.begin(), site.runs.end(), [](const Run& run) { return run.side == WallFrame::kNorth; });
        const double lamp = (north.from + north.to) / 2;
        const double palest = painted(PaintBox::kLinen, Matter::kStone).column;
        struct Ledge {
            double pale = 0, up = 2;  // so much of it has the palest stones, and so far up looks what looks up least
        };
        const auto look = [&](double least, double most) {  // so far from the lamp
            const Catacombs place(site);
            const UpperStorey::Stand stand = place.stand();
            Ledge ledge;
            double count = 0;
            for (int i = 0; i < place.pieces(); i++) {
                const Run& run = stand.runs[stand.of_part[static_cast<size_t>(i)]];
                if (run.side != WallFrame::kNorth || std::fabs(run.at - north.at) > 1) continue;
                std::vector<Corner> corners;
                place.build(i, corners);
                for (const Corner& corner : corners) {
                    const double up = static_cast<double>(corner.z) - crown, far = std::fabs(static_cast<double>(corner.x) - lamp);
                    if (corner.colour >> 24 == Matter::kBone || is_shade(corner) || up < 0.9 || up > CatacombRow::number(0).foot + 0.01 || far < least || far > most || light_of(corner) < 60) continue;
                    const double aside = (static_cast<double>(corner.colour & 255) - 128) / 127, out = (static_cast<double>(corner.colour >> 8 & 255) - 128) / 127;
                    ledge.pale += std::fabs(static_cast<double>(corner.u) - palest) < 0.5, count++;
                    ledge.up = std::min(ledge.up, std::sqrt(std::max(1 - aside * aside - out * out, 0.0)));
                }
            }
            ledge.pale /= std::max(count, 1.0);
            return ledge;
        };
        const Ledge without = look(0, 20);
        site.marks.push_back({WallFrame::kNorth, lamp, north.at, UpperStorey::Mark::kLamp});
        const Ledge beside = look(0, 20), further = look(90, 200);
        std::printf("the palest stones: %.2f of the ledge beside a lamp, %.2f further away, %.2f where there is none. Its front looks up by %.2f, or %.2f\n", beside.pale, further.pale, without.pale, beside.up, without.up);
        check(beside.pale > 0.95 && beside.up > 0.7 && beside.up > without.up, "beside a lamp in the dark the ledge has its palest stones, and they look up");
        check(further.pale <= 0 && without.pale <= 0, "and only there");
        site.is_dark = false;
        check(look(0, 20).pale <= 0, "in a room with light of its own it is as it was");
    }
}

void check_the_cost() {
    const BuiltHall hall(make_hall(3, false));
    const auto rise = [&](bool fine) {
        StoreySite site = site_in(hall, fine);
        site.is_dark = true;  // where there are the most
        const UpperStorey storey = build_upper_storey(site, hall_of_the_catacombs());
        return storey.quads - storey.mass;
    };
    const int few = rise(false), many = rise(true);
    std::printf("a room of one screen: %d faces, %d in the lighter qualities\n", many, few);
    check(many < 13000 && few < 3900 && few < many / 3, "it is not too much, and less in the lighter qualities");
}

// Half as wide a head is so far down, wherever in its depth that is
double half_as_wide(double down) {
    double wide = 0;
    for (double deep = -1.3; deep < 1.3; deep += 0.05) {
        for (double aside = wide; aside < 1.3 && SkullForm::way_to({aside, down, deep}) < 0; aside += 0.005) wide = aside;
    }
    return wide;
}

// The heads are those of the drawing on the same walls (catacombs/prisoner), which is 8 pixels wide: 4 in its first row, 6 in the second, and all of them from the third one down to the
// cheekbones. Otherwise it would be an onion. The jaw is half as wide. And it has three dark places, two sockets and the hole of its nose below them, two pixels wide and high.
void check_the_form() {
    constexpr double kPixel = 0.25;
    double top = 0;
    while (half_as_wide(top - 0.01) > 0) top -= 0.01;
    const double rows[] = {half_as_wide(top + 0.5 * kPixel), half_as_wide(top + 1.5 * kPixel), half_as_wide(top + 2.5 * kPixel), half_as_wide(top + 3.5 * kPixel), half_as_wide(0.5), half_as_wide(1.2)};
    check(rows[0] > 0.4 && rows[0] < 0.65 && rows[1] > 0.7 && rows[1] < 0.95, "its crown is round: " + std::to_string(rows[0]) + ", " + std::to_string(rows[1]));
    check(rows[2] > 0.94 && rows[3] > 0.97 && rows[4] > 0.97 && std::max(rows[3], rows[4]) < 1.05, "and from its third row on it is as wide as at the cheekbones: " + std::to_string(rows[2]) + ", " + std::to_string(rows[4]));
    check(rows[5] > 0.45 && rows[5] < 0.65, "its jaw is half as wide: " + std::to_string(rows[5]));
    size_t last = 1000;
    for (int number = 0; number < 2 * SkullForm::kDetails; number++) {
        const int i = number % SkullForm::kDetails;
        const bool all_around = number >= SkullForm::kDetails;
        if (i == 0) last = 1000;
        const SkullForm& form = SkullForm::of(static_cast<SkullForm::Detail>(i), all_around);
        const std::string name = "form " + std::to_string(i) + (all_around ? " from all sides: " : ": ");
        check(form.faces.size() < last, name + "it has fewer faces than the one before");
        last = form.faces.size();
        double furthest = 0, shortest = 1, wide = 0, crown = 0, chin = 0, least_dark = 1, sockets_end = -9, nose_wide = 0, nose_from = 9, nose_to = -9;
        int light_left = 0, hollows = 0, turned_over = 0;
        for (const SkullForm::Face& face : form.faces) {
            hollows += face.is_hollow;
            const bool is_nose = face.is_hollow && std::all_of(std::begin(face.around), std::end(face.around), [](const SkullForm::Point& point) { return std::fabs(point.at.x) < 0.3 && point.at.y > 0.45 && point.at.y < 1.1; });
            check(!hollows || face.is_hollow, name + "what goes in lies over all of the skin");
            const Vector out = cross(face.around[2].at - face.around[0].at, face.around[3].at - face.around[1].at);
            for (const SkullForm::Point& point : face.around) {
                turned_over += !face.is_hollow && dot(out, point.way) <= 0;
                if (!all_around || !face.is_hollow) furthest = std::max(furthest, std::fabs(SkullForm::way_to(point.at)));
                shortest = std::min(shortest, length(point.way));
                check(point.open >= 0 && point.open <= 1, name + "its light is a part of all light");
                const double far = std::fabs(point.at.x);
                if (is_nose) nose_wide = std::max(nose_wide, 2 * far), nose_from = std::min(nose_from, point.at.y), nose_to = std::max(nose_to, point.at.y);
                if (face.is_hollow) {
                    if (far > 0.4) least_dark = std::min(least_dark, point.open), sockets_end = std::max(sockets_end, point.at.y);
                    continue;
                }
                wide = std::max(wide, far);
                if (point.at.y < -0.5) crown = std::max(crown, far);
                if (point.at.y > 1.3) chin = std::max(chin, far);
                light_left += point.open < 0.95 && point.at.y > 0.45 && point.at.y < 0.95;
            }
        }
        check(shortest > 0.99 && furthest < (all_around ? 0.08 : 0.01), name + "its corners lie on the skin of the form, or close to it where a face has to be flat, " + std::to_string(furthest));
        check(turned_over == 0, name + "all of its skin looks out, " + std::to_string(turned_over) + " corners do not");
        check(nose_wide > 0.4 && nose_wide < 0.55 && nose_to - nose_from > 0.38 && nose_to - nose_from < 0.55, name + "it has a nose, or one would see masks");
        check(hollows >= 3 && least_dark > 0.8 && sockets_end < 0.7, name + "its sockets are black");
        check(wide > 0.94 && wide < 1.05 && light_left == 0, name + "lightest it is at the cheekbones");
        check(crown > (i >= SkullForm::kLeast ? 0.45 : 0.75) * wide && chin < 0.65 * wide, name + "round at the crown and narrow at the chin: " + std::to_string(crown) + ", " + std::to_string(chin));
        // It has the same left and right.
        const auto key = [](const Vector& at, bool turned) { return std::tuple(std::lround((turned ? -at.x : at.x) * 1000), std::lround(at.y * 1000), std::lround(at.z * 1000)); };
        std::multiset<std::tuple<long, long, long>> right, left;
        for (const SkullForm::Face& face : form.faces) {
            for (const SkullForm::Point& point : face.around) right.insert(key(point.at, false)), left.insert(key(point.at, true));
        }
        check(right == left, name + "its left side is that of a mirror");
    }
}

using Quad = std::array<Vector, 4>;
Quad quad_of(const Corner* around) {
    Quad quad;
    for (size_t k = 0; k < 4; k++) quad[k] = {static_cast<double>(around[k].x), static_cast<double>(around[k].y), static_cast<double>(around[k].z)};
    return quad;
}
// How far along this way a line meets a face: below 0 behind its beginning, and kNever if it goes past it
constexpr double kNever = 1e9;
double far_to(const Quad& face, const Vector& from, const Vector& way) {
    constexpr double kOnEdge = 1e-3;
    double next = kNever;
    for (const size_t half : {1u, 2u}) {
        const Vector one = face[half] - face[0], other = face[half + 1] - face[0], begin = from - face[0], across = cross(way, other), turned = cross(begin, one);
        const double all = dot(one, across);
        if (std::fabs(all) < 1e-9) continue;
        const double first = dot(begin, across) / all, second = dot(way, turned) / all, far = dot(other, turned) / all;
        if (first > -kOnEdge && second > -kOnEdge && first + second < 1 + kOnEdge && std::fabs(far) < std::fabs(next)) next = far;
    }
    return next;
}

// How far something flat lies before the face of bone next to it, over all of it and along the way that it looks
struct Before {
    struct Bone {
        Quad at;
        Vector out;  // roughly
    };
    double least = kNever, most = -kNever;
    int count = 0;

    void look(const Quad& hollow, const std::vector<Bone>& bones) {
        constexpr int kSteps = 12;
        const auto& [a, b, c, d] = hollow;
        const Vector flat = unit(cross(c - a, d - b));
        count++;
        for (int step = 0; step < (kSteps + 1) * (kSteps + 1); step++) {
            const double right = static_cast<double>(step % (kSteps + 1)) / kSteps, down = static_cast<double>(step / (kSteps + 1)) / kSteps;
            const Vector place = (a * (1 - right) + b * right) * (1 - down) + (d * (1 - right) + c * right) * down;
            double next = kNever;
            for (const Bone& bone : bones) {
                const double far = far_to(bone.at, place, flat);
                if (std::fabs(far) < std::fabs(next)) next = dot(flat, bone.out) < 0 ? far : -far;
            }
            least = std::min(least, next), most = std::max(most, next);
        }
    }
    void judge(const std::string& what, double smallest, double largest) const {
        std::printf("%s: %d dark places, from %.4f to %.4f before the bone\n", what.c_str(), count, least, most);
        check(count >= 3 && least > 0.8 * SkullForm::kBefore * smallest && most < 1.2 * SkullForm::kBefore * largest, what + ": no bone comes through eyes, noses and the gaps between teeth");
    }
};

UpperStorey raise_all_around(const BuiltHall& hall, bool fine) {
    AllAround::set(true);
    UpperStorey storey = raise(hall, fine);
    AllAround::set(false);
    return storey;
}

// For an eye that goes around the nearest face counts, whatever comes later. Noses that lay on the skin of the form and not on its faces were behind these in some places and before them in
// others, so they went on and off while somebody walked along the shelves.
void check_the_hollows() {
    for (int i = 0; i < SkullForm::kDetails; i++) {
        Before before;
        std::vector<Before::Bone> bones;
        for (const SkullForm::Face& face : SkullForm::of(static_cast<SkullForm::Detail>(i), true).faces) {
            Before::Bone here;
            for (size_t k = 0; k < 4; k++) here.at[k] = face.around[k].at, here.out = here.out + face.around[k].way;
            if (face.is_hollow) before.look(here.at, bones);
            else bones.push_back(here);
        }
        before.judge("form " + std::to_string(i) + " from all sides", 1, 1);
    }
    // And so they lie on the shelves: the bone of a head comes right before what is dark in it.
    const BuiltHall hall(make_hall(3, false));
    for (const bool fine : {true, false}) {
        const UpperStorey storey = raise_all_around(hall, fine);
        Before before;
        std::vector<Before::Bone> bones;
        bool was_bone = false;
        for (size_t i = static_cast<size_t>(storey.mass) * 4; i < static_cast<size_t>(storey.quads) * 4; i += 4) {
            const Corner* const around = &storey.corners[i];
            Before::Bone here{quad_of(around), {}};
            const bool is_bone = around->colour >> 24 == Matter::kBone, is_even = std::all_of(around, around + 4, [&](const Corner& corner) { return corner.colour == around->colour; });
            const bool is_hollow = is_shade(*around) && is_even && light_of(*around) > 100 && light_of(*around) < 255;  // What is quite black lies over everything there.
            for (int k = 0; k < 4; k++) {
                const double x = (around[k].colour & 255) / 127.5 - 1, y = (around[k].colour >> 8 & 255) / 127.5 - 1;  // body_colour
                here.out = here.out + Vector{x, y, std::sqrt(std::max(1 - x * x - y * y, 0.0))};
            }
            if (is_bone && !was_bone) bones.clear();
            if (is_bone) bones.push_back(here);
            if (is_hollow) before.look(here.at, bones);
            was_bone = is_bone;
        }
        before.judge(fine ? "the heads on the shelves" : "those in the lighter qualities", 2, 4.6);
    }
}

// Below the front of a shelf that eye sees a dark edge and then the wall behind it. The edge was thinner than a pixel, and in the lighter qualities one looked out into the dark there: a line that
// came and went.
void check_below_the_shelves() {
    const BuiltHall hall(make_hall(3, false));
    const double crown = hall.relief.walls->base() + hall.relief.walls->high();
    constexpr double kCorner = 16;  // There the shelves of the next wall stand before these.
    for (const bool fine : {true, false}) {
        const UpperStorey storey = raise_all_around(hall, fine);
        const Run north = *std::find_if(storey.runs.begin(), storey.runs.end(), [](const Run& run) { return run.side == WallFrame::kNorth; });
        const double wall = north.at;
        int asked = 0, open = 0, thin = 0;
        double off = 0;
        for (int which = 1; which <= (fine ? CatacombRow::kRows : CatacombRow::kFewer); which++) {
            const CatacombRow row = CatacombRow::number(which);
            const double ends = crown + row.foot - 3.4 * row.size - 0.7;
            for (const auto& [over, away] : {std::pair{5.0, 180.0}, std::pair{2.0, 90.0}}) {
                for (double along = north.from + kCorner; along < north.to - kCorner; along += 2.3) {
                    const Vector eye{along, wall + away, crown + over};
                    bool is_stone = false;
                    const auto look_at = [&](double y, double z) {  // how far behind the front of this shelf the nearest thing there is
                        const Vector way = Vector{along, y, z} - eye;
                        double nearest = kNever;
                        for (size_t i = static_cast<size_t>(storey.mass) * 4; i < static_cast<size_t>(storey.quads) * 4; i += 4) {
                            const auto [west, east] = std::minmax({storey.corners[i].x, storey.corners[i + 1].x, storey.corners[i + 2].x, storey.corners[i + 3].x});
                            if (static_cast<double>(west) > along || static_cast<double>(east) < along) continue;
                            const double far = far_to(quad_of(&storey.corners[i]), eye, way);
                            if (far > 0 && far < nearest) nearest = far, is_stone = storey.corners[i].colour >> 24 == Matter::kStone;
                        }
                        return nearest < kNever ? wall - (eye.y + nearest * way.y) - row.front : kNever;
                    };
                    const double front = look_at(wall - row.front, ends + 0.3);
                    if (!is_stone || std::fabs(front) > 0.6) continue;  // a head, a carrying stone or a joint
                    const double foot = look_at(wall - row.front - front, ends + 0.01);
                    if (is_stone) off = std::max(off, std::fabs(foot - front));
                    double seen = 0, behind = 0;  // so much of the dark edge, up and down, and what comes below it
                    bool is_open = false, is_free = true;
                    for (double down = 0.01; down < 1.5; down += 0.05) {
                        behind = look_at(wall - row.front - front, ends - down);
                        is_open |= behind == kNever, is_free &= is_stone || behind == kNever;
                        if (is_stone && std::fabs(behind - 0.7) < 0.05) seen += 0.05;
                    }
                    if (is_free && behind > 0.9) asked++, thin += seen < 0.25;  // no head there, and no stone that carries the shelves
                    open += is_open;
                }
            }
        }
        std::printf("below the fronts of the shelves%s: %d places, %d open to the dark, %d without a dark edge\n", fine ? "" : " in the lighter qualities", asked, open, thin);
        check(off < 0.2, "the front of a shelf reaches down to where the edge is looked for: " + std::to_string(off));
        check(asked > 60 && open == 0 && thin == 0, "whoever stands below a shelf sees a dark edge under its front, as wide everywhere, and then the wall behind it");
    }
}

}  // namespace

int main() {
    check_with_walls_inside();
    check_that_it_tells_nothing();
    check_the_corners();
    check_the_upright_stones();
    check_the_ways();
    check_a_pier();
    check_the_dark();
    check_the_sides_in_the_light();
    check_a_corner_in_the_light();
    check_behind_the_heads();
    check_that_no_head_is_cut_off();
    check_the_ledge_beside_a_lamp();
    check_the_cost();
    check_the_form();
    check_the_hollows();
    check_below_the_shelves();
    return result();
}
