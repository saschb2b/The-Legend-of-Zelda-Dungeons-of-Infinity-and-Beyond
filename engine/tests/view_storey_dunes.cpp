// The upper storey of the lair under the sand (view/storey_dunes.h): a gap for the sun with a deep reveal, with nothing before it, sand that meets in the
// corners, and in a few rooms somebody who sleeps in the wall.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/hall.h"
#include "view/matter.h"
#include "view/openings.h"
#include "view/storey_dunes.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

using Run = UpperStorey::Run;
using Mark = UpperStorey::Mark;

constexpr uint32_t kEmpty = 1u << 9;  // no sleeper

struct Lair {
    const BuiltHall hall{make_hall(6, false)};
    const Walls& walls = *hall.relief.walls;
    const std::vector<Run> runs = find_upper_runs(walls);
    const double crown = walls.base() + walls.high();

    const Run& run(WallFrame::Side side) const {
        return *std::find_if(runs.begin(), runs.end(), [side](const Run& one) { return one.side == side; });
    }
    UpperStorey build(std::vector<Mark> marks, uint32_t dice, bool is_dark = false, std::vector<Run> only = {}) const {
        StoreySite site(walls, std::move(marks), 6);
        site.dice = dice, site.is_dark = is_dark;
        if (!only.empty()) site.runs = std::move(only);
        return build_upper_storey(site, hall_of_the_dunes());
    }
};

bool is_of(const Corner& corner, Matter::Kind matter) { return static_cast<int>(corner.colour >> 24 & 31) == matter; }
int count(const UpperStorey& storey, Matter::Kind matter) {
    return static_cast<int>(std::count_if(storey.corners.begin(), storey.corners.end(), [matter](const Corner& corner) { return is_of(corner, matter); }));
}

void check_the_gap(const Lair& lair) {
    constexpr double kAt = 150;
    const Opening& gap = *opening_of(hall_of_the_dunes().windows);
    check(gap.by_storey && gap.in_east && !gap.in_north && !gap.in_west, "the sun comes from the east, and the storey builds the gap for it");
    const UpperStorey with = lair.build({{WallFrame::kEast, kAt, lair.run(WallFrame::kEast).at, Mark::kWindow}}, kEmpty), without = lair.build({}, kEmpty);
    check(count(with, Matter::kFire) == 4 && count(without, Matter::kFire) == 0, "the morning shines through one gap, and nowhere else");
    double far = 0, half = 0, low = 1e9, high = -1e9;
    for (const Corner& corner : with.corners) {
        if (!is_of(corner, Matter::kFire)) continue;
        const double up = static_cast<double>(corner.z) - lair.crown;
        far = static_cast<double>(corner.x), half = std::max(half, std::fabs(static_cast<double>(corner.y) - kAt)), low = std::min(low, up), high = std::max(high, up);
    }
    const double middle = -static_cast<double>(gap.shape.below), tall = static_cast<double>(gap.shape.tall);
    // The sun grazes the sill. The 11 pixels of stone above it cut five pixels off the top of the band (openings.cpp).
    const double depth = far - lair.run(WallFrame::kEast).at - static_cast<double>(gap.shape.deep);
    check(std::fabs(half - 6.5) < 0.1 && std::fabs(low - 3) < 0.1 && std::fabs(high - 32) < 0.1 && std::fabs(depth - 11) < 0.1, "the missing stones leave a gap 13 by 29 through 11 of wall");
    check(std::fabs(half - gap.shape.half - 1) < 0.1 && std::fabs(low - (middle - tall)) < 0.1 && std::fabs(high - depth / gap.steep() - (middle + tall)) < 0.5, "only the band clear of both reveals reaches the sand");
    int before = 0;
    for (size_t i = static_cast<size_t>(with.mass) * 4; i < with.corners.size(); i += 4) {
        double x = 0, y = 0, z = 0;
        for (size_t k = i; k < i + 4; k++) x += static_cast<double>(with.corners[k].x) / 4, y += static_cast<double>(with.corners[k].y) / 4, z += static_cast<double>(with.corners[k].z) / 4;
        before += x < far - 0.5 && x > lair.run(WallFrame::kEast).at - 12 && std::fabs(y - kAt) < half - 1 && z - lair.crown > low + 3 && z - lair.crown < high - 1;
    }
    check(before == 0, "and nothing stands before it: " + std::to_string(before));
}

// A bay of two between pilasters of the lair is too narrow for that head, and so is the dark.
void check_who_sleeps(const Lair& lair) {
    int asleep = 0, in_the_dark = 0;
    const int plain = lair.build({}, kEmpty).quads;
    for (uint32_t dice = 0; dice < 16; dice++) {
        asleep += lair.build({}, dice << 9).quads > plain + 200;
        in_the_dark += lair.build({}, dice << 9, true).quads > plain + 200;
    }
    check(asleep == 2, "somebody sleeps in a few rooms: " + std::to_string(asleep) + " of 16");
    check(in_the_dark == 0, "and in none that the game keeps dark");
    auto split = lair.runs;
    split.push_back(lair.run(WallFrame::kNorth));
    split.back().to = split.back().from + 48;
    check(lair.build({}, 0, false, split).quads == lair.build({}, kEmpty, false, split).quads, "nobody in a wall that breaks off and begins again");
    auto narrow = lair.runs;
    for (Run& run : narrow) {
        if (run.side == WallFrame::kNorth) run.to = run.from + 144;
    }
    check(lair.build({}, 0, false, narrow).quads == lair.build({}, kEmpty, false, narrow).quads, "both eyes must clear the column in front of them");
    const Run& west = lair.run(WallFrame::kWest);
    const std::vector<Mark> close{{WallFrame::kWest, west.from + 40, west.at, Mark::kPillar}};
    check(lair.build(close, 0).quads < lair.build(close, kEmpty).quads + 200, "nobody where pilasters of the lair stand close to each other");
}

// Both walls of a corner end in the line between them, and there their sand is as high.
void check_the_corners(const Lair& lair) {
    const Run &north = lair.run(WallFrame::kNorth), &west = lair.run(WallFrame::kWest);
    const auto on_the_line = [&](const Run& run) {
        std::vector<std::pair<double, double>> places;  // how far out, and how high
        const UpperStorey storey = lair.build({}, kEmpty, false, {run});
        for (size_t i = static_cast<size_t>(storey.mass) * 4; i < storey.corners.size(); i++) {
            const Corner& corner = storey.corners[i];
            const double right = static_cast<double>(corner.x) - west.at, down = static_cast<double>(corner.y) - north.at;
            if (is_of(corner, Matter::kSand) && std::fabs(right - down) < 0.05 && std::fabs(right) < 12) places.emplace_back(right, static_cast<double>(corner.z));
        }
        return places;
    };
    const auto first = on_the_line(north), second = on_the_line(west);
    double most = 0;
    for (const auto& [out, high] : first) {
        double least = 1e9;
        for (const auto& [other_out, other_high] : second) least = std::fabs(other_out - out) < 0.1 ? std::min(least, std::fabs(other_high - high)) : least;
        most = std::max(most, least);
    }
    check(first.size() > 3 && second.size() > 3 && most < 0.8, "the sand of two walls meets in their corner: " + std::to_string(most));
}

}  // namespace

int main() {
    const Lair lair;
    check(Hall::of(7, false, false) == &hall_of_the_dunes(), "it is that of the desert");
    check_the_gap(lair);
    check_who_sleeps(lair);
    check_the_corners(lair);
    return result();
}
