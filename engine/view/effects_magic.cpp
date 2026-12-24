// What the player does with rods, canes, powder and medallions, and what flies on his behalf. Ice has its own file (effects_ice.cpp).
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr float kRound = 6.2832f, kUpright = static_cast<float>(kSolidRise);
constexpr Colour kFire{1.00f, 0.50f, 0.12f}, kSpark{1.25f, 0.92f, 0.42f}, kSmoke{0.40f, 0.37f, 0.40f}, kStone{0.64f, 0.62f, 0.60f};
constexpr Colour kCanes[] = {{0.62f, 0.80f, 1.25f}, {1.25f, 0.52f, 0.56f}, {0.70f, 1.20f, 0.48f}};  // for bombs, hearts and rupees
constexpr Colour kPowder[] = {{1.20f, 0.44f, 0.46f}, {0.52f, 0.76f, 1.25f}, {0.62f, 1.15f, 0.46f}, {1.10f, 1.10f, 1.10f}};

}  // namespace

// --- Rods ------------------------------------------------------------------------------------------------------------

bool Effects::watch_rod_beam(Sight& sight) {
    Particle middle = middle_of(sight);
    middle.depth.row = 2;
    const int rod = static_cast<int>(read(sight, known_.index));
    remember(sight, middle, {static_cast<float>(rod), 0, 0});
    if (rod == kIceRod) fly_ice(sight, middle);
    else if (rod == kStoneRod) fly_stones(sight, middle);
    else fly_fire(sight, middle);
    return false;
}

void Effects::fly_fire(const Sight& sight, const Particle& middle) {
    Particle ball = middle;
    ball.shape = Particle::kFire;
    ball.light = Particle::kBurns;
    ball.seed = static_cast<uint8_t>(sight.id % 64);
    ball.size = 5.4f + 0.4f * std::sin(static_cast<float>(sight.age) * 0.9f);
    ball.colour = ball.last = kFire * 1.15f;
    show(ball);
    show_light(middle, 19, kFire, 0.50f);
    if (sight.age == 0) add_flash(middle, 14, 9, kFire, 0.6f);
    draw_trail(sight, middle, 3.6f, 11, {1.10f, 0.42f, 0.10f}, 0.55f);
    if (sight.age > 0) add_flame_behind(sight, middle, 4.8f, kFire);
    if (now(sight, 3)) add_ember(middle, kFire, 0.6f);
    if (now(sight, 5)) add_smoke(middle, 2.2f, kSmoke, 0.20f);
}

// Four stones that tumble around each other, and their dust.
void Effects::fly_stones(const Sight& sight, const Particle& middle) {
    constexpr int kStones = 4;
    constexpr float kFast = 0.24f, kFar = 2.9f;
    for (int i = 0; i < kStones; i++) {
        const float turn = static_cast<float>(sight.age) * kFast + kRound * static_cast<float>(i) / kStones, own = static_cast<float>(i) * 1.7f;
        Particle stone = middle;
        stone.shape = Particle::kStone;
        stone.seed = static_cast<uint8_t>((sight.id + i * 17) % 64);
        stone.x += std::cos(turn) * kFar;
        stone.z += std::sin(turn) * kFar * kUpright;
        stone.size = 2.7f - 0.45f * static_cast<float>(i % 3);
        stone.turn = turn * 1.3f + own;
        stone.shades = i == 0 ? 0.4f : 0;
        stone.under = static_cast<float>(sight.z);
        stone.colour = stone.last = kStone * (0.9f + 0.1f * static_cast<float>(i));
        show(stone);
    }
    if (now(sight, 2)) {
        Particle puff = middle;
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(between(0, 63));
        puff.depth.row = -3;
        puff.up = between(-0.05f, 0.15f);
        puff.size = between(2.2f, 3.2f);
        puff.grows = 0.09f;
        puff.life = static_cast<int>(between(16, 26));
        puff.fades = 0.8f;
        puff.strength = 0.42f;
        puff.colour = puff.last = {0.72f, 0.70f, 0.67f};
        add(puff, 0.8f);
    }
    if (now(sight, 5)) add_chips(middle, 1, 0.4f, 0.4f, 0.8f, kStone);
}

