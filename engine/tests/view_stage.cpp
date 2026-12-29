// What a staged moment may ask of the picture (view/stage.h), how the camera comes near for it (view/camera.h), the way through a hole in a
// wall (view/door.h), where puddles show the castle (view/far_castle.h), and for how long the view lingers (view/linger.h).
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "system_checks.h"
#include "view/camera.h"
#include "view/door.h"
#include "view/far_castle.h"
#include "view/linger.h"
#include "view/stage.h"
#include "view/stairwell.h"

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
    check(!stage.lights[0].lamp.on_scenery && stage.lights[1].lamp.casts && stage.lights[1].lamp.on_scenery && !stage.lights[1].lamp.enters, "what one stands on throws no shadow");
    stage.add(6, {10, 20, 0}, 8, 60, {1, 0.5f, 0.2f}, 0, Stage::kThroughWalls);
    check(stage.lights[2].lamp.casts && stage.lights[2].lamp.enters, "and nothing of a wall does in what comes through its door");
    stage.step_back(0.4f);
    stage.step_back(0.2f);
    check(stage.back == 0.4f, "the room steps back as far as one of them wants");
    stage.glows.push_back({});
    stage.castle = 1;
    stage.near = 1.2f;
    stage.low = 1;
    stage.found = 7;
    stage.brought_out = 1;
    stage.ways.push_back({3, {1, 1, 1}});
    stage.sparks.push_back({});
    stage.lamps = 0.5f;
    stage.light = {0.5f, 0.5f, 0.5f};
    stage.fires = 100;
    stage.edges = {0.5f, 4, {1, 1, 1}};
    stage.stair.light = 1;
    stage.instead = {40, 60, 8};
    check(stage.has_better(44, 57) && !stage.has_better(50, 60), "a lamp of the game goes out where the moment has a better light, and only there");
    stage.clear();
    check(stage.is_plain() && stage.lights.empty() && stage.glows.empty() && stage.castle == 0 && stage.near == 1 && stage.low == 0 && stage.back == 0,
          "for the next picture everything is as before");
    check(stage.found == 0 && stage.brought_out == 0 && stage.ways.empty() && stage.sparks.empty() && stage.lamps == 1 && stage.light.red == 1,
          "nothing is held up, no light comes through a door, and nothing flies");
    check(stage.edges.much == 0 && stage.stair.light == 0 && stage.fire_at(5000, 5000) == 1 && !stage.has_better(40, 60),
          "no mist, no stair, and all fires and lamps burn");

    stage.spot.at = {100, 100, 0};
    stage.fires = 60;
    check(stage.fire_at(110, 100) == 1 && stage.fire_at(100, 170) == 0, "those near the place of the spotlight burn, the others are out");
    const float close = stage.fire_at(140, 100), far = stage.fire_at(150, 100);
    check(close < 1 && far > 0 && close > far, "and between them they get smaller");
    check(is_near(stage.glow_at(110, 100), 1) && stage.glow_at(100, 170) == 0, "without a past what burns glows, and what does not is dark");
    stage.burnt.assign(Stage::kGlows / 2, 60);
    check(is_near(stage.glow_at(100, 170), 0.5f) && stage.glow_at(110, 100) == 1, "the coals of one that has gone out glow for a while");
    const float before = stage.glow_at(100, 170);
    stage.burnt.push_back(60);
    check(stage.glow_at(100, 170) < before, "less and less");
    stage.burnt.assign(Stage::kGlows, 60);
    check(stage.glow_at(100, 170) == 0, "until they are dark");
    stage.fires = 100;
    check(stage.glow_at(100, 170) == stage.fire_at(100, 170) && stage.glow_at(100, 170) > 0, "and when it burns again they are at once as it is");
    stage.clear();
    check(stage.burnt.empty() && stage.glow_at(100, 170) == 1, "the next picture knows nothing of all that");

    stage.veil.much = 0.5f;
    check(!stage.is_plain(), "a veil is something to do for the lens");
    stage.clear();
    stage.squares.much = 0.3f;
    check(!stage.is_plain(), "so are squares");
    stage.squares.wide = 4;
    const Stage::Squares::Count count = stage.squares.in(256, 224);
    check(count.across > 256 / 8.0f && count.across < 256 / 2.0f && is_near(count.across * 224, count.down * 256) && count.halfway >= 0 && count.halfway <= 1,
          "that are as wide as they are high, and about four pixels of the game");
    stage.squares.wide = 8;
    check(is_near(stage.squares.in(256, 224).across, count.across / 2), "twice as wide there are half as many");

    stage.clear();
    stage.spot.outside = {0, 0, 0};
    check(!stage.is_black(), "with a light around the hero the picture is not black");
    stage.spot.inside = 0;
    check(stage.is_black(), "without it it is");
    stage.stair.light = 0.5f;
    check(!stage.is_black(), "but not while one sees him on the stair");
}

