// Draws the fires in the furniture of the rooms (fires.h), each right after its piece, so that whoever stands before it hides it.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/flame_drawing.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/thinning.h"

namespace beyond {

class FireDrawing {
public:
    FireDrawing(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms), flames_(graphics, shaders) {}

    void close();
    // With those on one of the floors. What has gone before an eye behind the player takes its fire with it.
    void begin(const Frame& frame, bool lower, RoomModels::Which which, const Thinning* thinning = nullptr);
    double next() const;            // the row of the first that is not drawn yet, or infinity
    void draw(const Frame& frame);  // that one

private:
    struct Shown {
        const RoomFire* fire;
        float strength, gone;  // how much of its thing has dissolved
    };
    void draw_tongues(const Frame& frame, const Shown& shown);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    FlameDrawing flames_;
    std::vector<Shown> shown_;  // from the front to the back
    int plane_ = 0;             // a mesh that all of them share
};

}  // namespace beyond
