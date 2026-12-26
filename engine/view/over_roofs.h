// Where the fireworks open over the village (fireworks.h has everything else about them). One looks down on it, so each of them has a place in the
// room: over the roofs at the edges of what the camera shows when its rocket starts, away from the player, and so that water shows it a second time,
// if there is any in the picture. There it stays while the player walks on.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/camera.h"
#include "view/fireworks.h"
#include "view/pools.h"

namespace beyond {

class OverRoofs {
public:
    struct Opened {
        int number = -1;
        int64_t opens = 0;
        float x = 0, y = 0, z = 0;  // its middle, in the room and over the upper floor
        float ground = 0;           // how high the land lies there, with its water
        float radius = 0;
        bool is_lamp = false;       // whether its light throws shadows. No more than two at a time do so, because lanterns need lamps, too
        float glare = 0;            // how much lighter that makes the snow below it
    };
    // What there is in the picture when one of them starts.
    struct Seen {
        TiltedCamera camera;
        float ground = 0;
        Pools water;
        bool has_player = false;
        double x = 0, y = 0;  // where that one stands
    };

    void clear() { opened_.clear(); }
    bool is_empty() const { return opened_.empty(); }
    // Forgets those that are gone. Whether there is one without a place
    bool wants(const std::vector<Fireworks::Burst>& bursts);
    void add(const std::vector<Fireworks::Burst>& bursts, const Seen& seen);
    const Opened* find(int number) const;  // or nullptr

    static Opened find_place(const Fireworks::Burst& burst, const Seen& seen, const std::vector<Opened>& others);
    // Where its light comes from. It sinks and drifts, so all shadows of it swing.
    static Fireworks::Place light_of(const Opened& opened, float age);

private:
    std::vector<Opened> opened_;
};

}  // namespace beyond
