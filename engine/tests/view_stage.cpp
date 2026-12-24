// What a staged moment may ask of the picture (view/stage.h), how the camera comes near for it (view/camera.h), the way through a hole in a
// wall (view/door.h), and where puddles show the castle (view/far_castle.h).
#include <cmath>

#include "system_checks.h"
#include "view/camera.h"
#include "view/door.h"
#include "view/far_castle.h"
#include "view/stage.h"

using namespace beyond;

namespace {

bool is_near(double a, double b, double most = 0.001) { return std::fabs(a - b) <= most; }

void test_going() {
    Ease ease;
    ease.go(false, 10, 20);
    check(ease.part == 0, "nothing goes below its beginning");
    for (int i = 0; i < 5; i++) ease.go(true, 10, 20);
    check(is_near(ease.part, 0.5f) && is_near(ease.soft(), 0.5f), "in half of its time it is half there");
    ease.go(true, 10, 20);
    check(is_near(ease.part, 0.6f), "it goes evenly");
    for (int i = 0; i < 30; i++) ease.go(true, 10, 20);
    check(ease.part == 1 && ease.soft() == 1, "nor beyond its end");
    ease.go(false, 10, 20);
    check(is_near(ease.part, 0.95f) && ease.soft() > 0.99f, "it comes back in a time of its own, and begins softly");
    check(part_of(5, 0, 10) == 0.5f && part_of(-3, 0, 10) == 0 && part_of(30, 0, 10) == 1, "a part of a way is known");
    check(part_of(2, 10, 0) == 0.8f && part_of(12, 10, 0) == 0, "also of one that leads back");
}

Spotlight dark(float outside, float blur = 0) {
    Spotlight spot;
    spot.reach = 100 * outside;
    spot.outside = {outside, outside, outside};
    spot.blur = blur;
    return spot;
}

void test_stage() {
    Stage stage;
    check(stage.is_plain(), "an empty stage changes nothing");
    stage.show(dark(0.5f));
    stage.show(dark(0.2f));
    stage.show(dark(0.8f, 0.3f));
    check(stage.spot.outside.red == 0.2f && stage.spot.reach == 20, "of several spotlights the darkest one counts");
    check(!stage.is_plain(), "and the lens has something to do");

    stage.add(3, {10, 20, -22}, 8, 60, {1, 0.5f, 0.2f}, 0.1f, Stage::kAllShades);
    stage.add(4, {10, 20, 0}, 8, 60, {0, 0, 0});
    check(stage.lights.size() == 1 && stage.lights[0].name == 3 && stage.lights[0].lamp.z == -14 && stage.lights[0].lamp.casts,
          "a light stands over the floor of its place, and one without light is none");
    stage.add(5, {10, 20, 0}, 8, 60, {1, 0.5f, 0.2f}, 0, Stage::kShadesOfThings);
    check(!stage.lights[0].lamp.on_scenery && stage.lights[1].lamp.casts && stage.lights[1].lamp.on_scenery, "one in a wall gets no shadow of the wall");
    stage.step_back(0.4f);
    stage.step_back(0.2f);
    check(stage.back == 0.4f, "the room steps back as far as one of them wants");
    stage.glows.push_back({});
    stage.castle = 1;
    stage.near = 1.2f;
    stage.found = 7;
    stage.brought_out = 1;
    stage.ways.push_back({3, {1, 1, 1}});
    stage.sparks.push_back({});
    stage.lamps = 0.5f;
    stage.light = {0.5f, 0.5f, 0.5f};
    stage.fires = 100;
    stage.edges = {0.5f, 4, {1, 1, 1}};
    stage.stair.light = 1;
    stage.clear();
    check(stage.is_plain() && stage.lights.empty() && stage.glows.empty() && stage.castle == 0 && stage.near == 1 && stage.back == 0,
          "for the next picture everything is as before");
    check(stage.found == 0 && stage.brought_out == 0 && stage.ways.empty() && stage.sparks.empty() && stage.lamps == 1 && stage.light.red == 1,
          "nothing is held up, no light comes through a door, and nothing flies");
    check(stage.edges.much == 0 && stage.stair.light == 0 && stage.fire_at(5000, 5000) == 1, "no mist, no stair, and all fires burn");

    stage.spot.at = {100, 100, 0};
    stage.fires = 60;
    check(stage.fire_at(110, 100) == 1 && stage.fire_at(100, 170) == 0, "those near the place of the spotlight burn, the others are out");
    const float close = stage.fire_at(140, 100), far = stage.fire_at(150, 100);
    check(close < 1 && far > 0 && close > far, "and between them they get smaller");
    stage.clear();

    stage.veil.much = 0.5f;
    check(!stage.is_plain(), "a veil is something to do for the lens");
    stage.clear();
    stage.squares.much = 0.3f;
    check(!stage.is_plain(), "so are squares");

    stage.clear();
    stage.spot.outside = {0, 0, 0};
    check(!stage.is_black(), "with a light around the hero the picture is not black");
    stage.spot.inside = 0;
    check(stage.is_black(), "without it it is");
    stage.stair.light = 0.5f;
    check(!stage.is_black(), "but not while one sees him on the stair");
}

void test_between() {
    const Spotlight from = dark(1), to = dark(0.2f, 0.8f), half = mix(from, to, 0.5f);
    check(is_near(half.outside.green, 0.6f) && is_near(half.blur, 0.4f) && is_near(half.reach, 60), "between two spotlights there is one in the middle");
    check(is_near(mix(from, to, 1).reach, to.reach) && is_near(mix(from, to, 0).blur, 0), "and at both ends these themselves");
}

// The camera comes near to a place in the picture. That stays where it is, and everything else goes away from it evenly.
void test_coming_near() {
    TiltedCamera camera;
    const TiltedCamera::Point place = camera.project(100, 60, 5), other = camera.project(180, 170, 0);
    camera.come_near(place, 1.25);
    const TiltedCamera::Point after = camera.project(100, 60, 5), moved = camera.project(180, 170, 0);
    check(is_near(after.x, place.x) && is_near(after.y, place.y), "what the camera comes near to stays in its place");
    check(is_near(moved.x - place.x, (other.x - place.x) * 1.25) && is_near(moved.y - place.y, (other.y - place.y) * 1.25), "the rest gets larger around it");
    check(is_near(after.size, place.size * 1.25), "and so do things");
    camera.come_near({}, 1);
    const TiltedCamera::Point back = camera.project(180, 170, 0);
    check(back.x == other.x && back.y == other.y && back.size == other.size, "it comes back exactly");
    camera.come_near(place, 0.5);
    check(camera.project(180, 170, 0).x == other.x, "and never goes further away than it was");
}

// The castle's outer wall ends at its foot. A hole there is as deep as a door, only without a frame.
void test_hole() {
    Door hole;
    hole.x = 152;
    hole.y = 48;
    hole.down = -1;
    hole.hole = true;
    check(hole.inside(168, 73) == 0, "whoever stands before a hole is not in it");
    check(hole.inside(168, 60) == 12 && hole.inside(168, 40) == 32, "but behind the wall's foot, deeper and deeper");
    check(hole.inside(150, 60) == 0 && hole.inside(186, 60) == 0, "and beside it there is only the wall");
}

// What it needs of the picture around its middle is 40 pixels wide and 50 high at this size.
void test_castle() {
    constexpr float kSize = 0.4f, kTop = 121;
    Pools pools(256, 224);
    check(pools.at(100, 100) == Pools::kNothing && pools.at(-1, 100) == Pools::kNothing && pools.at(100, 300) == Pools::kNothing, "at first no ground shows the sky, and none outside");
    const auto lay = [&](float left, float top, float right, float bottom, Pools::Shows shows) {
        for (float y = top; y < bottom; y += 3) {
            for (float x = left; x < right; x += 3) pools.set(x, y, shows);
        }
    };
    lay(24, 60, 90, 150, Pools::kInLightning);
    const FarCastle::Place on_earth = FarCastle::find_place(pools, kSize);
    check(on_earth.middle > 40 && on_earth.middle < 74, "the castle is seen in wet earth where there is no water");
    lay(156, 78, 240, 138, Pools::kAlways);
    const FarCastle::Place place = FarCastle::find_place(pools, kSize);
    check(place.middle > 172 && place.middle < 224, "but water is better");
    check(place.foot > 60 && place.foot + kTop * kSize < 140, "and shows it up to its highest roof");
    check(place.side == 1, "lightning goes down beside it where more of the sky is seen");
}

}  // namespace

int main() {
    test_going();
    test_stage();
    test_between();
    test_coming_near();
    test_hole();
    test_castle();
    return result();
}
