// The slopes in the game's drawings: bright pixels stand out, dark ones lie deeper. They are worked out once for each pixel of the game,
// on a canvas that is laid out like the one with the flat pictures. Only the best quality needs it.
#pragma once

#include "draw/graphics.h"
#include "view/look.h"
#include "view/prints.h"
#include "view/roofs.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

class Structure {
public:
    Structure(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void open() { canvas_ = graphics_.add_surface(Atlas::kCanvasWidth, Atlas::kCanvasHeight); }
    void close();
    void draw(const Frame& frame, const Roofs& roofs);  // these say how many stones of walls are there
    void press(const Atlas& atlas, const Prints& prints);  // into the upper floor. Alpha is 1 where there are none
    int canvas() const { return canvas_; }

private:
    bool is_needed(const Atlas& atlas, Atlas::Place place) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    int canvas_ = 0;
};

}  // namespace beyond
