// The houses of the village (view/houses.h), what stands beside them under the open sky (view/village_models.h, view/palisades.h), and what
// stands inside of them (view/furniture.h). view_mines.cpp has the mines.
#include <algorithm>
#include <cmath>
#include <iterator>
#include <numeric>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "draw/tiles.h"
#include "system_checks.h"
#include "view/all_around.h"
#include "view/arcade_shapes.h"
#include "view/atlas.h"
#include "view/bridges.h"
#include "view/camera.h"
#include "view/fires.h"
#include "view/furniture.h"
#include "view/hours.h"
#include "view/house_door.h"
#include "view/household.h"
#include "view/houses.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/pieces.h"
#include "view/prop_builder.h"
#include "view/props.h"
#include "view/village_models.h"
#include "view/village_signs.h"
#include "view/weathercock.h"
#include "view_scenery.h"

#include "tests/model_pack.h"

using namespace beyond;

namespace {

void test_finding() {
    Room room;
    room.house(6, 4, 12, 6);
    room.house(20, 10, 10, 4);
    const std::vector<House> houses = find_houses(room.look());
    check_same(static_cast<int>(houses.size()), 2, "houses that are found");
    if (houses.size() != 2) return;
    const House& first = houses[0];
    check(first.left == 6 && first.top == 4 && first.columns == 12 && first.rows == 6, "one is as large as its roof");
    check(first.cover == House::Cover::kRed && first.front == House::Front::kPlaster && first.lower, "its tiles say what it is made of");
    check(first.door == 40 && first.windows == std::vector<int>{20, 76}, "and where its door and its windows are");
    check(is_near(first.x, kLeft + 48) && is_near(first.y, kTop + 48) && first.z == kLowerFloor, "it stands on the ground below its picture");
    AllAround::set(true);
    const Props front = room.look();
    for (int column = 9; column <= 14; column++) {
        check(HouseDoor::above(front, column, 9) == (column >= 10 && column <= 13), "only the four shoots above the doorway are cut back");
    }
    AllAround::set(false);
    check(first.seed != houses[1].seed, "one differs from the next");
    std::vector<RoomFire> panes;
    light_by_windows(room.look(), panes);
    check(panes.size() == first.windows.size() + houses[1].windows.size() && is_near(panes[1].x, first.x + 76) && is_near(panes[1].y, first.y + first.deep()) && panes[1].z > first.z,
          "and in the evening every window throws its light before it");

    // As in the mines
    Room joined;
    joined.house(4, 4, 10, 6);
    joined.house(14, 4, 12, 6);
    const std::vector<House> both = find_houses(joined.look());
    check(both.size() == 2 && both[0].columns == 10 && both[1].left == 14 && both[1].columns == 12 && both[0].door == 32 && both[1].door == 40, "two that share a wall are two houses");

    Room upper(true);
    upper.house(6, 4, 12, 6, Props::kUpper);
    const std::vector<House> above = find_houses(upper.look());
    check(above.size() == 1 && !above[0].lower && above[0].z == 0, "another stands on the upper floor");

    // A shop has its sign on its roof.
    Room street;
    street.house(2, 4, 12, 6);
    street.house(18, 4, 12, 6);
    Props shown = street.look();
    const float across = static_cast<float>(kLeft) + 20 * kTile, down = static_cast<float>(kTop) + 5 * kTile;
    shown.signs.push_back({across, down, across + 32, down + 24});
    const std::vector<House> shops = find_houses(shown);
    check(shops.size() == 2 && !shops[0].open && shops[1].open, "and one of two is a shop");

    Room cut;
    cut.house(6, 26, 12, 6);
    check(find_houses(cut.look()).empty(), "one that the end of the room cuts off is not built");
}

// The two kitchen windows belong to the same house. The herbs and shawl leave the door free.
void test_kitchen() {
    Room room;
    room.house(6, 4, 12, 8);
    for (int i = 0; i < 96; i++) room.put(Props::kOver, 6 + i % 12, 4 + i / 12, std::min(i % 12, 6), 76 + std::min(i / 12, 5));
    Props winter = room.look();
    winter.snows = winter.evening = true;
    const auto houses = find_houses(winter);
    check(houses.size() == 1 && houses.front().snows && houses.front().glow == House::kBright, "snow still lies on the awnings when the lamps come on");
    for (const bool fine : {true, false}) {
        for (const bool lane : {false, true}) {
            AllAround::set(lane);
            const Props front = room.build(fine);
            AllAround::set(false);
            bool shawl = false, herbs = false, box = false, in_way = false;
            for (const Props::Wall& wall : front.walls) {
                for (uint32_t i = 4 * wall.first; i < 4 * (wall.first + wall.count); i++) {
                    const Corner& at = front.corners[i];
                    const double across = at.x - (kLeft + 96), out = at.y - (kTop + 112);
                    const auto matter = at.colour >> 24 & 31;
                    if (out < 0 || (matter != Matter::kLeaves && matter != Matter::kClay && matter != Matter::kCloth)) continue;
                    if (std::fabs(across) < 18 || out > 3.2) in_way = true;
                    if (across > 18 && matter == Matter::kClay) box = true;
                    if (across < -18 && matter == Matter::kCloth) shawl = true;
                }
            }
            const Props::Range plants = front.between(Props::kOnLower, kTop + 112, kTop + 120, Props::kPlants);
            for (uint32_t i = 4 * plants.first; i < 4 * (plants.first + plants.count); i++) {
                const Corner& at = front.corners[i];
                if (at.x < kLeft + 96 + 18 || at.y > kTop + 116 || at.z < kLowerFloor + 6) in_way = true;
                if (at.z > kLowerFloor + 10) herbs = true;
            }
            check(box == lane && shawl == lane && herbs == lane, "only from the lane one sees the shawl, herbs and clay box");
            check(!in_way, "the kitchen herbs leave the path and the doorway clear");
        }
    }
}

// Shop signs, the roof and the courses of the wall distinguish the thirteen houses along the two lanes.
void test_households() {
    using Cover = House::Cover;
    using Front = House::Front;
    constexpr struct { Cover cover; Front front; int columns, rows; bool shop; Home home; } kLane[] = {
        {Cover::kBlue, Front::kPlaster, 12, 8, false, Home::kDoris}, {Cover::kPlanks, Front::kRubble, 12, 8, false, Home::kScholar},
        {Cover::kLeaves, Front::kBlocks, 12, 8, false, Home::kGardener}, {Cover::kRed, Front::kPlaster, 12, 6, false, Home::kPotter},
        {Cover::kBlue, Front::kPlaster, 12, 9, true, Home::kLibrary}, {Cover::kLeaves, Front::kRubble, 12, 8, false, Home::kBilly},
        {Cover::kGreen, Front::kPlaster, 12, 9, true, Home::kArcade}, {Cover::kBlue, Front::kPlaster, 14, 18, true, Home::kPub},
        {Cover::kRed, Front::kPlaster, 14, 6, true, Home::kMarket}, {Cover::kBlue, Front::kRubble, 12, 6, true, Home::kSmith},
        {Cover::kGolden, Front::kGolden, 12, 6, true, Home::kJeweller}, {Cover::kRed, Front::kBlocks, 12, 6, true, Home::kMerv},
        {Cover::kBlue, Front::kPlaster, 12, 6, true, Home::kPete},
    };
    ModelSpace space;
    space.right = {1, 0, 0};
    space.down = {0, 1, 0};
    space.out = {0, 0, HouseDoor::kScale};
    AllAround::set(true);
    for (const auto& there : kLane) {
        House house;
        house.columns = there.columns;
        house.rows = there.rows;
        house.front = there.front;
        house.cover = there.cover;
        house.open = there.shop;
        check(home_of(house) == Home::kNone, "nothing hung on a side wall");
        const int middle = house.columns * kTile / 2;
        house.door = middle - 8;
        house.windows = {middle - 32, middle + 32};
        check(home_of(house) == there.home, "the right household");
        for (const bool fine : {true, false}) {
            for (const bool snow : {true, false}) {
                house.snows = snow;
                house.glow = snow ? House::kBright : House::kFaint;
                std::vector<Corner> outside;
                Modeller to(space, fine, outside);
                add_household(to, house, 0);
                const std::string where = " on house " + std::to_string(static_cast<int>(there.home));
                check(std::none_of(outside.begin(), outside.end(), [&](const Corner& at) {
                    return !is_shade(at) && (at.y > 5.61 || (std::fabs(at.x - middle) < HouseDoor::kHalf * space.out.z && at.z <= HouseDoor::kHigh * space.out.z));
                }), "the doorway and the lane stay free" + where);
                const auto plants = herbs_on_sill(space, house, fine);
                const bool garden = there.home == Home::kGardener || there.home == Home::kDoris || there.home == Home::kMarket;
                check(!plants.empty() == (there.home == Home::kMerv || (!snow && garden)), "only dried flowers hang through the winter" + where);
            }
        }
    }
    AllAround::set(false);
}

void test_building() {
    Room room;
    room.house(6, 4, 12, 6);
    for (const bool fine : {true, false}) {
        const std::string way = fine ? "" : ", also with fewer faces";
        const Props props = room.build(fine);
        const std::vector<Corner> all = bodies(props, Props::kOnLower);
        check(all.size() > 400, "a house is there" + way);
        check(std::all_of(all.begin(), all.end(), [](const Corner& corner) { return is_shade(corner) || is_painted(corner); }), "all of it has colours of its own" + way);
        const Extent size = extent_of(all);
        const double left = kLeft + 48, right = left + 96, foot = kTop + 96;
        check(size.left > left - 3 && size.right < right + 3 && size.front < foot + 4 && size.back > kTop + 46, "it is no larger than its picture" + way + told(size));
        check(is_near(size.low, kLowerFloor), "and stands on the ground" + way);
        const double top = kLowerFloor + House::kWall + Props::Roof::kHigh + roofs_of(find_houses(room.look()).front()).front().arch();
        check(size.high > top && size.high < top + 1.5, "with an arched field on top of its slopes, and nothing on that" + way);

        // Somebody in its doorway
        const double behind = 6 * kTile - 1, inside = 11 * kTile, before = 12 * kTile + 1;
        check(bodies(props, Props::kOnLower, -1e6, behind).empty(), "who is behind it is drawn before it" + way);
        const std::vector<Corner> wall = bodies(props, Props::kOnLower, behind, inside), roof = bodies(props, Props::kOnLower, inside, before);
        check(!wall.empty() && !roof.empty() && wall.size() + roof.size() == all.size(), "who is in the doorway comes between its wall and its roof" + way);
        check(extent_of(roof).low > kLowerFloor + House::kWall - 4, "and the roof lies on the wall" + way);
        check(props.is_below_roof(left + 48, foot - 17) && !props.is_below_roof(left + 48, foot - 15), "it takes the sun from him as soon as it covers him in the flat picture" + way);
        check(props.walls.size() == 1 && props.walls[0].foot == foot && props.walls[0].count * 4 == wall.size(), "it is known where the wall really stands" + way);
    }
    const Props props = room.build();
    int marked = 0;
    for (const PropCell& cell : props.cells) marked += cell.house;
    check_same(marked, 12 * 8, "tiles that are part of it");
    Spot spot;
    const double eaves = kLowerFloor + House::kWall;
    const Props::Roof& roof = props.roofs.front();
    check(props.find_roof(kLeft + 96, kTop + 5.5 * kTile, spot) && spot.z > eaves + Props::Roof::kHigh && spot.z < eaves + Props::Roof::kHigh + roof.arch() + 0.1, "what the game shows on its field is as high as that");
    check(props.find_roof(kLeft + 96, kTop + 10 * kTile - 0.01, spot) && is_near(spot.z, eaves + Props::Roof::kLow, 0.1), "and at its eaves it is as low as these");
    // A house is higher for an eye behind the hero, and so is what stands on its roof.
    AllAround::set(true);
    const Props higher = room.build();
    Spot there;
    for (const double y : {kTop + 5.5 * kTile, kTop + 10 * kTile - 0.01}) {
        AllAround::set(false);
        const bool is_there = props.find_roof(kLeft + 96, y, spot);
        AllAround::set(true);
        check(is_there && higher.find_roof(kLeft + 96, y, there) && is_near(there.z - kLowerFloor, (spot.z - kLowerFloor) * House::tall(), 0.1), "a sign stands on the roof from behind him, too");
    }
    AllAround::set(false);
}

// On the rubble wall the lintel is a beam cut across at both ends. On the plaster wall it leaves a strip of plaster under the eaves.
void test_lintels() {
    for (const bool fine : {true, false}) {
        for (const bool plaster : {true, false}) {
            Room room;
            room.house(6, 4, 12, 6);
            if (!plaster) room.put(Props::kLower, 6, 10, 11, 85);
            AllAround::set(true);
            const Props front = room.build(fine);
            AllAround::set(false);
            bool west = false, east = false, cream = false;
            for (const Props::Wall& wall : front.walls) {
                for (uint32_t i = 4 * wall.first; i < 4 * (wall.first + wall.count); i++) {
                    const Corner& at = front.corners[i];
                    const double across = at.x - (kLeft + 96), high = at.z - kLowerFloor;
                    if (at.y < kTop + 96 - 2.4 || high < 16) continue;
                    const auto matter = at.colour >> 24 & 31;
                    if (std::fabs(across) < 5 && high > 20 && matter == Matter::kSand) cream = true;
                    if (std::fabs(across) < 8 || std::fabs(across) > 15 || matter != Matter::kWood) continue;
                    bool cut = false;
                    if (WoodGrain::is_told(at)) WoodGrain::place_of(at, cut);
                    if (fine && !cut) continue;  // only the finer level has grain
                    if (across < 0) west = true;
                    else east = true;
                }
            }
            if (plaster) check(cream, "plaster above the low lintel");
            else check(west && east, "both cut ends of the timber over the door in the rubble wall");
        }
    }
}

// An eye behind the player sees them higher, and so it does what grows and what lies on them.
// Below the leaves a beam lies over the door only from above. That eye sees another frame there (house_door.h), so the door is not measured.
void test_tall() {
    for (const bool overgrown : {false, true}) {
        Room room;
        room.house(6, 4, 12, 6);
        for (int i = 0; i < 12 * 6 && overgrown; i++) room.put(Props::kOver, 6 + i % 12, 4 + i / 12, 7 + i % 4, 84 + std::min(i / 12, 3));
        check(find_houses(room.look()).front().overgrown() == overgrown, "its roof says what is on it");
        const auto measure = [&](double& high, Spot& spot) {
            const Props props = room.build();
            std::vector<Corner> all = bodies(props, Props::kOnLower);
            all.erase(std::remove_if(all.begin(), all.end(), [&](const Corner& at) { return overgrown && std::fabs(at.x - (kLeft + 96)) < 24; }), all.end());
            high = extent_of(all).high - kLowerFloor;
            check(props.find_roof(kLeft + 96, kTop + 5.5 * kTile, spot), "it has a roof");
        };
        double low = 0, high = 0;
        Spot was, is;
        measure(low, was);
        AllAround::set(true);
        measure(high, is);
        const std::string way = (overgrown ? ", overgrown, from " : ", from ") + std::to_string(low) + " to " + std::to_string(high);
        check(House::tall() > 1 && is_near(high / low, House::tall(), 0.05), "all of a house is higher for an eye behind him" + way);
        check(is_near(is.z - kLowerFloor, (was.z - kLowerFloor) * House::tall(), 0.1), "and so is what lies on its roof" + way);
        check(overgrown || is.z - kLowerFloor < high, "which is no higher than that");
        AllAround::set(false);
    }
}

// What has fallen from a tree in blossom lies on the side where that stands.
void test_fallen() {
    Room room;
    room.house(6, 4, 12, 8);
    check(find_houses(room.look()).front().fallen.empty(), "nothing lies on a roof where nothing grows");
    room.put_all(Props::kLower, 18, 6, 4, 4, 38, 82);
    const std::vector<House> houses = find_houses(room.look());
    const std::vector<House::Fallen>& fallen = houses.front().fallen;
    check(!fallen.empty() && fallen.size() < 6, "a few petals lie on one beside a tree in blossom");
    check(std::all_of(fallen.begin(), fallen.end(), [&](const House::Fallen& one) { return one.x > 96 - 14 && one.x < 96 - Props::Roof::kFoot && one.y > 0 && one.y < 64 && (one.kind == House::kLeaf || one.kind == House::kPinkPetal); }), "all of them behind the rim on that side");
}

// Slopes on all sides, those in the front the longest, and what is arched on top of them
void test_roofs() {
    using Roof = Props::Roof;
    House house;
    for (const int columns : {8, 12, 16}) {
        for (const int rows : {4, 6, 14}) {
            house.columns = columns;
            house.rows = rows;
            const std::vector<Roof> roofs = roofs_of(house);
            const std::string name = "a house of " + std::to_string(columns) + " by " + std::to_string(rows);
            check(roofs.size() == 1 && roofs[0].left == 0 && roofs[0].back == 0 && roofs[0].right == house.wide() && roofs[0].front >= house.deep(), name + " has one roof, as large as it is");
            const Roof& roof = roofs[0];
            const Roof::Place first = roof.corner(false, false, 1), last = roof.corner(true, true, 1);
            const double middle_x = (first.x + last.x) / 2, middle_y = (first.y + last.y) / 2;
            check(last.x - first.x > 10 && last.y - first.y > 5 && is_near(roof.rise(middle_x, middle_y), Roof::kHigh + roof.arch()) && is_near(roof.rise(middle_x, last.y - 0.01), Roof::kHigh, 0.1),
                  name + " has a field on it, which is highest in its middle");
            check(roof.rise(-1, middle_y) < 0 && roof.rise(middle_x, roof.front + 1) < 0, name + " has nothing beside it");
            bool climbs = true;
            for (double part = 0; part < 1; part += 0.05) {
                for (int i = 0; i < 4; i++) {
                    const Roof::Place low = roof.corner(i % 2, i / 2, part), high = roof.corner(i % 2, i / 2, part + 0.05);
                    climbs = climbs && high.z > low.z - 0.05 && is_near(roof.rise(low.x, low.y), low.z, 0.01);
                }
            }
            check(climbs, name + " has slopes that climb from its edges");
            bool found = true;
            for (double y = 1; y < roof.front - 1; y += 3) {
                const double high = roof.rise(middle_x, y), there = roof.find_row(middle_x, y - high * 0.559 / 0.829);
                found = found && there >= 0 && std::fabs(roof.rise(middle_x, there) * 0.559 - there * 0.829 - (high * 0.559 - y * 0.829)) < 0.1;
            }
            check(found, name + ": what the picture shows there is found");
        }
    }
    house.cover = House::Cover::kPlanks;
    const Roof boards = roofs_of(house)[0];
    check(boards.rise(1, 1) > boards.rise(1, 40) && boards.rise(-1, 24) < 0 && boards.rise(house.wide() / 2, 24) == boards.rise(1, 24), "one of boards has a single slope to the front");
}

// Whether something stands in the way through a door: between its posts, before the wall, and lower than somebody's head
bool is_in_way(const std::vector<Corner>& corners, double left, double right, double line) {
    return std::any_of(corners.begin(), corners.end(), [&](const Corner& corner) {
        return !is_shade(corner) && corner.x > left && corner.x < right && corner.y > line && corner.z > kLowerFloor + 4 && corner.z < kLowerFloor + 17;
    });
}

// The jeweller has a frame like that of a stage on the roof, and curtains beside the way in.
void test_shop() {
    Room room;
    room.shop(6, 4, 12, 6);
    const std::vector<House> houses = find_houses(room.look());
    check(houses.size() == 1 && houses[0].cover == House::Cover::kGolden && houses[0].front == House::Front::kGolden && houses[0].door == 40, "the shop of the jeweller is found");
    if (houses.size() != 1) return;
    for (const bool fine : {true, false}) {
        const std::string way = fine ? "" : ", also with fewer faces";
        const std::vector<Corner> all = bodies(room.build(fine), Props::kOnLower);
        const Extent size = extent_of(all);
        const double left = kLeft + 48, foot = kTop + 96;
        check(size.left > left - 3 && size.right < left + 96 + 3 && size.front < foot + 7.5 && size.back > kTop + 46, "it is no larger than its picture" + way + told(size));
        const double field = kLowerFloor + House::kWall + Props::Roof::kHigh;
        check(size.high > field + 2 && size.high < field + 5, "its frame lies on its field" + way + told(size));
        check(!is_in_way(all, left + 41, left + 55, foot - 1), "nobody bumps into its curtains" + way);
    }
}

// The tubes around the door of the arcade (view/arcade_shapes.h), two pixels before the foot of its front as the level has them: nothing of the
// house lies before them, neither its posts nor the rim of its roof, and nobody bumps into them. The handles of the posts are further out.
void test_porch() {
    Room room;
    room.house(6, 4, 12, 6);
    const double middle = kLeft + 48 + 48, line = kTop + 96 + 2;
    for (const bool fine : {true, false}) {
        const std::string way = fine ? "" : ", also with fewer faces";
        const Props props = room.build(fine);
        ShapeFaces porch;
        SolidPlace place;
        place.x = middle - 14;
        place.y = line;
        place.z = kLowerFloor;
        add_arcade_porch(place, fine, porch);
        const Extent size = extent_of(porch.seen);
        check(is_near(middle - size.left, size.right - middle) && size.right > middle + 11 && size.right < middle + 15, "the tubes stand on both sides of the door" + way + told(size));
        check(is_near(size.low, kLowerFloor, 0.1) && size.high > kLowerFloor + 23 && size.high < kLowerFloor + House::kWall, "from the ground to the eaves" + way + told(size));
        check(bodies(props, Props::kOnLower, line - kTop).empty(), "they are drawn after their house" + way);
        const std::vector<Corner> house = bodies(props, Props::kOnLower);
        check(std::none_of(house.begin(), house.end(), [&](const Corner& corner) {
                  return !is_shade(corner) && std::fabs(corner.x - middle) < 13 && corner.z > kLowerFloor + 2 && corner.z < size.high && corner.y > line;
              }), "nothing of it lies before them" + way);
        check(!is_in_way(porch.seen, middle - 8, middle + 8, line - 2), "one can go in below them" + way);
        check(!porch.mirrored.empty() && std::none_of(porch.mirrored.begin(), porch.mirrored.end(), is_shade), "and a puddle shows them without their soft light" + way);
    }
}

// A mat on four pillars, the middle of which reaches further to the front
void test_hut() {
    Room room;
    room.hut(6, 4);
    const std::vector<Hut> huts = find_huts(room.look());
    check_same(static_cast<int>(huts.size()), 1, "huts that are found");
    if (huts.size() != 1) return;
    const Hut& hut = huts[0];
    check(hut.left == 6 && hut.top == 4 && hut.columns == 10 && hut.rows == 4 && hut.in == 2 && hut.out == 3 && hut.lower, "it has the form of its tiles");
    check(find_houses(room.look()).empty(), "and is no house");
    const double left = kLeft + 48, behind = kTop + 12 * kTile, before = kTop + 14 * kTile;  // where its pillars stand
    for (const bool fine : {true, false}) {
        const std::string way = fine ? "" : ", also with fewer faces";
        const Props props = room.build(fine);
        const std::vector<Corner> all = bodies(props, Props::kOnLower);
        const Extent size = extent_of(all);
        check(!all.empty() && size.left > left - 2 && size.right < left + 82 && size.back > kTop + 7 * kTile - 1 && size.front < before + 3, "it is no larger than its picture" + way + told(size));
        check(is_near(size.low, kLowerFloor, 0.1) && size.high > kLowerFloor + Hut::kHigh + 2 && size.high < kLowerFloor + Hut::kHigh + 7, "and as high as that" + way + told(size));
        const std::vector<Corner> dark = bodies(props, Props::kOnLower, -1e6, 7 * kTile + 1), rest = bodies(props, Props::kOnLower, 7 * kTile + 1);
        check(extent_of(bodies(props, Props::kOnLower, 7 * kTile + 1, 12 * kTile + 1)).front < behind + 3, "who stands between its pillars comes before those behind, and after those in the front" + way);
        const auto in_way = [&](const Corner& corner) { return corner.x > left + 32 && corner.x < left + 48 && corner.z < kLowerFloor + Hut::kHigh - 7; };
        check(std::any_of(dark.begin(), dark.end(), in_way) && std::none_of(rest.begin(), rest.end(), in_way), "and whoever goes in is seen before the dark in there" + way);
        check(!is_in_way(all, left + 33, left + 47, before - 8), "one can go in" + way);
        check(props.is_below_roof(left + 40, kTop + 10 * kTile) && !props.is_below_roof(left + 40, before - 1) && !props.is_below_roof(-1e5, 0), "and has no sun below its mat" + way);
        const Extent mat = extent_of([&] {
            std::vector<Corner> high;
            std::copy_if(all.begin(), all.end(), std::back_inserter(high), [&](const Corner& corner) { return corner.z > kLowerFloor + Hut::kHigh + 1; });
            return high;
        }());
        check(mat.left > left - 1 && mat.right < left + 81, "its mat ends with it" + way + told(mat));
    }
    const Props props = room.look();
    check(props.is_dark(left + 40, kTop + 11 * kTile + 1) && !props.is_dark(left + 8, kTop + 10 * kTile) && !props.is_dark(-1e5, 0), "where its way in is dark there is no door");
}

// The barrel between the hearth and the crate has a tap. An ordinary cellar barrel does not.
void test_pub() {
    Room room(true);
    room.put_all(Props::kUpper, 6, 8, 2, 3, 76, 90);
    room.put_all(Props::kUpper, 8, 9, 2, 2, 48, 91);
    room.put_all(Props::kUpper, 10, 6, 6, 5, 62, 80);
    room.put_all(Props::kUpper, 18, 8, 2, 3, 76, 90);
    room.put_all(Props::kUpper, 4, 17, 6, 3, 80, 76);
    room.put_all(Props::kUpper, 10, 17, 3, 3, 27, 89);
    room.put_all(Props::kUpper, 18, 17, 6, 3, 80, 76);
    for (const bool fine : {false, true}) {
        // What is in a pan depends on who lives there (view/meals.h). Here it is the pub, and then nobody whom one knows.
        for (const int number : {19, 0}) {
            Props props = room.look();
            props.home.floor = 6;
            props.home.room = number;
            PropBuilder builder(props, fine);
            while (builder.step()) {}
            builder.finish();
            const auto all = bodies(props, Props::kOnUpper);
            const auto tapped = [&](int column) {
                return std::any_of(all.begin(), all.end(), [&](const Corner& c) {
                    return std::fabs(c.x - kLeft - (column + 1) * kTile) < 2 && c.y > kTop + 11 * kTile + 1 && c.y < kTop + 12 * kTile && c.z > 11;
                });
            };
            check(tapped(6), "the tap reaches over a mug in front of the keg");
            check(!tapped(18), "the other barrel stays shut");
            const auto stew = [&](int column) {
                return std::any_of(all.begin(), all.end(), [&](const Corner& c) {
                    return std::fabs(c.x - kLeft - (column + 3) * kTile) < 5 && c.y > kTop + 17 * kTile && c.z > 17 &&
                        static_cast<int>((c.u - Props::kOnCanvas) / PaintBox::kField) == PaintBox::kScarlet;
                });
            };
            check(stew(4) == (number == 19), number ? "the iron pan of the pub has red stew under its rim" : "no other kitchen has that");
        }
    }
}

// A stool has one cut that turns on the seat. A crate keeps its six
// boards while the wood darkens and the shopkeeper changes the contents.
void test_furniture_seeds() {
    const auto draw = [](int column, int row, int seed, bool fine) {
        std::vector<Corner> made;
        Modeller to(space_on_floor(96, 64, 0, 0, 0), fine, made);
        if (const auto* body = find_village_body(column, row)) body->model(to, seed);
        return made;
    };
    const auto same_point = [](const Corner& a, const Corner& b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
    for (bool fine : {true, false}) {
        const auto first = draw(50, 88, 1, fine), other = draw(50, 88, 4, fine);
        const auto ends = std::mismatch(first.begin(), first.end(), other.begin(), other.end(), same_point);
        check(!first.empty() && first.size() == other.size() &&
              (fine ? ends.first != first.end() && ends.first->z > 8.3 : ends.first == first.end()), "only the split on the seat turns");
    }
    const auto plain = draw(48, 91, 1, false), shaded = draw(48, 91, 4, false);
    check(std::equal(plain.begin(), plain.end(), shaded.begin(), shaded.end(), same_point) &&
          !std::equal(plain.begin(), plain.end(), shaded.begin(), shaded.end(), [](const Corner& a, const Corner& b) { return a.colour == b.colour; }),
          "the slats vary in colour without changing shape");
    const auto straw = draw(48, 91, 0, true), bottles = draw(48, 91, 1, true), fruit = draw(48, 91, 4, true);
    check(!straw.empty() && straw.size() != bottles.size() && bottles.size() != fruit.size() && straw.size() != fruit.size(), "the crate can still hold three different loads");
    // A room may pull just one drawer forward a pixel. Its handle
    // should travel with it while the frame and cornice stay put.
    for (bool fine : {true, false}) {
        const auto closed = draw(69, 85, 0, fine), open = draw(69, 85, 1, fine);
        const auto* drawer = ModelFiles::get(ModelFiles::kDrawers).part("drawer 4", fine);
        size_t moved = 0, expected = 0;
        if (drawer) {
            for (const auto& face : drawer->faces) if (face.surface[AllAround::is_on() ? 1 : 0] >= 0) expected += 4;
        }
        const bool right = std::equal(closed.begin(), closed.end(), open.begin(), open.end(), [&](const Corner& a, const Corner& b) {
            if (same_point(a, b)) return true;
            ++moved;
            return a.x == b.x && a.z == b.z && std::abs(b.y - a.y - 1) < .00002;
        });
        check(right && moved && moved == expected, "only the bottom drawer stands out");
    }
    // Three complete arrangements per shelf, barrel or piece cut from a trunk.
    for (const auto& place : {std::pair{74, 81}, {58, 85}, {62, 80}, {68, 81}, {74, 90}, {76, 90}, {78, 90}, {50, 86}, {66, 76}, {69, 76}}) {
        for (bool fine : {true, false}) {
            const auto piece = [&](int seed) { return draw(place.first, place.second, seed, fine); };
            const auto first = piece(6), second = piece(1234), third = piece(5);
            const auto same = [&](const auto& a, const auto& b) { return std::equal(a.begin(), a.end(), b.begin(), b.end(), same_point); };
            check(!first.empty() && same(first, piece(3)), "the first arrangement repeats after three");
            check(!same(first, second) && !same(second, third) && !same(third, first), "three arrangements of the same piece");
        }
    }
}

// A room chooses one complete set in either camera and at either
// quality. Changing detail must not put a second quilt on top.
void test_bedding() {
    const bool saved = AllAround::is_on();
    for (const int column : {50, 54, 58}) {
        const auto* bed = find_bed(column, 80);
        check(bed != nullptr, "a bed belongs to this tile");
        if (!bed) continue;
        for (const bool around : {true, false}) {
            AllAround::set(around);
            for (const bool fine : {true, false}) {
                const auto draw = [&](int seed) {
                    std::vector<Corner> made;
                    Modeller to(space_on_floor(96, 64, 0, 0, 0), fine, made);
                    bed->model(to, seed);
                    return made;
                };
                const auto first = draw(0), second = draw(1), third = draw(3);
                const auto same_point = [](const Corner& a, const Corner& b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
                const auto same = [&](const auto& a, const auto& b) { return std::equal(a.begin(), a.end(), b.begin(), b.end(), same_point); };
                check(!first.empty() && same(first, draw(0)), "the same room keeps its bedding");
                check(!same(first, second) && !same(second, third) && !same(first, third), "three sets of bedding");
                const auto name = column == 50 ? ModelFiles::kBlueBed : column == 54 ? ModelFiles::kOpenBed : ModelFiles::kLowBed;
                std::vector<Corner> preview;
                Modeller to(space_on_floor(96, 64, 0, 0, 0), fine, preview);
                ModelFiles::put(to, name);
                check(same(first, preview), "the workshop shows the first set alone");
                // A fold can hide another fold from above. Only the complete meshes have the same size.
                if (around) check(first.size() == second.size() && second.size() == third.size(), "one quilt from behind");
            }
        }
    }
    AllAround::set(saved);
}

void test_bodies() {
    int found = 0;
    for (const Piece& piece : kPieceTable) {
        const VillageBody* const body = find_village_body(piece.left, piece.top);
        if (!body) continue;
        found++;
        const std::string name = "the piece at " + std::to_string(piece.left) + ", " + std::to_string(piece.top);
        const double wide = piece.width * kTile * (piece.doubled ? 2 : 1), deep = (piece.height + piece.under) * kTile;
        std::vector<Corner> seeds[2];
        for (const bool fine : {true, false}) {
            std::vector<Corner> corners;
            Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, corners);
            body->model(to, 7);
            check(!corners.empty() && corners.size() % 4 == 0, name + " has a body");
            check(std::all_of(corners.begin(), corners.end(), is_painted), name + " has colours of its own");
            const Extent size = extent_of(corners);
            // A rail goes on into the posts beside it, also to the south.
            const bool goes_on = piece.left == 29 && piece.top == 84;
            check(size.left > -4 && size.right < wide + 4 && size.back > -1 && size.front < deep + (goes_on ? 10 : 2.5), name + " stays at its place" + told(size));
            if (piece.left == 80 && piece.top == 90) {
                // In the smithy the wall reaches the back of the rack. Both hammers and the crossed blades must stand clear of it.
                for (double x : {12.5, 24.0, 35.5}) {
                    const auto in_front = [&](const Corner& c) { return std::fabs(c.x - x) < 3 && c.z > 5 && c.z < 20 && c.y > deep + 1; };
                    check(std::any_of(corners.begin(), corners.end(), in_front), "the smith's tools stand out from the rack at " + std::to_string(x));
                }
            }
            check(size.low > -1.5, name + " does not sink into the ground");
            // As the tilted camera sees it: no higher than the picture of the game, so that nothing disappears behind it.
            double highest = 1e6;
            for (const Corner& corner : corners) highest = std::min(highest, corner.y * 0.829 - corner.z * 0.559);
            const bool is_below_lintel = piece.left == 30 && piece.top == 89;
            check(highest > -deep * 0.171 - 6 || is_below_lintel, name + " is as high as its picture");
            seeds[fine] = corners;
        }
        check(seeds[true].size() > seeds[false].size(), name + " has fewer faces for the lighter qualities");
        check(body->wide <= wide && body->x + body->wide / 2 <= wide + 4, name + " darkens the ground below itself");
    }
    check_same(found, 60, "pieces with a body of the village");
}

// Nobody gets over the bones in the desert: the game stops him 16 pixels wide in their middle, over the whole of their picture. Over the small ones
// beside them he walks.
void test_bones() {
    const VillageBody* const body = find_village_body(42, 82);
    check(body && body->around, "there are large bones and small ones");
    if (!body || !body->around) return;
    for (const bool fine : {true, false}) {
        const std::string way = fine ? "" : ", also with fewer faces";
        std::vector<Corner> bones, small, ribs;
        Modeller large(space_on_floor(0, 0, 0, 0, 0), fine, bones), beside(space_on_floor(0, 0, 0, 0, 0), fine, small);
        body->model(large, 7);
        body->around(beside, 7);
        std::copy_if(bones.begin(), bones.end(), std::back_inserter(ribs), [](const Corner& corner) { return corner.y < 14; });
        const Extent all = extent_of(bones), chest = extent_of(ribs), low = extent_of(small);
        check(is_near(chest.left, 8, 3) && is_near(chest.right, 24, 3) && is_near(all.back, 0, 3) && is_near(all.front, 32, 3), "the large ones begin where he stops" + way + told(all));
        check(all.high > 6, "and are high enough for that" + way);
        check(low.high < 2.5 && std::none_of(small.begin(), small.end(), [](const Corner& corner) { return corner.x > 9 && corner.x < 23; }), "the small ones lie beside them" + way + told(low));
    }
}

// Only the bird turns, and its wheel around the axle. The blade that is furthest away comes first, and the hub before the one that is nearest.
void test_weathercock() {
    for (const bool fine : {true, false}) {
        std::vector<Corner> corners;
        Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, corners);
        find_village_body(40, 86)->model(to, 7);
        const Vector hub = Weathercock::kPole + Weathercock::hub(), axle = Weathercock::axle(), viewer{0, 0.559, 0.829};
        int parts[3] = {};
        double low = 1e6, widest = 0;
        std::vector<double> nearer;
        for (size_t at = 0; at + 4 <= corners.size(); at += 4) {
            const int part = static_cast<int>(corners[at].v / static_cast<float>(Modeller::kPlain)) - 1;
            check(part >= 0 && part <= Weathercock::kWheel, "every part of it is known");
            parts[std::clamp(part, 0, 2)]++;
            const Vector from = Vector{corners[at].x, corners[at].y, corners[at].z} - hub;
            if (part == Weathercock::kBird) low = std::min(low, static_cast<double>(corners[at].z));
            if (part == Weathercock::kWheel) {
                widest = std::max(widest, length(from - axle * dot(from, axle)));
                nearer.push_back(dot((from + cross(axle, from)) * std::sqrt(0.5), viewer));  // when all blades are in the middle of their quarters
            }
        }
        check(parts[0] > 50 && parts[1] > 300 && parts[2] > 20, "it has a pedestal, a bird and a wheel");
        check(low > Weathercock::kPole.z - 1.5, "only what is above its pole turns");
        check(widest > 5.5 && widest < 7, "the wheel is as large as it is drawn");
        const size_t blade = nearer.size() / 4;
        const auto middle = [&](size_t from) { return std::accumulate(nearer.begin() + static_cast<std::ptrdiff_t>(from), nearer.begin() + static_cast<std::ptrdiff_t>(from + blade), 0.0) / static_cast<double>(blade); };
        check(nearer.size() % 4 == 0 && middle(0) < middle(blade) - 1 && middle(0) < middle(2 * blade) - 1 && middle(3 * blade) > middle(blade) + 1 && middle(3 * blade) > middle(2 * blade) + 1,
              "its blades come from the back to the front");
    }
}

double top_of(const VillageBody& body, double x, double y) {
    std::vector<Corner> corners;
    Modeller to(space_on_floor(0, 0, 0, 0, 0), true, corners);
    body.model(to, 7);
    // The highest level face over that place
    double highest = -1;
    for (size_t at = 0; at + 4 <= corners.size(); at += 4) {
        const Extent face = extent_of({corners[at], corners[at + 1], corners[at + 2], corners[at + 3]});
        if (face.left <= x && face.right >= x && face.back <= y && face.front >= y && face.high - face.low < 0.8) highest = std::max(highest, face.high);
    }
    return highest;
}

// What lies on a table lies at the height that its piece has. So its body has to be as high.
void test_tables() {
    struct Table {
        int column, row;
        double x, y;  // a place on it where nothing stands
    };
    for (const Table& table : {Table{54, 76, 16, 12}, Table{58, 76, 22, 8}, Table{62, 76, 16, 16}, Table{66, 76, 12, 14}, Table{50, 86, 8, 8}, Table{120, 58, 16, 14}}) {
        const Piece* const piece = std::find_if(std::begin(kPieceTable), std::end(kPieceTable), [&](const Piece& one) { return one.left == table.column && one.top == table.row; });
        const VillageBody* const body = find_village_body(table.column, table.row);
        const std::string name = "the table at " + std::to_string(table.column) + ", " + std::to_string(table.row);
        check(body && piece != std::end(kPieceTable), name + " is there");
        if (!body || piece == std::end(kPieceTable)) continue;
        const SolidSpot spot = find_solid(piece->parts, piece->count_parts(), piece->height * kTile, table.x, table.y);
        const double y = piece->height * kTile - spot.north, high = top_of(*body, table.x, y);
        check(spot.kind == SolidSpot::kSolid && is_near(high, spot.rise, 1), name + " is as high as what lies on it: " + std::to_string(high) + " and " + std::to_string(spot.rise));
    }
}

void test_things_on_tables() {
    for (const Upon& upon : kUponTable) {
        if (upon.top >= 20 && upon.top < 28) continue;  // those of the prison and of the catacombs (view_models.cpp)
        const std::string name = "the thing at " + std::to_string(upon.left) + ", " + std::to_string(upon.top);
        const VillageBody* const body = find_table_thing(upon.left, upon.top);
        check(body != nullptr, name + " has a body");
        if (!body) continue;
        for (const bool fine : {true, false}) {
            std::vector<Corner> corners;
            Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, corners);
            body->model(to, 7);
            const Extent size = extent_of(corners);
            check(std::all_of(corners.begin(), corners.end(), is_painted), name + " has colours of its own");
            // Who looks down at a bottle sees it shorter than it is. So what counts is how far up the picture it reaches.
            double reach = 0;
            for (const Corner& corner : corners) reach = std::max(reach, corner.z * TiltedCamera::kSine - corner.y * TiltedCamera::kCosine);
            check(size.left > -2 && size.right < upon.width * kTile + 3 && reach < 16 && size.front < 3 && size.low > -0.5, name + " is as large as its picture" + told(size));
        }
    }
}

