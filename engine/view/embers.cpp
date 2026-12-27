#include "view/embers.h"

#include "view/things.h"

namespace beyond {

void rise_embers(const Lamps& lamps, float much, Dice& dice, Particles& particles) {
    constexpr float kEvery = 20;  // steps
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = lamps.at(i);
        if (!lamp.flame || lamp.sum() <= 0 || dice.roll() * kEvery >= much) continue;
        Particle ember;
        ember.light = Particle::kShines;
        ember.seed = static_cast<uint8_t>(dice.between(0, 63));
        ember.x = lamp.x + dice.around(0, 2.6f);
        ember.y = lamp.y + 0.6f;
        ember.z = lamp.z + dice.between(3, 8);
        ember.across = dice.around(0, 0.05f);
        ember.up = dice.between(0.22f, 0.52f);
        ember.sways = 0.11f;
        ember.wind = 0.8f;
        ember.size = dice.between(0.26f, 0.46f);
        ember.life = static_cast<int>(dice.between(46, 110));
        ember.opens = 6;
        ember.fades = 0.6f;
        ember.blinks = 0.35f;
        ember.colour = {1.25f, 0.74f, 0.30f};
        ember.last = {0.70f, 0.16f, 0.05f};
        particles.add(ember);
    }
}

void rise_smoke(const Vector& from, Particles& particles) {
    constexpr int kPuffs = 14, kApart = 3;  // steps
    const int curls = static_cast<int>(particles.chance() * 63);
    for (int i = 0; i < kPuffs; i++) {
        Particle puff;
        puff.shape = Particle::kPuff;
        puff.light = Particle::kBurns;     // it is pale even where no light is left
        puff.seed = static_cast<uint8_t>((curls + i / 2) % 64);  // each swings a little later than the one before it, so they are one thread
        puff.depth.level = kLevelHighest;  // a lamp on a wall near the viewer would hide it
        puff.x = particles.around(static_cast<float>(from.x), 0.3f);
        puff.y = static_cast<float>(from.y);
        puff.z = static_cast<float>(from.z);
        puff.up = particles.between(0.42f, 0.46f);
        puff.drag = 0.006f;
        puff.sways = 0.13f;
        puff.age = -kApart * i;
        puff.life = static_cast<int>(particles.between(70, 100));
        puff.size = particles.between(1.1f, 1.4f);
        puff.grows = 0.028f;
        puff.opens = 5;
        puff.fades = 0.9f;
        puff.strength = 0.68f * (1 - 0.045f * static_cast<float>(i));
        puff.colour = puff.last = {0.86f, 0.84f, 0.90f};
        particles.add(puff, 0.8f);
    }
}

}  // namespace beyond
