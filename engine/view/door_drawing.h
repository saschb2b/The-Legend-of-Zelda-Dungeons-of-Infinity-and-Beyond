// Draws what changes in the doors of the rooms: the way that one sees through the opening, and the leaf that closes it. The game swaps
// pictures of a door at once. Here its shutter slides up and falls, and the halves of a locked one swing open (door_motion.h).
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/door_leaves.h"
#include "view/door_motion.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/structure.h"
#include "view/wall_meshes.h"

namespace beyond {

class DoorDrawing {
public:
    DoorDrawing(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms)
        : graphics_(graphics), shaders_(shaders), rooms_(rooms), meshes_(graphics) {}

    void close();
    // Once for every step of the game that is seen: moves the leaves as far as they get in so many steps.
    void update(int passed);
    // They are drawn as they were so many steps before that.
    void look_back(float early) { early_ = early; }
    // Those that move have other pictures in the game. This draws them whole, onto the canvas of the flat pictures, which is the target.
    // The game's own shader darkens them like all others, where a room is dark.
    void lay(const Atlas& atlas, Structure& structure, bool upper);
    void draw_ways(const Frame& frame, bool upper);
    void draw_openings(const Frame& frame);  // nothing but these, with the shader that is set
    // Those that are drawn together with a group of what hangs on walls (hangings.h), with the shader of scenery.
    bool has_leaves(Props::Group group) const;
    void draw_leaves(const Frame& frame, Props::Group group, RoomModels::Which which = RoomModels::kEvery);

private:
    struct Leaf {
        int door;           // the game's number
        DoorMotion motion;
        bool seen;          // in this picture
    };
    template <typename Visit>
    void each(bool upper, Visit&& visit) const;
    template <typename Visit>
    void each_leaf(Props::Group group, Visit&& visit) const;
    const Leaf* leaf_of(const Doorway& doorway) const;  // nullptr if nothing is in the opening
    void move(const Door& door, int passed);
    void draw_way(const Frame& frame, const Doorway& doorway);
    void draw_opening(const Frame& frame, const Doorway& doorway);
    // The model of a leaf without what is over a line.
    const WallMeshes::Mesh& mesh_of(const Doorway& doorway, DoorLeaf::Part part, int line = 0);
    void draw_shutter(const Frame& frame, const Doorway& doorway, const Leaf& leaf);
    void draw_halves(const Frame& frame, const Doorway& doorway, const Leaf& leaf);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    WallMeshes meshes_;
    int floor_ = 0;  // for which they are
    std::vector<Leaf> leaves_;
    float early_ = 0;
};

}  // namespace beyond
