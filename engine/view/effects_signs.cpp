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
void Effects::add_star(const Particle& from, float size, int life, const Colour& colour, float plump, int later) {
    constexpr float kEnds = 0.25f;
    Particle star = sign_of(Particle::kStar, from, size, life, colour, later);
    star.torn = plump;
    star.grows = -size * (1 - kEnds) / static_cast<float>(life);
    add(star);
}

void Effects::add_cross(const Particle& from, float size, int life, const Colour& colour, int later) {
    Particle cross = sign_of(Particle::kStar, from, size * 0.45f, life, colour, later);
    cross.turn = kSlanted;
    cross.torn = 0.30f;
    cross.grows = size * 0.55f / static_cast<float>(life);
    add(cross);
}

void Effects::add_orb(const Particle& from, float size, int life, const Colour& colour, float clear, int later) {
    constexpr float kEnds = 0.4f;
    Particle orb = sign_of(Particle::kOrb, from, size, life, colour, later);
    orb.torn = clear;
    orb.grows = -size * (1 - kEnds) / static_cast<float>(life);
    add(orb);
}

void Effects::add_burst(const Particle& from, float size, int life, const Colour& colour, float flares, int later) {
    constexpr float kBegins = 0.7f;
    Particle burst = sign_of(Particle::kBurst, from, size * kBegins, life, colour, later);
    burst.torn = flares;
    burst.turn = flares > 0 ? kSlanted : 0;
    burst.grows = size * (1 - kBegins) / static_cast<float>(life);
    add(burst);
}

void Effects::add_hoop(const Particle& from, float size, int life, const Colour& colour, int dots, int later) {
    constexpr float kBegins = 0.75f;
    Particle hoop = sign_of(Particle::kHoop, from, size * kBegins, life, colour, later);
    hoop.seed = static_cast<uint8_t>(dots);
    hoop.grows = size * (1 - kBegins) / static_cast<float>(life);
    hoop.fades = 0.5f;
    hoop.torn = dots > 0 ? 1.0f : 0.0f;
    add(hoop);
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
        add(bolt);
    }
}

// It falls apart into smaller ones by itself (particle_shaders.h).
void Effects::add_puff(const Particle& from, float size, int life, const Colour& colour, int later) {
    Particle puff = from;
    puff.shape = Particle::kFire;
    puff.light = Particle::kBurns;
    puff.seed = static_cast<uint8_t>(between(0, 63));
    puff.age = -later;
    puff.life = life;
    puff.size = size;
    puff.fades = 0.25f;
    puff.colour = puff.last = colour;
    add(puff);
}

void Effects::part_cloud(const Particle& from, float size, int later) {
    constexpr Colour kCloud{0.44f, 0.58f, 1.25f};
    constexpr int kPuffs = 4, kTakes = 24;
    constexpr float kBegins = 3.4f, kFast = 0.36f;
    add_puff(from, 8.5f * size, 11, kCloud, later);
    for (int i = 0; i < kPuffs; i++) {
        const float way = kSlanted + kRound * static_cast<float>(i) / kPuffs;
        Particle puff = from;
        puff.x += std::cos(way) * kBegins * size;
        puff.z -= std::sin(way) * kBegins * size * kUpright;
        puff.across = std::cos(way) * kFast * size;
        puff.up = -std::sin(way) * kFast * size * kUpright;
        puff.grows = -0.05f * size;
        add_puff(puff, 5.4f * size, kTakes, kCloud, later);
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
