// What the player does with rods, canes, powder and medallions, and what flies on his behalf. Ice has its own file (effects_ice.cpp).
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr float kRound = 6.2832f, kUpright = static_cast<float>(kSolidRise);
constexpr Colour kFire{1.25f, 0.42f, 0.07f}, kSpark{1.25f, 0.92f, 0.42f}, kStone{0.64f, 0.62f, 0.60f}, kStoneGlow{1.00f, 0.80f, 0.70f}, kPearl{0.58f, 0.51f, 0.49f};
constexpr Colour kCanes[] = {{0.36f, 0.58f, 1.25f}, {1.25f, 0.28f, 0.34f}, {0.44f, 1.15f, 0.28f}};  // for bombs, hearts and rupees
constexpr Colour kPowder[] = {{1.25f, 0.28f, 0.34f}, {0.36f, 0.58f, 1.25f}, {0.36f, 1.10f, 0.30f}, {1.20f, 1.20f, 1.20f}};

}  // namespace

// --- Rods ------------------------------------------------------------------------------------------------------------

bool Effects::watch_rod_beam(Sight& sight) {
    Particle middle = middle_of(sight);
    middle.depth.row = 2;
    const int rod = static_cast<int>(read(sight, known_.index));
    sight.middle = middle;
    sight.held[0] = static_cast<float>(rod);
    const Colour light = rod == kIceRod ? Colour{0.10f, 0.18f, 0.38f} : rod == kStoneRod ? Colour{0.16f, 0.13f, 0.12f} : Colour{0.36f, 0.15f, 0.03f};
    if (sight.age == 0) cast_light(middle, light);
    light_shot(sight, middle, 62, light * 1.2f, 0);
    if (rod == kIceRod) fly_ice(sight, middle);
    else if (rod == kStoneRod) fly_stones(sight, middle);
    else fly_fire(sight, middle);
    return false;
}

// What flies out of a rod in the game: two balls of its light and a small star that circle around each other, and leave smaller ones behind.
void Effects::fly_orbs(const Sight& sight, const Particle& middle, const Colour& colour, float size, float clear) {
    constexpr float kFast = 0.42f, kFar = 3.6f;
    const float sizes[] = {3.8f * size, 2.4f * size};
    const auto place = [&](int number) {
        const float turn = static_cast<float>(sight.age) * kFast + kRound * static_cast<float>(number) / 3;
        Particle one = middle;
        one.x += std::cos(turn) * kFar;
        one.z += std::sin(turn) * kFar * kUpright;
        return one;
    };
    const bool leaves = sight.age > 0 && now(sight, 4);  // as often as the game, whose first are far from his head, too
    for (int i = 0; i < 2; i++) {
        Particle orb = sign_of(Particle::kOrb, place(i), sizes[i], 1, colour);
        orb.torn = clear;
        show(orb);
        if (leaves) add_orb(place(i), sizes[i] * 0.9f, 15, colour, clear);
    }
    show(sign_of(Particle::kStar, place(2), 2.4f * size, 1, colour));
    if (leaves) add_star(place(2), 2.2f * size, 15, colour);
    // The game has a lamp of its own on the floor below them.
    show_light(middle, 15, colour, 0.12f);
    show_pool(middle, 27, colour, 0.05f);
    if (sight.age == 0) add_flash(middle, 13, 9, colour, 0.12f);
}

void Effects::fly_fire(const Sight& sight, const Particle& middle) {
    fly_orbs(sight, middle, kFire, 1, 0);
    if (now(sight, 4)) add_ember(middle, kFire, 0.6f);
}

