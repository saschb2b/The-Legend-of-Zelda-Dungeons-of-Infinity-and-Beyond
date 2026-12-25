// What burns for a while: enemies, the floor where a fire ball or a rod has hit it, the oil of the lamp, coal, and columns of fire.
#include <algorithm>
#include <cmath>

#include "view/effects.h"

namespace beyond {

namespace {
constexpr Colour kFire{1.20f, 0.52f, 0.12f}, kOld{0.55f, 0.10f, 0.03f}, kSpark{1.25f, 0.92f, 0.42f}, kSmoke{0.40f, 0.37f, 0.40f};
}  // namespace

// How far a thing is with the pictures of its sprite, from 0 to 1.
float Effects::progress(const Sight& sight) const {
    const Drawing::Sprite* const sprite = drawing_.find_sprite(sight.instance->sprite);
    return sprite && !sprite->pictures.empty() ? std::clamp(sight.picture / static_cast<float>(sprite->pictures.size()), 0.0f, 1.0f) : 0;
}

// A fire on its place. `much` is how strongly it burns, from 0 to 1.
void Effects::show_flames(const Particle& foot, float size, const Colour& colour, float much, int own) {
    Particle fire = foot;
    fire.shape = Particle::kBlaze;
    fire.light = Particle::kBurns;
    fire.seed = static_cast<uint8_t>(own % 64);
    fire.size = size * (0.35f + 0.65f * much);
    fire.z += (fire.size - 1) * static_cast<float>(kSolidRise);  // its middle
    fire.colour = fire.last = colour;
    fire.strength = std::min(much * 3, 1.0f);
    show(fire);
}

void Effects::add_ember(const Particle& from, const Colour& colour, float up) {
    Particle ember = from;
    ember.light = Particle::kBurns;
    ember.seed = static_cast<uint8_t>(between(0, 63));
    ember.across = around(0, 0.18f);
    ember.up = up * between(0.6f, 1.2f);
    ember.drag = 0.01f;
    ember.wind = 0.6f;
    ember.sways = 0.12f;
    ember.size = 0.25f + 0.5f * chance() * chance();  // few are large
    ember.life = static_cast<int>(between(28, 62));
    ember.fades = 0.5f;
    ember.blinks = 0.3f;
    ember.colour = colour * 0.4f + kSpark * 0.6f;
    ember.last = {colour.red * 0.6f, colour.green * 0.25f, colour.blue * 0.35f};
    add(ember, 0.8f);
}

void Effects::add_smoke(const Particle& from, float size, const Colour& colour, float strength) {
    Particle smoke = from;
    smoke.shape = Particle::kPuff;
    smoke.seed = static_cast<uint8_t>(between(0, 63));
    smoke.across = around(0, 0.08f);
    smoke.up = between(0.35f, 0.6f);
    smoke.wind = 0.8f;
    smoke.size = size * between(0.7f, 1.2f);
    smoke.grows = 0.045f;
    smoke.life = static_cast<int>(between(36, 60));
    smoke.opens = 8;
    smoke.fades = 0.8f;
    smoke.strength = strength;
    smoke.colour = smoke.last = cloud_there(from, colour, Matter::kStone);
    add(smoke, 0.7f);
}

// Whatever burns on its place in this picture.
void Effects::burn(const Sight& sight, const Particle& foot, float size, const Colour& colour, float much) {
    show_flames(foot, size, colour, much, sight.id);
    Particle top = foot;
    top.x += around(0, size * 0.5f);
    top.z += size * 1.8f * much;
    top.depth.row -= 2;  // before the flames they would be dark
    if (now(sight, 6)) add_ember(top, colour, 0.7f);
    if (now(sight, 9, 6)) add_smoke(top, size * 0.34f, kSmoke, 0.26f);
}

// An enemy that burns, or the place where a fire ball has ended. That before the tent is larger and lies on its wood, and it never ends.
bool Effects::watch_fire(Sight& sight) {
    constexpr float kFoot = 3, kSize = 10, kLarge = 1.1f;
    const bool stays = sight.instance->sprite == campfire_sprite_;
    Particle foot = at(sight, sight.instance->x, sight.instance->y + (stays ? kFoot * 2 : kFoot));
    if (stays) foot.depth.row += 9;
    else lift(sight, sight.instance->x, sight.instance->y + kFoot, foot, kIsOnFire);
    if (sight.age == 0) {
        Particle middle = foot;
        middle.z += 6;
        add_flash(middle, 12, 8, kFire, 0.5f);
        add_sparks(middle, 5, 1.4f, kSpark);
    }
    const float begins = std::min(0.4f + static_cast<float>(sight.age) * 0.12f, 1.0f), ends = stays ? 1 : std::min((1 - progress(sight)) * 6, 1.0f);
    burn(sight, foot, stays ? kSize * kLarge : kSize, kFire, begins * ends);
    return false;
}

// The lamp spits a flame. A little of its oil burns on the floor for a moment longer.
bool Effects::watch_lamp_flame(Sight& sight) {
    constexpr float kFoot = 3, kSize = 8.5f;
    const Particle foot = at(sight, sight.instance->x, sight.instance->y + kFoot);
    if (sight.age == 0) {
        Particle middle = foot;
        middle.z += 6;
        add_flash(middle, 14, 9, kFire, 0.6f);
        add_sparks(middle, 7, 1.5f, kSpark);
        for (int i = many(4); i > 0; i--) {
            Particle drop = foot;
            drop.shape = Particle::kFlame;
            drop.light = Particle::kBurns;
            drop.seed = static_cast<uint8_t>(between(0, 63));
            drop.size = between(1.5f, 2.6f);
            drop.x += around(0, 6);
            drop.y += around(1, 3);
            drop.z += drop.size * static_cast<float>(kSolidRise);
            drop.life = static_cast<int>(between(34, 70));
            drop.fades = 0.15f;
            drop.colour = drop.last = kFire;
            add(drop);
        }
    }
    burn(sight, foot, kSize, kFire, std::min((1 - progress(sight)) * 1.6f, 1.0f));
    return false;
}

// Coal glows, and now and then a flame licks out of it.
bool Effects::watch_coal(Sight& sight) {
    constexpr float kEdge = 3;
    constexpr int kLasts = 46;
    const float wide = static_cast<float>(read(sight, known_.wide, 16)), high = static_cast<float>(read(sight, known_.high, 24));
    const auto somewhere = [&] { return at(sight, sight.instance->x + between(kEdge, wide - kEdge), sight.instance->y + between(kEdge, high - kEdge), 1); };
    if (now(sight, 9)) add_ember(somewhere(), kFire, 0.5f);
    if (now(sight, 13)) {
        Particle flame = somewhere();
        flame.shape = Particle::kFlame;
        flame.light = Particle::kBurns;
        flame.seed = static_cast<uint8_t>(between(0, 63));
        flame.size = between(2.2f, 3.4f);
        flame.z += flame.size * static_cast<float>(kSolidRise);
        flame.life = static_cast<int>(kLasts * between(0.6f, 1.1f));
        flame.opens = 6;
        flame.fades = 0.4f;
        flame.colour = {0.92f, 0.34f, 0.08f};
        flame.last = kOld;
        add(flame, 0.6f);
    }
    return true;
}

// The glow behind the bars of a furnace.
bool Effects::watch_mine_fire(Sight& sight) {
    constexpr double kWide = 18, kHigh = 8;
    if (now(sight, 11)) add_ember(on(sight, sight.instance->x + kWide * static_cast<double>(chance()), sight.instance->y + kHigh * 0.5), kFire, 0.55f);
    return true;
}

// A column shoots out of the floor, tears off below, and leaves stars in the air. Gives how high it reaches.
float Effects::raise_column(const Sight& sight, const Particle& foot, const Colour& colour, const Colour& stars) {
    constexpr float kLow = 15, kTall = 46, kRises = 8, kBreaks = 6, kGone = 10;  // pixels, and pictures of the game's sprite
    constexpr float kFirst = 6;                                                  // by so much it is lower in the first of them
    constexpr Colour kPale{1.25f, 1.22f, 1.10f};
    const float picture = sight.picture, high = kLow + (kTall - kLow) * std::min(picture / kRises, 1.0f) - kFirst * std::max(1 - picture, 0.0f);
    const float torn = std::max((picture - kBreaks) / (kGone - kBreaks), 0.0f);
    if (torn < 1) {
        Particle column = foot;
        column.shape = Particle::kBlaze;
        column.light = Particle::kBurns;
        column.seed = static_cast<uint8_t>(sight.id % 64);
        column.size = high * 0.5f + 2;
        column.z += (column.size - 1) * static_cast<float>(kSolidRise);
        column.torn = 0.01f + 0.99f * torn;
        column.colour = column.last = colour;
        show(column);
    }
    for (int i = torn > 0 && torn < 1 ? passed_ : 0; i > 0; i--) {
        // Where it has just been.
        Particle star = foot;
        star.x += around(0, 8);
        star.z += kTall * std::max(torn - between(-0.1f, 0.3f), 0.03f);
        star.depth.row = 3;
        star.up = 0.12f;
        const bool is_large = i % 3 == 0;
        add_star(star, is_large ? 3.6f : between(2.0f, 2.8f), static_cast<int>(between(10, 18)), is_large ? kPale : stars);
    }
    return high;
}

// Many of them can stand at the same time.
bool Effects::watch_fire_tower(Sight& sight) {
    const Particle foot = at(sight, sight.instance->x, sight.instance->y);
    if (sight.age == 0) {
        add_flash(foot, 17, 10, kFire, 0.6f);
        add_ring(foot, 13, 12, {1.1f, 0.62f, 0.25f}, 0.5f);
        add_soot(foot, between(6.5f, 9.5f), 220, between(0.24f, 0.40f));
    }
    constexpr Colour kEdge{1.25f, 0.30f, 0.0f}, kYellow{1.25f, 1.12f, 0.20f};
    const float high = raise_column(sight, foot, kEdge, kYellow);
    for (int i = passed_; i > 0; i--) {
        if (chance() >= 0.35f) continue;
        Particle top = foot;
        top.x += around(0, 6);
        top.z += high * between(0.3f, 1.1f);
        add_ember(top, kFire, 0.8f);
    }
    return false;
}

}  // namespace beyond
