// The upper storey of the sewers (view/storey_sewers.h) and the water of the storm in it (view/storm_drain.h): whatever falls up there lands in the channel and never
// over a door, the floor below is wet, and after a flash all of it comes harder for a while.
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/hall.h"
#include "view/matter.h"
#include "view/storey_sewers.h"
#include "view/storm_drain.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

using Mark = UpperStorey::Mark;
using Run = UpperStorey::Run;

void check_the_bays(const StoreySite& site, bool has_curtain) {
    int inlets = 0, roots = 0;
    for (const Run& run : site.runs) {
        const std::vector<SewerBay> bays = lay_sewer_bays(site, run);
        for (size_t i = 0; i < bays.size(); i++) {
            check(!bays[i].pours || bays[i].over != Mark::kOpening, "nothing falls over a door");
            check((bays[i].what == SewerBay::kRoots) == (bays[i].over == Mark::kCurtain), "roots come only from the arch over those that a sword cuts");
            check(bays[i].what != SewerBay::kInlet || bays[i].pours, "water comes out of every inlet");
            check(bays[i].has_day == (bays[i].what == SewerBay::kInlet), "and the day stands behind it");
            inlets += bays[i].what == SewerBay::kInlet, roots += bays[i].what == SewerBay::kRoots;
            int wide = 0, narrow = 0;
            for (size_t j = i; j < std::min(i + 4, bays.size()); j++) wide += bays[j].what == SewerBay::kInlet, narrow += bays[j].pours && bays[j].what != SewerBay::kInlet;
            check(wide <= 1 && narrow <= 1, "of four arches at most one is an inlet, and one a pipe that pours");
        }
    }
    check(inlets > 0, "the room has an inlet");
    check((roots > 0) == has_curtain, "and there they are");
}

// Every mat has its arch, also one in a corner, and those that hang side by side. Between two of these is one pier, on a pilaster if there is one.
void check_the_mats(const Walls& walls) {
    const auto bays_with = [&](const std::vector<double>& mats, double pilaster) {
        std::vector<Mark> marks{{WallFrame::kEast, pilaster, 220, Mark::kPillar}};
        for (const double at : mats) marks.push_back({WallFrame::kEast, at, 208, Mark::kCurtain});
        const StoreySite site(walls, marks, 4);
        const auto run = std::find_if(site.runs.begin(), site.runs.end(), [](const Run& one) { return one.side == WallFrame::kEast; });
        const std::vector<SewerBay> bays = lay_sewer_bays(site, *run);
        for (const double at : mats) {
            check(std::count_if(bays.begin(), bays.end(), [&](const SewerBay& bay) { return bay.what == SewerBay::kRoots && bay.middle == at && bay.from < at && bay.to > at; }) == 1, "a mat has one arch, right over it");
        }
        for (size_t i = 0; i < bays.size(); i++) {
            check(bays[i].from >= run->from && bays[i].to <= run->to && bays[i].to - bays[i].from >= 27, "that is as narrow as it has to be, and goes around no corner");
            check(i == 0 || std::fabs(bays[i].from - bays[i - 1].to) < 0.01, "and one pier stands between two");
        }
        return bays;
    };
    bays_with({34, 72, 104, 136, 190, 238}, 0);
    const std::vector<SewerBay> bays = bays_with({104, 152}, 131);
    check(std::any_of(bays.begin(), bays.end(), [](const SewerBay& bay) { return bay.from == 131; }), "on a pilaster where one is near");
}

// Right in a corner the next wall hides one of the two knots that a mat has. No stem goes over that wall.
void check_the_corner(const Walls& walls, const Hall& hall) {
    // From where to where there are roots along the north, seen from its corner in the west, with a mat so far from that
    const auto reach_of = [&](double mat) {
        const StoreySite empty(walls, {}, 4);
        const Run north = *std::find_if(empty.runs.begin(), empty.runs.end(), [](const Run& one) { return one.side == WallFrame::kNorth; });
        const StoreySite site(walls, {{WallFrame::kNorth, north.from + mat, north.at, Mark::kCurtain}}, 4);
        std::pair<double, double> reach{1000, -1000};
        for (const Corner& corner : build_upper_storey(site, hall).corners) {
            if ((corner.colour >> 24 & 31) != Matter::kRoots) continue;
            const double along = static_cast<double>(corner.x) - north.from;
            reach = {std::min(reach.first, along), std::max(reach.second, along)};
        }
        return reach;
    };
    const std::pair<double, double> whole = reach_of(100), half = reach_of(6);
    check(whole.first > 82 && whole.first < 90 && whole.second > 110 && whole.second < 118, "a mat hangs from both of its knots");
    check(half.first > -0.5 && half.second > 16 && half.second < 32, "and in a corner only from the one that one sees");
}

