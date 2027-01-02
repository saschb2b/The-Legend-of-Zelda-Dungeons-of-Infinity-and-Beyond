// The place of the title (view/vista.h): the land around the first two rooms of the game (view/valley.h), the forest on it (view/woods.h), what one
// sees between the trees, and how it rains there (view/weather.h). Without a window.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/grove_looks.h"
#include "view/kept_floor.h"
#include "view/lens.h"
#include "view/made_pictures.h"
#include "view/planter.h"
#include "view/prop_builder.h"
#include "view/relief_builder.h"
#include "view/room_cells.h"
#include "view/sheet.h"
#include "view/skin_painter.h"
#include "view/surroundings.h"
#include "view/valley.h"
#include "view/vista.h"
#include "view/weather.h"
#include "view/woods.h"

using namespace beyond;

namespace {

constexpr double kMiddle = (KeptFloor::kLeft + KeptFloor::kRight) / 2;
constexpr PlantSight kTitleSight = {0.256, 0.967};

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

// The tiles of both rooms, which `maps` keeps
RoomTiles tiles_of(std::vector<uint32_t> (&maps)[RoomTiles::kMaps]) {
    RoomTiles tiles;
    for (int map = 0; map < RoomTiles::kMaps; map++) {
        maps[map] = KeptFloor::tiles(map);
        if (!maps[map].empty()) tiles.maps[map] = {maps[map].data(), KeptFloor::kColumns, KeptFloor::kRows};
    }
    tiles.columns = KeptFloor::kColumns;
    tiles.rows = KeptFloor::kRows;
    tiles.x = KeptFloor::kLeft;
    tiles.y = KeptFloor::kTop;
    return tiles;
}

// All that stands there, seen from there
Props make_props(bool leaves, const PlantSight& sight) {
    Props props;
    std::vector<uint32_t> maps[RoomTiles::kMaps];
    const RoomTiles tiles = tiles_of(maps);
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

void test_moving_camera() {
    const TiltedCamera from = camera_for({640, 480});
    TiltedCamera::Shot next;
    next.tilt = 70;
    next.z = 150;
    next.width = from.width() - 2;
    next.height = from.height() - 1;
    TiltedCamera to;
    to.take(next);
    const TiltedCamera middle = TiltedCamera::on_the_way(from, to, 0.5);
    check(middle.low() == 1, "the horizon stays there between two views of the title");
    check(to.height() < middle.height() && middle.height() < from.height(), "the lens travels part of its way");
    check(is_near(middle.eye().z, (from.eye().z + to.eye().z) / 2, 0.001), "the eye travels half the way up");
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

// The way into a new adventure ends at the game's own camera, in a window of any shape: its picture is where the game shows it, the same land goes on
// around that, and right before the end nothing jumps.
void test_arrival() {
    const Size screens[] = {{640, 480}, {1920, 1080}, {720, 720}, {2560, 2880}, {2560, 1080}, {3840, 1080}, {1080, 2400}};
    for (const Size& screen : screens) {
        const std::string name = std::to_string(screen.width) + "x" + std::to_string(screen.height);
        Vista::View view;
        view.play_high = std::min(screen.height, screen.width * 3 / 4);
        view.play_wide = view.play_high * 4 / 3;
        view.play_left = (screen.width - view.play_wide) / 2;
        view.play_top = screen.height > 2 * screen.width ? 120 : (screen.height - view.play_high) / 2;  // a phone has its buttons below the picture
        TiltedCamera plain, game;
        plain.x = view.play_x, plain.y = view.play_y;
        plain.aim(0);
        game.aim(0);
        game.look_at(view.play_x, view.play_y);
        game.show_beside(Vista::around(view, screen));
        const TiltedCamera there = TiltedCamera::between(camera_for(screen), game, 1), nearly = TiltedCamera::between(camera_for(screen), game, 0.999);
        const double wide = screen.width / there.width(), high = screen.height / there.height(), pixel = view.play_wide / TiltedCamera::kWidth;
        double worst = 0, jump = 0;
        for (double y = 1100; y <= 1600; y += 50) {
            for (double x = 640; x <= 1150; x += 51) {
                for (const double z : {0.0, 40.0}) {
                    const TiltedCamera::Point own = plain.project(x, y, z), at = there.project(x, y, z), before = nearly.project(x, y, z);
                    worst = std::max({worst, std::fabs(view.play_left + own.x * view.play_wide / TiltedCamera::kWidth - at.x * wide), std::fabs(view.play_top + own.y * view.play_high / TiltedCamera::kHeight - at.y * high)});
                    jump = std::max(jump, std::hypot(at.x * wide - before.x * screen.width / nearly.width(), at.y * high - before.y * screen.height / nearly.height()) / pixel);
                }
            }
        }
        check(worst < 0.001, name + ": the camera ends where the game's stands, " + std::to_string(worst) + " pixels away");
        check(jump < 2.5, name + ": and gets there without a jump: " + std::to_string(jump));
    }
}

// While somebody pulls a window it may be a single pixel for a moment. The game's picture has no size there, but the camera still looks somewhere.
void test_tiny_windows() {
    for (const Size& screen : {Size{1, 1}, Size{1, 700}, Size{700, 1}, Size{2, 700}}) {
        Vista::View view;
        view.play_high = std::min(screen.height, screen.width * 3 / 4);
        view.play_wide = std::round(view.play_high * 4 / 3);
        view.play_left = std::floor((screen.width - view.play_wide) / 2);
        view.play_top = std::floor((screen.height - view.play_high) / 2);
        TiltedCamera game;
        game.aim(0);
        game.look_at(view.play_x, view.play_y);
        game.show_beside(Vista::around(view, screen));
        const TiltedCamera there = TiltedCamera::between(camera_for(screen), game, 0.5);
        const double sum = there.x + there.y + there.width() + there.height() + there.north() + there.south();
        check(std::isfinite(sum), std::to_string(screen.width) + "x" + std::to_string(screen.height) + ": the camera on its way into the game looks at " + std::to_string(sum));
    }
}

// Crowns rise over the castle's wall. Where one of them covers only a part of a pixel, the lens lays as much air before that as there is of the crown.
void test_edges() {
    const Size screens[] = {{3440, 1440}, {640, 480}, {1280, 1024}, {720, 720}, {2560, 2880}, {1080, 1920}, {1080, 2400}};
    for (const Size& screen : screens) {
        const TiltedCamera camera = camera_for(screen);
        const double behind = Valley::row_behind(camera), crown = camera.project(kMiddle, KeptFloor::kEastLine, 0).y / camera.height();
        const Lens::Edge edge = Lens::edge_before(camera);
        double worst = 0;
        for (const double much : {0.0, 0.25, 0.5, 0.75, 1.0}) worst = std::max(worst, std::fabs(std::clamp((behind + (crown - behind) * much - edge.row) * edge.part, 0.0, 1.0) - much));
        check(worst < 0.15, std::to_string(screen.width) + "x" + std::to_string(screen.height) + ": no line around a crown before the castle: " + std::to_string(worst));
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

// Where the rooms end the land goes on. Below their last row the flat picture is empty, and a dark line lay across the lawn when something looked there: a skin
// reads its picture up to so many pixels away, and from there the shader of the path looks at some places around.
void test_seam() {
    std::vector<uint32_t> maps[RoomTiles::kMaps];
    ReliefBuilder builder(read_cells(Sheet(), tiles_of(maps)).grid, {}, true);
    while (builder.step()) {}
    Relief relief = builder.take();
    const size_t own = relief.corners.size();
    Surroundings(PlantSight{}).add_land(relief);
    constexpr double kAround = 1.6, kFurthest = KeptFloor::kBottom - SkinPainter::kReach - kAround;
    double last = 0, end = 0, begin = 1e9;
    for (size_t i = 0; i < relief.corners.size(); i++) {
        const Corner &corner = relief.corners[i], *const quad = &relief.corners[i / 4 * 4];
        // Only the level ground. That of the rim shows nothing but the empty rows, so nobody sees it.
        const bool is_rim = i < own && std::all_of(quad, quad + 4, [](const Corner& one) { return static_cast<double>(one.y) >= KeptFloor::kBottom; });
        if (is_rim || corner.z != 0 || (corner.colour & 0xffff) != 0x8080) continue;
        const double matter = std::floor((static_cast<double>(corner.v) + 1024) / static_cast<double>(Relief::kMatter));
        last = std::max(last, static_cast<double>(corner.v) - matter * static_cast<double>(Relief::kMatter));
        if (i < own) end = std::max(end, static_cast<double>(corner.y));
        else begin = std::min(begin, static_cast<double>(corner.y));
    }
    check(last <= kFurthest, "nobody who looks at the ground's picture sees the empty rows below it: " + std::to_string(last));
    check(begin < end && end - begin < 2, "and the land begins where the ground of the rooms ends: " + std::to_string(begin) + ", " + std::to_string(end));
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

// The trees of the rooms stand 48 pixels apart, and the next one with the same roots (view/wood_plans.h) is never one of those beside it.
void test_roots(const Rooms& place) {
    const std::vector<Props::Trunk>& trunks = place.props.trunks;
    double nearest = 1e9;
    int count[kTreeVariants] = {};
    for (size_t i = 0; i < trunks.size(); i++) {
        count[trunks[i].wood]++;
        for (size_t other = 0; other < i; other++) {
            if (trunks[i].wood == trunks[other].wood) nearest = std::min(nearest, std::hypot(trunks[i].x - trunks[other].x, trunks[i].y - trunks[other].y));
        }
    }
    check(nearest > 80, "two trees with the same roots are " + std::to_string(nearest) + " pixels apart");
    check(*std::min_element(std::begin(count), std::end(count)) * 10 >= static_cast<int>(trunks.size()), "and all of them are there about as often");
}

// In the game a wide window shows the same trees beside the path (view/wide_forest.h).
void test_beside_the_path(const Rooms& place) {
    const std::vector<Props::Trunk> known = Surroundings::trunks_of_rooms(), trunks = make_props(false, kTitleSight).trunks;
    bool is_same = known.size() == trunks.size();
    for (size_t i = 0; is_same && i < known.size(); i++) is_same = known[i].x == trunks[i].x && known[i].y == trunks[i].y;
    check(is_same, "the trees of the rooms are those that stand there");
    std::vector<GroveTree> trees = place.woods;
    trees.insert(trees.end(), place.rooms.begin(), place.rooms.end());
    const Size windows[] = {{1280, 800}, {1280, 720}, {1720, 720}, {2560, 720}};
    for (const Size& window : windows) {
        const Size shown{window.height * 4 / 3, window.height};
        const std::string name = std::to_string(window.width) + "x" + std::to_string(window.height);
        TiltedCamera camera;
        camera.show_beside(sides_of({window, (window.width - shown.width) / 2, 0, shown}, {1024, 896}));
        for (const bool east : {false, true}) {
            int empty = 0;
            for (double y = 720; y < 1500; y += 60) {
                camera.look_at(KeptFloor::kLeft, std::clamp(y - 112, 512.0, 1312.0));
                camera.aim(0);
                empty += std::none_of(trees.begin(), trees.end(), [&](const GroveTree& tree) {
                    if (std::fabs(tree.y - y) > 80) return false;
                    const TiltedCamera::Point at = camera.project(tree.x, tree.y, tree.z + 40);
                    const double reach = 45 * at.size;
                    return at.x - reach < camera.width() && at.x + reach > 0 && (east ? at.x + reach > camera.width() - 12 : at.x - reach < 12);
                });
            }
            check(empty <= 1, name + ": in the game the forest goes on to the " + (east ? "eastern" : "western") + " edge, " + std::to_string(empty) + " rows do not");
        }
    }
}

// Where the land around the two rooms has its like in them, for whoever lays something on it
void test_home() {
    const auto is_like = [](float x, float y, float like_x, float like_y) {
        const Surroundings::Home home = Surroundings::home_of(x, y);
        return home.x == like_x && home.y == like_y && home.is_here == (x == like_x && y == like_y) && static_cast<double>(home.z) == Valley::ground(static_cast<double>(x), static_cast<double>(y));
    };
    check(is_like(800, 700, 800, 700) && is_like(768, 1300, 768, 1300) && is_like(1024, 1531, 1024, 1531), "a place in the rooms is its own home");
    check(is_like(758, 1000, 778, 1000) && is_like(1034, 1000, 1014, 1000), "beside them the ground is like in a mirror");
    check(is_like(900, 1540, 900, 1524) && is_like(760, 1540, 776, 1524) && is_like(900, 1580, 900, 1516), "and behind them as the path goes on");
    float last = 1;
    bool gets_less = true;
    for (float x = 1024; x < 1200; x += 4) {
        const Surroundings::Home home = Surroundings::home_of(x, 1200);
        gets_less = gets_less && home.part <= last && last - home.part < 0.15f && (home.part == 0 || home.z < 12);
        last = home.part;
    }
    check(gets_less && last == 0, "further aside there is less and less of it, and none where the land rises");
}

// Grass grows on both sides of the path that goes on south of the rooms, wherever that is wide or narrow there.
void test_path() {
    constexpr int kStep = GroundForm::Land::kStep;
    constexpr double kMiddleOfPath = 898, kPiece = 24;
    GroundForm::Land land;
    land.columns = KeptFloor::kColumns * kTile / kStep + 1;
    land.rows = KeptFloor::kRows * kTile / kStep + 1;
    for (int i = 0; i < land.columns * land.rows; i++) {
        GroundForm::Land::Point point;
        point.lawn = static_cast<float>(std::fabs(KeptFloor::kLeft + i % land.columns * kStep - kMiddleOfPath) - 24 - 5 * std::sin(i / land.columns * 0.8));
        land.points.push_back(point);
    }
    Planter planter(KeptFloor::kTop, Valley::kSouth - KeptFloor::kTop);
    Surroundings(PlantSight{}).add_meadow(planter, land, true);
    const Meadow meadow = planter.take();
    std::vector<int> pieces[2];
    for (std::vector<int>& side : pieces) side.resize(static_cast<size_t>((Valley::kWoods - KeptFloor::kBottom) / kPiece));
    int on_it = 0;
    for (size_t i = 0; i < meadow.corners.size(); i += 4) {
        const double x = static_cast<double>(meadow.corners[i].x), y = static_cast<double>(meadow.corners[i].y), south = y - KeptFloor::kBottom;
        if (south < 0 || std::fabs(x - kMiddleOfPath) > 60) continue;
        const Surroundings::Home home = Surroundings::home_of(meadow.corners[i].x, meadow.corners[i].y);
        const float lawn = land.at(static_cast<double>(home.x) - KeptFloor::kLeft, static_cast<double>(home.y) - KeptFloor::kTop).lawn;
        on_it += lawn < -2.5f;
        std::vector<int>& side = pieces[x > kMiddleOfPath];
        if (lawn < 5 && static_cast<size_t>(south / kPiece) < side.size()) side[static_cast<size_t>(south / kPiece)]++;
    }
    check_same(on_it, 0, "blades that grow on the path");
    for (const std::vector<int>& side : pieces) check(*std::min_element(side.begin(), side.end()) >= 4, "and at least so many at each piece of its edge: " + std::to_string(*std::min_element(side.begin(), side.end())));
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
    const Props title = make_props(true, kTitleSight), game = make_props(true, {});
    const auto is_same = [](const Corner& a, const Corner& b) { return a.x == b.x && a.y == b.y && a.z == b.z && a.colour == b.colour && a.u == b.u && a.v == b.v; };
    const auto feet = [](const Props& props) {
        const auto of = [&](int group) { return props.starts[static_cast<size_t>(((Props::kBodies * Props::kGroups + group + 1) * props.rows))] - props.starts[static_cast<size_t>((Props::kBodies * Props::kGroups + group) * props.rows)]; };
        return of(Props::kFeetLower) + of(Props::kFeetUpper);
    };
    const auto is_in_game = [&](const Corner* first, const Corner* last) { return std::search(game.corners.begin(), game.corners.end(), first, last, is_same) != game.corners.end(); };
    const uint32_t first_wood = title.starts[static_cast<size_t>(Props::kWood * Props::kGroups * title.rows)];
    int pairs = 0, others = 0, strangers = 0, cut = 0, trunks = 0;
    for (const Props::Grown& one : title.grown) {
        if (!one.later) continue;
        const bool has_other = std::any_of(title.grown.begin(), title.grown.end(), [&](const Props::Grown& at) { return !at.later && at.x == one.x && at.y == one.y; }), is_trunk = one.first >= first_wood;
        (!has_other ? others : is_trunk ? trunks : pairs)++;
        const Corner* const first = &title.corners[one.first * 4], * const last = first + one.count * 4;
        if (is_in_game(first, last)) continue;
        // The room's edge cuts trunks off in the game. The crown comes last, and is more than half of the rest.
        const bool is_cut = one.y > KeptFloor::kBottom && (is_trunk || is_in_game(last - one.count / 2 * 4, last));
        if (!is_cut) strangers++;
        else if (!is_trunk) cut++;
    }
    check(pairs > 40 && trunks == pairs && others == 0, std::to_string(pairs) + " trees give way to others with " + std::to_string(trunks) + " trunks, and " + std::to_string(others) + " stand where there was none");
    check(strangers == 0, "at last the title shows the same wood and leaves as the game: " + std::to_string(strangers) + " pieces are others");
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
    test_moving_camera();
    test_canvas();
    test_arrival();
    test_tiny_windows();
    test_edges();
    test_ground();
    test_seam();
    test_roots(place);
    test_forest(place);
    test_beside_the_path(place);
    test_home();
    test_path();
    test_exchange();
    test_sight(place);
    test_cover();
    test_weather();
    return result();
}