// The level has some of them as in a mirror.
void test_mirrored_pieces() {
    Room room(true);
    constexpr int kSide = 4;
    for (int at = 0; at < kSide * kSide; at++) {
        room.put(Props::kUpper, 6 + at % kSide, 6 + at / kSide, 116 + at % kSide, 58 + at / kSide);
        room.put(Props::kUpper, 23 - at % kSide, 6 + at / kSide, 116 + at % kSide, 58 + at / kSide, true);
    }
    const Props props = room.build();
    int whole = 0, turned = 0;
    for (const PropCell& cell : props.cells) whole += cell.whole, turned += cell.whole && cell.prop.mirrored;
    check(whole == 32 && turned == 16, "one that is mirrored is as whole");
    const std::vector<Corner> all = bodies(props, Props::kOnUpper);
    double extent[2] = {0, 0};
    for (const Corner& corner : all) {
        const bool other = corner.x > kLeft + 15 * kTile;
        extent[other] = std::max(extent[other], std::fabs(corner.x - kLeft - 15 * kTile));
    }
    check(!all.empty() && is_near(extent[0], extent[1], 0.01), "and has the same form the other way round");
    Spot left, right;
    const double y = kTop + 6 * kTile + 20;
    check(props.find_spot(kLeft + 6 * kTile + 3, y, false, left) && props.find_spot(kLeft + 24 * kTile - 3, y, false, right) && left.z == right.z && left.z > 0, "what lies on one is as high");
}

