// The light that falls into a room through its windows and holes (windows.h), as one sees it in the air: thin sheets that begin at the glass and end
// where the light meets the floor.
#pragma once

#include <cstdint>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

class Sunbeams {
public:
    Sunbeams(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void draw(const Frame& frame) const;  // over all that stands in the rooms

private:
    void add(const Frame& frame, const RoomWindow& window, const Sunlight& light, uint32_t colour) const;
    int sheets() const { return shaders_.have_all() ? 4 : 2; }

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
};

}  // namespace beyond
