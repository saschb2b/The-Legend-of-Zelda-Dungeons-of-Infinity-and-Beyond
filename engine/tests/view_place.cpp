// The place of the title (view/vista.h): the land around the first two rooms of the game (view/valley.h), the forest on it (view/woods.h), what one
// sees between the trees, and how it rains there (view/weather.h). Without a window.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/grove_looks.h"
#include "view/kept_floor.h"
#include "view/made_pictures.h"
#include "view/prop_builder.h"
#include "view/room_cells.h"
#include "view/sheet.h"
#include "view/valley.h"
#include "view/vista.h"
#include "view/weather.h"
#include "view/woods.h"

using namespace beyond;

namespace {

constexpr double kMiddle = (KeptFloor::kLeft + KeptFloor::kRight) / 2;

bool is_near(double a, double b, double far) { return std::fabs(a - b) <= far; }

// The camera while the title waits. A wider screen shows more at both sides, an upright one more above and below.
TiltedCamera camera_for(const Size& screen) {
    const Vista::View view;
    const double unit = Vista::unit_of(screen);
    TiltedCamera::Shot shot;
    shot.x = view.x;
    shot.y = view.y;
    shot.z = view.z;
    shot.tilt = view.tilt;
    shot.away = view.away;
    shot.width = view.width * screen.width / unit / 400;
    shot.height = view.height * screen.height / unit / 300;
    shot.north = Valley::kNorth;
    shot.south = Valley::kWoods;
    TiltedCamera camera;
    camera.take(shot);
    return camera;
}

// All that stands in both rooms, seen from there
Props make_props(bool leaves, const PlantSight& sight) {
    Props props;
    std::vector<uint32_t> maps[RoomTiles::kMaps];
    RoomTiles tiles;
    for (int map = 0; map < RoomTiles::kMaps; map++) {
        maps[map] = KeptFloor::tiles(map);
        if (!maps[map].empty()) tiles.maps[map] = {maps[map].data(), KeptFloor::kColumns, KeptFloor::kRows};
    }
    tiles.columns = KeptFloor::kColumns;
    tiles.rows = KeptFloor::kRows;
    tiles.x = KeptFloor::kLeft;
    tiles.y = KeptFloor::kTop;
    const RoomCells cells = read_cells(Sheet(), tiles);
    props.width = tiles.columns;
    props.height = tiles.rows;
    props.x = tiles.x;
    props.y = tiles.y;
    props.cells = cells.props;
    PropBuilder builder(props, leaves, sight);
    while (builder.step()) {}
    builder.finish();
    return props;
}

struct Rooms {
    Props props;
    std::vector<GroveTree> rooms, woods;
};

Rooms make_rooms() {
    Rooms place;
    place.props = make_props(false, {});
    place.rooms = Woods::of_rooms(place.props.trunks);
    place.woods = Woods::grow(place.props.trunks);
    return place;
}

void test_canvas() {
    const Size screens[] = {{320, 240}, {640, 480}, {720, 720}, {1280, 960}, {1080, 2400}, {2560, 1080}, {2880, 1920}, {3840, 2160}};
    constexpr int kMost = 1000;  // steps, more than any window has
    for (const Size& screen : screens) {
        const std::string name = std::to_string(screen.width) + "x" + std::to_string(screen.height);
        check(Vista::canvas_for(screen, Quality::kFull, kMost, kMost) == screen, name + ": in full quality a pixel of the canvas is one of the screen");
        const Size best = Vista::canvas_for(screen, Quality::kBest, kMost, kMost), least = Vista::canvas_for(screen, Quality::kSmallest, 1, kMost);
        check(best.height >= screen.height && best.height <= std::max(screen.height, 2160), name + ": the best one has more, but not too many");
        check(least.width <= screen.width && least.height <= screen.height && least.width > 0, name + ": and a slow computer gets fewer");
        const double shape = static_cast<double>(screen.width) / screen.height;
        check(is_near(static_cast<double>(best.width) / best.height, shape, 0.01) && is_near(static_cast<double>(least.width) / least.height, shape, 0.02), name + " keeps its shape");
    }
}

void test_ground() {
    double steepest = 0, in_the_rooms = 0;
    for (double y = Valley::kNorth; y < Valley::kSouth; y += 8) {
        for (double x = Valley::kWest; x + 4 < Valley::kEast; x += 4) {
            const double here = Valley::ground(x, y);
            steepest = std::max({steepest, std::fabs(Valley::ground(x + 4, y) - here) / 4, std::fabs(Valley::ground(x, y + 4) - here) / 4});
            if (x >= KeptFloor::kLeft && x <= KeptFloor::kRight) in_the_rooms = std::max(in_the_rooms, std::fabs(here));
        }
    }
    check_same(in_the_rooms, 0.0, "the highest place in the rooms of the game");
    check(steepest < 0.8, "and no slope beside them is a cliff: " + std::to_string(steepest));
    check(Valley::ground(Valley::kWest, 900) > 120 && Valley::ground(Valley::kEast, 900) > 120, "but it is a valley");
    const double x = KeptFloor::kRight + 100, wall = Valley::wall_line(x);
    check(Valley::haze(x, wall) < 0.3 * Valley::mist(x, wall), "where the slope meets the wall one sees the grass, or the mist ends there in a line");
    check_same(Valley::haze(x, wall + 300), Valley::mist(x, wall + 300), "the mist on the ground a little before it");
}

void test_forest(const Rooms& place) {
    check(place.props.trunks.size() > 60, "trees in the rooms: " + std::to_string(place.props.trunks.size()));
    check(place.woods.size() > 400, "trees around them: " + std::to_string(place.woods.size()));
    int twins = 0, in_the_way = 0, too_close = 0;
    for (size_t i = 0; i < place.woods.size(); i++) {
        const GroveTree& tree = place.woods[i];
        if (tree.y < KeptFloor::kBottom && tree.x > KeptFloor::kLeft && tree.x < KeptFloor::kRight) in_the_way++;
        double nearest = 1e9, second = 1e9;
        const GroveTree* beside = nullptr;
        for (size_t other = 0; other < place.woods.size(); other++) {
            const double away = std::hypot(place.woods[other].x - tree.x, place.woods[other].y - tree.y);
            if (other == i || away >= second) continue;
            second = away;
            if (away >= nearest) continue;
            nearest = away;
            beside = &place.woods[other];
        }
        too_close += nearest < 14;
        twins += beside && beside->look == tree.look && is_near(beside->size, tree.size, 0.02);
    }
    check_same(in_the_way, 0, "of ours in the rooms");
    check_same(too_close, 0, "that stand in each other");
    check(twins * 40 < static_cast<int>(place.woods.size()), "hardly any has its twin beside it: " + std::to_string(twins));
    // At both edges of every screen there are crowns from the front to the wall. In front of the first ones there is only ground.
    const Size screens[] = {{640, 480}, {720, 720}, {720, 480}, {1280, 720}, {1200, 2000}, {2560, 1080}};
    for (const Size& screen : screens) {
        const TiltedCamera camera = camera_for(screen);
        const std::string name = std::to_string(screen.width) + "x" + std::to_string(screen.height);
        for (const bool east : {false, true}) {
            int empty = 0;
            for (double y = 700; y < 1500; y += 100) {
                const auto is_at_edge = [&](const GroveTree& tree) {
                    if (std::fabs(tree.y - y) > 100) return false;
                    const TiltedCamera::Point at = camera.project(tree.x, tree.y, tree.z + 40);
                    const double reach = 45 * at.size;
                    return east ? at.x + reach > camera.width() : at.x - reach < 0;
                };
                empty += std::none_of(place.woods.begin(), place.woods.end(), is_at_edge);
            }
            check(empty <= 1, name + ": the forest goes on past the " + (east ? "eastern" : "western") + " edge, " + std::to_string(empty) + " rows do not");
        }
    }
}

// Whether something round hides a place from the eye
bool is_hidden(const Rooms& place, const TiltedCamera& camera, const Vector& at) {
    const TiltedCamera::Way eye = camera.eye();
    const Vector from{eye.x, eye.y, eye.z}, way = at - from;
    const double all = dot(way, way);
    for (const std::vector<GroveTree>* const trees : {&place.rooms, &place.woods}) {
        for (const GroveTree& tree : *trees) {
            const GroveLook& look = kGroveLook[tree.look];
            for (int i = 0; i < look.count(); i++) {
                const Lobe& lobe = look.lobes[i];
                const double high = static_cast<double>(lobe.up) * tree.size;
                const Vector middle{tree.x + static_cast<double>(lobe.across) * tree.size + tree.leans * high, tree.y + static_cast<double>(lobe.toward) * tree.size, tree.z + high};
                const double part = dot(middle - from, way) / all;
                if (part > 0 && part < 0.995 && length(from + way * part - middle) < static_cast<double>(lobe.radius) * tree.size * 0.95) return true;
            }
        }
    }
    return false;
}

// On the way into the game its own trees take the place of those that were made for the low camera (view/grove.h).
void test_exchange() {
    const Props title = make_props(true, {0.256, 0.967}), game = make_props(true, {});
    const auto is_same = [](const Corner& a, const Corner& b) { return a.x == b.x && a.y == b.y && a.z == b.z && a.colour == b.colour && a.u == b.u && a.v == b.v; };
    const auto feet = [](const Props& props) {
        const auto of = [&](int group) { return props.starts[static_cast<size_t>(((Props::kBodies * Props::kGroups + group + 1) * props.rows))] - props.starts[static_cast<size_t>((Props::kBodies * Props::kGroups + group) * props.rows)]; };
        return of(Props::kFeetLower) + of(Props::kFeetUpper);
    };
    const auto is_in_game = [&](const Corner* first, const Corner* last) { return std::search(game.corners.begin(), game.corners.end(), first, last, is_same) != game.corners.end(); };
    int pairs = 0, others = 0, strangers = 0, cut = 0;
    for (const Props::Grown& one : title.grown) {
        if (!one.later) continue;
        const bool has_other = std::any_of(title.grown.begin(), title.grown.end(), [&](const Props::Grown& at) { return !at.later && at.x == one.x && at.y == one.y; });
        (has_other ? pairs : others)++;
        const Corner* const first = &title.corners[one.first * 4], * const last = first + one.count * 4;
        if (is_in_game(first, last)) continue;
        // The room's edge cuts trunks off in the game. The crown comes last.
        const bool is_cut = one.y > KeptFloor::kBottom && is_in_game(first + one.count / 2 * 4, last);
        (is_cut ? cut : strangers)++;
    }
    check(pairs > 40 && others == 0, std::to_string(pairs) + " trees give way to others, and " + std::to_string(others) + " stand where there was none");
    check(strangers == 0, "at last the title shows the same leaves as the game: " + std::to_string(strangers) + " trees do not");
    check_same(feet(title) - feet(game), static_cast<uint32_t>(cut), "shades more than in the game, one under each trunk that the room's edge cuts off there");
}

void test_sight(const Rooms& place) {
    constexpr double kFire = 44, kTorches[] = {911, 961};
    const TiltedCamera camera = camera_for({640, 480});
    for (const double x : kTorches) check(!is_hidden(place, camera, {x, KeptFloor::kWallY + 2, kFire}), "one sees the torch at " + std::to_string(x));
    check(!is_hidden(place, camera, {KeptFloor::kWallX, KeptFloor::kWallY, 26}), "and the cracked place between them");
    check(!is_hidden(place, camera, {KeptFloor::kHeroX, 1552, 10}), "and the hero");
    for (const Size& screen : {Size{640, 480}, Size{720, 720}, Size{1200, 2000}, Size{2560, 1080}}) {
        const TiltedCamera one = camera_for(screen);
        const TiltedCamera::Point hero = one.project(KeptFloor::kHeroX, 1552, 0), wall = one.project(KeptFloor::kWallX, KeptFloor::kWallY, 0);
        const std::string name = std::to_string(screen.width) + "x" + std::to_string(screen.height);
        check(hero.y < one.height() * 0.97 && hero.x > 0 && hero.x < one.width(), name + " shows the hero");
        check(wall.y > one.height() * 0.2 && wall.y < hero.y, name + " shows the wall above him");
    }
}

size_t rain_in(Weather& weather, const TiltedCamera& camera, double storm) {
    const std::vector<Valley::Crown> crowns{{820, 1500, 50, 27}};
    size_t drops = 0;
    for (int step = 0; step < 200; step++) {
        weather.step({camera, crowns, static_cast<double>(step), storm, 1, false, KeptFloor::kHeroX, 1552, nullptr});
        if (step >= 100) drops += weather.rain().drops().size();
    }
    return drops / 100;
}

void test_weather() {
    const TiltedCamera camera = camera_for({640, 480}), wide = camera_for({1120, 480});
    const Pixels noise = make_noise();
    const std::vector<Valley::Crown> none_there;
    Weather weather;
    for (int i = 0; i < kQualities; i++) {
        const std::string name = "quality " + std::to_string(i + 1);
        weather.open(static_cast<Quality>(i), noise);
        const size_t none = rain_in(weather, camera, 0), few = rain_in(weather, camera, 0.25), many = rain_in(weather, camera, 1), more = rain_in(weather, wide, 1);
        check_same(none, size_t{0}, name + ", drops without a storm");
        check(few > 0 && many > few * 3, name + ": it pours in a storm, " + std::to_string(many) + " drops against " + std::to_string(few));
        check(more > many * 5 / 4, name + ": a wider picture has more, " + std::to_string(more) + " and not " + std::to_string(many));
        check(more < 6000, name + ": but not too many, " + std::to_string(more));
    }
    // Lightning holds them for a moment, and a pause does not fill the air with what would have fallen meanwhile.
    const auto step = [&](double time, bool still) { weather.step({camera, none_there, time, 1, 1, still, KeptFloor::kHeroX, 1552, nullptr}); };
    step(500, false);
    const size_t before = weather.rain().drops().size();
    const float left = weather.rain().drops().front().left;
    step(501, true);
    check(weather.rain().drops().size() == before && weather.rain().drops().front().left == left, "drops stand still in the light of a stroke");
    step(90000, false);
    check(weather.rain().drops().size() < before * 2, "after a pause there are as many as before");
}

// What this camera shows is what is there: rain lands on it.
void test_cover() {
    const TiltedCamera camera = camera_for({640, 480});
    const std::vector<Valley::Crown> crowns{{820, 1300, 50, 27}};
    const auto seen_at = [&](double x, double y, double z) {
        const TiltedCamera::Point at = camera.project(x, y, z);
        return Valley::seen(crowns, camera, at.x, at.y);
    };
    const auto on = [&](double x, double y, double z, Cover::On wanted, const std::string& name) {
        const Cover cover = seen_at(x, y, z);
        check(cover.on == wanted, name + " is what it is: " + std::to_string(cover.on));
        check(cover.on == Cover::kNothing || is_near(static_cast<double>(cover.x), x, 8), name + " is where it is");
    };
    on(888, 1552, 0, Cover::kEarth, "the path");
    on(990, 1500, 0, Cover::kGrass, "the grass");
    on(820, 1300, 60, Cover::kLeaves, "a crown");
    on(600, 1300, Valley::ground(600, 1300), Cover::kGrass, "a slope");
    const TiltedCamera::Point sky = camera.project(kMiddle, 584, 400);
    check(Valley::seen(crowns, camera, sky.x, sky.y).on == Cover::kNothing, "it lands on nothing over the wall");

    // The one around all crowns of a tree is there for whoever searches, and nothing lands on it.
    const std::vector<Valley::Crown> tree{{820, 1300, 60, 45, 2}, {800, 1300, 50, 20}, {842, 1300, 70, 18}}, crowns_only(tree.begin() + 1, tree.end());
    int leaves = 0;
    bool same = true;
    for (double y = 0; y < camera.height(); y += 3) {
        for (double x = 0; x < camera.width(); x += 3) {
            const Cover one = Valley::seen(tree, camera, x, y), other = Valley::seen(crowns_only, camera, x, y);
            leaves += one.on == Cover::kLeaves;
            same = same && one.on == other.on && one.x == other.x && one.y == other.y && one.z == other.z;
        }
    }
    check(same && leaves > 20, "a tree of several crowns is found as fast as one: " + std::to_string(leaves) + " places");
}

}  // namespace

int main() {
    const Rooms place = make_rooms();
    test_canvas();
    test_ground();
    test_forest(place);
    test_exchange();
    test_sight(place);
    test_cover();
    test_weather();
    return result();
}
