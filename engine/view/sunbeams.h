// The light that falls into a room through its windows and holes (openings.h), as one sees it in the air. From every patch on the floor a shaft goes
// up to where the light comes from. A few sheets of it, one behind the other, make it look deep.
#pragma once

#include "draw/graphics.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

class Sunbeams {
public:
    Sunbeams(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void draw(const Frame& frame) const;  // over everything that stands in the rooms

private:
    void add(const Frame& frame, const Opening& opening, float floor, uint32_t colour) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
};

}  // namespace beyond