// A till that the level has mirrored, on a counter.
void test_mirrored_things() {
    for (const bool mirrored : {false, true}) {
        Room room(true);
        for (int at = 0; at < 4 * 4; at++) room.put(Props::kUpper, 8 + at % 4, 8 + at / 4, 120 + at % 4, 58 + at / 4);
        for (int at = 0; at < 4; at++) {
            const int tile = (86 + at / 2) * Sheet::kColumns + 52 + at % 2, column = 9 + (mirrored ? 1 - at % 2 : at % 2);
            room.at(Props::kUpper, column, 8 + at / 2).upon = static_cast<uint16_t>(tile | (mirrored ? PropCell::kMirrored : 0));
        }
        const Props props = room.build();
        const Extent size = extent_of(bodies(props, Props::kOnUpper));
        check(size.high > 17 && size.high < 26, "a till stands on its table" + told(size));
    }
}

// Three rooms of the level where furniture stands close together.
void test_crowded_rooms() {
    constexpr int kOverCounter = 7;  // the tile layer that has the pieces
    {
        // A fireplace before a counter, whose tiles are below the upper half of its picture
        Room room(true);
        for (int at = 0; at < 4 * 4; at++) {
            const int column = 8 + at % 4, row = 8 + at / 4;
            if (at >= 8) {
                room.put(Props::kUpper, column, row, 72 + at % 4, 76 + at / 4);
                continue;
            }
            room.put(Props::kUpper, column, row, 83, 81 + at / 4);
            room.at(Props::kUpper, column, row).decor = static_cast<uint16_t>((76 + at / 4) * Sheet::kColumns + 72 + at % 4);
            room.at(Props::kUpper, column, row).over = kOverCounter + 1;
        }
        const Props props = room.build();
        const int taken = static_cast<int>(std::count_if(props.cells.begin(), props.cells.end(), [](const PropCell& cell) { return cell.shows_hung(kOverCounter); }));
        check(props.fires.size() == 1 && taken == 8, "a fireplace that stands before a counter is whole, and its picture does not lie on that");
    }
    {
        // A bookcase that has all of its tiles over the player but those of its foot
        Room room(true);
        room.put_all(Props::kOver, 8, 8, 6, 3, 74, 81);
        room.put_all(Props::kUpper, 8, 11, 6, 1, 74, 84);
        const Extent size = extent_of(bodies(room.build(), Props::kOnUpper));
        check(size.low > -0.1 && size.high > 30, "a bookcase stands on the floor that has its foot" + told(size));
    }
    {
        // A plate that has the place of four tiles of its table
        Room room(true);
        room.put_all(Props::kUpper, 8, 8, 4, 4, 54, 76);
        for (int at = 0; at < 4; at++) {
            PropCell& cell = room.at(Props::kUpper, 9 + at % 2, 8 + at / 2);
            cell = {};
            cell.cover = true;
            cell.upon = static_cast<uint16_t>((90 + at / 2) * Sheet::kColumns + 50 + at % 2);
        }
        std::vector<Corner> all = bodies(room.build(), Props::kOnUpper);
        const double table = extent_of(all).high;
        double plate = -1;
        for (const Corner& corner : all) {
            if (is_shade(corner)) plate = std::max<double>(plate, corner.z);
        }
        check(plate > 10 && table > plate && table < plate + 6, "and a dish of stew stands on it all the same: " + std::to_string(plate) + " and " + std::to_string(table));
    }
}

