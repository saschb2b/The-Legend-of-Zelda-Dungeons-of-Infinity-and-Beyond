// Draws the tall windows of a hall (RoomWindow::kTall). Each is one opening through the wall of the room and through the upper storey behind it: a deep sill, its
// sides, and the glass with the storm behind that.
#pragma once

#include "draw/graphics.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

class TallWindows {
public:
    TallWindows(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void close();
    // Its lower part right after the walls, and what is above their crown right after the upper storey.
    void draw(const Frame& frame, bool upper);

private:
    void begin(const Frame& frame);
    int planes_of(RoomWindow::Style style);
    void draw_window(const RoomModel& room, const RoomWindow& window, const Lighting::Room& light, bool upper);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    int planes_[2] = {};  // a mesh that all of a style share: on the upper storey, on the top of the wall below it, and on the face of that
};

}  // namespace beyond