// An eye behind the player tells what is before what by depths alone. Where two faces of different colours lie in one place and look the same way it would see both flicker.
void check_that_none_flickers(StoreySite site, const Hall& hall, bool is_fine) {
    constexpr double kNear = 0.02, kInside = 0.15, kDiffers = 0.06, kSmall = 0.3;  // pixels, and of a colour
    struct Piece {
        Vector at[3], out;
        double far;  // from the corner of the room along that way
        const Corner* face;
    };
    site.fine = is_fine;
    const UpperStorey storey = build_upper_storey(site, hall);
    std::vector<Piece> pieces;
    for (size_t i = static_cast<size_t>(storey.mass) * 4; i < storey.corners.size(); i += 4) {
        const auto place = [&](size_t j) { return Vector{static_cast<double>(storey.corners[i + j].x), static_cast<double>(storey.corners[i + j].y), static_cast<double>(storey.corners[i + j].z)}; };
        for (const size_t half : {size_t{1}, size_t{2}}) {
            Piece piece{{place(0), place(half), place(half + 1)}, {}, 0, &storey.corners[i]};
            const Vector out = cross(piece.at[1] - piece.at[0], piece.at[2] - piece.at[0]);
            if (length(out) < kSmall || std::min({piece.at[0].z, piece.at[1].z, piece.at[2].z}) < storey.crown + 0.1) continue;
            piece.out = unit(out), piece.far = dot(piece.out, piece.at[0]);
            pieces.push_back(piece);
        }
    }
    std::sort(pieces.begin(), pieces.end(), [](const Piece& one, const Piece& other) { return one.far < other.far; });
    const auto differ = [](const Corner& one, const Corner& other) {
        if (StoreyColour::runs(one) || StoreyColour::runs(other)) return true;
        const StoreyColour a = StoreyColour::of(one), b = StoreyColour::of(other);
        return std::max({std::fabs(a.red - b.red), std::fabs(a.green - b.green), std::fabs(a.blue - b.blue)}) > kDiffers;
    };
    // Whether a place lies on that one, and not right at its edge
    const auto holds = [&](const Piece& piece, const Vector& at) {
        if (std::fabs(dot(piece.out, at) - piece.far) > kNear) return false;
        int left = 0, right = 0;
        for (int i = 0; i < 3; i++) {
            const Vector &from = piece.at[i], along = unit(piece.at[(i + 1) % 3] - from);
            const double side = dot(cross(along, at - from), piece.out);
            left += side > kInside, right += side < -kInside;
        }
        return left == 3 || right == 3;
    };
    int twice = 0;
    for (size_t i = 0; i < pieces.size(); i++) {
        for (size_t j = i + 1; j < pieces.size() && pieces[j].far - pieces[i].far < kNear; j++) {
            const Piece &one = pieces[i], &other = pieces[j];
            if (one.face == other.face || dot(one.out, other.out) < 0.9999 || !differ(*one.face, *other.face)) continue;
            constexpr double kParts[][2] = {{0.34, 0.33}, {0.8, 0.1}, {0.1, 0.8}, {0.1, 0.1}, {0.45, 0.45}, {0.1, 0.45}, {0.45, 0.1}};
            bool is_twice = false;
            for (const auto& [a, b] : kParts) {
                const auto inside = [&](const Piece& piece) { return piece.at[0] * a + piece.at[1] * b + piece.at[2] * (1 - a - b); };
                is_twice = is_twice || holds(other, inside(one)) || holds(one, inside(other));
            }
            if (is_twice && !twice) std::printf("two faces in one place at %.1f, %.1f, %.1f up\n", one.at[0].x, one.at[0].y, one.at[0].z - storey.crown);
            twice += is_twice;
        }
    }
    if (twice) std::printf("%d of %zu\n", twice, pieces.size());
    check(twice == 0, "no two faces of different colours lie in one place");
}

void check_the_water(const StoreySite& site) {
    const double crown = site.walls.base() + site.walls.high();
    const std::vector<SewerPour> pours = find_sewer_pours(site);
    check(!pours.empty(), "water falls there");
    for (const SewerPour& pour : pours) {
        check(pour.top > pour.foot + 3 && pour.to > pour.from + 6, "it falls from an edge");
        check(pour.lands > SewerChannel::kFree && pour.lands < SewerChannel::kFront && pour.out < SewerChannel::kFront && pour.foot == SewerChannel::kWater, "and lands in the channel");
    }
    std::vector<Corner> corners;
    StormDrain::build(site, corners);
    check(corners.size() % 4 == 0 && corners.size() > pours.size() * 4 * 20, "it is made of quads");
    int lost = 0, low = 0;
    for (const Corner& corner : corners) {
        low += static_cast<double>(corner.z) < crown + SewerChannel::kWater - 0.01;
        // Behind the kerb of one of the walls
        lost += std::none_of(site.runs.begin(), site.runs.end(), [&](const Run& run) {
            const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y);
            const double out = run.side == WallFrame::kNorth ? y - run.at : run.side == WallFrame::kWest ? x - run.at : run.at - x, along = run.side == WallFrame::kNorth ? x : y;
            return out <= SewerChannel::kFront + 0.01 && out >= SewerChannel::kBack && along >= run.from - 4 && along <= run.to + 4;
        });
    }
    check(lost == 0, "none of it is before the kerb, or behind what stands there");
    check(low == 0, "or lower than the channel");
}