// Everybody in the village goes to bed at another time (view/hours.h).
void test_sleep() {
    House house;
    house.windows = {10, 26, 70, 86};
    std::vector<double> all;
    for (int seed = 0; seed < 40; seed++) {
        house.seed = seed;
        for (size_t i = 0; i < house.windows.size(); i++) all.push_back(house.sleeps(i));
        const std::vector<double> four(all.end() - 4, all.end());
        for (size_t i = 1; i < 4; i++) check(std::fabs(four[i] - four[i - 1]) > 0.2, "no two beside each other do it together");
    }
    std::sort(all.begin(), all.end());
    check(all.front() >= 0 && all.back() < 1 && all[80] > 0.4 && all[80] < 0.6, "and they are spread over the whole evening");
    house.open = true;
    bool lit = true;
    for (size_t i = 0; i < house.windows.size(); i++) lit = lit && light_behind_window(hour_at(26), static_cast<float>(house.sleeps(i))) == 1;
    check(lit, "in a shop all lamps burn the whole night");
    house.cover = House::Cover::kLeaves;
    check(house.sleeps(0) == 0, "the witch is always awake");
    // Windows side by side never have the same lamp behind them, or they would breathe together. Nor have the lanterns beside the door, which burn the whole night.
    int together = 0, alike = 0, early = 0;
    for (int seed = 0; seed < 400; seed++) {
        House other;
        other.windows = house.windows, other.seed = seed, other.open = seed % 4 == 0, other.cover = seed % 5 == 0 ? House::Cover::kLeaves : House::Cover::kBlue;
        for (size_t i = 1; i < 4; i++) together += Burning::home_of(other.sleeps(i)) == Burning::home_of(other.sleeps(i - 1));
        const int first = Burning::home_of(other.lantern(0)), second = Burning::home_of(other.lantern(1));
        for (size_t i = 0; i < other.windows.size(); i++) alike += Burning::home_of(other.sleeps(i)) == first || Burning::home_of(other.sleeps(i)) == second;
        alike += first == second;
        early += other.lantern(0) >= 0.4 || other.lantern(1) >= 0.4;  // so many are always awake (hours.cpp)
    }
    check_same(together, 0, "neighbours whose lamps breathe together");
    check_same(alike, 0, "lanterns at a door that breathe as a window does");
    check_same(early, 0, "lanterns at a door that go out in the night");
    // A shader finds that by the place in the field of a colour (view/hour_shaders.h). By day nobody sees where in it that is.
    const Modeller::Paint paint = painted(PaintBox::Colour{3}, Matter::kGlass), pane = of_window(paint, 0.37), shine = of_window(paint, House::kNobody, true);
    const auto field = [](double at) { return std::floor(at / PaintBox::kField); };
    check(field(pane.column) == field(paint.column) && field(pane.row) == field(paint.row) && field(shine.column) == field(paint.column) && field(shine.row) == field(paint.row), "it keeps its colour");
    check(is_near(std::fmod(pane.column, PaintBox::kField) - 1.5, 0.37, 0.001) && std::floor(pane.row - Atlas::kPaints) == 1 && std::floor(shine.row - Atlas::kPaints) == 0, "and carries when it sleeps");
    // And so it does by which lamp, as the shader finds it (lit_there)
    int others = 0;
    for (int i = 0; i <= 500; i++) {
        const double sleeps = i * 0.0041;
        const float at = static_cast<float>(of_window(paint, sleeps).column), part = std::fmod(at, 4.0f) - 1.5f;
        others += static_cast<int>(std::fmod(std::floor(part * 16), 8.0f)) != Burning::home_of(sleeps);
    }
    check_same(others, 0, "panes that breathe as another lamp than the one that lights the ground before them");
    for (int home = 0; home < Burning::kHomes; home++) check(Burning::home_of(Burning::last_with(home)) == home, "one can ask for any of them");
}

