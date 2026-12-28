// Where and when the next rings open on puddles and other water. The shader of the relief draws them out of nothing but the place and the
// time (kRings in relief_shaders.h): in every cell of a grid one after the other. This works out the same before it happens, so that a
// drop can be sent there in time. Whoever changes one changes the other.
#pragma once

#include "core/png.h"
#include "draw/graphics.h"
#include "view/wind.h"

namespace beyond {

class Rings {
public:
    // `noise` is the picture that the shader reads (made_pictures.h). Without it nobody draws rings.
    void read(const Pixels* noise) { noise_ = noise; }
    bool ready() const { return noise_ && !noise_->rgba.empty(); }
    // How much water has collected at a place, from 0 to 1. From kFull on it is a puddle.
    static constexpr float kFull = 0.575f;
    float water_at(float x, float y) const;
    float pool_at(float x, float y) const;  // of what a shower has left in the village (kPoolAt in hour_shaders.h)
    bool is_puddle(float x, float y) const { return ready() && water_at(x, y) > kFull; }
    // How far a small ring can open there before it meets the bank, and how much of the sky it lies in, from 0 to 1.
    float space_at(float x, float y) const;
    float sky_at(float x, float y, float time) const;

    // Calls `visit(x, y, left, part)` for all rings in a part of the room to which a drop has to be sent now, which arrives after `left`
    // steps. `part` is the ring's own number from 0 to 1. To be asked once in every step.
    template <typename Visit>
    void each_due(const Rectangle& room, float time, Visit&& visit) const {
        for (const bool turned : {false, true}) {
            const Rectangle on = turned ? Rectangle{room.top + kAside, room.left + kAside, room.bottom + kAside, room.right + kAside} : room;
            for (int row = cell_of(on.top); row <= cell_of(on.bottom); row++) {
                for (int column = cell_of(on.left); column <= cell_of(on.right); column++) {
                    Ring ring;
                    if (!find_next(column, row, time, turned, ring)) continue;
                    const float x = turned ? ring.y - kAside : ring.x, y = turned ? ring.x - kAside : ring.y;
                    if (ring.much < Wind::downpour(x, y, time + ring.left)) visit(x, y, ring.left, ring.part);
                }
            }
        }
    }

private:
    static constexpr float kCell = 13, kLasts = 36, kSlower = 0.83f, kAside = 31;
    struct Ring {
        float x = 0, y = 0, left = 0, part = 0, much = 0;
    };
    static int cell_of(float at);
    bool find_next(int column, int row, float time, bool turned, Ring& ring) const;
    float noise_at(float u, float v, int channel) const;

    const Pixels* noise_ = nullptr;
};

}  // namespace beyond
