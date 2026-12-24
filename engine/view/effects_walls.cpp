// Walls that are blown open.
#include <algorithm>
#include <cmath>

#include "view/effects.h"

namespace beyond {

namespace {
constexpr Colour kDust{0.70f, 0.65f, 0.61f}, kLitDust{1.02f, 0.72f, 0.46f}, kMote{0.80f, 0.50f, 0.22f};
constexpr float kMiddle = 16, kFoot = 24;  // of the picture of the castle's wall door
constexpr float kHigh = 17;                // how high its opening is there
}  // namespace

// A few grains that run down a wall from a point of its picture.
void Effects::trickle(const Sight& sight, double x, double y, int count, float far) {
    for (int i = many(static_cast<float>(count)); i > 0; i--) {
        Particle grain = on(sight, x + around(0, far), y);
        grain.y += 1.5f;
        grain.weight = 0.045f;
        grain.drag = 0.02f;
        grain.across = around(0, 0.06f);
        grain.bounce = 0;
        grain.size = between(0.3f, 0.6f);
        grain.age = -static_cast<int>(between(0, 26));
        grain.life = static_cast<int>(between(40, 70));
        grain.colour = grain.last = kDust * between(0.7f, 1.1f);
        add(grain, 0.5f);
    }
}

// The castle's outer wall, where somebody can blow himself a way in. Before that dust trickles from the crack now and then. When it opens,
// stones tumble out onto the grass and stay there, dust rolls after them in the light from inside, and a few more stones come later.
bool Effects::watch_wall_door(Sight& sight) {
    const double x = sight.instance->x + kMiddle, foot = sight.instance->y + kFoot;
    float& since = sight.held[0];  // it was opened. 0 before
    if (sight.picture < 1) {
        since = 0;
        if (now(sight, 150, 40)) trickle(sight, x - 3, foot - 9, 7, 4);
        return true;
    }
    const auto throw_stone = [&](double from, double up, float speed) {
        Particle stone = on(sight, from, foot - up);
        stone.y += 1.5f;
        const bool is_large = chance() < 0.4f;
        stone.size = is_large ? between(1.6f, 3.4f) : between(0.4f, 1.3f);
        stone.shape = stone.size > 0.6f ? Particle::kStone : Particle::kGrain;
        stone.seed = static_cast<uint8_t>(between(0, 63));
        stone.shades = is_large ? 0.4f : 0;
        stone.colour = stone.last = Colour{0.66f, 0.60f, 0.54f} * between(0.6f, 1.15f);
        stone.across = around(static_cast<float>(from - x) * 0.07f, 0.55f) * speed;
        stone.down = between(0.25f, 2.0f) * speed;
        stone.up = between(-0.2f, 2.1f) * speed;
        stone.weight = 0.19f;
        stone.drag = 0.006f;
        stone.bounce = 0.36f;
        stone.turn = between(0, 6.2832f);
        stone.spin = around(0, 0.3f);
        stone.life = static_cast<int>(between(800, 1300));
        stone.fades = 0.12f;
        add(stone);
    };
    const auto roll_dust = [&](int count, float size, float speed) {
        for (int i = many(static_cast<float>(count)); i > 0; i--) {
            Particle puff = on(sight, x + around(0, 8), foot - between(1, kHigh * 0.7f));
            puff.shape = Particle::kPuff;
            puff.seed = static_cast<uint8_t>(between(0, 63));
            puff.y += 2;
            puff.across = around(0, 0.75f) * speed;
            puff.down = between(0.4f, 2.0f) * speed;
            puff.up = between(0, 0.35f) * speed;
            puff.drag = 0.055f;
            puff.wind = 0.5f;
            puff.age = -static_cast<int>(between(0, 12));
            puff.size = size * between(0.7f, 1.2f);
            puff.grows = 0.05f * speed;
            puff.life = static_cast<int>(between(60, 118));
            puff.opens = 4;
            puff.fades = 0.85f;
            puff.strength = 0.55f;
            puff.colour = kLitDust;
            puff.last = kDust * 0.8f;
            puff.cools = 0.6f;
            add(puff);
        }
    };
    const bool opens = since == 0;
    if (opens && sight.last_picture >= 1) since = 1000;  // that was before he came here
    const float before = since;
    since += static_cast<float>(opens ? 1 : passed_);
    const auto reaches = [&](float step) { return before < step && since >= step; };
    if (opens && before == 0) {
        for (int i = many(38); i > 0; i--) throw_stone(x + around(0, 9), between(2, kHigh), 1);
        roll_dust(15, 5.5f, 1);
        trickle(sight, x, foot - kHigh, 22, 11);
    }
    // The edge is loose for a while.
    if (reaches(34) || reaches(58) || reaches(103)) {
        const double from = x + around(0, 9);
        for (int i = 0; i < 2; i++) throw_stone(from, kHigh, 0.35f);
        trickle(sight, from, foot - kHigh, 9, 3);
        roll_dust(2, 2.6f, 0.4f);
    }
    // What floats in the light that falls out.
    if (now(sight, 7)) {
        Particle mote = on(sight, x + around(0, 11), foot);
        mote.light = Particle::kShines;
        mote.y += between(3, 42);
        mote.z += between(2, 24);
        mote.across = around(0, 0.07f);
        mote.down = around(0.02f, 0.07f);
        mote.up = between(-0.03f, 0.05f);
        mote.wind = 0.06f;
        mote.size = between(0.28f, 0.5f);
        mote.life = static_cast<int>(between(80, 150));
        mote.opens = 24;
        mote.fades = 0.5f;
        mote.blinks = 0.3f;
        mote.colour = mote.last = kMote * between(0.6f, 1.1f);
        add(mote, 0.3f);
    }
    return true;
}

// The leaves that the storm blows into the castle behind the hero bring some of the rain with them.
void Effects::blow_in_rain(const Sight& sight) {
    for (int i = many(5); i > 0; i--) {
        Particle drop = at(sight, sight.instance->x + around(0, 5), sight.instance->y - between(2, 14), between(3, 15));
        drop.shape = Particle::kStreak;
        drop.across = around(0, 0.9f);
        drop.down = -between(1.2f, 4.2f);
        drop.up = between(-0.2f, 1.1f);
        drop.weight = 0.09f;
        drop.drag = 0.02f;
        drop.size = between(0.28f, 0.5f);
        drop.age = -static_cast<int>(between(0, 16));
        drop.life = static_cast<int>(between(18, 34));
        drop.fades = 0.5f;
        drop.strength = 0.75f;
        drop.colour = drop.last = Colour{0.78f, 0.92f, 1.15f} * between(0.7f, 1.1f);
        add(drop, 0.4f);
    }
}

}  // namespace beyond
