// How the adventure ends: three crystals open the gate to the last fight, and when it is won, the light comes back.
#include <algorithm>
#include <cmath>

#include "script/instance.h"
#include "view/read.h"
#include "view/staging.h"
#include "view/things.h"
#include "world/world.h"

namespace beyond {

namespace {

enum { kCrystalLight = 85, kGateLight = 88, kPeaceLight, kDawnLight, kFallenLight };  // see Stage::add. There are three crystals
constexpr float kRound = 6.2832f;
constexpr float kRowRises = 1.6f;  // so high in the room is a row of an upright picture, about
constexpr Colour kWhite{1, 1, 1}, kOfCrystals{0.52f, 0.72f, 1.00f}, kOfGate{1.00f, 0.80f, 0.34f}, kMorning{1.00f, 0.86f, 0.62f};

}  // namespace

// They gather between him and the gate while the hall goes dark, and strike it one after the other. The light of each blow swallows the
// picture from the gate on, as long as the flat picture is white.
void Staging::open_gate() {
    Instance* const crystals = find(kCrystals);
    const bool gather = crystals && read(crystals, "Setup") > 0.5 && hero_.y > static_cast<float>(read(crystals, "GateY"));  // before he has gone through it
    if (gather) {
        gate_at_ = {static_cast<float>(read(crystals, "GateX")), static_cast<float>(read(crystals, "GateY")) + 14, 0};
    }
    gate_.go(gather, 110, 100);
    if (struck_ < 1000) struck_++;
    if (gate_.part <= 0) {
        if (Instance* const seal = find(kGate); seal && read(seal, "ShowBeam") > 0) {
            const Place at{static_cast<float>(read(seal, "BatX")), static_cast<float>(seal->y) - 6, 0};
            stage_.add(kGateLight, at, 13, 64, {1.18f, 0.67f, 0.16f}, 0.05f, Stage::kShadesOfThings);
        }
        gate_hits_ = 0;
        return;
    }
    const float there = gate_.soft(), time = static_cast<float>(time_ % 100000);
    const float strength = static_cast<float>(global("NovaFlashes", 10) / 10);
    const float flash = crystals ? strength * std::clamp(static_cast<float>(read(crystals, "AttackScreenFade")), 0.0f, 1.0f) : 0;
    stage_.light = both(stage_.light, mix(kWhite, {0.90f, 0.90f, 0.93f}, there));
    stage_.lamps *= 1 - 0.25f * there;
    stage_.near = std::max(stage_.near, 1 + 0.12f * there);
    Spotlight spot;
    spot.at = {gate_at_.x, gate_at_.y + 22, 8};
    spot.reach = mix(430, 214, there);
    spot.edge = 0.85f;
    spot.outside = mix(kWhite, {0.68f, 0.68f, 0.73f}, there);
    spot.blur = 0.45f * there;
    stage_.show(spot);
    dissolve(0.8f * there, kOfCrystals * 0.8f);
    if (flash > 0) stage_.veil = {{0.88f, 0.94f, 1.0f}, flash, mix(0, 420, flash * flash), mix(150, 900, flash)};
    const float struck = strength * (1 - part_of(static_cast<float>(struck_), 4, 46));
    stage_.add(kGateLight, gate_at_, 12, 118 + 40 * struck, mix(kOfGate, kWhite, struck) * ((0.7f + 0.25f * static_cast<float>(gate_hits_) + 2.4f * struck) * there), 0.06f,
               Stage::kShadesOfThings);
    if (!crystals || read(crystals, "Start") < 0.5) return;

    const Value* const across = crystals->find("Cx");
    const Value* const down = crystals->find("Cy");
    const Value* const high = crystals->find("Cz");
    const Value* const shows = crystals->find("CVisible");
    const int turn = static_cast<int>(read(crystals, "AttackTurn"));
    const bool attacks = read(crystals, "Attack") > 0.5;
    const float breath = 1 + 0.08f * std::sin(time * 0.05f);
    for (int i = 0; i < 3; i++) {
        if (read_number(read_item(shows, i), 0) < 0.5) continue;
        // The middle of its picture, which hovers over its shadow.
        const float over = static_cast<float>(read_number(read_item(high, i), 0)) + 7;
        const Place at{static_cast<float>(read_number(read_item(across, i), 0)), static_cast<float>(read_number(read_item(down, i), 0)), 0};
        const bool flies = attacks && i == turn;
        stage_.add(kCrystalLight + i, {at.x, at.y, 0}, over, 56, mix(kOfCrystals, kWhite, 0.4f) * ((flies ? 1.5f : 0.7f) * there * breath), 0.05f, Stage::kShadesOfThings);
        Glow rays{Glow::kRays, at, flies ? 40.0f : 26.0f, 2, kOfCrystals * (0.36f * there * breath)};
        rays.over = over;
        stage_.glows.push_back(rays);
        stage_.glows.push_back({Glow::kPool, at, 16, 1, kOfCrystals * (0.14f * there)});
        if (!flies && time_ % 14 != i * 4) continue;
        for (int part = 0; part < (flies ? 3 : 1); part++) {
            Particle mote;
            mote.shape = Particle::kSoftLight;
            mote.light = Particle::kShines;
            mote.depth.level = kLevelHighest;
            mote.x = sparks_.around(at.x, 5);
            mote.y = at.y;
            mote.z = over * kRowRises + sparks_.between(-8, 8);
            mote.across = sparks_.between(-0.12f, 0.12f);
            mote.up = flies ? 0 : sparks_.between(-0.30f, -0.12f);
            mote.life = static_cast<int>(sparks_.between(26, 60));
            mote.size = flies ? sparks_.between(1.0f, 2.2f) : sparks_.between(0.7f, 1.3f);
            mote.grows = flies ? -0.04f : 0;
            mote.opens = 2;
            mote.fades = 0.8f;
            mote.blinks = 0.4f;
            mote.colour = mix(kOfCrystals, kWhite, flies ? 0.2f : 0.6f);
            mote.last = kOfCrystals;
            sparks_.add(mote);
        }
    }
    if (turn != gate_hits_) {
        gate_hits_ = turn;
        struck_ = 0;
        strike_gate(gate_at_);
    }
}

// One crystal breaks at the gate, and the gate shakes: splinters of light, sparks and dust.
void Staging::strike_gate(const Place& at) {
    const bool last = gate_hits_ >= 3;
    for (int i = 0; i < (last ? 46 : 26); i++) {
        const float turn = sparks_.between(0, kRound), fast = sparks_.between(0.8f, last ? 4.2f : 3.0f);
        const bool splinter = i % 2 == 0;
        Particle bit;
        bit.shape = splinter ? Particle::kShard : Particle::kStreak;
        bit.light = Particle::kShines;
        bit.depth.level = kLevelHighest;
        bit.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        bit.x = at.x + std::cos(turn) * 6;
        bit.y = at.y + 2;
        bit.z = 14;
        bit.across = std::cos(turn) * fast;
        bit.down = 0.35f * fast * sparks_.chance();
        bit.up = std::sin(turn) * fast * 0.7f + 1.1f;
        bit.drag = 0.03f;
        bit.weight = 0.07f;
        bit.bounce = splinter ? 0.4f : -1;
        bit.size = splinter ? sparks_.between(0.8f, 2.0f) : sparks_.between(0.4f, 0.9f);
        bit.turn = turn;
        bit.spin = sparks_.between(-0.3f, 0.3f);
        bit.life = static_cast<int>(sparks_.between(40, 90));
        bit.fades = 0.6f;
        bit.blinks = splinter ? 0.5f : 0;
        bit.colour = splinter ? mix(kOfCrystals, kWhite, 0.5f) : mix(kOfGate, kWhite, 0.4f);
        bit.last = splinter ? kOfCrystals : kOfGate;
        sparks_.add(bit);
    }
    for (int i = 0; i < (last ? 14 : 6); i++) add_debris({at.x, at.y + 34, 0}, 96, 46);
    Particle ring;
    ring.shape = Particle::kRing;
    ring.light = Particle::kShines;
    ring.x = at.x;
    ring.y = at.y + 4;
    ring.z = 0.5f;
    ring.size = 10;
    ring.grows = last ? 3.0f : 2.0f;
    ring.life = 34;
    ring.fades = 0.9f;
    ring.strength = 0.7f;
    ring.colour = ring.last = kOfCrystals;
    sparks_.add(ring);
}

// The wizard is dead. For a moment nothing happens. Then morning comes over the edge of the world: a warm light grows around the hero and
// goes over the floor, and from everywhere small lights rise that were bound here. When the game's picture goes dark, the last of that light
// stays on him. What follows is NovaEnd.gml's.
void Staging::find_peace() {
    Instance* const end = find(kEnd);
    peace_.go(end, 330, 1);
    if (peace_.part <= 0) return;
    stage_.morning = softly(part_of(peace_.part, 0.06f, 0.92f));
    const float dark = static_cast<float>(read(end, "BlackoutFade")), leaves = 1 - softly(part_of(dark, 0.72f, 1));
    const float there = peace_.soft() * leaves, late = softly(part_of(peace_.part, 0.35f, 1)) * leaves;
    stage_.light = both(stage_.light, mix(mix(kWhite, {0.66f, 0.67f, 0.76f}, part_of(peace_.part, 0, 0.10f)), {1.04f, 1.00f, 0.92f}, late));
    stage_.near = std::max(stage_.near, 1 + 0.18f * there);
    Spotlight spot;
    spot.at = {hero_.x, hero_.y - 6, hero_.z + 8};
    spot.reach = mix(mix(430, 250, peace_.soft()), 44, softly(part_of(dark, 0.06f, 0.95f)));
    spot.edge = 0.9f;
    spot.outside = mix(kWhite, {0.80f, 0.76f, 0.70f}, late) * (1 - softly(part_of(dark, 0, 0.6f)));
    spot.inside = leaves;
    spot.blur = 0.4f * there;
    spot.warm = 0.3f;
    stage_.show(spot);
    dissolve(0.9f * late * (1 - softly(part_of(dark, 0, 0.5f))), kMorning);
    stage_.add(kPeaceLight, {hero_.x, hero_.y + 8, hero_.z}, 60, 190, mix(kMorning, kWhite, 0.45f) * (1.0f * there), 0, Stage::kAllShades);
    stage_.add(kDawnLight, {hero_.x, hero_.y - 120, hero_.z}, 60, 300, mix(kMorning, kWhite, 0.45f) * (0.8f * late), 0, Stage::kNoShades);
    // He who had to be beaten lies somewhere at the edge, and is not to be a dark heap there.
    if (Instance* const wizard = find(kWizard)) {
        const Place at = place_of(*wizard);
        stage_.add(kFallenLight, {at.x, at.y + 22, at.z}, 40, 78, mix(kMorning, kWhite, 0.7f) * (0.8f * there), 0, Stage::kNoShades);
    }
    shine_behind(find(kLink), {Glow::kRise, {hero_.x, hero_.y + 6, hero_.z}, mix(16, 70, there), 150, kMorning * (0.26f * there)});
    stage_.glows.push_back({Glow::kPool, {hero_.x, hero_.y + 2, hero_.z}, mix(20, 92, there), 1, kMorning * (0.16f * there)});
    const int every = late > 0.6f ? 2 : 4;
    if (time_ % every == 0 && dark < 0.6f) {
        Particle mote;
        mote.shape = Particle::kSoftLight;
        mote.light = Particle::kShines;
        mote.depth.level = kLevelHighest;
        mote.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        mote.x = sparks_.around(hero_.x, 120);
        mote.y = sparks_.around(hero_.y, 84);
        mote.z = hero_.z + 1;
        mote.up = sparks_.between(0.22f, 0.62f);
        mote.sways = 0.14f;
        mote.life = static_cast<int>(sparks_.between(120, 200));
        mote.size = sparks_.between(0.8f, 2.0f);
        mote.opens = 24;
        mote.blinks = 0.35f;
        mote.strength = 0.4f + 0.5f * there;
        mote.colour = mix(kMorning, kWhite, sparks_.chance() * 0.7f);
        mote.last = kMorning;
        sparks_.add(mote, 0.8f);
    }
}

}  // namespace beyond