// Fires that light a room burn where one sees them.
void test_fires() {
    int found = 0;
    for (const Piece& piece : kPieceTable) {
        const Hearth* const hearth = find_hearth(piece.left, piece.top);
        if (!hearth) continue;
        found++;
        Room room(true);
        room.put_all(Props::kUpper, 8, 8, piece.width, piece.height, piece.left, piece.top);
        const Props props = room.build();
        check_same(static_cast<int>(props.fires.size()), 1, "fires in one stove");
        if (props.fires.size() != 1) continue;
        const Props::Fire& fire = props.fires[0];
        const double left = kLeft + 8 * kTile, top = kTop + 8 * kTile, foot = top + piece.height * kTile;
        check(fire.x > left && fire.x < left + piece.width * kTile && fire.y > top && fire.y < foot + 4 && fire.z > 0 && fire.order == foot && fire.kind < RoomFire::kKinds, "and it burns there");
    }
    check(find_hearth(80, 76) == nullptr, "the cast iron pan stands on a cold range");
    check_same(found, 4, "kinds of furniture with a fire");
}

// A merchant's rug is light up to its corners, from something that nobody takes for a lamp.
void test_stalls() {
    CellGrid grid;
    grid.width = grid.height = 40;
    grid.cells.assign(static_cast<size_t>(grid.width * grid.height), 0);
    for (int at = 0; at < grid.width * grid.height / 2; at++) grid.cells[static_cast<size_t>(at)] = kCellCover;
    const std::vector<Rectangle> rugs = {{40, 48, 104, 112}, {64, 200, 224, 264}, {400, 48, 464, 112}};
    std::vector<RoomFire> lights;
    light_stalls(rugs, grid, lights);
    check(lights.size() == 3 && !lights[0].lower && lights[1].lower && lights[2].lower && lights[1].z == kLowerFloor, "a rug has one light on its own floor, a wide one two, and one in another room none");
    for (size_t i = 0; i < 2 && lights.size() == 3; i++) {
        const Rectangle& rug = rugs[i];
        for (const float x : {rug.left, (rug.left + rug.right) / 2, rug.right}) {
            for (const float y : {rug.top, rug.bottom}) {
                float much = 0;
                for (const RoomFire& light : lights) {
                    const Lamp lamp = light.lamp();
                    if (light.lower == lights[i].lower) much += lamp.arrive(x, y, static_cast<float>(light.z)).part * lamp.colour.green;
                }
                check(much > 0.10f && much < 0.40f, "it reaches the edge of the rug, and is weaker than any lamp: " + std::to_string(much));
            }
        }
        check(lights[i].shape().half == 0 && lights[i].lamp().halo == 0, "and there is nothing to see of it");
    }
}

