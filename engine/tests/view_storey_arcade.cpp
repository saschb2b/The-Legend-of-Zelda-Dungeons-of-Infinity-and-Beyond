// What rises over the walls of the arcade (view/storey_arcade.h), and the lights that turn there (view/arcade_spots.h): for both eyes everything is at the same places, no wall has more lamps than
// the shader takes, nothing flashes, and whoever wants it calm has it calm.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/arcade_spots.h"
#include "view/hall.h"
#include "view/storey_arcade.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

constexpr int kWide = 64;  // tiles
constexpr double kFirst = (kHallRoof + kHallWall) * kTile, kLast = kWide * kTile - kFirst;  // of its floor

// As large as the arcade is. The middle of a small one goes on and on.
Room make_large_hall() {
    const Room small = make_hall(0, false);
    Room room;
    room.begin(kWide, kWide);
    const auto from = [](int at) { return at < kHallSize / 2 ? at : at >= kWide - kHallSize / 2 ? at - (kWide - kHallSize) : kHallSize / 2 - 2 + at % 2; };
    for (int row = 0; row < kWide; row++) {
        for (int column = 0; column < kWide; column++) {
            for (size_t map = 0; map < room.maps.size(); map++) room.at(static_cast<Map>(map), column, row) = small.maps[map][static_cast<size_t>(from(row) * kHallSize + from(column))];
        }
    }
    return room;
}

UpperStorey built_for(const Walls& walls, bool fine) {
    StoreySite site(walls, {}, 0);
    site.fine = fine;
    return build_upper_storey(site, hall_of_the_arcade());
}

void check_the_lamps(const std::string& name, const UpperStorey& storey) {
    std::map<size_t, int> of_run;
    bool is_beside = true;
    for (size_t i = 0; i < storey.lights.size(); i++) {
        const Lamp& lamp = storey.lights[i];
        const UpperStorey::Run& run = storey.runs[storey.of_light[i]];
        const double out = run.out() * (static_cast<double>(run.is_across() ? lamp.y : lamp.x) - run.at);
        of_run[storey.of_light[i]]++;
        const bool here = out > 2 && out < 20 && static_cast<double>(lamp.z) > storey.crown + ArcadeGallery::kFloor;
        if (!here) std::printf("%s: a lamp at %.1f, %.1f, %.1f stands %.1f before side %d, which is at %.1f\n", name.c_str(), static_cast<double>(lamp.x), static_cast<double>(lamp.y), static_cast<double>(lamp.z), out, run.side, run.at);
        is_beside = is_beside && here;
    }
    const bool has_room = std::all_of(of_run.begin(), of_run.end(), [](const auto& one) { return one.second <= Lamps::kMost; });
    check(storey.of_light.size() == storey.lights.size() && of_run.size() == storey.runs.size() && has_room, name + ": every wall has lamps of its own, and no more than the shader takes");
    check(is_beside, name + ": and they stand on the gallery before it");
}

// Along each wall the lamps of the gallery are where the other eye has them.
void check_both_eyes(const UpperStorey& above, const UpperStorey& around) {
    bool same = true;
    for (size_t i = 0; i < above.lights.size(); i++) {
        const UpperStorey::Run& run = above.runs[above.of_light[i]];
        const auto along = [](const UpperStorey::Run& of, const Lamp& lamp) { return static_cast<double>(of.is_across() ? lamp.x : lamp.y); };
        bool found = false;
        for (size_t j = 0; j < around.lights.size(); j++) {
            const UpperStorey::Run& other = around.runs[around.of_light[j]];
            found = found || (other.side == run.side && std::fabs(along(other, around.lights[j]) - along(run, above.lights[i])) < 0.01);
        }
        same = same && found;
    }
    check(same, "for an eye in the hall the lamps are where one sees them from above");
}

