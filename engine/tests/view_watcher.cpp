// Who stands behind a window while it flashes far away (view/watcher.h): at one of them only, as long as the flash lasts, and never where the picture would cut off his horns.
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/camera.h"
#include "view/night.h"
#include "view/rare.h"
#include "view/sunlight.h"
#include "view/watcher.h"

using namespace beyond;

namespace {

constexpr int kFloor = 12, kRoom = 54;
constexpr double kNear = 110, kCrown = 34;  // the row of a wall that the picture shows as high as it goes, and how high the wall below its windows is

RoomWindow window_at(double x, double y, WallFrame::Side side = WallFrame::kNorth, RoomWindow::Style style = RoomWindow::kNarrow) {
    RoomWindow window;
    window.style = style;
    window.side = side;
    window.sunny = true;
    window.middle = {x, y, kCrown - static_cast<double>(shape_of(style).below)};
    window.along = side == WallFrame::kNorth ? RoomWindow::Way{1, 0, 0} : RoomWindow::Way{0, -1, 0};
    window.down = {0, 0, -1};
    window.out = side == WallFrame::kNorth ? RoomWindow::Way{0, 1, 0} : RoomWindow::Way{1, 0, 0};
    return window;
}

Sunlight light_through(const std::vector<RoomWindow>& windows) {
    Sunlight light;
    for (const RoomWindow& window : windows) {
        light.style = window.style;
        light.panes[light.count++].window = window;
    }
    return light;
}

// Somebody stays in this room, and it flashes now and then.
class Evening {
public:
    explicit Evening(std::vector<RoomWindow> windows) : windows_(std::move(windows)) { camera.aim(1); }
    // Goes on until it flashes the next time, and then until that is at its brightest.
    void wait() {
        const int before = storm.times();
        while (storm.times() == before) step();
        while (storm.age() < kBrightest) step();
    }
    void step() {
        constexpr Rare::Kind kSoon{Night::kFarLasts, 300, 60};
        storm.update(kSoon, kFloor, kRoom, Rare::kBest);
        watcher.update(storm, Night::far(storm.age()), light_through(windows_), camera);
    }
    void turn_around() { std::reverse(windows_.begin(), windows_.end()); }
    // The columns of the windows at which one sees him now
    std::vector<double> places() const {
        std::vector<double> all;
        for (const RoomWindow& window : windows_) {
            if (watcher.seen(kRoom, window) > 0) all.push_back(window.middle.x);
        }
        return all;
    }

    static constexpr int kBrightest = 94;
    TiltedCamera camera;
    Rare storm;
    Watcher watcher;

private:
    std::vector<RoomWindow> windows_;
};

void test_one() {
    Evening evening({window_at(60, kNear), window_at(128, kNear), window_at(196, kNear)});
    std::set<double> all;
    bool is_one = true, stays = true, is_known = true;
    for (int i = 0; i < 30; i++) {
        evening.wait();
        const std::vector<double> places = evening.places();
        is_one = is_one && places.size() == 1 && evening.watcher.seen(kRoom) == 1 && evening.watcher.lower() == 0;
        if (places.empty()) break;
        all.insert(places[0]);
        // The windows of a large room come in another order on the way through it.
        for (int j = 0; j < 40; j++) {
            evening.turn_around();
            evening.step();
            stays = stays && evening.places() == places;
            is_known = is_known && evening.watcher.window() == (places[0] == 128 ? 1 : (places[0] == 60) == (j % 2 == 1) ? 0 : 2);
        }
    }
    check(is_one, "in every flash he is at one window, and one sees all of him");
    check(stays, "he does not go to another one while it lasts");
    check(is_known, "the shaders are told which of the windows it is, in whatever order they are");
    check(all.size() == 3, "and it is not always the same one: " + std::to_string(all.size()) + " of 3");
    check(evening.watcher.seen(kRoom + 1) == 0, "nobody sees him in another room");
    while (evening.storm.age() >= 0) evening.step();
    check(evening.places().empty() && evening.watcher.window() < 0, "and after it he is gone");
}

void test_elsewhere() {
    Evening aside({window_at(10, 120, WallFrame::kWest)}), castle({window_at(128, kNear, WallFrame::kNorth, RoomWindow::kTall)});
    aside.wait();
    castle.wait();
    check(aside.places().empty(), "he does not stand at a side, where one would not know him");
    check(castle.places().empty(), "and never in the castle");
}

// The higher up in the picture a wall is the less of its windows it shows.
void test_horns() {
    bool are_seen = true, is_low = false, is_away = false;
    double last = 0;
    for (double y = kNear; y > -kNear; y--) {
        Evening evening({window_at(128, y)});
        evening.wait();
        if (evening.places().empty()) {
            is_away = true;
            continue;
        }
        check(!is_away, "he comes back at row " + std::to_string(y));
        const double lower = static_cast<double>(evening.watcher.lower()), tips = kCrown - static_cast<double>(shape_of(RoomWindow::kNarrow).below + shape_of(RoomWindow::kNarrow).tall) + 35 - lower;
        are_seen = are_seen && evening.camera.project(128, y, tips).y > 2 && lower >= last;
        is_low = is_low || lower > 0;
        last = lower;
    }
    check(are_seen, "the picture shows the tips of his horns wherever he is");
    check(is_low, "where a window goes on above the picture he stands lower");
    check(is_away, "and where that is not enough he stays away");
}

}  // namespace

int main() {
    test_one();
    test_elsewhere();
    test_horns();
    return result();
}
