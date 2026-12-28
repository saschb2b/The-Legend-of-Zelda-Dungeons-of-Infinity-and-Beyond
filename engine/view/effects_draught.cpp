// Air that comes through a wall, for whoever stands still beside it (game/scripts/NovaDraught.gml): some of the dust that hangs there goes with it, and a dry
// leaf on the floor. Flames lean to that place, too (staging_draught.cpp). What is loose at him the script draws itself.
#include <algorithm>
#include <cmath>

#include "view/effects.h"

namespace beyond {

bool Effects::watch_draught(Sight& sight) {
    constexpr int kGap = 3;                      // NovaComes
    constexpr Colour kDry{0.62f, 0.40f, 0.17f};  // of the leaf
    constexpr float kLying = 0.42f;              // radians. It is bent, and never lies quite flat
    constexpr uint8_t kSeed = 44;                // a leaf of which the upper side is seen
    if (static_cast<int>(read(sight, known_.comes)) == kGap) return false;
    const Instance& place = *sight.instance;
    const auto number = [&](Name name) { return static_cast<float>(read(sight, name)); };
    const float across = number(known_.way_across), down = number(known_.way_down), there = number(known_.there), air = number(known_.air);
    const auto before_it = [&](float out, float aside, float high) {
        return at(sight, place.x - static_cast<double>(across * out - std::fabs(down) * aside), place.y - static_cast<double>(down * out - std::fabs(across) * aside),
                  static_cast<double>(high));
    };
    const float out = number(known_.leaf), lifts = std::fabs(air);
    // Before a wall that is none it does not stop, and is gone as soon as it is at the lowest stones.
    const float seen = there * std::clamp((out - 2.5f) / 3.5f, 0.0f, 1.0f);
    if (seen > 0) {
        Particle leaf = before_it(out, number(known_.leaf_aside), 0.5f + 1.3f * lifts);
        leaf.shape = Particle::kLeaf;
        leaf.seed = kSeed;
        leaf.size = 2.5f;
        leaf.turn = 0.5f + out * 0.19f;
        leaf.age = 1;
        leaf.life = 1000;
        leaf.fades = 0;
        leaf.flips = kLying + 0.75f * lifts;
        leaf.colour = leaf.last = as_there(leaf, kDry, Matter::kLeaves);
        leaf.strength = seen;
        leaf.shades = 0.34f * seen;
        leaf.under = leaf.z - 0.5f - 1.3f * lifts;
        show(leaf);
    }
    const float puff = number(known_.puff), much = number(known_.puff_much);
    if (puff != sight.held[0] && puff > 0) {
        sight.held[0] = puff;
        const Colour dust = dust_of(before_it(12, 0, 0));
        const float way = much > 0 ? 1.0f : -1.0f;
        for (int i = many(11 * std::fabs(much)); i > 0; i--) {
            const float aside = around(0, 17), fast = way * between(0.17f, 0.30f);
            Particle grain = before_it(way > 0 ? between(12, 34) : between(0, 9), aside, between(3, 21));
            // All of it goes through the same gap.
            const float inward = way * aside * -0.006f;
            grain.across = across * fast + std::fabs(down) * inward;
            grain.down = down * fast + std::fabs(across) * inward;
            grain.up = around(0.01f, 0.03f);
            grain.drag = 0.004f;
            grain.size = between(0.28f, 0.52f);
            grain.age = -static_cast<int>(between(0, 24));
            grain.life = static_cast<int>(between(44, 74));
            grain.opens = 14;
            grain.fades = 0.5f;
            grain.colour = grain.last = dust * between(1.0f, 1.5f);
            grain.strength = 0.85f * there;
            add(grain, 0.5f);
        }
    }
    return false;
}

}  // namespace beyond
