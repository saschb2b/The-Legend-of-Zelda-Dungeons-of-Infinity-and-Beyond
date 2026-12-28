#include "view/lake_panes.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/storey_temple.h"

namespace beyond {

// Every arch that looks into the lake admits daylight. Use the same bays as the stone and glass.
std::vector<UpperStorey::Opening> LakePanes::openings(const StoreySite& site) {
    std::vector<UpperStorey::Opening> all;
    if (site.is_dark) return all;
    const double sill = site.walls.base() + site.walls.high() + TempleArch::kSill;
    for (const LakePane& pane : find_lake_panes(site)) {
        all.push_back({pane.run.side, (pane.from + pane.to) / 2, pane.run.at, sill, TempleArch::kSprings + TempleArch::kRise - TempleArch::kSill, (pane.to - pane.from) / 2, true});
    }
    return all;
}

// A few pieces side by side and one over the other, for the light of the room is only known in their corners.
void LakePanes::build(const StoreySite& site, std::vector<Corner>& to) {
    const int columns = site.fine ? 3 : 2, rows = site.fine ? 4 : 2;
    constexpr double kLow = TempleArch::kSill, kHigh = TempleArch::kSprings + TempleArch::kRise;
    const double crown = site.walls.base() + site.walls.high();
    int number = 0;
    for (const LakePane& pane : find_lake_panes(site)) {
        const bool is_north = pane.run.side == WallFrame::kNorth, is_west = pane.run.side == WallFrame::kWest;
        const double middle = (pane.from + pane.to) / 2, half = (pane.to - pane.from) / 2;
        const uint32_t across = is_north ? 1 : is_west ? 2 : 0, width = static_cast<uint32_t>(std::lround(half * 4)), own = static_cast<uint32_t>(number++ * 37 % 251);
        const uint32_t colour = across * 127 | width << 8 | own << 16 | static_cast<uint32_t>(pane.run.side) << 24;
        const auto corner = [&](int column, int row) {
            // To the right as one sees that wall from the room
            const double aside = half * (2.0 * column / columns - 1), up = kLow + (kHigh - kLow) * row / rows, along = middle + (is_west ? -aside : aside);
            to.push_back({static_cast<float>(is_north ? along : pane.at), static_cast<float>(is_north ? pane.at : along), static_cast<float>(crown + up), colour, static_cast<float>(aside), static_cast<float>(up - kLow)});
        };
        for (int row = 0; row < rows; row++) {
            for (int column = 0; column < columns; column++) corner(column, row + 1), corner(column + 1, row + 1), corner(column + 1, row), corner(column, row);
        }
    }
}

}  // namespace beyond