// Whether something of it is seen there from the front
bool is_covered(const std::vector<Corner>& faces, double x, double high) {
    for (size_t i = 0; i + 3 < faces.size(); i += 4) {
        const auto side = [&](size_t a, size_t b) {
            const Corner &one = faces[i + a], &other = faces[i + b];
            return (static_cast<double>(other.x) - static_cast<double>(one.x)) * (high - static_cast<double>(one.z)) - (static_cast<double>(other.z) - static_cast<double>(one.z)) * (x - static_cast<double>(one.x));
        };
        const auto within = [](double a, double b, double c) { return (a > 0 && b > 0 && c > 0) || (a < 0 && b < 0 && c < 0); };
        if (within(side(0, 1), side(1, 2), side(2, 0)) || within(side(1, 2), side(2, 3), side(3, 1))) return true;
    }
    return false;
}

// Nowhere does one see through the boards, and where the heart is only what lies behind them.
void check_leaf(const std::vector<Corner>& faces, double scale = 1) {
    const auto covered = [&](const std::vector<Corner>& part, double x, double high) { return is_covered(part, 8 + (x - 8) * scale, high * scale); };
    std::vector<Corner> boards;
    for (size_t i = 0; i + 3 < faces.size(); i += 4) {
        const auto from = faces.begin() + static_cast<std::ptrdiff_t>(i);
        if (std::any_of(from, from + 4, [scale](const Corner& corner) { return corner.y > (scale == 1 ? -3 : -4.1); })) boards.insert(boards.end(), from, from + 4);
    }
    int open = 0;
    for (double x = 1.03; x < 15; x += 0.41) {
        for (double high = 0.61; high < 14.2; high += 0.37) open += !covered(faces, x, high);
    }
    check_same(open, 0, "places where one sees through the leaf");
    check(covered(faces, 7.9, 12.5) && !covered(boards, 7.9, 12.5) && !covered(boards, 6.1, 13.4), "the heart goes through all of its boards");
    check(covered(boards, 8.1, 7) && covered(boards, 8.1, 16.5) && covered(boards, 3.1, 13.4), "and there are boards all around it");
}

// They have the size of the game's pictures.
void test_things() {
    for (const bool fine : {true, false}) {
        for (int frame = 0; frame < kStoreSigns; frame++) {
            const std::string name = "sign " + std::to_string(frame);
            ShapeFaces sign;
            add_village_thing(ThingShape::kStoreSign, frame, fine, sign);
            const Extent size = extent_of(sign.seen);
            check(std::all_of(sign.seen.begin(), sign.seen.end(), [](const Corner& corner) { return is_painted(corner) || is_shade(corner); }), name + " has colours of its own");
            check(size.left > -1 && size.right < 33 && size.right - size.left > 27, name + " is as wide as its picture");
            // The slope of the roof below it, whose foot is at 0
            check(size.front < 3 && size.back > -26 && size.high < 32, name + " leans on the slope of a roof");
        }
        AllAround::set(true);
        ShapeFaces smith;
        add_village_thing(ThingShape::kStoreSign, 1, fine, smith);
        AllAround::set(false);
        // Only the two iron posts disappear behind the beam.
        check(std::all_of(smith.seen.begin(), smith.seen.end(), [](const Corner& at) {
            return (at.colour >> 24 & 31) == Matter::kIron || at.z > 3.5;
        }), "the whole carving of the sword and shield stands above the beam");
        for (int frame = 0; frame < kHouseDoors; frame++) {
            ShapeFaces door;
            add_village_thing(ThingShape::kHouseDoor, frame, fine, door);
            const Extent size = extent_of(door.seen);
            check(size.left > -0.1 && size.right < 16.1 && size.low > -0.1 && size.high < 22.5 && size.front < 0 && size.back > -6, "a door fits into its opening" + told(size));
            if (frame == 0) check_leaf(door.seen);
            ShapeFaces evening;
            add_village_thing(ThingShape::kHouseDoor, frame, fine, evening, true);
            const auto heart = [](const ShapeFaces& leaf, bool lit) {
                const auto light = painted(lit ? PaintBox::kDimGlow : PaintBox::kSootyStone, Matter::kFire);
                return std::any_of(leaf.seen.begin(), leaf.seen.end(), [&](const Corner& corner) {
                    return is_near(corner.u, light.column) && (corner.colour >> 24 & 31) == Matter::kFire && ((corner.colour >> 16 & 255) != 0) == lit && corner.z > 7;
                });
            };
            check(heart(door, false) && heart(evening, true), "warm light behind the heart by day and a lamp in the evening");

            AllAround::set(true);
            ShapeFaces large, open;
            add_village_thing(ThingShape::kHouseDoor, frame, fine, large, false, HouseDoor::size());
            add_village_thing(ThingShape::kHouseDoor, kHouseDoors, fine, open, false, HouseDoor::size());
            AllAround::set(false);
            check(open.seen.empty(), "the leaf is gone when the door opens");
            const Extent lane = extent_of(large.seen);
            const double half = (frame == 0 ? 7.4 : 8) * 1.5;  // the hinges of the jeweller go beyond the rim
            check(is_near(lane.left, 8 - half) && is_near(lane.right, 8 + half) && is_near(lane.high, (frame == 0 ? 19 : 19.15) * 1.5), "the same door half as large again in both directions" + told(lane));
            if (frame == 0) check_leaf(large.seen, 1.5);
        }
    }
}