// Its light tears small stones out of the floor.
void Effects::fly_stones(const Sight& sight, const Particle& middle) {
    fly_orbs(sight, middle, kPearl, 0.90f, 0);
    if (now(sight, 2)) {
        Particle puff = middle;
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(between(0, 63));
        puff.depth.row = kBehind;
        puff.up = between(-0.05f, 0.15f);
        puff.size = between(2.2f, 3.2f);
        puff.grows = 0.09f;
        puff.life = static_cast<int>(between(16, 26));
        puff.fades = 0.8f;
        puff.strength = 0.30f;
        puff.colour = puff.last = {0.72f, 0.70f, 0.67f};
        add(puff, 0.8f);
    }
    if (now(sight, 4)) add_chips(middle, 1, 0.4f, 0.4f, 1.0f, kStone);
}

// It has met somebody. Where it meets a wall the game shows something else, which has its own effect.
void Effects::leave_rod_beam(const Trace& sight) {
    Particle middle = sight.middle;
    middle.depth.row = 7;
    const int rod = static_cast<int>(sight.held[0]);
    if (rod == kIceRod) {
        burst_ice(middle, 5);
    } else if (rod == kStoneRod) {
        add_chips(middle, 7, 1.1f, 1.4f, 1.6f, kStone);
        add_cloud(middle, 8, 6, {0.80f, 0.78f, 0.75f}, {0.58f, 0.56f, 0.55f}, 0.55f);
    } else {
        add_flash(middle, 17, 10, kFire, 0.7f);
        add_sparks(middle, 11, 2.0f, kSpark);
    }
}

// Where it has hit a wall.
bool Effects::watch_rod_fire(Sight& sight) {
    const int rod = static_cast<int>(read(sight, known_.index));
    sight.held[0] = static_cast<float>(rod);  // for blacken_floor
    if (rod == kIceRod) return watch_cold_fire(sight);
    if (rod != kStoneRod) return watch_fire(sight);
    constexpr float kFoot = 3, kSize = 10;
    show_flames(at(sight, sight.instance->x, sight.instance->y + kFoot), kSize, kStoneGlow, std::min((1 - progress(sight)) * 5, 1.0f), sight.id);
    if (sight.age > 0) return false;
    Particle middle = on(sight, sight.instance->x, sight.instance->y - 4);
    middle.depth.row = 4;
    add_flash(middle, 12, 8, {0.9f, 0.86f, 0.80f}, 0.30f);
    add_chips(middle, 12, 1.4f, 2.0f, 2.2f, kStone);
    add_cloud(middle, 11, 9, {0.80f, 0.78f, 0.75f}, {0.58f, 0.56f, 0.55f}, 0.62f);
    return false;
}

// --- Canes -----------------------------------------------------------------------------------------------------------

const Colour& Effects::cane_of(const Sight& sight) const {
    constexpr int kFirst = 3, kLast = 2;  // of the canes among the rods
    return kCanes[std::clamp(static_cast<int>(read(sight, known_.index)) - kFirst, 0, kLast)];
}

// A wreath of stars that turns, every other one slanted, as in the game. It leaves some of them behind.
bool Effects::watch_cane_beam(Sight& sight) {
    constexpr int kStars = 4;
    constexpr float kFast = 0.16f, kFar = 6.6f, kSize = 4.4f;
    const Colour& colour = cane_of(sight);
    Particle middle = middle_of(sight);
    middle.depth.row = 2;
    if (sight.age == 0) cast_light(middle, colour * 0.12f);
    const auto star_at = [&](int number) {
        const float turn = static_cast<float>(sight.age) * kFast + kRound * static_cast<float>(number) / kStars;
        Particle star = middle;
        star.x += std::cos(turn) * kFar;
        star.z += std::sin(turn) * kFar * kUpright;
        return star;
    };
    const bool leaves = sight.age > 0 && now(sight, 4);  // all of them where it was
    for (int i = 0; i < kStars; i++) {
        Particle star = star_at(i);
        star.turn = i % 2 ? kRound / 8 : 0;
        show(sign_of(Particle::kStar, star, kSize, 1, colour));
        if (leaves) add_star(star, kSize * 0.9f, 17, colour);
    }
    show_light(middle, 12, colour, 0.07f);
    show_pool(middle, 22, colour, 0.10f);
    return false;
}

