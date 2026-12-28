// What stands at the feet of the walls of a hall (view/wall_feet.h), and the crystals that have grown there in the dark rooms of the mines (view/dim_crystals.h).
#include <algorithm>
#include <cmath>
#include <vector>

#include "system_checks.h"
#include "view/dim_crystals.h"
#include "view/matter.h"
#include "view/prop_builder.h"
#include "view/solids.h"
#include "view/wall_feet.h"
#include "view_test_halls.h"

using namespace beyond;

namespace {

using Place = WallFeet::Place;

struct Site {
    BuiltHall hall;
    Props props;

    explicit Site(const Room& room) : hall(room) {
        props.width = room.columns, props.height = room.rows;
        props.cells = hall.cells.props;
    }
    WallFeet feet(uint32_t dice = 5) const { return {hall.relief, hall.cells.grid, props, {}, true, dice}; }
};

int count(const std::vector<Place>& places, WallFrame::Side side) {
    return static_cast<int>(std::count_if(places.begin(), places.end(), [&](const Place& one) { return one.side == side; }));
}

void check_the_places() {
    constexpr double kBeside = 12;
    const Site site(make_hall(0, false));
    const std::vector<Place> all = site.feet().find_free(kBeside);
    const Walls& walls = *site.hall.relief.walls;
    int wrong = 0, close = 0;
    for (const Place& place : all) {
        const auto kind = [&](double out, double along) {
            const Vector at = place.foot + place.facing * out + place.along * along;
            return walls.kind(static_cast<int>(std::floor((at.x - walls.x()) / kTile)), static_cast<int>(std::floor((at.y - walls.y()) / kTile)));
        };
        wrong += kind(1, 0) != Walls::kOpen || kind(-6, 0) != Walls::kHigh || place.foot.z != walls.base() || place.lower != walls.is_lower();
        for (const double along : {-kBeside, kBeside}) close += kind(1, along) != Walls::kOpen || kind(-6, along) != Walls::kHigh;
        wrong += length(cross(Vector{0, 0, 1}, place.along) - place.facing) > 1e-9;
    }
    check(count(all, WallFrame::kNorth) > 10 && count(all, WallFrame::kWest) > 10 && count(all, WallFrame::kEast) > 10, "there are places on three sides");
    check(count(all, WallFrame::kSouth) == 0, "and none in the south, where one looks over the wall");
    check(wrong == 0, "each is on the floor right before a wall");
    check(close == 0, "and the wall goes on beside it");

    const Site two(make_hall(0, true));
    const std::vector<Place> both = two.feet().find_free(kBeside);
    check(std::any_of(both.begin(), both.end(), [](const Place& one) { return one.lower; }), "a lower floor has them, too");

    WallFeet kept = site.feet();
    const Place& middle = all[all.size() / 2];
    const float x = static_cast<float>(middle.foot.x), y = static_cast<float>(middle.foot.y);
    kept.kept.push_back({x - 20, y - 20, x + 20, y + 20});
    const std::vector<Place> rest = kept.find_free(kBeside);
    check(rest.size() < all.size() && std::none_of(rest.begin(), rest.end(), [&](const Place& one) { return length(one.foot - middle.foot) < 20; }), "nothing stands before a door or a lamp");
}

void check_what_lies_there() {
    constexpr int kRow = kHallRoof + kHallWall, kColumn = 16;
    Site site(make_hall(0, false));
    const size_t before = site.feet().find_free(0).size();
    const size_t upper = static_cast<size_t>((Props::kUpper * site.props.height + kRow) * site.props.width + kColumn);
    site.props.cells[upper].prop.shape = Prop::kLow;
    check(site.feet().find_free(0).size() == before - 1, "nor where the level has something");
    site.props.cells[upper].prop.shape = Prop::kFlat;
    site.hall.cells.grid.cell(kColumn + kRim, kRow + kRim) |= kCellWater;
    check(site.feet().find_free(0).size() == before - 1, "nor in water or in lava");
    uint16_t& cell = site.hall.cells.grid.cell(kColumn + kRim, kRow + kRim);
    cell = static_cast<uint16_t>(cell & ~(kCellWater | kCellCover | kCellBed));
    check(site.feet().find_free(0).size() == before - 1, "nor over a pit");
}

// Also away from a door that nobody has found, or its wall would open behind them
void check_what_is_kept() {
    constexpr double kLeft = 112, kLamp = 100;
    Room room = make_hall(0, false);
    Door door;
    door.x = kLeft, door.y = kHallRoof * kTile, door.down = -1, door.secret = true;
    room.doors.push_back(door);
    room.things.push_back({false, kHallRoof * kTile, kLamp, WallFrame::kWest});
    const Site site(room);
    WallFeet feet = site.feet();
    const size_t before = feet.find_free(12).size();
    feet.keep_away(room.tiles(), {}, {});
    const std::vector<Place> rest = feet.find_free(12);
    int near = 0;
    for (const Place& one : rest) {
        near += one.side == WallFrame::kNorth && one.foot.x > kLeft - 24 && one.foot.x < kLeft + Door::kWide + 24;
        near += one.side == WallFrame::kWest && one.foot.y > kLamp - 8 && one.foot.y < kLamp + 40;
    }
    check(rest.size() < before && near == 0, "a hidden door and a lamp stay free");
    check(feet.has_lamps && find_dim_crystals(feet).empty(), "in a room with a lamp no crystal has to show where it ends");
    room.things.clear();
    WallFeet without = site.feet();
    without.keep_away(room.tiles(), {}, {});
    check(!without.has_lamps && !find_dim_crystals(without).empty(), "and in one without there are some");
}

void check_the_crystals() {
    constexpr int kRooms = 40;
    const Site site(make_hall(0, false));
    int close = 0, one_sided = 0, alike = 0;
    Vector last;
    for (uint32_t room = 0; room < kRooms; room++) {
        const std::vector<Place> found = find_dim_crystals(site.feet(room * 7919 + 3)), again = find_dim_crystals(site.feet(room * 7919 + 3));
        check(found.size() == 2 && again.size() == 2 && again[0].foot.x == found[0].foot.x && again[1].foot.y == found[1].foot.y, "a room has two, always at the same places");
        if (found.size() < 2) return;
        close += length(found[0].foot - found[1].foot) < 60;
        one_sided += found[0].side == found[1].side;
        alike += room > 0 && length(found[0].foot - last) < 1;
        last = found[0].foot;
    }
    check(close == 0 && one_sided == 0, "on two of its sides, and not close to each other");
    check(alike < 4, "and other rooms have them elsewhere");
    WallFeet lit = site.feet();
    lit.is_dark = false;
    check(find_dim_crystals(lit).empty(), "in the light there are none");
}

void check_how_they_are_built() {
    const Site site(make_hall(0, false));
    for (const Place& place : find_dim_crystals(site.feet())) {
        size_t faces[2] = {};
        for (const bool fine : {true, false}) {
            for (int seed = 0; seed < 24; seed++) {
                std::vector<Corner> corners;
                build_dim_crystals(corners, place, 1, seed, fine);
                faces[fine] += corners.size() / 4;
                double high = -1e9, low = 1e9, out = -1e9, behind = 1e9, aside = 0;
                int bodies = 0, lights = 0, shown_only_there = 0;
                for (const Corner& corner : corners) {
                    const uint32_t matter = corner.colour >> 24;
                    if ((matter & 31) == Matter::kShade) {
                        lights += (matter & kGleams) != 0;
                        shown_only_there += (matter & kLies) != 0;
                        continue;
                    }
                    const Vector way = Vector{static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)} - place.foot;
                    bodies++;
                    high = std::max(high, way.z), low = std::min(low, way.z);
                    out = std::max(out, dot(way, place.facing)), behind = std::min(behind, dot(way, place.facing)), aside = std::max(aside, std::fabs(dot(way, place.along)));
                }
                check(bodies > 100 && high > 9 && high < 17 && low > -5, "they are as high as one's knees and stand on the floor");
                check(out < 11 && behind > -8 && aside < 11, "and nobody has to go around them");
                check(lights > 0 && lights == shown_only_there, "their light is there in the dark");
            }
        }
        check(faces[true] > faces[false] && faces[true] < 24 * 520, "and they have fewer faces for the lighter qualities");
    }
}

}  // namespace

int main() {
    check_the_places();
    check_what_lies_there();
    check_what_is_kept();
    check_the_crystals();
    check_how_they_are_built();
    return result();
}
