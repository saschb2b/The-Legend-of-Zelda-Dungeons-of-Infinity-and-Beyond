// Ice and cold: crystals that shoot out of the floor and break, shards, mist that sinks, and rime where it has been.
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/read.h"

namespace beyond {

namespace {
constexpr float kRound = 6.2832f, kUpright = static_cast<float>(kSolidRise);
constexpr Colour kIce{0.70f, 0.90f, 1.18f}, kBlue{0.36f, 0.60f, 1.12f}, kDeep{0.42f, 0.64f, 1.05f}, kRime{0.88f, 1.02f, 1.04f};
constexpr Colour kShards[3] = {{0.72f, 0.90f, 1.12f}, {0.52f, 0.74f, 1.05f}, {0.86f, 0.97f, 1.12f}};
}  // namespace

// Cold air is heavy: it sinks and spreads.
void Effects::add_mist(const Particle& from, float size, float strength) {
    Particle mist = from;
    mist.shape = Particle::kPuff;
    mist.seed = static_cast<uint8_t>(between(0, 63));
    mist.across = around(0, 0.22f);
    mist.down = around(0, 0.12f);
    mist.up = -between(0.02f, 0.12f);
    mist.wind = 0.4f;
    mist.size = size * between(0.75f, 1.2f);
    mist.grows = size * 0.022f;
    mist.life = static_cast<int>(between(30, 54));
    mist.opens = 6;
    mist.fades = 0.8f;
    mist.strength = strength;
    mist.colour = mist.last = {0.80f, 0.92f, 1.12f};
    add(mist, 0.6f);
}

// The finest of it glitters.
void Effects::add_frost(Particle grain) {
    grain.light = Particle::kShines;
    grain.seed = static_cast<uint8_t>(between(0, 63));
    grain.sways = 0.10f;
    grain.wind = 0.3f;
    grain.drag = 0.006f;
    grain.size = between(0.16f, 0.36f);
    grain.life = static_cast<int>(between(18, 48));
    grain.fades = 0.7f;
    grain.blinks = 0.7f;
    grain.strength = 0.85f;
    grain.colour = grain.last = kIce;
    add(grain, 0.6f);
}

// Splinters fly, with a cloud of what was too small for that.
void Effects::burst_ice(const Particle& middle, float half) {
    constexpr float kClear = 0.18f;  // light goes through it, so its shadow is weak
    add_flash(middle, half * 2.4f, 9, kBlue, 0.40f);
    add_shards(middle, static_cast<int>(3 + half * 0.5f), half, kShards, kClear);
    add_splinters(middle, static_cast<int>(5 + half), half, kIce, kClear);
    add_cloud(middle, half * 1.5f, 6, {0.92f, 0.98f, 1.10f}, {0.62f, 0.76f, 1.02f}, 0.42f);
    for (int i = many(3); i > 0; i--) {
        Particle star = middle;
        star.x += around(0, half);
        star.z += around(0, half) * kUpright;
        star.up = -0.06f;
        add_glint(star, between(2.0f, 3.4f), static_cast<int>(between(12, 26)), kIce);
    }
}

// The shot of the rod: splinters that whirl around their middle, with cold air behind them.
void Effects::fly_ice(const Sight& sight, const Particle& middle) {
    constexpr int kArms = 3;
    constexpr float kFast = 0.44f;
    for (int i = 0; i < kArms; i++) {
        Particle arm = middle;
        arm.shape = Particle::kShard;
        arm.light = Particle::kBurns;
        arm.seed = static_cast<uint8_t>(44 + i * 6);
        arm.size = 6.4f;
        arm.turn = static_cast<float>(sight.age) * kFast + kRound * static_cast<float>(i) / (2 * kArms);
        arm.flips = -static_cast<float>(arm.seed);
        arm.colour = arm.last = kShards[i];
        show(arm);
    }
    Particle core = middle;
    core.depth.row += 1;
    show_light(core, 4.6f, {1.0f, 1.1f, 1.25f}, 0.8f);
    show_light(middle, 17, kBlue, 0.46f);
    if (sight.age == 0) add_flash(middle, 13, 9, kBlue, 0.6f);
    draw_trail(sight, middle, 3.0f, 13, {0.52f, 0.78f, 1.20f}, 0.50f);
    if (now(sight, 2)) {
        Particle behind = middle;
        behind.depth.row = -3;
        add_mist(behind, 2.6f, 0.34f);
    }
    for (int i = passed_; i > 0; i--) {
        Particle mote = middle;
        mote.x += around(0, 3);
        mote.z += around(0, 3) * kUpright;
        mote.up = -between(0.05f, 0.35f);
        add_frost(mote);
    }
}

// Crystals that stand on a place. `grown` is from 0 to 1.
void Effects::show_ice(const Particle& foot, float size, float grown, int own) {
    Particle ice = foot;
    ice.shape = Particle::kIce;
    ice.light = Particle::kBurns;
    ice.seed = static_cast<uint8_t>(own % 64);
    ice.size = size;
    ice.z += (size - 1) * kUpright;  // its middle
    ice.torn = grown;
    ice.colour = ice.last = kDeep;
    show(ice);
}

// Where the shot of the rod has hit a wall, ice grows for a moment. Then it bursts.
bool Effects::watch_cold_fire(Sight& sight) {
    constexpr float kFoot = 3, kSize = 9, kStands = 0.62f;
    const Particle foot = at(sight, sight.instance->x, sight.instance->y + kFoot);
    const float part = progress(sight);
    float& broken = sight.held[0];
    if (sight.age == 0) {
        Particle middle = foot;
        middle.z += 7;
        add_flash(middle, 15, 9, kBlue, 0.6f);
        add_splinters(middle, 5, 5, kIce);
        add_stain(foot, 9, 220, kRime, 0.34f);
    }
    if (part < kStands) {
        show_ice(foot, kSize, std::min(0.45f + static_cast<float>(sight.age) * 0.11f, 1.0f), sight.id);
        if (now(sight, 6)) add_mist(foot, 2.6f, 0.36f);
    } else if (broken == 0) {
        broken = 1;
        Particle middle = foot;
        middle.z += kSize * 0.8f * kUpright;
        burst_ice(middle, 6);
    }
    return false;
}

// A column of ice shoots up. Many of them can stand at the same time.
bool Effects::watch_ice_tower(Sight& sight) {
    constexpr float kSize = 21, kRises = 2.6f, kBreaks = 10;  // pixels, and pictures of the game's sprite. After the last one it hurts nobody
    const Particle foot = at(sight, sight.instance->x, sight.instance->y);
    float& broken = sight.held[0];
    if (sight.age == 0) {
        add_flash(foot, 18, 10, kBlue, 0.55f);
        add_ring(foot, 14, 13, kIce, 0.45f);
        add_stain(foot, 9, 200, kRime, 0.34f);
        add_chips(foot, 3, 0.8f, 1.8f, 1.1f, dust_of(foot));
    }
    if (sight.picture < kBreaks) {
        show_ice(foot, kSize, std::min((sight.picture + 0.7f) / kRises, 1.0f), sight.id);
        if (now(sight, 9, 4)) add_mist(foot, 3.0f, 0.34f);
    } else if (broken == 0) {
        broken = 1;
        Particle middle = foot;
        for (const float high : {0.5f, 1.1f}) {
            middle.z = foot.z + kSize * high * kUpright;
            add_splinters(middle, 5, 6, kIce, 0.18f);
        }
        burst_ice(middle, 6);
    }
    return false;
}

// A piece of what had been frozen, on the way that the game gives it.
bool Effects::watch_ice_shard(Sight& sight) {
    const Drawing::Sprite* const sprite = drawing_.find_sprite(sight.instance->sprite);
    const float size = sprite ? static_cast<float>(sprite->height) * 0.42f : 3, own = static_cast<float>(sight.id % 24);
    Particle piece = middle_of(sight);
    piece.shape = Particle::kShard;
    piece.light = Particle::kBurns;
    piece.seed = static_cast<uint8_t>(size > 3 ? own : 40 + own);
    piece.size = size;
    piece.turn = own + static_cast<float>(sight.age) * (sight.id % 2 ? 0.14f : -0.11f);
    piece.flips = own * 0.7f + static_cast<float>(sight.age) * 0.19f;
    piece.shades = 0.4f;
    piece.under = static_cast<float>(sight.z);
    piece.colour = piece.last = kShards[sight.id % 3];
    show(piece);
    remember(sight, foot_of(sight), kIce);
    return false;
}

// It falls apart on the floor.
void Effects::leave_ice_shard(Sight& sight) {
    Particle place;
    place.depth = sight.depth;
    place.x = static_cast<float>(sight.x);
    place.y = static_cast<float>(sight.row);
    place.z = sight.held[3] + 1;
    add_splinters(place, 2, 3.2f, kIce * 1.2f, 0.08f);
    add_mist(place, 1.9f, 0.32f);
}

// Whoever is frozen: cold sinks from the block, and the floor around it gets white.
void Effects::chill(const Sight& sight, bool begins) {
    Particle foot = at(sight, sight.instance->x + around(0, 8), sight.foot + between(0, 3), 1);
    if (begins) {
        Particle middle = middle_of(sight);
        middle.depth.row = 8;
        for (int i = many(4); i > 0; i--) {
            Particle star = middle;
            star.x += around(0, 9);
            star.z += around(0, 9) * kUpright;
            add_glint(star, between(2.2f, 4), static_cast<int>(between(12, 28)), kIce);
        }
        add_dust(at(sight, sight.instance->x, sight.foot), 8, 13, 2.8f, {0.80f, 0.92f, 1.12f}, 0.42f);
        add_stain(at(sight, sight.instance->x, sight.foot), 14, 420, kRime, 0.38f);
    }
    foot.depth.row = 3;
    if (now(sight, 11)) add_mist(foot, 2.8f, 0.30f);
}

}  // namespace beyond