void check_the_spots(const UpperStorey& above, const UpperStorey& around) {
    constexpr double kSecond = 60, kBeside = 8;
    bool on_floor = true, is_slow = true;
    for (const ArcadeSpots::Box& box : ArcadeSpots::boxes()) {
        const double sweep = box.period / 2 / kSecond;
        is_slow = is_slow && sweep >= 8 && sweep <= 12;
        Vector before = ArcadeSpots::lights_up(box, 0);
        for (double time = 1; time < box.period; time++) {
            const Vector now = ArcadeSpots::lights_up(box, time);
            on_floor = on_floor && std::min(now.x, now.y) > kFirst + kBeside && std::max(now.x, now.y) < kLast - kBeside;
            is_slow = is_slow && length(now - before) < 1;
            before = now;
        }
    }
    check(on_floor, "their light goes over the carpet and up no wall");
    check(is_slow, "and takes its time: from one side to the other in 8 to 12 seconds, less than a pixel in a step");
    const auto lit = [](const UpperStorey& storey, double time) {
        ArcadeSpots spots;
        spots.update(&storey, 0, 0, time, 0);
        double most = 0;
        int count = 0;
        for (double y = kFirst; y < kLast; y += 4) {
            for (double x = kFirst; x < kLast; x += 4) {
                const Colour there = spots.on(x, y);
                most = std::max(most, static_cast<double>(std::max({there.red, there.green, there.blue})));
                count += there.red + there.green + there.blue > 0;
            }
        }
        return std::pair{most, count};
    };
    check(lit(above, 100).second > 0 && lit(above, 100).second < lit(around, 100).second, "the one over the wall in the south is only there for an eye that has that wall");
    check(lit(around, 100).first < 0.6, "whoever stands in one is a little brighter, " + std::to_string(lit(around, 100).first));
    ArcadeSpots none;
    none.update(nullptr, 0, 0, 100, 0);
    check(none.empty() && none.on(256, 256).red == 0, "and nowhere else there are any");
}

// The cucco on the wall runs from one picture to the next. No part of it goes on or off at once, and none comes twice in three seconds.
void check_the_sign() {
    const Hall& hall = hall_of_the_arcade();
    float most = 0, brightest = 0, darkest = 1;
    int swells = 0;
    constexpr int kSteps = 1800, kStep = 60;
    float before = hall.glow.beats({0, 1, -1}).at(256, 30);
    bool rises = false;
    for (int step = 1; step < kSteps; step++) {
        const float now = hall.glow.beats({step, 1, -1}).at(256, 30);
        most = std::max(most, std::fabs(now - before));
        brightest = std::max(brightest, now), darkest = std::min(darkest, now);
        if (now > before + 1e-5f && !rises) rises = true, swells++;
        if (now < before - 1e-5f) rises = false;
        before = now;
    }
    check(most < 0.05f, "no tube goes on or off at once: " + std::to_string(most) + " in a step");
    check(swells <= kSteps / (3 * kStep) + 1 && swells > 4, "and none more often than once in three seconds, " + std::to_string(swells) + " times in thirty");
    check(brightest <= 1.001f && darkest > 0.3f, "and none is ever dark");
    StoreyGlow::Clock calm;
    calm.is_still = true;
    const float still = hall.glow.beats(calm).at(256, 30);
    calm.steps = 77;
    check(hall.glow.beats(calm).at(256, 30) == still && hall.glow.beats(calm).at(219, 30) == still, "for whoever wants no flashes all of it shines alike and stands still");
}

}  // namespace

int main() {
    const Room room = make_large_hall();
    const BuiltHall hall(room);
    check(Hall::of(6, false, true, true) == &hall_of_the_arcade() && Hall::of(6, false, true) != &hall_of_the_arcade(), "it is that of the arcade, and of no other house");
    Mood mood;
    mood.haze_strength = 0.7f, mood.corners = 0.5f;
    const Mood in = hall_of_the_arcade().in(mood);
    check(in.haze_strength == mood.haze_strength && in.corners == mood.corners, "and leaves the light of the room below as it is");
    for (const bool fine : {true, false}) {
        const std::string name = fine ? "from above" : "from above, from fewer faces";
        StoreySite site(*hall.relief.walls, {}, 0);
        site.fine = fine;
        const StoreyChecks checks(name, site, hall_of_the_arcade());
        checks.all();
        check_the_lamps(name, checks.storey());
    }
    AllAround::set(true);
    const BuiltHall closed(room, {}, CellGrid::kRoof);
    for (const bool fine : {true, false}) {
        const std::string name = fine ? "for an eye in the hall" : "for an eye in the hall, from fewer faces";
        const UpperStorey storey = built_for(*closed.relief.walls, fine);
        check(storey.runs.size() == 4, name + ": it has four walls");
        check_the_lamps(name, storey);
        if (!fine) continue;
        const UpperStorey above = built_for(*hall.relief.walls, true);
        check_both_eyes(above, storey);
        check_the_spots(above, storey);
    }
    AllAround::set(false);
    check_the_sign();
    return result();
}