// Four stars fly to the corners of the picture, and smaller ones between them.
bool Effects::watch_cane_hit(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr int kStars = 8;
    const Colour& colour = cane_of(sight);
    Particle middle = middle_of(sight);
    middle.depth.row = 6;
    add_flash(middle, 16, 10, colour, 0.16f);
    add_pool(middle, 26, 14, colour, 0.16f);
    for (int i = 0; i < kStars; i++) {
        const float way = kRound * (static_cast<float>(i) + 0.5f * static_cast<float>(i % 2 == 0) + 0.5f) / kStars, fast = i % 2 ? 1.3f : 1.0f;
        Particle star = middle;
        star.x += std::cos(way) * 4;
        star.z += std::sin(way) * 4 * kUpright;
        star.across = std::cos(way) * fast;
        star.up = std::sin(way) * fast * kUpright;
        star.drag = 0.07f;
        add_star(star, i % 2 ? 3.6f : 2.2f, i % 2 ? 18 : 14, colour);
    }
    return false;
}

// --- Powder ----------------------------------------------------------------------------------------------------------

// A handful of it. It flies, and in the middle of its way it works, and glitters.
bool Effects::watch_powder(Sight& sight) {
    constexpr float kThrown = 3, kWorks = 6, kTakes = 15;  // two pictures of the game's sprite, and the steps between them
    const auto passes = [&](float picture) { return sight.picture >= picture && (sight.age == 0 || sight.last_picture < picture); };
    Particle middle = middle_of(sight);
    middle.depth.row = 5;
    const auto grain_at = [&](const Particle& from) {
        Particle grain = from;
        const Colour& colour = kPowder[static_cast<size_t>(chance() * 3.99f)];
        grain.light = Particle::kShines;
        grain.seed = static_cast<uint8_t>(between(0, 63));
        grain.size = between(0.30f, 0.55f);
        grain.fades = 0.6f;
        grain.blinks = 0.5f;
        grain.strength = 0.85f;
        grain.colour = colour;
        grain.last = colour * 0.6f;
        return grain;
    };
    if (const Trace& thrower = player().sight; passes(kThrown) && thrower.id) {
        Particle hand = middle;
        hand.x = static_cast<float>(thrower.x);
        hand.y = static_cast<float>(thrower.row);
        hand.z = static_cast<float>(thrower.z) + 15;
        for (int i = many(26); i > 0; i--) {
            Particle grain = grain_at(hand);
            constexpr float kWeight = 0.10f, kFar = 9;
            grain.across = (middle.x + around(0, kFar) - hand.x) / kTakes;
            grain.down = (middle.y + around(0, kFar * 0.6f) - hand.y) / kTakes;
            grain.up = (middle.z + around(0, kFar) - hand.z) / kTakes + kWeight * kTakes / 2;
            grain.weight = kWeight;
            grain.drag = 0.01f;
            grain.bounce = 0;
            grain.life = static_cast<int>(between(26, 52));
            add(grain);
        }
    }
    if (passes(kWorks)) {
        cast_light(middle, {0.12f, 0.13f, 0.20f});
        // Each of them alone, or else their colours add up to white.
        constexpr int kStars = 14;
        constexpr float kSunflower = 2.39996f, kFar = 9.5f;  // the turn from each of its seeds to the next, and pixels
        for (int i = 0; i < kStars; i++) {
            Particle star = middle;
            const float way = kSunflower * static_cast<float>(i) + around(0, 0.2f), far = kFar * std::sqrt((static_cast<float>(i) + 0.5f) / kStars);
            star.x += std::cos(way) * far;
            star.z += std::sin(way) * far * kUpright;
            star.up = -0.12f;
            add_star(star, between(1.7f, 2.2f), static_cast<int>(between(14, 26)), kPowder[static_cast<size_t>(i % 4)]);
        }
        for (int i = many(9); i > 0; i--) {
            Particle grain = grain_at(middle);
            const float way = between(0, kRound), far = std::sqrt(chance()) * 9;
            grain.x += std::cos(way) * far;
            grain.z += std::sin(way) * far * kUpright;
            grain.across = std::cos(way) * 0.12f;
            grain.up = -between(0.05f, 0.30f);
            grain.sways = 0.14f;
            grain.bounce = 0;
            grain.life = static_cast<int>(between(28, 60));
            add(grain);
        }
    }
    return false;
}

