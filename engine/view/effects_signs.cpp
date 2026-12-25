// The signs by which one knows an effect in the game: what its artists drew where magic works or something hits (sign_shaders.h).
#include <algorithm>
#include <cmath>

#include "view/effects.h"

namespace beyond {

namespace {
constexpr float kRound = 6.2832f, kSlanted = kRound / 8;
constexpr float kUpright = static_cast<float>(kSolidRise);
}  // namespace

Particle Effects::sign_of(Particle::Shape shape, const Particle& from, float size, int life, const Colour& colour, int later) {
    Particle sign = from;
    sign.shape = shape;
    sign.light = Particle::kShines;
    sign.size = size;
    sign.life = life;
    sign.age = -later;
    sign.fades = 0.25f;
    sign.colour = sign.last = colour;
    return sign;
}

// It begins as large as it is drawn and ends as a point.
void Effects::add_star(const Particle& from, float size, int life, const Colour& colour, float plump, int later, float matters) {
    constexpr float kEnds = 0.25f;
    Particle star = sign_of(Particle::kStar, from, size, life, colour, later);
    star.torn = plump;
    star.grows = -size * (1 - kEnds) / static_cast<float>(life);
    add(star, matters);
}

void Effects::add_cross(const Particle& from, float size, int life, int later) {
    constexpr Colour kRedHot{1.25f, 0.38f, 0.08f};
    constexpr float kBegins = 0.7f;
    Particle cross = sign_of(Particle::kStar, from, size * kBegins, life, kRedHot, later);
    cross.turn = kSlanted;
    cross.torn = 0.5f;
    cross.grows = size * (1 - kBegins) / static_cast<float>(life);
    add(cross, kTells);
}

void Effects::add_orb(const Particle& from, float size, int life, const Colour& colour, float clear, int later) {
    constexpr float kEnds = 0.4f;
    Particle orb = sign_of(Particle::kOrb, from, size, life, colour, later);
    orb.torn = clear;
    orb.grows = -size * (1 - kEnds) / static_cast<float>(life);
    add(orb, kTells);
}

void Effects::add_burst(const Particle& from, float size, int life, const Colour& colour, float flares, int later) {
    constexpr float kBegins = 0.88f;
    Particle burst = sign_of(Particle::kBurst, from, size * kBegins, life, colour, later);
    burst.torn = flares;
    burst.turn = flares > 0 ? kSlanted : 0;
    burst.grows = size * (1 - kBegins) / static_cast<float>(life);
    add(burst, kTells);
}

void Effects::add_hoop(const Particle& from, float size, int life, const Colour& colour, int dots, int later) {
    constexpr float kBegins = 0.75f;
    Particle hoop = sign_of(Particle::kHoop, from, size * kBegins, life, colour, later);
    hoop.seed = static_cast<uint8_t>(dots);
    hoop.grows = size * (1 - kBegins) / static_cast<float>(life);
    hoop.fades = 0.5f;
    hoop.torn = dots > 0 ? 1.0f : 0.0f;
    add(hoop, kTells);
}

void Effects::add_bolts(const Particle& from, float begins, float far, float size, int life, const Colour& colour, int later) {
    constexpr int kBolts = 4;
    constexpr float kDrag = 0.06f;
    // What slows down like this comes so many times as far as its first step takes it.
    const float steps = (1 - std::pow(1 - kDrag, static_cast<float>(life))) / kDrag, fast = (far - begins) / steps;
    for (int i = 0; i < kBolts; i++) {
        const float way = kSlanted + kRound * static_cast<float>(i) / kBolts;
        Particle bolt = sign_of(Particle::kBolt, from, size, life, colour, later);
        bolt.x += std::cos(way) * begins;
        bolt.z -= std::sin(way) * begins * kUpright;
        bolt.across = std::cos(way) * fast;
        bolt.up = -std::sin(way) * fast * kUpright;
        bolt.drag = kDrag;
        bolt.turn = way;
        bolt.fades = 0.4f;
        add(bolt, kTells);
    }
}

// It falls apart into smaller ones by itself (particle_shaders.h).
void Effects::add_puff(const Particle& from, float size, int life, const Colour& colour, int later, float breaks) {
    Particle puff = from;
    puff.shape = Particle::kFire;
    puff.light = Particle::kBurns;
    puff.seed = static_cast<uint8_t>(between(0, 63));
    puff.age = -later;
    puff.life = life;
    puff.size = size;
    puff.torn = breaks;
    puff.fades = 0.25f;
    puff.colour = puff.last = colour;
    add(puff, kTells);
}

void Effects::part_cloud(const Particle& from, float size, int later) {
    constexpr Colour kCloud{0.44f, 0.58f, 1.25f};
    constexpr int kPuffs = 4, kWhole = 9, kTakes = 13;  // steps, first as a ball and then as what is left of that
    constexpr float kBegins = 7, kFast = 0.42f, kBall = -0.16f, kApart = 1.50f;
    for (int i = 0; i < kPuffs; i++) {
        const float way = kSlanted + kRound * static_cast<float>(i) / kPuffs;
        Particle puff = from;
        puff.x += std::cos(way) * kBegins * size;
        puff.z -= std::sin(way) * kBegins * size * kUpright;
        puff.across = std::cos(way) * kFast * size;
        puff.up = -std::sin(way) * kFast * size * kUpright;
        add_puff(puff, 4.7f * size, kWhole + 2, kCloud, later, kBall);
        puff.x += puff.across * kWhole;
        puff.z += puff.up * kWhole;
        puff.grows = -0.14f * size;
        add_puff(puff, 4.4f * size, kTakes, kCloud, later + kWhole - 1, kApart);
    }
}

// Lumps shoot to both sides, as the game draws what comes out of the water or the sand.
void Effects::fan_out(const Particle& foot, const Particle& lump, int count, float size) {
    constexpr float kWeight = 0.13f;
    for (int i = many(static_cast<float>(count)); i > 0; i--) {
        const float side = i % 2 ? 1.0f : -1.0f, far = chance();
        Particle one = lump;
        one.depth = foot.depth;
        one.depth.row = 4;
        one.seed = static_cast<uint8_t>(between(0, 63));
        one.x = foot.x + side * between(2, 9) * size;
        one.y = foot.y + around(0, 2);
        one.z = foot.z + between(1, 5) * size;
        one.across = side * (0.35f + 0.95f * far) * size;
        one.down = around(0, 0.12f);
        one.up = between(1.0f, 2.3f) * std::sqrt(size) * (1.15f - 0.4f * far);
        one.weight = kWeight;
        one.size = lump.size * (i % 3 ? between(0.4f, 0.75f) : between(0.8f, 1.15f)) * size;
        one.turn = between(0, kRound);
        one.life = static_cast<int>(between(20, 34));
        one.fades = 0.25f;
        add(one, kTells);
    }
}

void Effects::add_pool(const Particle& from, float size, int life, const Colour& colour, float strength) {
    constexpr float kFaint = 0.7f;
    Particle pool = from;
    bool low = pool.depth.low;
    const float floor = ground(this, pool.x, pool.y, low);
    if (floor < kLowerFloor) return;
    pool.depth.low = low;
    if (low) pool.depth.level = kLevelLower;
    pool.shape = Particle::kPool;
    pool.light = Particle::kShines;
    pool.z = floor + 0.5f;
    pool.across = pool.down = pool.up = 0;
    pool.size = size;
    pool.life = life;
    pool.fades = 0.8f;
    pool.colour = pool.last = colour;
    pool.strength = strength * kFaint;
    add(pool, 0.8f);
}

}  // namespace beyond
