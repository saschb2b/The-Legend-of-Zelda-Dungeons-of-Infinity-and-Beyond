// The soot that a bomb or a fire leaves on the walls beside it. It rises: up there it gets further than on a floor (ground_marks.h).
//
// All walls get it in the same way, whatever they are made of. One that sounds hollow or has a crack looks after a blast as every other one does, and its crack
// is still to be seen. A few quads lie on the faces of the walls, and they are only made when there is other soot. Where there is none nothing is drawn.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/ground_marks.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/walls.h"

namespace beyond {

class WallSoot {
public:
    WallSoot(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void close();
    void clear();
    // A mark whose place counts from the corner of this room
    void add(int room, bool is_upper, const GroundMark& mark);
    // Right after the walls that rise from the lower floor, or the others, and before what hangs there
    void draw(const Frame& frame, bool upper);

    // The faces of the walls that soot from this place on their floor reaches, from one row of their picture up to another. In u and v is how far each corner is
    // from there, along the wall and away from it, in parts of the mark's size, and in its colour how much gets there at all.
    static void add_faces(const Walls& walls, const GroundMark& mark, float x, float y, int from, int to, std::vector<Corner>& corners);

private:
    struct Spot {
        int room;
        bool is_upper;
        GroundMark mark;
    };
    struct Part {                      // of the mesh: what lies on the walls of one room that are drawn at once
        int room;
        bool is_upper;
        uint32_t first, count;
    };
    void build();
    void add(const RoomModel& room, bool is_upper);
    bool is_old() const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    std::vector<Spot> spots_;
    std::vector<Part> parts_;
    std::vector<Corner> corners_;
    std::vector<int> missing_;         // rooms that were not there when the mesh was made
    bool has_changed_ = false;
    int mesh_ = 0;                     // in Graphics, and nothing before there is soot
};

}  // namespace beyond