// --- What comes back -------------------------------------------------------------------------------------------------

bool Effects::watch_boomerang(Sight& sight) {
    constexpr float kFlies = 1;  // pixels in a step
    if (std::fabs(sight.x - sight.last_x) + std::fabs(sight.y - sight.last_y) < kFlies * static_cast<double>(passed_) && sight.age > 0) return true;
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    thrown_ = middle;
    thrown_at_ = steps_;
    middle.depth.row = kBehind;
    draw_trail(sight, middle, 3.6f, 9, {1.05f, 0.46f, 0.38f}, 0.36f);
    return true;
}

bool Effects::watch_hookshot(Sight& sight) {
    const Instance& self = *sight.instance;
    constexpr float kTip = 6;
    const float turn = self.image_angle * 0.0174533f;
    Particle tip = on(sight, self.x + std::cos(turn) * kTip, self.y - std::sin(turn) * kTip);
    thrown_ = tip;
    thrown_at_ = steps_;
    tip.depth.row = 3;
    if (sight.age == 0) {
        add_flash(tip, 8, 6, {1.1f, 0.95f, 0.75f}, 0.4f);
        add_sparks(tip, 5, 1.1f, kSpark);
    }
    draw_trail(sight, tip, 1.2f, 6, {0.85f, 0.92f, 1.10f}, 0.40f);
    return true;
}

// --- Magic that fills something --------------------------------------------------------------------------------------

// Light rises from the ring. When a rod is filled there, it gathers what it gets.
bool Effects::watch_rod_charger(Sight& sight) {
    constexpr Colour kGlow{0.55f, 0.68f, 1.25f};
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = 2;
    if (now(sight, 15)) {
        const float way = between(0, kRound);
        Particle mote = middle;
        mote.x += std::cos(way) * 4;
        mote.z += std::sin(way) * 4 * kUpright;
        mote.up = between(0.15f, 0.4f);
        add_mote(mote, kGlow);
    }
    const float fills = static_cast<float>(sight.instance->alarm[0]);
    float& before = sight.held[0];
    if (fills > before && sight.age > 0) {
        add_flash(middle, 15, 14, kGlow, 0.5f);
        add_glint(middle, 6, 12, kGlow);
    }
    if (fills > 0) {
        for (int i = passed_; i > 0; i--) {
            constexpr float kFar = 17, kTakes = 13;
            const float way = between(0, kRound);
            Particle drop = middle;
            drop.shape = Particle::kStreak;
            drop.light = Particle::kShines;
            drop.x += std::cos(way) * kFar;
            drop.z += std::sin(way) * kFar * kUpright;
            drop.across = -std::cos(way) * kFar / kTakes;
            drop.up = -std::sin(way) * kFar / kTakes * kUpright;
            drop.size = between(0.35f, 0.6f);
            drop.life = static_cast<int>(kTakes);
            drop.opens = 5;
            drop.fades = 0.1f;
            drop.colour = drop.last = kGlow;
            add(drop);
        }
    }
    before = fills;
    return true;
}

// Under the cape nobody sees him, and the player knows him only by his shadow. A little of its magic falls off it.
void Effects::follow_cape(const Player& player) {
    const Trace& sight = player.sight;
    if (passed_ == 0 || sight.id == 0 || chance() > 0.16f * static_cast<float>(passed_)) return;
    Particle mote;
    mote.depth = sight.depth;
    mote.depth.row = 2;
    mote.x = static_cast<float>(sight.x) + around(0, 6);
    mote.y = static_cast<float>(sight.row);
    mote.z = static_cast<float>(sight.z) + between(2, 30);
    mote.up = -between(0.02f, 0.16f);
    add_mote(mote, {0.66f, 0.72f, 1.15f});
}