// It has met somebody. Where it meets a wall the game shows something else, which has its own effect.
void Effects::leave_rod_beam(Sight& sight) {
    Particle middle;
    middle.depth = sight.depth;
    middle.depth.row = 7;
    middle.x = static_cast<float>(sight.x);
    middle.y = static_cast<float>(sight.row);
    middle.z = sight.held[3];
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
    if (rod == kIceRod) return watch_cold_fire(sight);
    if (rod != kStoneRod) return watch_fire(sight);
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

// A wreath of stars that turns.
bool Effects::watch_cane_beam(Sight& sight) {
    constexpr int kStars = 7;
    constexpr float kFast = 0.30f, kFar = 6.2f;
    const Colour& colour = cane_of(sight);
    Particle middle = middle_of(sight);
    middle.depth.row = 2;
    const auto star_at = [&](int number) {
        const float turn = static_cast<float>(sight.age) * kFast + kRound * static_cast<float>(number) / kStars;
        Particle star = middle;
        star.x += std::cos(turn) * kFar;
        star.z += std::sin(turn) * kFar * kUpright;
        return star;
    };
    for (int i = 0; i < kStars; i++) {
        Particle star = star_at(i);
        star.shape = Particle::kGlint;
        star.light = Particle::kShines;
        star.size = i % 2 ? 2.6f : 4.2f;
        star.colour = star.last = colour;
        show(star);
    }
    show_light(middle, 13, colour, 0.42f);
    show_light(middle, 5, colour, 0.40f);
    show_pool(middle, 20, colour, 0.14f);
    draw_trail(sight, middle, 2.2f, 14, colour, 0.32f);
    if (now(sight, 2)) {
        Particle mote = star_at(static_cast<int>(chance() * kStars));
        mote.up = -between(0, 0.12f);
        add_mote(mote, colour);
    }
    return false;
}

bool Effects::watch_cane_hit(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr int kStars = 8;
    const Colour& colour = cane_of(sight);
    Particle middle = middle_of(sight);
    middle.depth.row = 6;
    add_flash(middle, 18, 11, colour, 0.30f);
    for (int i = 0; i < kStars; i++) {
        const float way = kRound * (static_cast<float>(i) + 0.5f) / kStars;
        Particle star = middle;
        star.across = std::cos(way) * 1.5f;
        star.up = std::sin(way) * 1.5f * kUpright;
        star.drag = 0.07f;
        add_glint(star, i % 2 ? 2.2f : 3.4f, static_cast<int>(between(14, 22)), colour);
    }
    add_motes(middle, 6, 9, colour);
    Particle floor = middle;
    floor.z = static_cast<float>(sight.z);
    add_ring(floor, 17, 13, colour, 0.40f);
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
        grain.size = between(0.22f, 0.48f);
        grain.fades = 0.6f;
        grain.blinks = 0.5f;
        grain.strength = 0.85f;
        grain.colour = colour;
        grain.last = colour * 0.6f;
        return grain;
    };
    if (passes(kThrown) && player_.id) {
        Particle hand = middle;
        hand.x = static_cast<float>(player_.x);
        hand.y = static_cast<float>(player_.row);
        hand.z = static_cast<float>(player_.z) + 15;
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
        add_flash(middle, 15, 12, {0.80f, 0.85f, 1.05f}, 0.16f);
        for (int i = many(6); i > 0; i--) {
            Particle star = middle;
            const float way = between(0, kRound), far = between(1, 9);
            star.x += std::cos(way) * far;
            star.z += std::sin(way) * far * kUpright;
            star.up = -0.12f;
            add_glint(star, between(1.8f, 3.6f), static_cast<int>(between(12, 28)), kPowder[static_cast<size_t>(i % 4)]);
        }
        for (int i = many(16); i > 0; i--) {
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
    middle.depth.row = -2;
    draw_trail(sight, middle, 3.6f, 9, {1.05f, 0.46f, 0.38f}, 0.36f);
    return true;
}

bool Effects::watch_hookshot(Sight& sight) {
    const Instance& self = *sight.instance;
    constexpr float kTip = 6;
    const float turn = self.image_angle * 0.0174533f;
    Particle tip = on(sight, self.x + std::cos(turn) * kTip, self.y - std::sin(turn) * kTip);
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
void Effects::follow_cape(const Instance& link) {
    if (passed_ == 0 || player_.id != link.id || chance() > 0.16f * static_cast<float>(passed_)) return;
    Particle mote;
    mote.depth = player_.depth;
    mote.depth.row = 2;
    mote.x = static_cast<float>(player_.x) + around(0, 6);
    mote.y = static_cast<float>(player_.row);
    mote.z = static_cast<float>(player_.z) + between(2, 30);
    mote.up = -between(0.02f, 0.16f);
    add_mote(mote, {0.66f, 0.72f, 1.15f});
}

// The medallion wreaks havoc in the whole room: the air glows, and embers rise from the floor everywhere.
void Effects::follow_medallion(const TiltedCamera& camera) {
    if (player_.id == 0) return;
    if (storm_of_fire_ == 0) {
        Particle foot;
        foot.depth = player_.depth;
        foot.x = static_cast<float>(player_.x);
        foot.y = static_cast<float>(player_.row);
        foot.z = static_cast<float>(player_.z);
        add_ring(foot, 46, 30, {1.1f, 0.62f, 0.25f}, 0.6f);
        add_flash(foot, 34, 24, kFire, 0.5f);
        add_dust(foot, 12, 30, 2.6f, dust_of(foot), 0.4f);
    }
    storm_of_fire_ += elapsed_;
    const float much = std::min(static_cast<float>(storm_of_fire_) / 60, 1.0f);
    for (int i = elapsed_; i > 0; i--) {
        if (chance() > 0.55f * much) continue;
        Particle ember;
        ember.x = static_cast<float>(camera.x + camera.width() * static_cast<double>(chance()));
        ember.y = static_cast<float>(camera.y + camera.height() * static_cast<double>(chance()));
        bool low = rooms_.is_low(ember.x, ember.y);
        const float floor = ground(this, ember.x, ember.y, low);
        if (floor < kLowerFloor) continue;
        ember.depth.low = low;
        ember.depth.level = kLevelHighest;
        ember.z = floor + 1;
        add_ember(ember, kFire, 1.1f);
    }
}

}  // namespace beyond
