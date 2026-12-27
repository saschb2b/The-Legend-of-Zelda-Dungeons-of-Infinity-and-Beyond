// What flies and burns carries its light with it. In a lit room that has to be stronger than in a dark one, or nobody would see how the shadows of all that stands there turn
// while it flies past. It grows and goes softly, so that whoever shoots quickly does not make the room blink, and many at a time give no more than one and a half of them.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/lamps.h"

namespace beyond {

class ShotLights {
public:
    struct Light {
        int name = 0;
        Lamp lamp;           // as it is in a dark room,
        float dark = 1;      // and so much of that it has there
        float there = 0;     // of what it has in a lit one, from 0 to 1
        bool flies = false;  // or it has hit something, and its light goes out there
        bool said = true;
    };
    // In every picture of its flight.
    void carry(int name, const Lamp& lamp, float dark);
    // After that, so many steps after the last picture.
    void step(int passed);
    void clear() { all_.clear(); }
    const std::vector<Light>& all() const { return all_; }
    // One of them in a room that is so `open`, from 0 to 1 (Lighting::Room).
    Lamp in(const Light& light, float open) const;

private:
    std::vector<Light> all_;
    float share_ = 1;  // that each of them has
};

}  // namespace beyond
