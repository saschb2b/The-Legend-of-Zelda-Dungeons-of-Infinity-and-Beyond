// Who floats over the pool of the fairies gives light to it (fairy_pool.h) and to all that is around: the great one until she has healed him and goes, or some small
// ones, whose light goes about with them.
#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/fairy_pool_picture.h"
#include "view/read.h"
#include "view/rooms.h"
#include "view/staging.h"
#include "world/world.h"

namespace beyond {

void Staging::float_over_pool() {
    constexpr Colour kHers{1.0f, 0.86f, 0.82f};
    constexpr int kPoolLight = 740;
    const RoomModel* const room = rooms_.room_at(hero_.x, hero_.y);
    if (!room || !room->fairy_pool.picture) return;
    const float time = static_cast<float>(time_ % 100000), floor = room->fairy_pool.upper ? 0 : kLowerFloor;
    Particle::Depth depth;
    depth.low = !room->fairy_pool.upper;
    depth.tall = room->relief.tall;
    // Now and then a mote goes up from the water: around her more of them, and some as well when she is gone.
    const auto rise = [&](const Place& at, float wide, float deep, int often, float light) {
        if (time_ % often != 0) return;
        Particle mote;
        mote.depth = depth;
        mote.shape = Particle::kSoftLight;
        mote.light = Particle::kShines;
        mote.x = sparks_.around(at.x, wide);
        mote.y = sparks_.around(at.y, deep);
        mote.z = floor + at.z;
        mote.up = sparks_.between(0.05f, 0.16f);
        mote.sways = 0.10f;
        mote.seed = static_cast<uint8_t>(sparks_.chance() * 63);
        mote.life = static_cast<int>(sparks_.between(150, 260));
        mote.size = sparks_.between(0.6f, 1.2f);
        mote.opens = 40;
        mote.blinks = 0.3f;
        mote.strength = light;
        mote.colour = mote.last = mix(Colour{0.66f, 0.80f, 1.00f}, kHers, sparks_.chance() * 0.7f);
        sparks_.add(mote);
    };
    // And one drop falls from high above, so that it is so still all the more.
    if (constexpr int kOften = 460; time_ % kOften == 0) {
        constexpr Colour kWater{0.62f, 0.82f, 1.0f};
        constexpr float kHigh = 74, kWeight = 0.11f;
        const int falls = static_cast<int>(std::sqrt(2 * kHigh / kWeight));
        Particle drop;
        drop.depth = depth;
        drop.shape = Particle::kStreak;
        drop.x = sparks_.around(room->fairy_pool.x, 38);
        drop.y = sparks_.around(room->fairy_pool.y - 4, 9);
        Particle ring = drop;
        drop.z = floor + kHigh;
        drop.weight = kWeight;
        drop.size = 0.42f;
        drop.life = falls;
        drop.fades = 0;
        drop.opens = 8;
        drop.strength = 0.9f;
        drop.colour = drop.last = kWater * 1.35f;
        sparks_.add(drop);
        ring.shape = Particle::kRing;
        ring.seed = Particle::kWave;
        ring.z = floor + 0.4f;
        ring.depth.level = depth.on_floor();
        ring.fades = 0.85f;
        ring.colour = ring.last = kWater * 1.2f;
        for (int i = 0; i < 2; i++) {
            ring.age = -falls - i * 11;
            ring.size = 15;
            ring.life = 84;
            ring.strength = 0.42f - 0.16f * static_cast<float>(i);
            sparks_.add(ring);
        }
    }
    const auto add = [&](Place at, float light, float reach) {
        at.z += floor;
        const int number = static_cast<int>(stage_.fairies.size());
        if (number == Stage::kFairies || light <= 0.01f) return;
        // As calm as breath
        const float breath = 1 + 0.05f * std::sin(time * 0.045f + static_cast<float>(number) * 2.1f);
        stage_.fairies.push_back({at, light * breath});
        stage_.add(kPoolLight + number, at, 10, reach, kHers * (0.42f * light * breath), 0);
    };
    if (Instance* const great = find(kFairy)) {
        const Place at = place_of(*great);
        const float there = std::clamp(static_cast<float>(great->image_alpha), 0.0f, 1.0f);
        add({at.x, at.y, 13}, there * (1 + 0.35f * heals_.soft()), 120);
        if (there > 0.5f) {
            rise({at.x, at.y + 8, 0}, 34, 9, 17, 0.55f);
            return;
        }
    }
    world_.lists.each(objects_[kSmallFairy], [&](Instance& small) {
        const Place at = place_of(small);
        if (rooms_.room_at(at.x, at.y) == room) add({at.x, at.y + 7, 9}, 0.42f * std::clamp(static_cast<float>(small.image_alpha), 0.0f, 1.0f), 70);
    });
    rise({room->fairy_pool.x, room->fairy_pool.y - 4, 0}, 42, 14, 41, 0.30f);
}

}  // namespace beyond
