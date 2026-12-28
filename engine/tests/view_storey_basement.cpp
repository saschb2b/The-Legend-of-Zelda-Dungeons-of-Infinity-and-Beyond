// The upper storey of the basement (view/storey_basement.h): arches over what the wall below has, one of them open to the yard, and the water that comes in there.
#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <set>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/cellar_water.h"
#include "view/ground.h"
#include "view/hall.h"
#include "view/solids.h"
#include "view/storey_basement.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

using Mark = UpperStorey::Mark;
using Run = UpperStorey::Run;

const Run& north_of(const StoreySite& site) {
    return *std::find_if(site.runs.begin(), site.runs.end(), [](const Run& run) { return run.side == WallFrame::kNorth; });
}
int count_open(const std::vector<BasementBay>& bays) {
    return static_cast<int>(std::count_if(bays.begin(), bays.end(), [](const BasementBay& bay) { return bay.open; }));
}

void check_the_arches(const BuiltHall& built) {
    const StoreySite site(*built.relief.walls, {{WallFrame::kNorth, 72, 34, Mark::kLamp}, {WallFrame::kNorth, 176, 34, Mark::kOpening}}, 1);
    const std::vector<BasementBay> bays = lay_basement_bays(site, north_of(site));
    for (const double at : {72.0, 176.0}) {
        check(std::any_of(bays.begin(), bays.end(), [at](const BasementBay& bay) { return bay.half > 10 && std::fabs(bay.middle - at) < 0.01; }), "an arch is over every lamp and every passage");
    }
    for (const BasementBay& bay : bays) {
        check(!bay.open || (std::fabs(bay.middle - 72) > bay.half + 12 && std::fabs(bay.middle - 176) > bay.half + 12), "water comes down beside neither of them");
        check(bay.open == bay.wet, "it comes from outside");
    }
    check(count_open(bays) == 1, "one is open in a small room");
    // With one lamp alone there is room for a closed one beside it.
    const StoreySite lit(*built.relief.walls, {{WallFrame::kNorth, 72, 34, Mark::kLamp}}, 1);
    const std::vector<BasementBay> others = lay_basement_bays(lit, north_of(lit));
    check(count_open(others) == 1 && std::none_of(others.begin(), others.end(), [](const BasementBay& bay) { return bay.open && std::fabs(bay.middle - 72) < 60; }), "a closed one lies between a lamp and the storm");
}

void check_a_long_wall(const BuiltHall& built) {
    StoreySite site(*built.relief.walls, {}, 1);
    Run& north = *std::find_if(site.runs.begin(), site.runs.end(), [](const Run& run) { return run.side == WallFrame::kNorth; });
    north.to += 256;
    std::vector<BasementBay> bays = lay_basement_bays(site, north);
    check(count_open(bays) >= 2, "a long wall has more of them");
    double before = -1000;
    for (const BasementBay& bay : bays) {
        if (!bay.open) continue;
        check(bay.middle - before > 150, "and three closed ones are between two");
        before = bay.middle;
    }
    site.is_dark = true;
    bays = lay_basement_bays(site, north);
    check(count_open(bays) == 0 && std::any_of(bays.begin(), bays.end(), [](const BasementBay& bay) { return bay.wet; }), "in the dark there is only the water");
}