// So many corners are of the day itself, of the channel where that lies on it, and of what falls before it
struct Day {
    int veils = 0, lit = 0, falls = 0;
    bool is_none() const { return !veils && !lit && !falls; }
};
Day day_of(const StoreySite& site) {
    std::vector<Corner> corners;
    StormDrain::build(site, corners);
    Day day;
    for (const Corner& corner : corners) {
        const uint32_t part = corner.colour >> 24;
        day.veils += part == StormDrain::kVeil;
        day.lit += part == StormDrain::kChannel && (corner.colour >> 16 & 255) > 0;
        day.falls += part == StormDrain::kFalls + StormDrain::kDaylit;
    }
    return day;
}

void check_the_day(StoreySite site) {
    const Day day = day_of(site);
    check(day.veils > 0 && day.lit > 0 && day.falls > 0, "the day stands in an inlet and behind its water, and lies on the channel before it");
    site.is_dark = true;
    check(day_of(site).is_none(), "but not in a dark room");
}

void check_the_floor(const StoreySite& site, const Hall& hall) {
    std::vector<GroundTrace> traces;
    hall.traces(site, traces);
    const std::vector<SewerPour> pours = find_sewer_pours(site);
    int beside = 0;
    for (const GroundTrace& trace : traces) {
        // On the floor right before one of the walls
        const double x = static_cast<double>(trace.x), y = static_cast<double>(trace.y);
        beside += std::none_of(site.runs.begin(), site.runs.end(), [&](const Run& run) {
            const bool north = run.side == WallFrame::kNorth;
            const double out = (north ? y - run.at : run.side == WallFrame::kWest ? x - run.at : run.at - x) - UpperStorey::kBehind - (north ? site.walls.lean() : site.walls.lean_aside()) * kTile, along = north ? x : y;
            return out > 0 && out < 2 * kTile && along > run.from && along < run.to;
        });
    }
    check(beside == 0, "what comes down lies on the floor before the wall");
    check(std::count_if(traces.begin(), traces.end(), [](const GroundTrace& trace) { return trace.kind == GroundTrace::kWet; }) == static_cast<std::ptrdiff_t>(pours.size()), "it is wet below every fall");
}

void check_the_surge() {
    check(StormDrain::surge(-1) == 0 && StormDrain::surge(0) == 0 && StormDrain::surge(StormDrain::kWaits) == 0, "it comes some seconds after the flash");
    check(StormDrain::kWaits >= 120 && StormDrain::kWaits <= 240, "three, about");
    const double high = StormDrain::kWaits + StormDrain::kSwells, ends = high + StormDrain::kStays + StormDrain::kCalms;
    check(StormDrain::surge(high) == 1 && StormDrain::surge(high + StormDrain::kStays) == 1, "then all of it comes harder for a while");
    check(StormDrain::surge(ends) == 0 && StormDrain::surge(ends + 10000) == 0, "and calms down again");
    float most = 0;
    for (int i = 0; i < 1000; i++) most = std::max(most, std::fabs(StormDrain::surge(i + 1) - StormDrain::surge(i)));
    check(most < 0.05f, "without a jump");
    for (const int passed : {1, 2, 5}) {
        int times = 0, first = 0;
        for (int since = passed; since < 1000; since += passed) {
            if (StormDrain::roars(since, passed) && ++times == 1) first = since;
        }
        check(times == 1 && first < StormDrain::kWaits && first >= StormDrain::kWaits - 60, "one hears it once, a little earlier than it is there");
    }
    check(!StormDrain::roars(-1, 1), "and never without a flash");
}

}  // namespace

int main() {
    const std::vector<Mark> marks{{WallFrame::kNorth, 64, 34, Mark::kPillar}, {WallFrame::kNorth, 128, 34, Mark::kOpening}, {WallFrame::kNorth, 192, 34, Mark::kPillar}, {WallFrame::kWest, 84, 30, Mark::kPillar}};
    for (const bool tall : {false, true}) {
        const BuiltHall built(make_hall(4, tall));
        for (uint32_t dice = 0; dice < 40; dice++) {
            std::vector<Mark> all = marks;
            if (dice % 2) all.push_back({WallFrame::kWest, 140, 32, Mark::kCurtain});
            if (dice % 4 < 2) all.push_back({WallFrame::kEast, 120, 220, Mark::kWindow});
            StoreySite site(*built.relief.walls, all, 4);
            site.dice = dice * 2654435761u;
            check_the_bays(site, dice % 2);
            if (dice < 6) check_the_water(site), check_the_day(site);
            if (dice < 4) check_that_none_flickers(site, *Hall::of(5, false, false), true), check_that_none_flickers(site, *Hall::of(5, false, false), false);
            check_the_floor(site, *Hall::of(5, false, false));
        }
    }
    check_the_mats(*BuiltHall(make_hall(4, false)).relief.walls);
    check_the_corner(*BuiltHall(make_hall(4, false)).relief.walls, *Hall::of(5, false, false));
    check_the_surge();
    const Hall* const hall = Hall::of(5, false, false);
    check(hall && hall->pours && hall->flash > 0, "the sewers have it");
    return result();
}
