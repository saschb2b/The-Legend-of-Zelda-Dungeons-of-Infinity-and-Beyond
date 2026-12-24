// Draws the lights, curtains and signs on the walls of rooms (wall_pictures.h). The picture that the game draws of each lies on the canvas of
// the flat pictures, and its body shows it.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/structure.h"
#include "view/things.h"
#include "view/wall_meshes.h"

namespace beyond {

class WallThings {
public:
    WallThings(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms)
        : graphics_(graphics), shaders_(shaders), rooms_(rooms), meshes_(graphics) {}

    void close() { meshes_.close(); }
    // Once for every picture: draws theirs onto that canvas, which is the target.
    void lay(const std::vector<Stand>& stands, const Atlas& atlas, Structure& structure);
    // Those that hang on a wall, or those that stand on top of one that is cut.
    bool has(bool on_top) const;
    void draw(const Frame& frame, bool on_top);  // with the shader of scenery
    void draw_flames(const Frame& frame, bool on_top) const;

private:
    struct Hung {
        const WallPicture* picture;
        const RoomModel* room;
        WallFrame frame;
    };

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    WallMeshes meshes_;
    std::vector<Hung> hung_;  // from the north to the south
};

}  // namespace beyond
