// What burns for a while: enemies, the floor where a fire ball or a rod has hit it, the oil of the lamp, coal, and columns of fire.
#include <algorithm>
#include <cmath>

#include "view/burning.h"
#include "view/camp.h"
#include "view/effects.h"
#include "world/world.h"

namespace beyond {

namespace {
constexpr Colour kFlame{1.0f, 0.55f, 0.14f}, kFire{1.20f, 0.52f, 0.12f}, kSpark{1.25f, 0.92f, 0.42f}, kSmoke{0.40f, 0.37f, 0.40f};
}  // namespace

// How far a thing is with the pictures of its sprite, from 0 to 1.
float Effects::progress(const Sight& sight) const {
    const Drawing::Sprite* const sprite = drawing_.find_sprite(sight.instance->sprite);
    return sprite && !sprite->pictures.empty() ? std::clamp(sight.picture / static_cast<float>(sprite->pictures.size()), 0.0f, 1.0f) : 0;
}

// A fire on its place. `much` is how strongly it burns, from 0 to 1.
void Effects::show_flames(const Particle& foot, float size, const Colour& colour, float much, int own) {
    constexpr float kLicks = 1.25f;  // so much larger is its picture, because pieces of it fly up
    Particle fire = foot;
    fire.shape = Particle::kBlaze;
    fire.light = Particle::kBurns;
    fire.seed = static_cast<uint8_t>(own % 64);
    fire.size = kLicks * size * (0.35f + 0.65f * much);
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
void Effects::burn(const Sight& sight, const Particle& foot, float size, const Colour& colour, float much, const Burning::Moment& moment) {
    show_flames(foot, size * (0.4f + 0.6f * moment.high), colour, much, sight.id);
    throw_embers(sight, foot, size, colour, much);
}

void Effects::throw_embers(const Sight& sight, const Particle& foot, float size, const Colour& colour, float much) {
    Particle top = foot;
    top.x += around(0, size * 0.5f);
    top.z += size * 1.8f * much;
    top.depth.row -= 2;  // before the flames they would be dark
    if (now(sight, 6)) add_ember(top, colour, 0.7f);
    if (now(sight, 9, 6)) add_smoke(top, size * 0.34f, kSmoke, 0.26f);
}

// An enemy that burns, or the place where a fire ball has ended. That before the tent lies on its wood, and it never ends.
bool Effects::watch_fire(Sight& sight) {
    constexpr float kFoot = 3, kSize = 10;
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
    // The light of that one is of the moment in which he rests (Staging::rest).
    const Instance* const wood = stays && campfire_ >= 0 ? world_.first(campfire_) : nullptr;
    const Burning::Moment moment = wood ? lighting_.fire(Burning::kHearth, Burning::own_at(wood->x, wood->y)) : lighting_.fire(Burning::kBowl, sight.id);
    if (stays) burn_under_kettle(sight, foot, begins, moment);
    else burn(sight, foot, kSize, kFlame, begins * ends, moment);
    return false;
}

// His fire before the tent (camp.h): low flames under the kettle, and higher ones on both sides of it, which throw embers in turn. The soup grows warm.
void Effects::burn_under_kettle(const Sight& sight, const Particle& foot, float much, const Burning::Moment& moment) {
    constexpr float kLow = 4.1f, kHigh = 5.8f, kVapour = 0.9f;
    constexpr int kTurn = 24, kWarms = 70;
    show_flames(foot, kLow * (0.5f + 0.5f * moment.high), kFlame, much, sight.id);
    for (int side = 0; side < 2; side++) {
        Particle tongue = foot;
        tongue.x += static_cast<float>(side ? Camp::kAside : -Camp::kAside);
        tongue.y -= 1;
        show_flames(tongue, kHigh * (0.4f + 0.6f * moment.high), kFlame, much, sight.id + 17 + 13 * side);
        if (sight.age / kTurn % 2 == side) throw_embers(sight, tongue, kHigh, kFlame, much);
    }
    kettle_ = {static_cast<double>(foot.x), static_cast<double>(foot.y) - 3, static_cast<double>(foot.z) + Camp::kHigh, static_cast<double>(kVapour * std::min(static_cast<float>(sight.age) / kWarms, 1.0f)),
               Props::Hot::kHigh, static_cast<double>(foot.y + foot.depth.row), foot.depth.low};
}

// The lamp spits a flame. A little of its oil burns on the floor for a moment longer. In a bowl that it has lit it only throws sparks, for there grows a fire
// of its own (Lighting::light_bowls).
bool Effects::watch_lamp_flame(Sight& sight) {
    constexpr float kFoot = 3, kSize = 8.5f, kInBowl = 10;
    const Instance& flame = *sight.instance;
    bool is_in_bowl = false;
    world_.lists.each(bowl_, [&](Instance& bowl) { is_in_bowl |= std::fabs(flame.x - bowl.x - 8) < 1 && std::fabs(flame.y - bowl.y - 6) < 1; });
    const Particle foot = at(sight, flame.x, flame.y + kFoot);
    if (sight.age == 0) {
        Particle middle = foot;
        middle.z += is_in_bowl ? kInBowl : 6;
        middle.depth.row += is_in_bowl ? kInBowl : 0;
        add_flash(middle, 14, 9, kFire, 0.6f);
        add_sparks(middle, 7, 1.5f, kSpark);
        for (int i = is_in_bowl ? 0 : many(4); i > 0; i--) {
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
            drop.colour = drop.last = kFlame;
            add(drop);
        }
    }
    if (!is_in_bowl) burn(sight, foot, kSize, kFlame, std::min((1 - progress(sight)) * 1.6f, 1.0f), lighting_.fire(Burning::kBowl, sight.id));
    return false;
}

// Coals glow, their heat wanders, and small flames run over them and are gone. They lie in a basin that has a height (coal_pits.h): on its bed, which is
// further down in the picture for that, and behind its front edge.
bool Effects::watch_coal(Sight& sight) {
    constexpr float kEdge = 3, kLower = 6, kBed = 4, kFront = 17, kSlow = 0.25f;
    constexpr int kTongues = 3, kWarm = 2;
    const float wide = static_cast<float>(read(sight, known_.wide, 16)) / 2, high = static_cast<float>(read(sight, known_.high, 24)) / 2, time = static_cast<float>(sight.age);
    const auto place = [&](float across, float down) {
        const float below = high + kLower + down * (high - kEdge);
        Particle there = at(sight, sight.instance->x + wide + across * (wide - kEdge), sight.instance->y + below, kBed);
        there.depth.row = 2 * high + kFront - below;
        return there;
    };
    if (now(sight, 9)) add_ember(place(around(0, 1), around(0, 1)), kFire, 0.5f);
    for (int i = 0; i < kWarm; i++) {
        const Burning::Tongue spot = Burning::tongue(sight.id, kTongues + i, time * kSlow);
        Particle warm = place(0.7f * spot.across, 0.7f * spot.down);
        warm.shape = Particle::kSoftLight;
        warm.light = Particle::kShines;
        warm.size = 9;
        warm.colour = warm.last = {1.0f, 0.42f, 0.09f};
        warm.strength = 0.42f * spot.much;
        if (spot.much > 0) show(warm);
    }
    for (int i = 0; i < kTongues; i++) {
        const Burning::Tongue tongue = Burning::tongue(sight.id, i, time);
        Particle flame = place(tongue.across, tongue.down);
        flame.shape = Particle::kFlame;
        flame.light = Particle::kBurns;
        flame.seed = static_cast<uint8_t>((sight.id + i * 17) % 64);
        flame.size = 1.4f + 4.6f * tongue.much;
        flame.z += flame.size * static_cast<float>(kSolidRise);
        flame.colour = flame.last = kFlame;
        if (tongue.much > 0) show(flame);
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
