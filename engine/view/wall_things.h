// Draws the lights, curtains and signs on the walls of rooms (wall_pictures.h). The picture that the game draws of each lies on the canvas of
// the flat pictures, and its body shows it. The game swaps the picture of a curtain that is cut. Here its roots fall (wall_roots.h).
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/hung_things.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/structure.h"
#include "view/thinning.h"
#include "view/things.h"
#include "view/wall_meshes.h"

namespace beyond {

class WallThings {
public:
    WallThings(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms, HungThings& swinging)
        : graphics_(graphics), shaders_(shaders), rooms_(rooms), swinging_(swinging), meshes_(graphics) {}

    void close();
    void begin(int passed) { passed_ = passed; }  // a picture, so many steps of the game after the last one
    // Once for every picture: draws theirs onto that canvas, which is the target.
    void lay(const std::vector<Stand>& stands, const Atlas& atlas, Structure& structure);
    // Those that hang on a wall, or those that stand on top of one that is cut.
    bool has(bool on_top) const;
    // With the shader of scenery, and without those that are on their way out if that is given
    void draw(const Frame& frame, bool on_top, const Thinning* thinning = nullptr);
    void draw_only(const Frame& frame, int number);  // one of them
    void draw_flames(const Frame& frame, bool on_top, const Thinning* thinning = nullptr) const;
    // As what an eye behind the player may have before it. There is no opening in a curtain before a door: he walks through it.
    void gather(std::vector<Thinning::Thing>& to) const;
    std::vector<Vector> flames() const;  // where all of them stand

private:
    struct Hung {
        const WallPicture* picture;
        const RoomModel* room;
        WallFrame frame;
        RootFires fires = {};  // before a curtain
    };
    HungThings::Curtain body_of(const Hung& hung, const WallPicture& picture) const;
    void draw_one(const Frame& frame, const Look& look, const Hung& hung);
    static Thinning::Thing thing_of(const Hung& hung);
    // A curtain. From the step in which it is cut its roots have another shape in each one, until they lie still.
    struct Curtain {
        double left, top;
        bool is_cut, is_seen;
        RootFall fall;
        int mesh, shown;  // in Graphics, and the step for which it was built
        uint32_t faces;
    };
    void follow(const Hung& hung);
    bool draw_falling(const Frame& frame, const Hung& hung, const HungThings::Curtain& body);  // false if it lies

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    HungThings& swinging_;
    WallMeshes meshes_;
    std::vector<Hung> hung_;  // from the north to the south
    std::vector<Curtain> curtains_;
    int passed_ = 0;
};

}  // namespace beyond