// Where it would run over something that one has to see, or over a door that nobody has found, it comes in elsewhere. And nobody can tell by that where one is, because
// in every other room it may come in there as well.
void check_the_secrets(const BuiltHall& built) {
    StoreySite site(*built.relief.walls, {}, 1);
    Run& north = *std::find_if(site.runs.begin(), site.runs.end(), [](const Run& run) { return run.side == WallFrame::kNorth; });
    north.to += 100;
    const auto all_middles = [&] {
        std::set<double> all;
        for (site.dice = 5; site.dice < 4000000000u; site.dice += 19999999) {
            for (const BasementBay& bay : lay_basement_bays(site, north)) {
                if (bay.wet) all.insert(bay.middle);
            }
        }
        return all;
    };
    const size_t count = lay_basement_bays(site, north).size();
    const std::set<double> before = all_middles();
    check(count > 3 && before.size() == count - 2, "by lot it is every arch but those beside the corners");
    const double hidden = *before.begin();
    site.taken.push_back({WallFrame::kNorth, hidden + 6, north.at, Mark::kNothing});
    const std::set<double> after = all_middles();
    check(after.size() + 1 == before.size() && !after.count(hidden), "it keeps away from a secret");
    check(site.is_bare(north, hidden + 11, hidden + 40) && !site.is_bare(north, hidden - 6, hidden + 6), "a tile is 8 wide");
    site.dice = 77;
    const std::vector<BasementBay> once = lay_basement_bays(site, north), again = lay_basement_bays(site, north);
    for (size_t i = 0; i < once.size(); i++) check(once[i].wet == again[i].wet, "and in a room it is always the same");
}

// Pots leave a plate on the map of the water, also when they are gone. Fires, switches and chests are things of the game.
void check_what_stands_there() {
    const Room empty = make_hall(1, true);
    const BuiltHall built(empty);
    const auto site_of = [&](const RoomTiles& tiles) {
        StoreySite site(*built.relief.walls, {}, 1);
        site.find_taken(tiles);
        return site;
    };
    const StoreySite bare = site_of(empty.tiles());
    const Run& north = north_of(bare);
    const int row = static_cast<int>((north.at + bare.walls.lean() * kTile + UpperStorey::kBehind) / kTile + 0.5), column = 14;
    const double left = column * kTile, right = left + 2 * kTile;
    check(bare.is_bare(north, left, right), "nothing stands at an empty wall");
    for (const Map map : {Map::kWaterLower, Map::kWater}) {
        Room room = make_hall(1, true);
        for (int i = 0; i < 4; i++) room.at(map, column + i % 2, row + i / 2) = sheet_tile(1 + i % 2, 2 + i / 2);
        const StoreySite site = site_of(room.tiles());
        check(site.is_bare(north, left, right) == ((map == Map::kWaterLower) != site.walls.is_lower()) && site.is_bare(north, left - 24, left - 1) && site.is_bare(north, right + 1, right + 24), "no water runs down where a pot stands on that floor, or stood");
    }
    Room barrel = make_hall(1, true);
    for (int i = 0; i < 4; i++) barrel.at(bare.walls.is_lower() ? Map::kWallsLower : Map::kWalls, column + i % 2, row + i / 2) = sheet_tile(1 + i % 2, 2 + i / 2);
    check(!site_of(barrel.tiles()).is_bare(north, left, right), "nor over a barrel, which is on the map of the walls");
    RoomTiles tiles = empty.tiles();
    const float x = static_cast<float>(left), y = static_cast<float>(row * kTile);
    tiles.standing.push_back({x, y, x + 16, y + 16});
    check(!site_of(tiles).is_bare(north, left, right), "nor over a fire or a chest");
    tiles.standing.back() = {x, y + 40, x + 16, y + 56};
    check(site_of(tiles).is_bare(north, left, right), "one that stands in the room is not in its way");
}

// It comes in over the longest wall in the north, or over the longest one with a free place.
void check_a_full_wall() {
    const BuiltHall built(make_corner_hall(true, 12));
    StoreySite site(*built.relief.walls, {}, 1);
    std::vector<Run> north;
    std::copy_if(site.runs.begin(), site.runs.end(), std::back_inserter(north), [](const Run& run) { return run.side == WallFrame::kNorth; });
    std::sort(north.begin(), north.end(), [](const Run& a, const Run& b) { return a.to - a.from > b.to - b.from; });
    check(north.size() == 2, "a hall without a corner has two walls in the north");
    if (north.size() != 2) return;
    const auto is_wet = [&](const Run& run) {
        const std::vector<BasementBay> bays = lay_basement_bays(site, run);
        return std::any_of(bays.begin(), bays.end(), [](const BasementBay& bay) { return bay.wet; });
    };
    check(is_wet(north[0]) && !is_wet(north[1]), "water comes in over the longer wall");
    for (double at = north[0].from; at < north[0].to; at += kTile) site.taken.push_back({WallFrame::kNorth, at, north[0].at, Mark::kNothing});
    check(!is_wet(north[0]) && is_wet(north[1]), "where nothing is free below that it comes in over the other one");
}

