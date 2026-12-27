// Draws the lights, curtains and signs on the walls of rooms (wall_pictures.h). The picture that the game draws of each lies on the canvas of
// the flat pictures, and its body shows it. The game swaps the picture of a curtain that is cut. Here its roots fall (wall_roots.h).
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

    void close();
    void begin(int passed) { passed_ = passed; }  // a picture, so many steps of the game after the last one
    // Once for every picture: draws theirs onto that canvas, which is the target.
    void lay(const std::vector<Stand>& stands, const Atlas& atlas, Structure& structure);
    // Those that hang on a wall, or those that stand on top of one that is cut.
    bool has(bool on_top) const;
    void draw(const Frame& frame, bool on_top);  // with the shader of scenery
    void draw_flames(const Frame& frame, bool on_top) const;
    std::vector<Vector> flames() const;  // where all of them stand

private:
    struct Hung {
        const WallPicture* picture;
        const RoomModel* room;
        WallFrame frame;
    };
    // A curtain. From the step in which it is cut its roots have another shape in each one, until they lie still.
    struct Curtain {
        double left, top;
        bool is_cut, is_seen;
        RootFall fall;
        int mesh, shown;  // in Graphics, and the step for which it was built
        uint32_t faces;
    };
    void follow(const Hung& hung);
    bool draw_falling(const Frame& frame, const Hung& hung, int shape, bool fine);  // false if it lies

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    WallMeshes meshes_;
    std::vector<Hung> hung_;  // from the north to the south
    std::vector<Curtain> curtains_;
    int passed_ = 0;
};

}  // namespace beyond
