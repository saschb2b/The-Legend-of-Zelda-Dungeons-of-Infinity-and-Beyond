// A few glowworms in the forest at night. Each sits on a leaf at the foot of a tree and stays there: a small green light that neither moves nor blinks. When
// somebody comes close it goes out, and some time after they have gone it comes back.
//
// The lights that move around under a tree are others: they say that somebody sits there (Staging::meet_frog). So these are cooler and smaller, and there is
// none where anybody stands or on the way.
#pragma once

#include <vector>

#include "view/camera.h"
#include "view/particles.h"
#include "view/rooms.h"
#include "view/things.h"

namespace beyond {

class Glowworms {
public:
    void clear() { all_.clear(); }
    void settle(const RoomModels& rooms, const RoomModel& room, int place, const std::vector<Stand>& stands);  // always in the same places of the same room
    void sit(const Particle& at, float bright, const std::vector<Stand>& stands);  // one more there
    // So many steps after the last picture. Adds those that are seen in this one.
    void step(const TiltedCamera& camera, const std::vector<Stand>& stands, int steps, std::vector<Particle>& shown);

private:
    struct Worm {
        Particle at;
        float bright = 1;  // its own
        float there = 1;   // how much of its light there is now
        int waits = 0;     // so many steps until it comes back
    };
    static bool is_somebody_near(const Worm& worm, const std::vector<Stand>& stands);

    std::vector<Worm> all_;
};

}  // namespace beyond
