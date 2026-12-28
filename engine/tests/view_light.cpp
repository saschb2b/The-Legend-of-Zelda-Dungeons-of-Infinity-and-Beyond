// What the HD-2D view works out with plain numbers: which lamps light a picture (view/lamps.h), where the camera shows a point
// (view/camera.h), and the moods (view/mood.h).
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>

#include "system_checks.h"
#include "view/camera.h"
#include "view/lamps.h"
#include "view/relief.h"

using namespace beyond;

namespace {

bool is_near(double a, double b, double most = 0.001) { return std::fabs(a - b) <= most; }

Lamp lamp_at(float x, bool casts = false) {
    Lamp lamp;
    lamp.x = x;
    lamp.reach = 80;
    lamp.colour = {1, 1, 1};
    lamp.casts = casts;
    return lamp;
}

struct Given {
    int name;
    float weight;
    bool casts = false, slow = false;
};
// The x of each lamp is its name, so that it can be found again.
void show(Lamps& lamps, const std::vector<Given>& all, bool jumped = false, int passed = 1) {
    lamps.begin(jumped, passed);
    for (const Given& one : all) {
        Lamp lamp = lamp_at(static_cast<float>(one.name), one.casts);
        lamp.slow = one.slow;
        lamps.add(one.name, lamp, one.weight);
    }
    lamps.choose();
}
int place_of(const Lamps& lamps, int name) {
    for (int place = 0; place < Lamps::kMost; place++) {
        if (lamps.at(place).sum() > 0 && lamps.at(place).x == static_cast<float>(name)) return place;
    }
    return -1;
}
float light_of(const Lamps& lamps, int name) {
    const int place = place_of(lamps, name);
    return place < 0 ? 0 : lamps.at(place).colour.red;
}

// --- Lamps -----------------------------------------------------------------------------------------------------------

void test_reach() {
    const Lamp lamp = lamp_at(100);
    check(lamp.arrive(100, 0, 0).part == 1, "all of a lamp's light arrives where it is");
    check(lamp.arrive(180, 0, 0).part == 0 && lamp.arrive(500, 0, 0).part == 0, "and nothing beyond its reach");
    const Lamp::Arrival half = lamp.arrive(140, 0, 0);
    check(half.part > 0.4f && half.part < 0.7f && half.across == -40 && half.down == 0, "in between it is something, and the way to it is known");
}

void test_strongest() {
    Lamps lamps;
    std::vector<Given> all;
    for (int i = 1; i <= 12; i++) all.push_back({i, static_cast<float>(i)});
    show(lamps, all, true);
    bool right = true;
    for (int i = 1; i <= 12; i++) right = right && light_of(lamps, i) == (i > 4 ? 1.0f : 0.0f);
    check(right, "the eight strongest light the picture, at once after a jump");

    // One that was too weak passes the weakest of the eight.
    all[3].weight = 5.5f;
    show(lamps, all);
    check(place_of(lamps, 4) < 0 && light_of(lamps, 5) == 1, "a little stronger is not enough to take the place of another");
    all[3].weight = 9;
    float last = 1;
    int steps = 0;
    bool falls = true, waits = true;
    for (; light_of(lamps, 5) > 0 && steps < 50; steps++) {
        show(lamps, all);
        const float now = light_of(lamps, 5);
        falls = falls && last - now < 0.11f;
        waits = waits && (now == 0 || light_of(lamps, 4) == 0);
        last = now;
    }
    check(steps >= 9 && steps < 50 && falls, "one that loses its place fades out");
    check(waits, "before the other begins");
    for (steps = 0; light_of(lamps, 4) < 1 && steps < 50; steps++) {
        const float before = light_of(lamps, 4);
        show(lamps, all);
        check(light_of(lamps, 4) - before < 0.11f, "which fades in");
    }
    check(steps >= 8 && steps < 50, "over some pictures");
}

// Until a lamp that has become stronger has taken the place of another, on a computer that draws one picture for so many steps.
int steps_to_change(int passed) {
    Lamps lamps;
    std::vector<Given> all;
    for (int i = 1; i <= 9; i++) all.push_back({i, static_cast<float>(i)});
    show(lamps, all, true);
    all[0].weight = 20;
    int steps = 0;
    for (; light_of(lamps, 1) < 1 && steps < 100; steps += passed) show(lamps, all, false, passed);
    return steps;
}

void test_slow_pictures() {
    const int all = steps_to_change(1);
    check(all > 15 && all < 25 && std::abs(steps_to_change(2) - all) <= 2 && std::abs(steps_to_change(4) - all) <= 4, "with fewer pictures lamps change as fast");
}

void test_sudden() {
    Lamps lamps;
    show(lamps, {{1, 1}, {2, 1}}, true);
    show(lamps, {{1, 1}, {2, 1}, {7, 0.1f}});
    check(light_of(lamps, 7) == 1, "a light that has just been lit is there at once, like an explosion");
    show(lamps, {{1, 1}, {7, 0.1f}});
    check(light_of(lamps, 2) == 0, "and one that the game has put out is gone at once");

    std::vector<Given> all;
    for (int i = 1; i <= 8; i++) all.push_back({i, 1});
    show(lamps, all, true);
    all.push_back({20, 5});
    show(lamps, all);
    int lit = 0;
    for (int place = 0; place < Lamps::kMost; place++) lit += lamps.at(place).sum() > 0;
    check(lit == Lamps::kMost, "there are never more than eight");
}

// One that is announced before it shines lets another fade first.
void test_slow() {
    Lamps lamps;
    std::vector<Given> all;
    for (int i = 1; i <= 8; i++) all.push_back({i, static_cast<float>(i)});
    show(lamps, all, true);
    all.push_back({20, 9, false, true});
    float last = 1;
    bool gentle = true;
    int steps = 0;
    for (; light_of(lamps, 20) < 1 && steps < 50; steps++) {
        show(lamps, all);
        gentle = gentle && last - light_of(lamps, 1) < 0.11f && (light_of(lamps, 1) == 0 || light_of(lamps, 20) == 0);
        last = light_of(lamps, 1);
    }
    check(gentle && steps > 15 && steps < 25, "a lamp that comes slowly waits until another has made room for it");
    all.pop_back();
    show(lamps, all);
    check(light_of(lamps, 1) < 0.2f, "which comes back as softly");
    for (steps = 0; steps < 12; steps++) show(lamps, all);
    check(light_of(lamps, 1) == 1, "when the other has gone");
}

// A flame wanders, but what keeps its light away was found for the place where it rests.
void test_strays() {
    Lamps lamps;
    const auto show_aside = [&](float aside, bool jumped, float up = 0) {
        Lamp lamp = lamp_at(100);
        lamp.fixed = true;
        lamp.strays[0] = aside;
        lamp.strays[2] = up;
        lamps.begin(jumped);
        lamps.add(1, lamp, 1);
        lamps.choose();
    };
    show_aside(0, true);
    check(!lamps.at(0).wanders, "a lamp is still at first");
    show_aside(1.5f, false);
    check(lamps.at(0).x == 101.5f && lamps.rests(0).x == 100, "the light of a flame comes from where that is, and its lamp is known by where it rests");
    check(lamps.at(0).fixed, "which counts as standing still");
    lamps.look_back(0.5f);
    check(is_near(lamps.at(0).x, 100.75), "between two steps it is between the places of both");
    show_aside(0, false);
    check(lamps.at(0).wanders && !lamps.at(0).swings, "it counts as one that wanders, also while it is right above its place");
    show_aside(3, false, -3);
    check(!lamps.at(0).swings, "nor does a flame swing that ducks and leans away");
    show_aside(4, false);
    check(lamps.at(0).swings && lamps.at(0).fixed, "what hangs on a chain and strays further swings, and stands still all the same");
    for (int i = 0; i < 29; i++) show_aside(1, false);
    check(lamps.at(0).swings, "between two swings, too");
    show_aside(1, false);
    check(!lamps.at(0).swings, "until it has been calm for half a second");
    Lamp calm, wild;
    calm.wander(0.1f, 0, 0);
    wild.wander(-4, 1.5f, 3);
    check(calm.strays[0] > 0.09f && calm.strays[0] <= 0.1f, "a little is what it is");
    check(std::hypot(wild.strays[0], wild.strays[1], wild.strays[2]) <= 0.5f && wild.strays[0] < -0.35f, "and much no more than half a pixel, or all shadows would tremble");
}

void test_shadows() {
    Lamps lamps;
    std::vector<Given> all{{1, 9}, {2, 8, true}, {3, 7, true}, {4, 6, true}, {5, 5, true}, {6, 4, true}};
    show(lamps, all, true);
    std::set<int> casting;
    for (int place = 0; place < Lamps::kShadows; place++) {
        check(lamps.shadow(place) == 1, "the first places throw shadows");
        casting.insert(static_cast<int>(lamps.at(place).x));
    }
    check(casting == std::set<int>{2, 3, 4, 5}, "and belong to the strongest that can");
    check(place_of(lamps, 1) >= Lamps::kShadows, "others come behind them");
    const int place = place_of(lamps, 3);

    all[1].weight = 2;  // the lamp 2 gets weak, and 6 takes its shadows
    bool stays = true, gentle = true;
    float before[Lamps::kShadows] = {1, 1, 1, 1};
    for (int i = 0; i < 40; i++) {
        show(lamps, all);
        stays = stays && place_of(lamps, 3) == place && lamps.shadow(place) == 1;
        for (int at = 0; at < Lamps::kShadows; at++) {
            gentle = gentle && std::fabs(lamps.shadow(at) - before[at]) < 0.11f;
            before[at] = lamps.shadow(at);
        }
    }
    check(stays, "whose shadows stay in their place while others change");
    check(gentle, "and none comes or goes at once");
    check(place_of(lamps, 6) < Lamps::kShadows && place_of(lamps, 2) >= Lamps::kShadows, "in the end the stronger one throws them");
}

// Every second place has its shadows in the same colour of their canvas.
void test_colours_of_shadows() {
    Lamps lamps;
    show(lamps, {{1, 9, true}, {2, 8, true}}, true);
    check(place_of(lamps, 1) % 2 != place_of(lamps, 2) % 2, "two lamps do not share a colour for their shadows");
    show(lamps, {{1, 9, true}, {2, 8, true}, {3, 7, true}});
    show(lamps, {{1, 9, true}, {3, 7, true}});
    show(lamps, {{1, 9, true}, {3, 7, true}, {4, 6, true}});
    check(place_of(lamps, 1) % 2 != place_of(lamps, 4) % 2 || place_of(lamps, 1) % 2 != place_of(lamps, 3) % 2, "three do only if there is no other way");
}

void test_no_lamps() {
    Lamps lamps;
    show(lamps, {}, true);
    bool dark = true;
    for (int place = 0; place < Lamps::kMost; place++) dark = dark && lamps.at(place).sum() == 0;
    for (int place = 0; place < Lamps::kShadows; place++) dark = dark && lamps.shadow(place) == 0;
    check(dark, "a room without lamps has none");
}

// What has light of its own, as the storey over a wall, gets that in the places of the weakest, and all others stay.
void test_others() {
    Lamps lamps;
    const std::vector<Lamp> others{lamp_at(101), lamp_at(102)};
    const auto count = [&] {
        int own = 0, kept = 0;
        for (const Lamp* const lamp : lamps.with(others)) {
            own += lamp == &others[0] || lamp == &others[1];
            kept += lamp->sum() > 0 && lamp->x < 100;
        }
        return own * 100 + kept;
    };
    show(lamps, {{1, 9}, {2, 8}, {3, 7}}, true);
    check(count() == 203, "lights of its own take empty places as long as there are some");
    std::vector<Given> many;
    for (int i = 1; i <= Lamps::kMost; i++) many.push_back({i, static_cast<float>(20 - i)});
    show(lamps, many, true);
    check(count() == 200 + Lamps::kMost - 2, "and those of two lamps when there are none");
    const std::array<const Lamp*, Lamps::kMost> same = lamps.with({});
    bool are_same = true;
    for (int i = 0; i < Lamps::kMost; i++) are_same = are_same && same[static_cast<size_t>(i)] == &lamps.at(i);
    check(are_same, "without any nothing changes");
}

// --- The camera ------------------------------------------------------------------------------------------------------

// Where a matrix and the lens put a point, in pixels of the flat picture.
TiltedCamera::Point through(const Matrix& view, const Matrix& projection, double x, double y, double z) {
    const Matrix whole = view * projection;
    const auto at = [&](int column) { return x * whole.at[column] + y * whole.at[4 + column] + z * whole.at[8 + column] + whole.at[12 + column]; };
    const double far = at(3);
    // A surface shows what is up as its lower rows, which the matrices have taken into account.
    return {(at(0) / far + 1) * TiltedCamera::kWidth / 2, (at(1) / far + 1) * TiltedCamera::kHeight / 2, 1};
}

void test_floor() {
    TiltedCamera camera;
    camera.x = 300;
    camera.y = 500;
    camera.aim(0);
    const double left = camera.x, middle = camera.x + TiltedCamera::kWidth / 2, bottom = camera.y + TiltedCamera::kHeight;
    check(is_near(camera.project(middle, bottom, 0).y, TiltedCamera::kHeight), "the floor meets the bottom of the picture");
    check(is_near(camera.project(middle, camera.y, 0).y, 0), "and its top where a room goes on");
    check(is_near(camera.project(middle, camera.y + 100, 0).x, TiltedCamera::kWidth / 2), "the middle stays in the middle");
    check(camera.project(left, bottom, 0).size > camera.project(left, camera.y, 0).size, "what is nearer is larger");
    camera.aim(1);
    check(is_near(camera.project(middle, camera.y, kWallHeight).y, 0), "at the end of a room the top of the picture meets the raised wall");
}

void test_one_place() {
    TiltedCamera camera;
    camera.x = 40;
    camera.y = 900;
    camera.aim(0.4);
    bool same = true;
    for (const double height : {-22.0, 0.0, 34.0}) {
        for (const double x : {40.0, 100.0, 290.0}) {
            for (const double y : {900.0, 1010.0, 1120.0}) {
                const TiltedCamera::Point asked = camera.project(x, y, height);
                const TiltedCamera::Point raised = through(camera.ground(), camera.projection(), x, y, height);
                const TiltedCamera::Point spread = through(camera.ground(height), camera.projection(), x, y, 0);
                Spot spot;
                spot.y = spot.order = y;
                spot.z = height;
                spot.foot = y;
                const TiltedCamera::Point standing = through(camera.standing(spot, x), camera.projection(), x, y, 0);
                for (const TiltedCamera::Point& other : {raised, spread, standing}) {
                    same = same && is_near(other.x, asked.x, 0.01) && is_near(other.y, asked.y, 0.01);
                }
            }
        }
    }
    check(same, "raised faces, flat pictures and what stands meet where the camera says that a point is");
}

// Light at the tip of a sword has to be where the picture shows that tip.
void test_above() {
    TiltedCamera camera;
    camera.x = 40;
    camera.y = 900;
    camera.aim(1);
    bool same = true;
    for (const double height : {-22.0, 0.0}) {
        for (const double x : {50.0, 168.0, 280.0}) {
            for (const double y : {930.0, 1010.0, 1120.0}) {
                Spot spot;
                spot.y = spot.foot = y;
                spot.z = height;
                for (const double up : {-3.0, 12.0, 40.0}) {
                    const TiltedCamera::Above above = camera.above(x, y, height, up);
                    const TiltedCamera::Point found = camera.project(above.x, y, above.z), pixel = through(camera.standing(spot, x), camera.projection(), x, y - up, 0);
                    same = same && is_near(found.x, pixel.x, 0.01) && is_near(found.y, pixel.y, 0.01);
                }
            }
        }
    }
    check(same, "over a foot in the room there is a point for each pixel of an upright picture");
}

void test_passage() {
    constexpr int kSteps = 64;
    double last = 0, furthest = 0;
    bool goes_on = true;
    for (int i = 0; i <= kSteps; i++) {
        const double part = static_cast<double>(i) / kSteps, now = TiltedCamera::passage(part);
        goes_on = goes_on && now >= last;
        furthest = std::max(furthest, std::fabs(now - part));
        last = now;
    }
    check(is_near(TiltedCamera::passage(0), 0) && is_near(TiltedCamera::passage(1), 1), "from room to room the camera begins and ends where the game's does");
    check(goes_on && furthest < 0.125, "never goes back, and is never far from that one");
    check(1 - TiltedCamera::passage(0.9) < 0.03, "and it arrives softly");
}

void test_what_stands() {
    TiltedCamera camera;
    camera.aim(1);
    Spot spot;
    spot.y = spot.foot = spot.order = 120;
    const Matrix view = camera.standing(spot, 100), lens = camera.projection();
    const TiltedCamera::Point foot = through(view, lens, 100, 120, 0), head = through(view, lens, 100, 100, 0), side = through(view, lens, 120, 120, 0);
    check(is_near(foot.x, head.x), "what stands is upright");
    check(is_near(foot.y - head.y, side.x - foot.x, 0.01), "and keeps its shape");
    const TiltedCamera::Point mirrored = through(camera.mirrored(spot, 100, 0), lens, 100, 100, 0);
    check(is_near(mirrored.y - foot.y, foot.y - head.y, 0.01) && is_near(mirrored.x, foot.x), "the floor mirrors it under its feet");
}

void test_behind_the_eye() {
    TiltedCamera camera;
    camera.aim(1);
    double last = 0;
    bool falls = true;
    for (double y = 0; y < 5000; y += 50) {
        const TiltedCamera::Point at = camera.project(100, y, 0);
        falls = falls && at.y >= last && at.size > 0;
        last = at.y;
    }
    check(falls && last > 2 * TiltedCamera::kHeight, "what lies behind the eye is below the picture and not above it");
}

// A view of another size and tilt, for a place that is no room.
void test_shot() {
    TiltedCamera camera;
    TiltedCamera::Shot shot;
    shot.x = 352;
    shot.y = 140;
    shot.z = 38;
    shot.away = 1000;
    shot.tilt = 61;
    shot.width = 400;
    shot.height = 300;
    shot.north = -100;
    shot.south = 480;
    camera.take(shot);
    const TiltedCamera::Point middle = camera.project(352, 140, 38), side = camera.project(402, 140, 38);
    check(is_near(middle.x, 200) && is_near(middle.y, 150), "the point that a shot looks at is in the middle of its picture");
    check(is_near(side.x - middle.x, 50) && is_near(middle.size, 1), "and as large there as it says");
    check(is_near(camera.north(), -100) && is_near(camera.south(), 480), "it knows which rows of the floor it shows");
    shot.up = 37;
    TiltedCamera higher;
    higher.take(shot);
    bool is_same = is_near(higher.north(), -100) && is_near(higher.south(), 480);
    for (double y = -100; y <= 480; y += 58) {
        const TiltedCamera::Point here = camera.project(300, y, 20), there = higher.project(300, y, 20);
        is_same = is_same && is_near(here.x, there.x) && is_near(here.y - 37, there.y) && is_near(here.size, there.size);
    }
    check(is_same, "all of it can stand higher in the picture, and nothing else is different");
    const TiltedCamera::Way eye = camera.eye();
    check(is_near(std::hypot(eye.x - 352, eye.y - 140, eye.z - 38), 1000), "the eye is as far away as it says");
    Spot spot;
    spot.y = spot.foot = spot.order = 200;
    const auto shown = [&](const Matrix& view, double x, double y, double z) {
        const Matrix whole = view * camera.projection();
        const auto at = [&](int column) { return x * whole.at[column] + y * whole.at[4 + column] + z * whole.at[8 + column] + whole.at[12 + column]; };
        return TiltedCamera::Point{(at(0) / at(3) + 1) * 200, (at(1) / at(3) + 1) * 150, 1};
    };
    const TiltedCamera::Point foot = shown(camera.standing(spot, 300), 300, 200, 0), head = shown(camera.standing(spot, 300), 300, 176, 0),
                              beside = shown(camera.standing(spot, 300), 324, 200, 0), floor = camera.project(300, 200, 0), raised = shown(camera.ground(), 300, 200, 20);
    check(is_near(foot.x, floor.x, 0.01) && is_near(foot.y, floor.y, 0.01), "what stands meets the floor in it");
    check(is_near(foot.y - head.y, beside.x - foot.x, 0.01), "and keeps its shape");
    check(is_near(raised.y, camera.project(300, 200, 20).y, 0.01), "raised faces are where the camera says");
}

// --- Moods -----------------------------------------------------------------------------------------------------------

void test_moods() {
    bool light = true;
    const auto look = [&](const Mood& mood) {
        const auto has = [](const Colour& colour) { return colour.red + colour.green + colour.blue; };
        // Nobody may get lost: a white figure has at least a third of its brightness left without any lamp.
        light = light && has(mood.ambient) + has(mood.key) > 1 && mood.saturation > 0.5f && mood.glow >= 0 && mood.haze_strength <= 1;
    };
    for (int floor = 0; floor <= 13; floor++) {
        look(mood_of(floor));
        look(mood_of_a_boss(floor));
        look(mood_of_a_camp(floor));
    }
    look(mood_of_a_house());
    check(light, "every floor, boss and camp has a mood in which something can be seen");
    const Mood &a = mood_of(3), &b = mood_of(7), half = mix(a, b, 0.5f);
    check(is_near(mix(a, b, 0).ambient.red, a.ambient.red) && is_near(mix(a, b, 1).ambient.red, b.ambient.red), "moods can be mixed");
    check(is_near(half.key.green, (a.key.green + b.key.green) / 2) && is_near(half.halo, (a.halo + b.halo) / 2), "in every number");
}

}  // namespace

int main() {
    test_reach();
    test_strongest();
    test_slow_pictures();
    test_sudden();
    test_slow();
    test_strays();
    test_shadows();
    test_colours_of_shadows();
    test_no_lamps();
    test_others();
    test_floor();
    test_one_place();
    test_above();
    test_passage();
    test_what_stands();
    test_behind_the_eye();
    test_shot();
    test_moods();
    return result();
}
