// Draws the fires in the furniture of the rooms (fires.h), each right after its piece, so that whoever stands before it hides it.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

class FireDrawing {
public:
    FireDrawing(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void close();
    void begin(const Frame& frame, bool lower, RoomModels::Which which);  // with those on one of the floors
    double next() const;            // the row of the first that is not drawn yet, or infinity
    void draw(const Frame& frame);  // that one

private:
    struct Shown {
        const RoomFire* fire;
        float strength;
    };
    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    std::vector<Shown> shown_;  // from the front to the back
    int plane_ = 0;             // a mesh that all of them share
};

}  // namespace beyond
