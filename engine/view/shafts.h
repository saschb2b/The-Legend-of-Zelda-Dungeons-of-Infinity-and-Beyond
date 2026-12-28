// The light of a tall window as one sees it in the air of a room, where dust and damp hang: a thin shaft from the glass to its patch on the floor (sunlight.h).
//
// It is as deep as it is long, and sheets of light (sunbeams.h) would stand in it like steps. So only its outer sides are drawn, and from there on every pixel follows
// the eye's ray through the light until that leaves it.
#pragma once

#include "draw/graphics.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

class Water;

class Shafts {
public:
    Shafts(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void close();
    void draw(const Frame& frame, const Water& water);  // over all that stands in the rooms

private:
    void begin(const Frame& frame);
    void draw_shaft(const Frame& frame, const Sunlight& light, const Sunlight::Pane& pane);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    int sides_ = 0;   // a mesh that all of them share: the upper side, the left one and the right one,
    int around_ = 0;  // and all six for an eye that goes around the player, each to be seen from inside only
};

}  // namespace beyond
