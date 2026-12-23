// The place of the title: what stands where (view/clearing.h, view/castle.h), how it rains there (view/weather.h) and what lies behind it
// (view/backdrop.h). Without a window.
#include <algorithm>
#include <cmath>
#include <vector>

#include "system_checks.h"
#include "view/backdrop.h"
#include "view/castle.h"
#include "view/clearing.h"
#include "view/made_pictures.h"
#include "view/vista.h"
#include "view/weather.h"

using namespace beyond;

namespace {

bool is_near(double a, double b, double far) { return std::fabs(a - b) <= far; }

// The camera at the end of the title, on a screen of 4:3 or a wider one.
TiltedCamera camera_of(double width, double height, double aside = 0) {
    const Vista::View view;
    TiltedCamera::Shot shot;
    shot.x = view.x + aside;
    shot.y = view.y;
    shot.z = view.z;
    shot.tilt = view.tilt;
    shot.away = view.away;
    shot.width = width;
    shot.height = height;
    shot.south = Clearing::kSouth;
    TiltedCamera camera;
    camera.take(shot);
    return camera;
}

void test_canvas() {
    const Size screens[] = {{320, 240}, {640, 480}, {720, 720}, {1280, 960}, {1080, 2400}, {2560, 1080}, {2880, 1920}, {3840, 2160}};
    for (const Size& screen : screens) {
        const std::string name = std::to_string(screen.width) + "x" + std::to_string(screen.height);
        check(Vista::canvas_for(screen, Quality::kFull, 1000) == screen, name + ": in full quality a pixel of the canvas is one of the screen");
        const Size best = Vista::canvas_for(screen, Quality::kBest, 1000), least = Vista::canvas_for(screen, Quality::kSmallest, 1);
        check(best.height >= screen.height && best.height <= std::max(screen.height, 2160), name + ": the best one has more, but not too many");
        check(least.width <= screen.width && least.height <= screen.height && least.width > 0, name + ": and a slow computer gets fewer");
        const double shape = static_cast<double>(screen.width) / screen.height;
        check(is_near(static_cast<double>(best.width) / best.height, shape, 0.01) && is_near(static_cast<double>(least.width) / least.height, shape, 0.02), name + " keeps its shape");
    }
}

void test_ground() {
    double steepest = 0, on_the_road = 0;
    for (double y = Clearing::kBank; y < Clearing::kSouth; y += 2) {
        double half;
        const double middle = Clearing::road(y, half);
        for (double aside = -half; aside <= half; aside += 2) on_the_road = std::max(on_the_road, Clearing::ground(middle + aside, y));
        for (double x = Clearing::kWest; x + 2 < Clearing::kEast; x += 2) steepest = std::max(steepest, std::fabs(Clearing::ground(x + 2, y) - Clearing::ground(x, y)) / 2);
    }
    check(on_the_road < 0.01, "the road is level");
    check(steepest < 0.5, "and no hill beside it is steep");
    double half;
    const double middle = Clearing::road(Clearing::kHeroY, half);
    check(is_near(middle, Clearing::kHeroX, half), "the hero stands on the road");
}

void test_castle() {
    const std::vector<CastleTower> towers = castle_towers();
    // Whether something hangs in front of a stone and not in it or in the air
    const auto hangs = [&](double x, double y) {
        for (const CastleTower& tower : towers) {
            const double aside = std::fabs(x - tower.x);
            if (aside < tower.radius) return y >= tower.y && std::hypot(x - tower.x, y - tower.y) >= tower.radius - 0.5 && std::hypot(x - tower.x, y - tower.y) < tower.radius + 8;
        }
        return y >= Castle::kFront - 0.5 && y < Castle::kFront + 8;
    };
    for (const Torch& torch : castle_torches()) check(hangs(torch.x, torch.y), "the torch at " + std::to_string(torch.x) + " hangs on a wall");
    for (const LitWindow& window : castle_windows()) check(hangs(window.x, window.y), "the window at " + std::to_string(window.x) + " is in a wall");
    double east = 0, west = 0;
    for (const CastleTower& tower : towers) (tower.x > Castle::kMiddle ? east : west)++;
    check(east == west && east >= 3, "there are as many towers on both sides");
}

void test_sight() {
    const TiltedCamera camera = camera_of(1067, 300);
    const auto seen_at = [&](double x, double y, double z) {
        const TiltedCamera::Point at = camera.project(x, y, z);
        return Clearing::seen(camera, at.x, at.y);
    };
    const auto on = [&](double x, double y, double z, Cover::On wanted, const std::string& name) {
        const Cover cover = seen_at(x, y, z);
        check(cover.on == wanted, name + " is what it is: " + std::to_string(cover.on));
        check(cover.on == Cover::kNothing || is_near(cover.x, x, 1), name + " is where it is");
    };
    on(Clearing::kHeroX, Clearing::kHeroY, 0, Cover::kEarth, "the road");
    on(Castle::kMiddle + 60, 170, Clearing::ground(Castle::kMiddle + 60, 170), Cover::kGrass, "the grass");
    on(Castle::kMiddle + 70, 74, kLowerFloor, Cover::kWater, "the moat");
    on(Castle::kMiddle + 70, Clearing::kBank + 4, 1.5, Cover::kStone, "its edge");
    on(Castle::kMiddle, 90, 2, Cover::kWood, "the bridge");
    on(Castle::kMiddle + 80, 41, 36, Cover::kStone, "the top of the wall");
    const TiltedCamera::Point sky = camera.project(Castle::kMiddle, -4000, 0);
    check(Clearing::seen(camera, sky.x, 4).on == Cover::kNothing, "it lands on nothing in the sky");
    int leaves = 0;
    for (int i = 0; i < 100; i++) {
        const Cover rim = Clearing::rim(i / 100.0, i * 0.37 - std::floor(i * 0.37));
        leaves += rim.on == Cover::kLeaves && rim.z > Clearing::ground(rim.x, rim.y) + 5;
    }
    check_same(leaves, 100, "so many of 100 leaves hang in the air");
    // On the widest screens it goes on to both edges.
    for (const double across : {2.0, 1065.0}) {
        const Cover cover = Clearing::seen(camera, across, 250);
        check(cover.on != Cover::kNothing && cover.x > Clearing::kWest && cover.x < Clearing::kEast, "there is something at the edge of a very wide picture");
    }
}

size_t rain_in(Weather& weather, const TiltedCamera& camera, double storm) {
    size_t drops = 0;
    for (int step = 0; step < 200; step++) {
        weather.step({camera, static_cast<double>(step), storm, 1, false, Clearing::kHeroX, Clearing::kHeroY});
        if (step >= 100) drops += weather.rain().drops().size();
    }
    return drops / 100;
}

void test_weather() {
    const TiltedCamera camera = camera_of(400, 300), wide = camera_of(700, 300);
    const Pixels noise = make_noise();
    Weather weather;
    for (int i = 0; i < kQualities; i++) {
        const std::string name = "quality " + std::to_string(i + 1);
        weather.open(static_cast<Quality>(i), noise);
        const size_t none = rain_in(weather, camera, 0), few = rain_in(weather, camera, 0.25), many = rain_in(weather, camera, 1), more = rain_in(weather, wide, 1);
        check_same(none, size_t{0}, name + ", drops without a storm");
        check(few > 0 && many > few * 3, name + ": it pours in a storm, " + std::to_string(many) + " drops against " + std::to_string(few));
        check(more > many * 5 / 4, name + ": a wider picture has more");
        check(more < 3000, name + ": but not too many, " + std::to_string(more));
    }
    // Lightning holds them for a moment, and a pause does not fill the air with what would have fallen meanwhile.
    weather.step({camera, 500, 1, 1, false, Clearing::kHeroX, Clearing::kHeroY});
    const size_t before = weather.rain().drops().size();
    const float left = weather.rain().drops().front().left;
    weather.step({camera, 501, 1, 1, true, Clearing::kHeroX, Clearing::kHeroY});
    check(weather.rain().drops().size() == before && weather.rain().drops().front().left == left, "drops stand still in the light of a stroke");
    weather.step({camera, 90000, 1, 1, false, Clearing::kHeroX, Clearing::kHeroY});
    check(weather.rain().drops().size() < before * 2, "after a pause there are as many as before");
}

// What is far away stays where it is when the camera moves, what is nearer moves more.
void test_distance() {
    const TiltedCamera home = camera_of(400, 300), aside = camera_of(400, 300, 40);
    const TiltedCamera::Point there = Backdrop::find(home, home, 3000, -120, -90);
    check(is_near(there.x, 80, 0.01) && is_near(there.y, 60, 0.01), "from its home the camera sees everything where it was put");
    double last = 1e9;
    for (const double distance : {1300.0, 2000.0, 5200.0}) {
        const double moved = Backdrop::find(home, home, distance, 0, 0).x - Backdrop::find(aside, home, distance, 0, 0).x;
        check(moved > 0 && moved < last && is_near(moved, 40 * 1000 / distance, 0.5), "and moves less what is further away");
        last = moved;
    }
}

}  // namespace

int main() {
    test_canvas();
    test_ground();
    test_castle();
    test_sight();
    test_weather();
    test_distance();
    return result();
}