void test_fences() {
    Room room;
    for (int column = 8; column < 12; column++) {
        room.put(Props::kOver, column, 6, 18, 76);
        for (const int row : {7, 8}) room.put(row < 8 ? Props::kOver : Props::kLower, column, row, 18, 77);
        room.put(Props::kLower, column, 9, 18, 78);
    }
    const Props props = room.build();
    int whole = 0;
    for (const PropCell& cell : props.cells) whole += cell.whole;
    check_same(whole, 16, "tiles of four stakes");
    const std::vector<Corner> stakes = bodies(props, Props::kOnLower);
    const Extent size = extent_of(stakes);
    std::vector<Corner> feet;
    std::copy_if(stakes.begin(), stakes.end(), std::back_inserter(feet), [&](const Corner& corner) { return corner.z < static_cast<float>(size.low + 8); });
    check(size.left > kLeft + 62 && size.right < kLeft + 98 && extent_of(feet).front < kTop + 80.5, "stakes stand side by side, each with its foot on its tile");
    check(size.front < kTop + 82.5, "and where a branch was cut off they reach a little over it");
    check(size.high > kLowerFloor + 40, "and are higher than a man");
    // A long run, a corner, and another fence across a gap in the same row
    Room yard;
    for (int x = 6; x <= 22; x++) {
        if (x % 2) yard.put(Props::kLower, x, 6, 27, 84);
        else yard.put_all(Props::kLower, x, 6, 1, 2, x == 6 ? 29 : 26, 84);
    }
    for (int y = 8; y <= 12; y += 2) yard.put_all(Props::kLower, 6, y, 1, 2, y == 12 ? 26 : 29, 84);
    yard.put_all(Props::kLower, 25, 6, 1, 2, 26, 84);
    AllAround::set(true);
    const Props runs = yard.build();
    AllAround::set(false);
    check_same(static_cast<int>(runs.wholes.size()), 3, "the two runs of a fence and the post beyond it");
    for (const Props::Whole& run : runs.wholes) {
        const double wide = run.place.right - run.place.left, deep = run.place.bottom - run.place.top;
        check((wide > 120 && wide < 136 && deep < 10) || (wide < 10 && deep > 44 && deep < 52) || (wide < 10 && deep < 10), "the fence never takes in the yard");
    }
    // Of the hind one of two posts the level has only the upper tile.
    Room posts;
    posts.put(Props::kLower, 10, 6, 26, 84);
    posts.put_all(Props::kLower, 10, 7, 1, 2, 26, 84);
    const Extent both = extent_of(bodies(posts.build(), Props::kOnLower));
    check(both.back < kTop + 57 && both.back > kTop + 54 && both.front > kTop + 69 && both.front < kTop + 72 && is_near(both.low, kLowerFloor, 0.1), "a post stands whole behind another" + told(both));
}

// Past the edges of a room one sees its own scenery once more, but not where another room of the village lies: that has its own there.
void test_edges() {
    constexpr int kWide = 4, kRow = 10;  // of a bush, in tiles
    constexpr double kRight = kLeft + kColumns * kTile, kOver = 8;  // no bush hangs so far over its tiles
    Room room;
    for (const int column : {0, kColumns - kWide}) room.put_all(Props::kLower, column, kRow, kWide, kWide, 34, 82);
    for (const bool fine : {true, false}) {
        for (const auto& [left, right] : {std::pair{false, false}, {true, false}, {false, true}, {true, true}}) {
            Props props = room.look();
            props.adjoins[0] = left, props.adjoins[1] = right;
            PropBuilder builder(props, fine);
            while (builder.step()) {}
            builder.finish();
            const Extent size = extent_of(props.corners);
            check((size.left > kLeft - kOver) == left && (size.right < kRight + kOver) == right, "a room shows nothing of its own in another one that adjoins" + told(size));
        }
    }
}

// In the lighter qualities a gap between two boards would be thinner than a pixel, and come and go with every step. So there is none.
void check_joints(const std::vector<Corner>& lying, const Rectangle& place, bool along) {
    constexpr double kStep = 0.05, kEdge = 1.5;
    const double x = (place.left + place.right) / 2, y = (place.top + place.bottom) / 2;
    int open = 0;
    for (double at = (along ? place.top : place.left) + kEdge; at < (along ? place.bottom : place.right) - kEdge; at += kStep) {
        const Vector here = along ? Vector{x, at, 0} : Vector{at, y, 0};
        bool is_covered = false;
        for (size_t i = 0; i + 3 < lying.size() && !is_covered; i += 4) {
            const Extent face = extent_of({lying.begin() + static_cast<std::ptrdiff_t>(i), lying.begin() + static_cast<std::ptrdiff_t>(i + 4)});
            is_covered = face.left <= here.x && face.right >= here.x && face.back <= here.y && face.front >= here.y && face.high > kLowerFloor + 0.6;
        }
        open += !is_covered;
    }
    check_same(open, 0, "places where one sees between its boards");
}

// One goes from west to east, and the other from north to south and on into the next room.
void test_drain() {
    AllAround::set(true);
    for (const bool fine : {true, false}) {
        std::vector<Corner> stone;
        Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, stone);
        find_village_body(48, 89)->model(to, 7);
        bool open = true;
        int over = 0;
        for (size_t i = 0; i + 3 < stone.size(); i += 4) {
            const Extent one = extent_of({stone[i], stone[i + 1], stone[i + 2], stone[i + 3]});
            if (one.left >= 9 || one.right <= 7) continue;
            if (one.low < 5.5) open = false;
            if (one.front - one.back > 7 && one.low > 6 && one.high < 8) over++;
        }
        check(open && over >= 2, "the arch has an open passage and stone overhead all the way through");
    }
    AllAround::set(false);
}

void test_bank() {
    Room room;
    room.put(Props::kLower, 10, 10, 113, 34);
    AllAround::set(true);
    for (const bool fine : {true, false}) {
        const auto stake = bodies(room.build(fine), Props::kOnLower);
        const double top = extent_of(stake).high;
        // A face on the end reaches the centre. The bark falls more than a pixel below it.
        std::vector<Corner> cut, bark;
        for (size_t i = 0; i + 3 < stake.size(); i += 4) {
            if (is_shade(stake[i])) continue;
            const auto first = stake.begin() + static_cast<std::ptrdiff_t>(i);
            const bool end = std::all_of(first, first + 4, [&](const Corner& c) { return c.z > top - 0.6; });
            for (auto c = first; c != first + 4; ++c) {
                if (c->z < top - 0.6 || c->z > top - 0.1) continue;
                (end ? cut : bark).push_back(*c);
            }
        }
        const auto joined = [](const std::vector<Corner>& a, const std::vector<Corner>& b) {
            return std::all_of(a.begin(), a.end(), [&](const Corner& at) {
                return std::any_of(b.begin(), b.end(), [&](const Corner& c) { return is_near(c.x, at.x) && is_near(c.y, at.y) && is_near(c.z, at.z); });
            });
        };
        check(cut.size() >= 9 && joined(bark, cut) && joined(cut, bark), "every point around the cut end joins the bark");
    }
    AllAround::set(false);
}

