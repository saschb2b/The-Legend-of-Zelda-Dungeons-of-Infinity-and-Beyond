// Draws the tall windows of a hall (RoomWindow::kTall). Each is an opening through its upper storey: a deep sill, its sides, and the glass with the storm behind that.
// The openings of other floors (openings.h) are like that, too, with their own bars and without glass.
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
    void draw(const Frame& frame);  // right after the storeys that they are in

private:
    void begin(const Frame& frame);
    int plane_of(RoomWindow::Style style);
    void draw_window(const RoomModel& room, const RoomWindow& window, const Lighting::Room& light);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    int planes_[RoomWindow::kStyles - RoomWindow::kTall] = {};  // a mesh that all of a style share, as large as one with its frame and the light around that
};

}  // namespace beyond
