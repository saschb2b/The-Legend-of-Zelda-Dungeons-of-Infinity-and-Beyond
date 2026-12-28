#include "view/rain.h"

#include <algorithm>
#include <cmath>

#include "view/wind.h"

namespace beyond {

namespace {

constexpr float kWeight = 0.17f;    // what water that jumps up loses of its speed in a step
constexpr float kHeavy = 0.34f;     // the same for what drips, which is seen from close by
constexpr float kHighest = 310;     // over the floor. The camera is not much higher
constexpr float kTurn = 6.2831853f;
constexpr size_t kMostBeads = 700, kMostTraces = 900;

bool is_water(Cover::On on) { return on == Cover::kWater || on == Cover::kPuddle; }

}  // namespace

void Rain::clear() {
    drops_.clear();
    beads_.clear();
    traces_.clear();
    bodies_.clear();
    waiting_ = 0;
}

// --- Falling ---------------------------------------------------------------------------------------------------------

// Fine rain is close to the ground and there is much of it. Most of what one sees are the drops behind it. A few pass close to the eye.
bool Rain::start(const Sky& sky, float x, float y, Drop& drop) {
    constexpr float kFine = 0.70f, kMiddle = 0.96f, kLarge = 0.85f;
    const float which = dice_.roll(), high = which < kFine ? dice_.between(60, 140) : which < kMiddle ? dice_.between(130, 230) : kHighest;
    drop.fall = which < kFine ? dice_.between(8.0f, 9.8f) : dice_.between(10.0f, 13.0f);
    drop.wide = which < kFine ? dice_.between(0.18f, 0.30f) : which < kMiddle ? dice_.between(0.32f, 0.50f) : dice_.between(0.55f, 0.80f);
    drop.strength = which < kFine ? dice_.between(0.38f, 0.72f) : which < kMiddle ? dice_.between(0.55f, 1.0f) : 0.8f;
    drop.large = which > kLarge;
    drop.left = high / drop.fall + dice_.roll();
    if (dice_.roll() > Wind::downpour(x, y, sky.time + drop.left)) return false;
    drop.place = sky.cover(sky.self, x, y);
    if (drop.place.on == Cover::kNothing || (sky.draws_rings && drop.large && is_water(drop.place.on))) return false;
    drop.left = std::min(drop.left, (kHighest - drop.place.z) / drop.fall);
    drop.spark = dice_.roll();
    slant(sky, drop);
    return drop.left > 1;
}

// On puddles one sees every one of them, so more fall there.
void Rain::start_some(const Sky& sky) {
    constexpr int kOnPuddles = 2;
    float x = sky.left + sky.wide * dice_.roll(), y = sky.top + sky.high * dice_.roll();
    for (int i = 0; i < kOnPuddles; i++) {
        Drop drop;
        if (!start(sky, x, y, drop)) return;
        drops_.push_back(drop);
        if (drop.place.on != Cover::kPuddle) return;
        x += dice_.around(0, 16);
        y += dice_.around(0, 11);
    }
}

// The wind takes fine drops further than heavy ones.
void Rain::slant(const Sky& sky, Drop& drop) {
    const float blow = Wind::gust(drop.place.x, drop.place.y, sky.time + drop.left);
    const float way = sky.wind * (0.7f + 3.0f * blow) * (drop.large ? 0.85f : 1.1f) * dice_.between(0.88f, 1.12f);
    drop.across = Wind::kAcross * way;
    drop.down = Wind::kDown * way + dice_.around(0, 0.15f);
}

void Rain::aim(const Sky& sky, const Cover& place, float left, float part) {
    Drop drop;
    drop.place = place;
    drop.left = left;
    drop.large = part > 0.72f;
    drop.fall = 9 + 4 * part;
    drop.wide = 0.24f + 0.26f * part;
    drop.strength = 0.5f + 0.5f * part;
    drop.spark = dice_.roll();
    drop.opens = !sky.draws_rings;
    slant(sky, drop);
    drops_.push_back(drop);
}

void Rain::step(const Sky& sky) {
    if (sky.bodies) bodies_ = *sky.bodies;
    for (Trace& trace : traces_) trace.age++;
    traces_.erase(std::remove_if(traces_.begin(), traces_.end(), [](const Trace& trace) { return trace.age >= trace.life; }), traces_.end());
    move_beads();
    for (Drop& drop : drops_) {
        const bool above = drop.left > 0;
        drop.left -= 1;
        drop.age += 1;
        if (above && drop.left <= 0) land(drop);
    }
    drops_.erase(std::remove_if(drops_.begin(), drops_.end(), [](const Drop& drop) { return drop.left <= -kOpen; }), drops_.end());
    for (waiting_ += rate_ * sky.much; waiting_ >= 1; waiting_--) start_some(sky);
}

void Rain::fill(const Sky& sky) {
    constexpr int kLongest = 30;  // that a drop falls
    clear();
    for (int i = 0; i < kLongest; i++) step(sky);
}

// --- Landing ---------------------------------------------------------------------------------------------------------

void Rain::land(const Drop& drop) {
    const float strength = std::min(drop.strength * 1.2f, 1.0f);
    if (hit_body(drop.place)) return;
    switch (drop.place.on) {
        case Cover::kEarth: case Cover::kStone: case Cover::kWood: return splash(drop.place, drop.large, strength);
        case Cover::kWater: case Cover::kPuddle: return hit_water(drop, strength);
        case Cover::kGrass:
            if (dice_.roll() < 0.5f) trace(Trace::kTick, drop.place, 0.7f, 3, strength * 0.45f);
            if (drop.large) add_beads(drop.place, 2, 0.32f, 0.75f, 0.24f, strength * 0.55f);
            return;
        case Cover::kLeaves: return hit_leaves(drop.place, drop.large, strength);
        default: return;
    }
}

// Seven of ten are only a short light on the wet ground. The others throw up water that falls apart.
void Rain::splash(const Cover& at, bool large, float strength) {
    if (!at.level) return burst(at, large, strength);
    const bool jumps = large || dice_.roll() < 0.12f;
    trace(Trace::kTick, at, jumps ? 1.3f : 0.9f, jumps ? 4 : 3, strength);
    if (large || dice_.roll() < 0.4f) trace(Trace::kRing, at, large ? 2.4f : 1.5f, large ? 9 : 6, strength * 0.6f);
    if (jumps) add_beads(at, large ? 7 : 3, large ? 0.42f : 0.34f, large ? 1.15f : 0.85f, 0.30f, strength);
}

// Upright stone and wood hold no water. It bursts away from them, and some of it runs down.
void Rain::burst(const Cover& at, bool large, float strength) {
    constexpr float kFar = 0.5f;
    const Cover before{at.on, at.x, at.y + kFar, at.z};
    trace(Trace::kSpray, before, large ? 1.0f : 0.6f, 4, strength * 0.7f);
    if (large || dice_.roll() < 0.14f) add_beads(before, large ? 4 : 2, 0.36f, 0.5f, 0.24f, strength * 0.8f);
    constexpr float kShortest = 5;
    const float most = (at.z - at.foot) / kRuns;  // steps to the ground
    if (most < kShortest || dice_.roll() > (large ? 0.8f : 0.22f)) return;
    trace(Trace::kRun, before, dice_.between(1.4f, 2.8f), static_cast<int>(std::min(dice_.between(22, 48), most)), strength * 0.6f);
}

// Fine rain makes waves that are as quick as they are small. One sees them best where the sky is seen in the water.
void Rain::hit_water(const Drop& drop, float strength) {
    const Cover& at = drop.place;
    if (drop.opens) {
        const float size = std::min(dice_.between(1.9f, 4.2f) * (drop.large ? 1.5f : 1.0f), at.space);
        trace(Trace::kWave, at, size, 5 + static_cast<int>(size * 4), strength * (0.55f + 0.45f * at.sky));
    }
    trace(Trace::kTick, at, 0.8f, 3, strength * 0.8f);
    if (!drop.large) return;
    // What has been pushed down comes up again as a column, with drops around it.
    trace(Trace::kColumn, at, dice_.between(2.6f, 4.2f), 13, strength);
    add_beads(at, 4, 0.34f, 0.95f, 0.26f, strength * 0.8f);
}

void Rain::hit_leaves(const Cover& at, bool large, float strength) {
    trace(Trace::kTick, at, large ? 1.2f : 0.8f, 3, strength * 0.9f);
    if (large || dice_.roll() < 0.10f) add_beads(at, large ? 3 : 1, 0.42f, 0.70f, 0.28f, strength * 0.8f);
}

// Whoever has come to that place in the meantime gets it on their head and shoulders. Below them it only runs down.
bool Rain::hit_body(const Cover& at) {
    if (at.on == Cover::kLeaves) return false;
    for (const Body& body : bodies_) {
        const float aside = at.x - body.x, up = body.foot - at.y;
        if (std::fabs(aside) > body.half || up < 1 || up > body.tall) continue;
        if (up > body.tall * 0.55f) spray(body, aside, up);
        return true;
    }
    return false;
}

void Rain::spray(const Body& body, float aside, float up) {
    const Cover at{Cover::kFigure, body.x + aside + up * body.leans, body.y + 0.5f, body.z + up * body.rises};
    trace(Trace::kSpray, at, 1.4f, 5, 0.6f);
    add_beads(at, 3, 0.36f, 0.66f, 0.24f, 0.85f);
}

void Rain::drip(float x, float y, float z, float floor, Cover::On on, float wide, float sky) {
    Bead& bead = beads_.emplace_back();
    bead.x = x;
    bead.y = y;
    bead.z = z;
    bead.floor = floor;
    bead.on = on;
    bead.wide = wide;
    bead.sky = sky;
    bead.life = 60;
}

void Rain::trace(Trace::Kind kind, const Cover& at, float size, int life, float strength) {
    if (traces_.size() >= kMostTraces || (answers_ < 1 && dice_.roll() > answers_)) return;
    traces_.push_back({kind, at.x, at.y, at.z, size, strength, 0, life, at.on == Cover::kEarth});
}

// No crown is even: most of it flies to one side, a little more with the wind. Small drops fly further than large ones and are gone sooner.
void Rain::add_beads(const Cover& at, float count, float out, float up, float wide, float strength) {
    const float first = kTurn * dice_.roll();
    for (count = count * answers_ + dice_.roll(); count >= 1 && beads_.size() < kMostBeads; count--) {
        const float turn = first + kTurn * 0.7f * dice_.roll(), part = dice_.roll(), heavy = part * part;
        const float far = out * dice_.between(0.3f, 1.2f) * (1.2f - 0.5f * heavy);
        Bead bead;
        bead.x = at.x + std::cos(turn) * 0.5f;
        bead.y = at.y + std::sin(turn) * 0.5f;
        bead.z = at.z + 0.2f;
        bead.across = std::cos(turn) * far + Wind::kAcross * out * 0.3f;
        bead.down = std::sin(turn) * far + Wind::kDown * out * 0.3f;
        bead.up = up * dice_.between(0.5f, 1.2f);
        bead.floor = at.on == Cover::kLeaves || at.on == Cover::kFigure || !at.level ? at.z - 7 : at.z;
        bead.wide = wide * (0.55f + 0.8f * heavy);
        bead.strength = strength;
        bead.life = 6 + static_cast<int>(7 * part);
        bead.muddy = at.on == Cover::kEarth;
        beads_.push_back(bead);
    }
}

Rain::Bead Rain::before(const Bead& bead) const {
    Bead past = bead;
    past.x -= bead.across * early_;
    past.y -= bead.down * early_;
    past.z -= (bead.up + (bead.on == Cover::kNothing ? kWeight : kHeavy)) * early_;
    return past;
}

void Rain::move_beads() {
    const size_t count = beads_.size();
    for (size_t i = 0; i < count; i++) {
        Bead bead = beads_[i];
        if (++bead.age > 0) {
            bead.x += bead.across;
            bead.y += bead.down;
            bead.z += bead.up;
            bead.up -= bead.on == Cover::kNothing ? kWeight : kHeavy;
            if (bead.z < bead.floor) {
                bead.life = 0;
                if (bead.on != Cover::kNothing) land({{bead.on, bead.x, bead.y, bead.floor}, 0, 0, 1, 0, 0, bead.wide, 0.9f, 0, bead.wide > 0.5f});
            }
        }
        beads_[i] = bead;
    }
    beads_.erase(std::remove_if(beads_.begin(), beads_.end(), [](const Bead& bead) { return bead.age >= bead.life; }), beads_.end());
}

}  // namespace beyond
