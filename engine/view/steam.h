// The steam over what is still hot in the pans and dishes of a house (Props::hot, meals.h) and in the kettle of his camp (camp.h): thin threads from its middle that sway in the draught of the room, grow
// wide, and are gone a hand above it. When Link walks past, they lean after him for a moment.
#pragma once

#include <cstdint>
#include <vector>

#include "view/camera.h"
#include "view/lighting.h"
#include "view/particle_drawing.h"
#include "view/rooms.h"

namespace beyond {

class Steam {
public:
    struct Now {
        const TiltedCamera& camera;
        const Lighting& lighting;
        int64_t clock = 0;             // steps,
        int steps = 0;                 // and how many of them since the last picture
        bool has_link = false;
        float link_x = 0, link_y = 0;
        float much = 1;                // of everything, in this quality
        Props::Hot kettle = {};        // over his own fire, if that burns
    };
    void show(const RoomModel& room, const Now& now, std::vector<ParticleDrawing::Piece>& pieces);

private:
    void follow(const Now& now);
    void rise(const Props::Hot& hot, const Now& now, std::vector<ParticleDrawing::Piece>& pieces) const;

    float wake_x_ = 0, wake_y_ = 0;    // the air that Link takes along when he walks, in pixels a step. It comes to rest slowly.
    float last_x_ = 0, last_y_ = 0;    // where he was
    bool knows_ = false;
};

}  // namespace beyond