void test_bridges() {
    Room room;
    for (int i = 0; i < 12 * 8; i++) {
        const int column = i % 12, row = i / 12;
        room.put(Props::kLower, 4 + column, 4 + row, column == 0 ? 26 : column == 11 ? 29 : 27 + column % 2, 76 + (row < 2 ? row : row < 6 ? 2 : row - 3));
    }
    for (int i = 0; i < 8 * 10; i++) {
        const int column = i % 8, row = i / 8;
        room.put(Props::kLower, 20 + column, 22 + row, 30 + (column < 2 ? column : column < 6 ? 2 : column - 3), row == 0 ? 76 : 77 + row % 2);
    }
    const std::vector<Bridge> found = find_bridges(room.look(), Props::kLower);
    check_same(static_cast<int>(found.size()), 2, "bridges that are found");
    if (found.size() != 2) return;
    check(!found[0].along && found[0].begins && found[0].ends && found[0].columns == 12 && found[0].rows == 8, "one is whole");
    check(found[1].along && found[1].begins && !found[1].ends && found[1].rows == 10, "and the other goes on beyond the room");
    room.put(Props::kLower, 2, 20, 113, 36);
    room.put(Props::kLower, 1, 20, 113, 34);
    room.put(Props::kLower, 1, 21, 113, 35);
    for (const bool fine : {true, false}) {
        AllAround::set(true);
        const Props around = room.build(fine);
        const auto behind = bodies(around, Props::kOnLower);
        AllAround::set(false);
        // The boards stay when a rail goes that is in the way of the eye.
        int decks = 0, rails = 0;
        for (const Props::Whole& one : around.wholes) {
            const bool is_low = one.high < kLowerFloor + 4 && one.low < kLowerFloor - 7;
            if (one.is_deck) decks += is_low && std::max(one.place.right - one.place.left, one.place.bottom - one.place.top) > 78;
            else rails += one.high > kLowerFloor + 10;
        }
        check(decks == 2 && rails >= 4, "one walks on the boards of both, and each has its rails apart: " + std::to_string(decks) + " and " + std::to_string(rails));
        std::vector<Corner> across, along;
        for (const Corner& at : behind) {
            if (at.z < kLowerFloor - 7) (at.x < kLeft + 150 ? across : along).push_back(at);
        }
        const Extent ew = extent_of(across), ns = extent_of(along);
        check(ew.right - ew.left > 94 && ns.front - ns.back > 78, "the beams under both decks reach from bank to bank");
        const Props props = room.build(fine);
        const auto part = [&](double left, double right, double from = -1e6, double to = 1e6) {
            std::vector<Corner> some;
            for (const Corner& corner : bodies(props, Props::kOnLower, from, to)) {
                if (corner.x > kLeft + left && corner.x < kLeft + right) some.push_back(corner);
            }
            return some;
        };
        const Extent whole = extent_of(part(26, 132)), other = extent_of(part(156, 228)), bank = extent_of(part(0, 26));
        check(whole.left > kLeft + 31 && whole.right < kLeft + 129 && whole.back > kTop + 32 && whole.front < kTop + 97, "it has its place");
        check(other.left > kLeft + 159 && other.right < kLeft + 225 && other.back > kTop + 176, "and so has the other");
        check(extent_of(part(156, 228, 0, 176)).front > kTop + 240, "all of its boards lie behind whoever sets a foot on the first of them");
        for (const Extent& one : {whole, other}) check(one.high > kLowerFloor + 10 && one.high < kLowerFloor + 16, "its rails are lower than whoever walks there");
        check(bank.high > kLowerFloor + 3 && bank.high < kLowerFloor + 9 && bank.low < kLowerFloor - 4, "stakes of a bank go down into the water");
        int left_over = 0;
        for (const PropCell& cell : props.cells) left_over += cell.prop.shape == Prop::kBuilt && !cell.whole;
        check_same(left_over, 0, "tiles of them that nobody has built");
        Spot spot;
        check(!props.find_spot(kLeft + 80, kTop + 60, true, spot) && !props.find_spot(kLeft + 20, kTop + 164, true, spot), "whoever is there stands on the ground");
        // Shadows lie on their boards. These reach over all of the place that is said of them.
        check(props.boards.size() == 2, "and each has boards");
        for (const Props::Boards& boards : props.boards) {
            const Rectangle& place = boards.place;
            std::vector<Corner> lying;
            for (const Corner& corner : bodies(props, Props::kOnLower)) {
                if ((corner.colour >> 24 & kLies) && corner.x > place.left - 4 && corner.x < place.right + 4 && corner.y > place.top - 4 && corner.y < place.bottom + 4) lying.push_back(corner);
            }
            const Extent size = extent_of(lying);
            const auto lies_at = [](double edge, float said) { return std::fabs(edge - static_cast<double>(said)) < 2; };
            check(boards.lower && !lying.empty() && lies_at(size.left, place.left) && lies_at(size.right, place.right) && lies_at(size.back, place.top) && lies_at(size.front, place.bottom), "which lie where it says");
            if (!fine) check_joints(lying, place, &boards != &props.boards[0]);
        }
    }
}

// One that goes on in the room east of it, one that comes from the room west of it, and a long one from north to south
void test_bridges_between_rooms() {
    constexpr int kWide = 8, kDeep = 8, kLong = 20, kFirst = 26, kLast = 29;
    Room room;
    for (int i = 0; i < kWide * kDeep; i++) {
        const int column = i % kWide, row = i / kWide, down = 76 + (row < 2 ? row : row < 6 ? 2 : row - 4);
        room.put(Props::kLower, kColumns - kWide + column, 2 + row, column == 0 ? kFirst : 27 + column % 2, down);
        room.put(Props::kLower, column, 2 + row, column == kWide - 1 ? kLast : 27 + column % 2, down);
    }
    for (int i = 0; i < kWide * kLong; i++) {
        const int column = i % kWide, row = i / kWide;
        room.put(Props::kLower, 12 + column, 10 + row, 30 + (column < 2 ? column : column < 6 ? 2 : column - 3), row == 0 ? 76 : row == kLong - 1 ? 79 : 77 + row % 2);
    }
    for (const bool seen_beside : {false, true}) {
        Props props = room.look();
        props.seen_beside = seen_beside;
        PropBuilder builder(props);
        while (builder.step()) {}
        builder.finish();
        // Where the posts are that stand closest to an edge, from there
        const auto posts_at = [&](double edge) {
            constexpr double kNear = 9;
            std::vector<Corner> some;
            for (const Corner& corner : bodies(props, Props::kOnLower)) {
                if (corner.z > kLowerFloor + 11 && std::fabs(corner.x - edge) < kNear) some.push_back(corner);
            }
            const Extent all = extent_of(some);
            return some.empty() ? 100 : (all.left + all.right) / 2 - edge;
        };
        const double west = posts_at(kLeft + kColumns * kTile), east = posts_at(kLeft);
        if (seen_beside) check(is_near(west, 0, 0.6) && is_near(east, 100), "two rooms beside each other have one post on the edge between them");
        else check(is_near(west, -3, 0.6) && is_near(east, 3, 0.6), "each room has a post at the edge if one never sees both for long");
        // What stands where the northern end of the long one is said to be
        std::vector<Corner> first;
        for (const Corner& corner : bodies(props, Props::kOnLower, 9 * kTile, 9 * kTile + Props::kRow)) {
            if (corner.x > kLeft + 12 * kTile && corner.x < kLeft + 20 * kTile && corner.z > kLowerFloor + 0.6) first.push_back(corner);
        }
        const double reach = extent_of(first).front - kTop - 10 * kTile;
        check(!first.empty() && (seen_beside ? reach < 4 * kTile : reach > (kLong - 1) * kTile), "a long bridge is made of several bodies where the lens has to tell its ends apart");
        check(props.boards.size() == 3, "and still has one place where people walk");
    }
}

// Its picture is only one half. The other one is the same in a mirror.
void test_gate() {
    Room room;
    for (int i = 0; i < 18; i++) {
        room.put(Props::kOver, 10 + i % 6, 6 + i / 6, 30 + i % 6, 86 + i / 6);
        room.put(Props::kOver, 21 - i % 6, 6 + i / 6, 30 + i % 6, 86 + i / 6, true);
    }
    const Props props = room.build();
    int whole = 0;
    for (const PropCell& cell : props.cells) whole += cell.whole;
    check_same(whole, 36, "tiles of a lintel");
    const std::vector<Corner> all = bodies(props, Props::kOnLower);
    const Extent size = extent_of(all);
    check(size.left > kLeft + 79 && size.right < kLeft + 177 && size.right > kLeft + 170, "it is one stone over the whole way");
    check(size.low > kLowerFloor + 40, "high enough for everybody");
    check(bodies(props, Props::kOnLower, -1e6, 12.9 * kTile).empty() && !all.empty(), "and lies on columns that stand further south than its picture");
    for (int column : {10, 18}) room.put_all(Props::kLower, column, 9, 4, 4, 30, 89);
    AllAround::set(true);
    const Props gate = room.build();
    AllAround::set(false);
    check_same(static_cast<int>(gate.wholes.size()), 1, "the posts and their lintel fade together");
    if (!gate.wholes.empty()) {
        const Props::Whole& one = gate.wholes.front();
        check(one.place.right - one.place.left > 94 && one.high - one.low > 60 && one.count >= 3, "the gate includes both feet and the whole lintel");
    }
}

void test_paints() {
    const Pixels picture = PaintBox::picture();
    std::set<uint32_t> colours;
    for (int i = 0; i < PaintBox::kTops; i++) {
        const uint8_t* const at = &picture.rgba[static_cast<size_t>((i * PaintBox::kField + 2) * 4)];
        colours.insert(static_cast<uint32_t>(at[0] << 16 | at[1] << 8 | at[2]));
    }
    check(static_cast<int>(colours.size()) == PaintBox::kTops && picture.width == PaintBox::kPerRow * PaintBox::kField && picture.height == PaintBox::kRows * PaintBox::kField, "every paint is there once, and then those of the tops of walls");
    check(picture.width <= Atlas::kCanvasWidth && picture.height <= Atlas::kPaintsHeight, "and all of them fit on the canvas");
}

}  // namespace

int main() {
    open_models();
    test_finding();
    test_building();
    test_lintels();
    test_kitchen();
    test_households();
    test_tall();
    test_roofs();
    test_shop();
    test_porch();
    test_hut();
    test_fallen();
    test_bodies();
    test_bedding();
    test_furniture_seeds();
    test_pub();
    test_bones();
    test_weathercock();
    test_tables();
    test_things_on_tables();
    test_mirrored_pieces();
    test_mirrored_things();
    test_crowded_rooms();
    test_sleep();
    test_fires();
    test_stalls();
    test_things();
    test_fences();
    test_drain();
    test_bank();
    test_bridges();
    test_bridges_between_rooms();
    test_edges();
    test_gate();
    test_paints();
    return result();
}