// A door in the north that nobody has found is taken, and after that nothing changes up there.
void check_a_find() {
    Room room = make_hall(1, true);
    const BuiltHall built(room);
    const auto taken_with = [&](Door::Status status) {
        RoomTiles tiles = room.tiles();
        Door door;
        door.x = tiles.x + 112, door.y = tiles.y + 40, door.down = -1, door.status = status;
        tiles.doors.push_back(door);
        StoreySite site(*built.relief.walls, {}, 1);
        site.find_taken(tiles);
        return site;
    };
    const StoreySite hidden = taken_with(Door::kSecret), found = taken_with(Door::kFound);
    const Run& north = north_of(hidden);
    check(!hidden.is_bare(north, 120, 136) && hidden.is_bare(north, 160, 176) && hidden.taken.size() == found.taken.size(), "a secret is taken before and after somebody has found it");
}

void check_the_water(const BuiltHall& built) {
    StoreySite site(*built.relief.walls, {}, 1);
    const std::vector<CellarWater::Step> way = CellarWater::way_down(site);
    check(way.size() > 5 && way.front().high == 0 && std::fabs(way.back().high + site.walls.high()) < 0.01, "it runs from the crown of the wall to the floor");
    check(way.back().out < site.walls.lean() * kTile + UpperStorey::kBehind + 2, "and stands no further in the room than the stones at its foot");
    for (size_t i = 1; i < way.size(); i++) check(way[i].out >= way[i - 1].out && way[i].high <= way[i - 1].high, "never up, and never back below a ledge");
    const auto run = [&](std::vector<Corner>& to) { CellarWater::add(site, north_of(site), 128, {{-1, 4}, {1, 4}, {1, 0}}, !site.is_dark, to); };
    std::vector<Corner> lit, dark;
    run(lit);
    site.is_dark = true;
    run(dark);
    const auto on_floor = [&](const std::vector<Corner>& all) { return std::count_if(all.begin(), all.end(), [&](const Corner& corner) { return static_cast<double>(corner.z) < site.walls.base() + 0.25 && corner.v < 0; }); };
    check(on_floor(lit) == 4 && on_floor(dark) == 0, "it has a pool at its foot, but not in the dark");
    const auto widest = [](const std::vector<Corner>& all) {
        double wide = 0;
        for (const Corner& corner : all) wide = corner.v < 0 ? wide : std::max(wide, std::fabs(static_cast<double>(corner.x) - 128));
        return wide;
    };
    check(widest(lit) > CellarWater::kHalf && widest(lit) < CellarWater::kHalf * 1.2 + CellarWater::kAside && widest(dark) < widest(lit) * 0.6, "there it is only a thread");
    // On every step it breaks and goes on elsewhere.
    std::set<long> middles, steps;
    for (size_t i = 0; i + 3 < lit.size(); i += 4) {
        if (lit[i].v < 0) continue;
        const bool lies = lit[i].v > 500;
        (lies ? steps : middles).insert(std::lround(lies ? static_cast<double>(lit[i].z) * 10 : (static_cast<double>(lit[i].x) + static_cast<double>(lit[i + 1].x)) * 50));
        check(lies == (std::fabs(static_cast<double>(lit[i].z - lit[i + 2].z)) < std::fabs(static_cast<double>(lit[i].y - lit[i + 2].y))), "it lies on what is level and falls from there");
    }
    check(steps.size() >= 4 && middles.size() == steps.size(), std::to_string(middles.size()) + " films, one below the other, from " + std::to_string(steps.size()) + " steps");
}

