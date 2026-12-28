#include "view/wall_fill.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/chance.h"
#include "view/floor_edges.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/rock_shelves.h"
#include "view/solids.h"
#include "view/wall_mass.h"

namespace beyond {

using Run = UpperStorey::Run;

WallFill::WallFill(const Walls& walls, const std::vector<Run>& runs) {
    if (!WallMass::lies_deep(walls)) return;
    const auto x_of = [&](int column) { return walls.x() + column * kTile; };
    const auto y_of = [&](int row) { return walls.y() + row * kTile; };
    const auto is_built = [&](int column, int row) { return WallMass::is_built(walls, column, row); };
    const int last = FloorEdges(walls).last;
    for (int row = 0; row <= last; row++) {
        const double middle = y_of(row) + kTile / 2.0;
        const auto [west, east] = WallMass::between(runs, middle);
        for (int column = 0; column < walls.width(); column++) {
            if (is_built(column, row) || x_of(column + 1) <= west || x_of(column) >= east) continue;
            Place here;
            here.first_row = here.last_row = row, here.first = column;
            while (column + 1 < walls.width() && !is_built(column + 1, row) && x_of(column + 1) < east) column++;
            here.last = column;
            const bool from_wall = is_built(here.first - 1, row), to_wall = is_built(here.last + 1, row);
            here.left = std::max(x_of(here.first) - (from_wall ? Walls::kCut : 0), west), here.right = std::min(x_of(here.last + 1) + (to_wall ? Walls::kCut : 0), east);
            const double place = (here.left + here.right) / 2;
            const bool is_behind = std::any_of(runs.begin(), runs.end(), [&](const Run& run) { return run.side == WallFrame::kNorth && place > run.from && place < run.to && middle < run.at; });
            const auto rises = [&](bool built, int beside) { return !built || walls.kind(beside, row) == Walls::kHigh; };
            if (is_behind || (!from_wall && !to_wall) || !rises(from_wall, here.first - 1) || !rises(to_wall, here.last + 1) || here.right - here.left > kWidest) continue;
            const auto is_any_built = [&](int line) {
                for (int one = here.first; one <= here.last; one++) {
                    if (is_built(one, line)) return true;
                }
                return false;
            };
            // It begins like the top of the wall beside it, and its end is cut back like those of walls.
            here.begins = true, here.ends = !is_any_built(row + 1);
            here.meets_left = from_wall, here.meets_right = to_wall;
            here.top = y_of(row), here.bottom = y_of(row + 1) + (here.ends ? -Walls::kCut : Walls::kCut);
            // What goes on to the south has no end.
            Place* goes_on = nullptr;
            for (Place& other : places_) {
                if (other.last_row != row - 1 || other.first > here.last || other.last < here.first) continue;
                other.bottom = here.top;
                other.ends = here.begins = false;
                if (other.first == here.first && other.last == here.last && other.left == here.left && other.right == here.right) goes_on = &other;
            }
            if (goes_on) goes_on->last_row = row, goes_on->bottom = here.bottom, goes_on->ends = here.ends;
            else places_.push_back(here);
        }
    }
}

const WallFill::Place* WallFill::at(int column, int row) const {
    const auto found = std::find_if(places_.begin(), places_.end(), [&](const Place& each) { return row >= each.first_row && row <= each.last_row && column >= each.first && column <= each.last; });
    return found == places_.end() ? nullptr : &*found;
}

bool WallFill::goes_on(int first, int last, int row) const {
    return std::any_of(places_.begin(), places_.end(), [&](const Place& each) { return row + 1 >= each.first_row && row + 1 <= each.last_row && each.first <= last && each.last >= first; });
}

// Slabs from one side to the other, a little darker than the ledge that lies on all walls of the room. A dark field within that ledge would be a shaft, and small stones would make a
// floor of it.
void WallFill::lay(const StoreySite& site, std::vector<Corner>& to) const {
    constexpr double kLight = 0.60, kInJoint = 0.24, kDiffers = 0.07, kCrown = 4.5, kLong = 24, kSlab = 19, kUneven = 6, kJoint = 0.17, kBroad = 22;
    ModelSpace space{};
    space.corner = {0, 0, site.walls.base() + site.walls.high()};
    space.right = {1, 0, 0};
    space.down = {0, 1, 0};
    space.out = {0, 0, 1};
    Modeller model(space, false, to);
    const auto paint_of = [&](double light) {
        // The tall walls shade the slab tops beside the narrow corridors in the lair.
        const double shade = site.kind == 6 ? 0.36 : 1.0;
        Modeller::Paint paint = own_paint(site.kind, light * shade);
        paint.foot = 1;
        return paint;
    };
    // The light of a lamp is reckoned at corners only, so these lie close to each other.
    const auto piece = [&](double left, double top, double right, double bottom, const Modeller::Paint& paint) {
        const int along = std::max(static_cast<int>(std::ceil((right - left) / kLong)), 1), down = std::max(static_cast<int>(std::ceil((bottom - top) / kLong)), 1);
        model.surface(along, down, paint, [&](double across, double below) { return Vector{left + (right - left) * across, top + (bottom - top) * below, 0}; });
    };
    const auto slabs = [&](const Place& place) {
        const auto any = [&](int slab, int which) { return chance(slab, place.first * 64 + place.first_row, which); };
        const double high = place.bottom - place.top, wide = place.right - place.left;
        const int count = std::max(static_cast<int>(std::lround(high / kSlab)), 1);
        const auto line = [&](int slab) { return place.top + high * slab / count + (slab > 0 && slab < count ? kUneven * (any(slab, 81) - 0.5) : 0); };
        piece(place.left, place.top, place.right, place.bottom, paint_of(kInJoint));
        for (int slab = 0; slab < count; slab++) {
            const double top = line(slab) + (slab > 0 ? kJoint : 0), bottom = line(slab + 1) - (slab + 1 < count ? kJoint : 0);
            const double cut = place.left + wide * (slab % 2 ? 0.36 : 0.60);
            const auto stone = [&](double left, double right, int which) {
                piece(left, top, right, bottom, tinted(site.kind, paint_of(kLight * (1 + kDiffers * (2 * any(slab, which) - 1))), any(slab, which + 1)));
            };
            if (wide < kBroad) stone(place.left, place.right, 82);
            else stone(place.left, cut - kJoint, 82), stone(cut + kJoint, place.right, 84);
        }
    };
    if (site.kind == kMountainStone) close_rock_ridges(site, model);
    for (const Place& place : places_) {
        if (site.kind == kMountainStone) close_in_rock(site, place, model);
        else slabs(place);
        if (!place.begins) continue;
        // It comes from the crown of the wall that ends there.
        if (!place.meets_left) piece(place.left, place.top - kBefore, place.left + kCrown, place.top, paint_of(kLight));
        if (!place.meets_right) piece(place.right - kCrown, place.top - kBefore, place.right, place.top, paint_of(kLight));
    }
}

}  // namespace beyond