void test_beside() {
    Stage stage;
    check(stage.beside(0.3f) == 1 && stage.beside(3) == 1, "beside a picture as ever its light goes on");
    stage.spot = dark(0);
    check(stage.beside(1.2f) == 0 && stage.beside(0.1f) == 1, "beside the dark there is none, but where the light around him reaches the edge");
    stage.spot.inside = 0;
    check(stage.beside(0.1f) == 0, "and beside a black picture there is none at all");
    stage.stair.light = 1;
    const float bright = stage.beside(0.1f);
    stage.stair.light = 0.1f;
    check(bright == 1 && stage.beside(0.1f) < 0.1f, "that of the stair goes out with him");
    stage.clear();
    stage.edges.much = 0.5f;
    check(stage.beside(1) == 0, "and mist runs out into black");
}

void test_between() {
    const Spotlight from = dark(1), to = dark(0.2f, 0.8f), half = mix(from, to, 0.5f);
    check(is_near(half.outside.green, 0.6f) && is_near(half.blur, 0.4f) && is_near(half.reach, 60), "between two spotlights there is one in the middle");
    check(is_near(mix(from, to, 1).reach, to.reach) && is_near(mix(from, to, 0).blur, 0), "and at both ends these themselves");
}

// The camera comes near to a place in the picture. That stays where it is, and everything else goes away from it evenly.
void test_coming_near() {
    TiltedCamera camera;
    const TiltedCamera original = camera;
    const TiltedCamera::Point place = camera.project(100, 60, 5), other = camera.project(180, 170, 0);
    camera.come_near(place, 1.25);
    check(!camera.same_projection(original), "coming near moves the roof even with the eye in the same place");
    const TiltedCamera::Point after = camera.project(100, 60, 5), moved = camera.project(180, 170, 0);
    check(is_near(after.x, place.x) && is_near(after.y, place.y), "what the camera comes near to stays in its place");
    check(is_near(moved.x - place.x, (other.x - place.x) * 1.25) && is_near(moved.y - place.y, (other.y - place.y) * 1.25), "the rest gets larger around it");
    check(is_near(after.size, place.size * 1.25), "and so do things");
    camera.come_near({}, 1);
    const TiltedCamera::Point back = camera.project(180, 170, 0);
    check(back.x == other.x && back.y == other.y && back.size == other.size, "it comes back exactly");
    camera.come_near(place, 0.5);
    check(camera.project(180, 170, 0).x == other.x, "and never goes further away than it was");
    // As Stage::low wants it
    camera.come_near({place.x, camera.height(), 1}, 1.25);
    const TiltedCamera::Point higher = camera.project(100, 60, 5), risen = camera.project(180, 170, 0);
    check(higher.y < place.y && risen.y < other.y && place.y - higher.y > other.y - risen.y, "around the lower edge everything rises, the more the higher it is");
}

