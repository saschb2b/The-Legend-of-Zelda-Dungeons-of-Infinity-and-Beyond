#include "view/embers.h"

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

}  // namespace beyond
