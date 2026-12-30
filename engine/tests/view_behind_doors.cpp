// What an open door tells of the room behind it (view/behind_doors.h): the colour of the light there, and what falls on the threshold.
#include <algorithm>
#include <cmath>

#include "system_checks.h"
#include "view/behind_doors.h"
#include "view/stage.h"

using namespace beyond;

namespace {

constexpr Colour kFire{0.74f, 0.46f, 0.22f}, kWater{0.16f, 0.30f, 0.39f}, kWindow{0.60f, 0.62f, 0.66f}, kNothing{0, 0, 0};

float most(const Colour& colour) { return std::max({colour.red, colour.green, colour.blue}); }
float brightness(const Colour& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; }

void test_light() {
    const Colour fire = falls_in(kFire, kWater), water = falls_in(kWater, kFire), alike = falls_in(kFire, kFire);
    check(fire.red > 2 * fire.blue && fire.red > 1.3f * fire.green, "beside a room with water a fire is warm");
    check(water.red <= 0 && water.blue > 0.2f && water.blue > water.green, "and water beside one with a fire a breath of blue");
    check(most(alike) < 0.5f * most(kFire), "what both rooms have needs no telling");
    check(most(falls_in(kNothing, kFire)) <= 0, "nothing comes from a room without light");
    const Colour all = falls_in(kWindow, kNothing);
    check(all.red == kWindow.red && all.green == kWindow.green && all.blue == kWindow.blue, "into the dark falls all that is there");
}

void test_threshold() {
    const Colour ambient{0.38f, 0.35f, 0.32f};
    const Colour none = threshold_light(kNothing, kNothing, kNothing);
    check(most(none) == 0, "a threshold has no light of its own");
    const Colour plain = threshold_light(kNothing, kNothing, ambient);
    check(plain.red > 0.3f && plain.red < ambient.red && plain.red > plain.blue, "a quiet room lends some of its own colour");
    const Colour fire = threshold_light(falls_in(kFire, kFire), kFire, ambient);
    check(fire.red > fire.green && fire.green > fire.blue && most(fire) < 0.47f, "a fire stays warm without making a bright strip");
    const Colour pool = threshold_light(falls_in(kWater, kWindow), kWater, ambient);
    check(pool.blue > pool.green && pool.green > pool.red, "the brighter room does not take away the colour of the water beyond");

    const Colour strong = threshold_light(kFire, kFire, ambient);
    check(strong.red >= kFire.red && strong.green >= kFire.green && strong.blue >= kFire.blue, "nothing is taken from a stronger light");

    Door door;
    door.lit = true;
    door.beyond = 4;
    BehindDoors::Light light;
    light.here = 3;
    light.next = 4;
    check(!light.open_to(door), "nothing before the other room is known");
    light.is_known = true;
    check(light.open_to(door), "an open way to the room that was measured");
    for (const auto status : {Door::kClosed, Door::kLocked, Door::kHalfClosed, Door::kHalfLocked, Door::kSecret, Door::kFound, Door::kCurtain, Door::kExit}) {
        door.status = status;
        check(!light.open_to(door), "a change of the door takes effect before the next measurement");
    }
    door.status = Door::kOpen;
    door.secret = true;
    check(!light.open_to(door), "no false wall gives itself away");
    door.secret = false;
    door.veiled = true;
    check(!light.open_to(door), "nothing through a curtain");
    door.veiled = false;
    door.hole = true;
    check(!light.open_to(door), "no threshold where a wall was blown open");
    door.hole = false;
    door.lit = false;
    check(!light.open_to(door), "the destination went dark");
    door.lit = true;
    light.into_dark = true;
    check(!light.open_to(door), "in the dark the game's own lamps suffice");
    light.into_dark = false;
    door.beyond = 5;
    check(!light.open_to(door), "no old light from a different room");
    door.beyond = light.next = -1;
    check(!light.open_to(door), "no light when both leave the destination unknown");
}

// The game's two lamps at the door of a dark room stay as bright as they are, or he would see further there.
void test_tint() {
    for (const Colour& light : {kFire, kWater, kWindow}) check(std::fabs(brightness(tint_of(light)) - 1) < 0.01f, "a tint does not change how bright a lamp is");
    const Colour warm = tint_of(kFire), little = tint_of(kFire * 0.05f), none = tint_of(kNothing);
    check(warm.red > 1.15f && warm.blue < 0.7f, "a lamp beside a fire is warm");
    check(little.red < 1 + (warm.red - 1) * 0.35f, "little light has little colour");
    check(none.red == 1 && none.green == 1 && none.blue == 1, "and none has none");

    Stage stage;
    stage.tints.push_back({100, 40, warm});
    check(stage.tint_at(104, 44).red == warm.red && stage.tint_at(100, 72).red == 1, "only the lamps at that door have it");
    stage.clear();
    check(stage.tint_at(100, 40).red == 1, "and only as long as it is told");
}

// A fire in there moves its light by a few percent, and what does not burn stands still.
void test_breath() {
    BehindDoors::Light fire{kFire, 1, 7}, water{kWater, 0, 0}, both{kFire, 0.5f, 7};
    float lowest = 1, highest = 1, all = 0;
    constexpr int kAround = 3600;
    for (int time = 0; time < kAround; time++) {
        const Burning::Moment now = Burning::course(Burning::kWallLamp, fire.own, static_cast<float>(time));
        const float is = fire.breath(now);
        lowest = std::min(lowest, is), highest = std::max(highest, is), all += is;
        check(water.breath(now) == 1, "the light of water and windows does not move");
        check(std::fabs(both.breath(now) - 1) <= std::fabs(is - 1), "and with half of it from a window it moves less");
    }
    check(lowest > 0.80f && highest < 1.12f && highest - lowest > 0.04f, "that of a fire breathes a little");
    check(std::fabs(all / kAround - 1) < 0.03f, "and is as strong as it is told, all in all");
}

}  // namespace

int main() {
    test_light();
    test_threshold();
    test_tint();
    test_breath();
    return result();
}
