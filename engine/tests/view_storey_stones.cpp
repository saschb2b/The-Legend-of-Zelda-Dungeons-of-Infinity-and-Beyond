// The stones of a wall as a storey lays them (view/storey_stones.cpp): in their place, in any size, and alike on all sides.
#include <algorithm>
#include <cmath>
#include <vector>

#include "system_checks.h"
#include "view/hall.h"
#include "view/storey_mason.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

using Stones = StoreyMason::Stones;

std::vector<Corner> lay(const StoreySite& site, WallFrame::Side side, const Stones& row, double from, double to) {
    std::vector<Corner> corners;
    for (const UpperStorey::Run& run : site.runs) {
        if (run.side == side) StoreyMason(site, run, corners, {}).stones(row, from, to);
    }
    return corners;
}

// How far they reach, out of the face of the storey and over the crown
struct Extent {
    double least_out = 1e9, most_out = -1e9, low = 1e9, high = -1e9;
};
Extent extent_of(const StoreySite& site, WallFrame::Side side, const std::vector<Corner>& corners) {
    const UpperStorey::Run& run = *std::find_if(site.runs.begin(), site.runs.end(), [side](const UpperStorey::Run& each) { return each.side == side; });
    const double crown = site.walls.base() + site.walls.high();
    Extent extent;
    for (const Corner& corner : corners) {
        const double out = side == WallFrame::kNorth ? static_cast<double>(corner.y) - run.at : side == WallFrame::kWest ? static_cast<double>(corner.x) - run.at : run.at - static_cast<double>(corner.x);
        const double up = static_cast<double>(corner.z) - crown;
        extent = {std::min(extent.least_out, out), std::max(extent.most_out, out), std::min(extent.low, up), std::max(extent.high, up)};
    }
    return extent;
}

void check_every_wall(const BuiltHall& built) {
    for (const int kind : {0, 1, 3, 6, 9, 10, 11}) {
        const StoreySite site(*built.relief.walls, {}, kind);
        Stones row;
        row.style = wall_style(kind, WallPart::kUpper);
        row.foot = 6, row.high = 34, row.out = 2, row.lean = 8;
        const std::vector<Corner> north = lay(site, WallFrame::kNorth, row, 60, 180), west = lay(site, WallFrame::kWest, row, 60, 180), east = lay(site, WallFrame::kEast, row, 60, 180);
        const std::string name = "the stones of kind " + std::to_string(kind);
        check(north.size() > 40 && north.size() % 4 == 0 && !west.empty() && !east.empty(), name + " are there on all sides");
        for (const auto& [side, corners] : {std::pair{WallFrame::kNorth, &north}, std::pair{WallFrame::kWest, &west}, std::pair{WallFrame::kEast, &east}}) {
            const Extent extent = extent_of(site, side, *corners);
            check(extent.low > 6 - 2 && extent.high < 6 + 34 + 3 && extent.high > 6 + 28, name + " lie where they shall");
            check(extent.most_out < 2 + 8 && extent.most_out > 1 && extent.least_out > 2 - 8 - 5, name + " stand out no further than in a wall");
        }
        const bool plain = std::all_of(north.begin(), north.end(), [](const Corner& corner) { return corner.v > 60000 && corner.u > 100000; });
        check(plain, name + " have colours of the paint box");
    }
}

void check_the_size(const BuiltHall& built) {
    const StoreySite site(*built.relief.walls, {}, 6);
    Stones row;
    row.style = wall_style(6, WallPart::kUpper);
    row.high = 34, row.lean = 8;
    const size_t small = lay(site, WallFrame::kNorth, row, 50, 200).size();
    row.high = 68, row.lean = 16, row.size = 2;
    const std::vector<Corner> large = lay(site, WallFrame::kNorth, row, 50, 200);
    const Extent extent = extent_of(site, WallFrame::kNorth, large);
    const double before = static_cast<double>(small), after = static_cast<double>(large.size());
    check(after < before * 0.7 && after > before * 0.4, "twice as large there are half as many beside each other");
    check(extent.high > 60 && extent.high < 72 && extent.least_out > -26, "and they reach twice as high");
}

}  // namespace

int main() {
    const BuiltHall built(make_hall(0, false));
    check_every_wall(built);
    check_the_size(built);
    return result();
}