void check_the_light(const BuiltHall& built) {
    const StoreySite site(*built.relief.walls, {}, 1);
    const UpperStorey storey = build_upper_storey(site, hall_of_the_basement());
    check(storey.openings.size() == 1 && storey.openings.front().outside && storey.openings.front().foot > storey.crown, "whoever lays the storm's light on the floor knows where it comes in");
    std::vector<GroundTrace> traces;
    hall_of_the_basement().traces(site, traces);
    const double foot = north_of(site).at + CellarWater::way_down(site).back().out;
    check(traces.size() == 1 && traces.front().kind == GroundTrace::kWet && std::fabs(static_cast<double>(traces.front().x) - storey.openings.front().at) < 0.1 && static_cast<double>(traces.front().y) > foot, "and the floor is wet below it");
    check(Hall::of(2, false, false) == &hall_of_the_basement() && storey.moving == storey.quads, "nobody goes by there");
    // The stones around it have some of that light, and it rains behind its bars.
    const UpperStorey::Opening& open = storey.openings.front();
    check(storey.lights.size() == 1 && std::fabs(static_cast<double>(storey.lights.front().x) - open.at) < 0.1 && static_cast<double>(storey.lights.front().y) > open.across && static_cast<double>(storey.lights.front().reach) > 2 * open.half,
          "a light before it reaches the stones around it");
    const auto count_rain = [&](const UpperStorey& of) {
        constexpr float kFirst = 1024, kLast = 1100;  // on its way (film_there). What is painted has other numbers there
        return std::count_if(of.corners.begin(), of.corners.end(), [&](const Corner& corner) {
            return corner.v >= kFirst && corner.v < kLast && std::fabs(static_cast<double>(corner.x) - open.at) < open.half + 0.1 && static_cast<double>(corner.y) < open.across && static_cast<double>(corner.z) > open.foot - 0.1 && static_cast<double>(corner.z) < open.foot + open.high + 0.1;
        });
    };
    StoreySite dark = site;
    dark.is_dark = true;
    const UpperStorey closed = build_upper_storey(dark, hall_of_the_basement());
    check(count_rain(storey) == 4 && count_rain(closed) == 0 && closed.lights.empty() && closed.openings.empty(), "it rains there, and a dark room has neither rain nor light");
}

// For an eye that goes around him the walls end elsewhere. The water comes in through the same arch as in the game's own view, and nothing goes past the ends of a wall.
void check_from_around() {
    for (const Room& room : {make_hall(1, true), make_corner_hall(true, 12)}) {
        AllAround::set(true);
        const BuiltHall built(room);
        AllAround::set(false);
        if (!built.relief.own_walls) return check(false, "a room that is seen from all around still has the walls of the game's own view");
        StoreySite site(*built.relief.walls, {}, 1);
        StoreySite own(*built.relief.own_walls, {}, 1);
        own.find_taken(room.tiles());
        check(site.runs.size() == own.runs.size(), "as many walls stand there from all around");
        AllAround::set(true);
        const UpperStorey storey = build_upper_storey(site, hall_of_the_basement());
        AllAround::set(false);
        const auto find_wet = [](const StoreySite& of) {
            std::vector<double> places;
            for (const Run& run : of.runs) {
                for (const BasementBay& bay : lay_basement_bays(of, run)) {
                    check(bay.from >= run.from && bay.to <= run.to && bay.half <= (bay.to - bay.from) / 2, "a bay ends where its wall does");
                    if (bay.wet) places.push_back((bay.from + bay.to) / 2);
                }
            }
            return places;
        };
        for (own.dice = 5; own.dice < 4000000000u; own.dice += 399999999) {
            site.above = std::make_shared<const StoreySite>(own);
            site.dice = own.dice;
            const std::vector<double> from_above = find_wet(own), around = find_wet(site);
            check(!around.empty() && around.size() == from_above.size(), "as much water comes in");
            for (size_t i = 0; i < std::min(around.size(), from_above.size()); i++) check(std::fabs(around[i] - from_above[i]) < 8, "and at the same place");
        }
    }
}

}  // namespace

int main() {
    const BuiltHall built(make_hall(1, true));
    check_the_arches(built);
    check_a_long_wall(built);
    check_the_secrets(built);
    check_what_stands_there();
    check_a_full_wall();
    check_a_find();
    check_the_water(built);
    check_the_light(built);
    check_from_around();
    return result();
}