void test_roof_corners() {
    TiltedCamera camera;
    TiltedCamera::Follow eye;
    camera.take(eye);
    const TiltedCamera first = camera;
    check(camera.same_projection(first), "a steady eye keeps its picture of the roof");
    eye.turn += 0.1;
    camera.take(eye);
    check(!camera.same_projection(first), "even a slight turn moves the roof");
    const auto straight = camera;
    Leaning lean;
    lean.sides[Leaning::kWest] = lean.above[Leaning::kWest] = 0.25;
    camera.lean(lean);
    check(!camera.same_projection(straight), "a leaning wall moves the corners");
    const TiltedCamera::Position points[] = {{0, 0, 0}, {-500, 0, 0}, {500, 0, 0}, {0, 500, 0}};
    TiltedCamera::Projected shown[4];
    camera.project_corners(points, shown, 4, 8);
    check(shown[0].outside == 0 && (shown[1].outside & 1) && (shown[2].outside & 2) && shown[3].outside == 16,
          "each edge and the near plane clip only their own side");
    for (int i = 0; i < 3; ++i) {
        const auto p = points[i];
        const auto at = camera.project(p.x, p.y, p.z);
        check(shown[i].x == static_cast<float>(at.x) && shown[i].y == static_cast<float>(at.y) && shown[i].depth == camera.far_of(p.x, p.y, p.z),
              "a group of corners projects as its members do separately");
    }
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
    // He goes in with a pixel and a half in a step. The game's own circle takes him from the player only 20 pixels further.
    constexpr double kStep = 1.5, kTakes = 20;
    double before = 0, most = 0;
    for (double deep = 0; deep < kTakes; deep += kStep) {
        most = std::max(most, Door::dark_in_hole(deep) - before);
        before = Door::dark_in_hole(deep);
    }
    check(Door::dark_in_hole(0) == 0 && most < 0.2, "he gets dark on his way in, and not at once");
    check(Door::dark_in_hole(kTakes / 2 + kStep) == 1, "and is as dark as the hole long before nobody sees him any more");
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

// The game makes the next floor right after the last picture of the hero going down. That takes up to 0.7 s on a small handheld, which leaves out up
// to three of four pictures, and all that time the one before it stays.
void test_linger() {
    Linger linger;
    check(!linger.goes_on() && linger.passed() == 0, "the game waits for nothing by itself");
    linger.ask(5);
    check(linger.goes_on(), "but for this moment");
    linger.pass(2);
    linger.pass(2);
    check(linger.goes_on() && linger.passed() == 4, "until its time has passed");
    linger.pass(2);
    check(!linger.goes_on() && linger.passed() == 6, "a slow device shows it in fewer pictures");
    linger.ask(5);
    linger.stop();
    check(!linger.goes_on() && linger.passed() == 6, "whoever has seen enough goes on");
    for (int rate : {10, 30, 60}) {
        Linger flight;
        flight.fly(370);
        int pictures = 0;
        while (flight.goes_on() && pictures < 400) {
            const double seconds = static_cast<double>(++pictures) / rate;
            flight.pass(flight.advance(std::min(4, 60 / rate), seconds, false));
        }
        check(flight.passed() == 370 && pictures == (370 * rate + 59) / 60, "the roof flight lasts 370 sixtieths at " + std::to_string(rate));
    }
    Linger sampled;
    sampled.fly(370);
    check(sampled.advance(1, -1, false) == 1, "a recording keeps every picture of the flight");
    for (int i = 0; i < 3; ++i) sampled.pass(sampled.advance(1, -1, true));
    check(!sampled.goes_on() && sampled.passed() == 370, "hidden samples leave the same clock for the next picture");
    sampled.ask(9);
    check(sampled.advance(1, 0.25, true) == 1, "the stair after a flight keeps its own pace");
    linger.switch_off();
    linger.ask(5);
    check(!linger.goes_on(), "and whoever never wants to see it does not");
}

// The way down as the view sees it (Staging::go_down): his pictures go by with the steps of the game, which stands still while the view lingers on the
// stair. Whoever is in a hurry ends that after so many sixtieths of a second. Each picture is `every` of them after the last one.
void go_down(int hurry, int every) {
    const std::string name = "way down, ended after " + std::to_string(hurry) + ", every " + std::to_string(every) + ": ";
    const float even = 0.21f * static_cast<float>(every);  // the most that may change from one picture to the next
    bool is_hidden = true, is_even = true;
    int seen = 0, waited = 0, black = 0;
    float picture = 0, brightest = 0;
    Stairwell::Passage last;
    Linger linger;
    for (int time = 0; picture < Stairwell::kLastPicture; time++) {
        const bool on_stair = picture >= Stairwell::kBegins;
        if (on_stair && seen == 0) linger.ask(Stairwell::kLingers);
        seen += on_stair;
        const Stairwell::Passage way = Stairwell::leaving(picture, static_cast<float>(seen));
        if (time % every == 0) {
            is_even = is_even && std::fabs(way.dark - last.dark) < even && std::fabs(way.light - last.light) < even && way.next >= last.next;
            last = way;
        }
        is_hidden = is_hidden && (way.light == 0 || way.dark == 1);
        brightest = std::max(brightest, way.light);
        black = way.light == 0 && way.dark == 1 ? black + 1 : 0;
        if (linger.goes_on() && ++waited == hurry) linger.stop();
        if (linger.goes_on()) linger.pass(1);
        else picture += Stairwell::kPicturesInStep;
    }
    check(is_hidden, name + "the stair is only seen when his room is dark");
    check(brightest == 1 && is_even, name + "its light comes and goes softly");
    check(black > 4, name + "when the game makes the next floor, nothing has been seen for some pictures: " + std::to_string(black));
    check(last.next > 0.95f, name + "the light of the next floor has reached him");
    const int wanted = Stairwell::kSeen - Stairwell::kLingers + std::min(hurry, Stairwell::kLingers), is = seen - black;
    check(std::abs(is - wanted) <= 2, name + "it is seen for so long: " + std::to_string(is) + " instead of " + std::to_string(wanted));
}

void test_way_down() {
    for (const int every : {1, 2, 4}) {
        for (const int hurry : {1, 2, 5, 20, 40, 1000}) go_down(hurry, every);
    }
    constexpr int kLeftOut = 4;
    constexpr float kMoves = 70;  // steps after the change he can be moved again
    const Stairwell::Passage first = Stairwell::arriving(0), then = Stairwell::arriving(kMoves);
    check(first.dark == 1 && first.light == 0 && Stairwell::arriving(kLeftOut).dark == 1, "the first pictures of the next floor are black, too");
    check(then.dark == 0 && Stairwell::arriving(kMoves / 2).dark < 0.5f, "and its room is there before he can be moved");
}

int main() {
    test_going();
    test_stage();
    test_beside();
    test_between();
    test_coming_near();
    test_roof_corners();
    test_hole();
    test_castle();
    test_linger();
    test_way_down();
    return result();
}