// The medallion wreaks havoc in the whole room: the air glows, and embers rise from the floor everywhere.
void Effects::follow_medallion(const Player& player) {
    const Trace& sight = player.sight;
    if (sight.id == 0) return;
    if (storm_of_fire_ == 0) {
        Particle foot;
        foot.depth = sight.depth;
        foot.x = static_cast<float>(sight.x);
        foot.y = static_cast<float>(sight.row);
        foot.z = static_cast<float>(sight.z);
        add_ring(foot, 46, 30, {1.1f, 0.62f, 0.25f}, 0.6f);
        add_flash(foot, 34, 24, kFire, 0.5f);
        stir_up(foot, 12, 30, 2.6f, 0.4f);
    }
    storm_of_fire_ += elapsed_;
    const float much = std::min(static_cast<float>(storm_of_fire_) / 60, 1.0f);
    Particle middle;
    middle.x = static_cast<float>(sight.x);
    middle.y = static_cast<float>(sight.row);
    if (storm_of_fire_ % 15 < std::max(elapsed_, 1)) cast_light(middle, kFire * (0.22f * much));
    for (int i = elapsed_; i > 0; i--) {
        if (chance() > 0.55f * much) continue;
        Particle ember;
        ember.x = static_cast<float>(camera_.x + camera_.width() * static_cast<double>(chance()));
        ember.y = static_cast<float>(camera_.y + camera_.height() * static_cast<double>(chance()));
        bool low = rooms_.is_low(ember.x, ember.y);
        const float floor = ground(this, ember.x, ember.y, low);
        if (floor < kLowerFloor) continue;
        ember.depth.low = low;
        ember.depth.level = kLevelHighest;
        ember.z = floor + 1;
        add_ember(ember, kFire, 1.1f);
    }
}

// A ball of glass with fire, cold or a fairy in it, which glows in the hand and breaks where it lands.
bool Effects::watch_orb(Sight& sight) {
    constexpr Colour kInside[] = {{1.25f, 0.58f, 0.20f}, {0.36f, 0.86f, 1.25f}, {1.10f, 0.72f, 0.95f}};
    constexpr int kFlies = 4;  // PickupObjState::Travelling
    const Colour& colour = kInside[std::clamp(static_cast<int>(read(sight, known_.index)), 0, 2)];
    Particle middle = part_of(sight, 0, 0);
    sight.middle = middle;
    sight.colour = colour;
    middle.depth.row = kBehind;
    show_light(middle, 13, colour, 0.26f);
    if (static_cast<int>(read(sight, known_.state)) != kFlies) {
        light_around(sight, middle, 48, colour * 0.30f);
        sight.colour = {0, 0, 0};
        if (now(sight, 12)) add_mote(part_of(sight, around(0, 0.6f), around(0, 0.6f)), colour);
        return true;
    }
    light_shot(sight, middle, 48, colour * 0.30f);
    draw_trail(sight, middle, 3.4f, 13, colour, 0.5f);
    if (now(sight, 2)) add_mote(middle, colour);
    return true;
}

// What was in it is an event of its own.
void Effects::leave_orb(const Trace& sight) {
    const Colour& colour = sight.colour;
    if (colour.blue <= 0) return;  // it did not fly
    constexpr float kHalf = 6;
    const Colour glass[] = {{0.90f, 0.98f, 1.05f}, colour * 0.5f + Colour{0.45f, 0.48f, 0.52f}, {0.62f, 0.72f, 0.82f}};
    Particle middle = sight.middle;
    middle.depth.row = 4;
    add_shards(middle, 13, kHalf, glass, 0.2f);
    add_flash(middle, 20, 14, colour, 0.45f);
    add_sparks(middle, 10, 1.6f, glass[0]);
}

}  // namespace beyond
