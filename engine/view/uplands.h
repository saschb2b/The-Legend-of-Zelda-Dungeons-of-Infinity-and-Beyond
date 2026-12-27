// The land around the village, for a window that shows more than the game's picture: the cliffs at its edge go on as grass with old trees on it.
//
// The game has nothing there but its caves and houses, which nobody sees from outside. So all of this gives way when somebody goes into one of them
// (RoomModel::ways). Every place belongs to the nearest of the rooms under the open sky, and what is there only follows from where it is.
#pragma once

#include <vector>

#include "view/camera.h"
#include "view/level.h"
#include "view/prop_builder.h"
#include "view/relief.h"

namespace beyond {

class Uplands {
public:
    // Around one of the rooms under the open sky, which are all there. `falls` are the edges of all waterfalls: their streams come through the trees. The
    // window shows so much beside the game's picture.
    Uplands(std::vector<Level::Room> rooms, const Level::Room& own, const std::vector<Rectangle>& falls, const TiltedCamera::Sides& seen);

    // As high as the tops of its cliffs
    void add_land(Relief& relief);
    // After its own scenery: one of the trees. False if nothing was left to do.
    bool step(PropBuilder& builder);
    const TiltedCamera::Sides& reach() const { return reach_; }  // so far beyond the room it goes: not at all where the next room lies

private:
    struct Old {  // a tree
        double x, y, size;
        bool is_own;
    };
    size_t nearest(double x, double y) const;  // of the rooms
    bool is_land(double x, double y) const;
    bool has_room_for_tree(double x, double y) const;
    void leave_out_next(Relief& relief) const;
    void find_trees();
    double light_at(double x, double y) const;
    void lay(Relief& relief, double left, double top, double right, double bottom) const;

    std::vector<Level::Room> rooms_;
    size_t own_ = 0;                  // which of them this is
    std::vector<Rectangle> falls_;    // under the open sky
    TiltedCamera::Sides reach_;
    double high_ = 0;
    std::vector<Old> trees_;          // from north to south, also some of the next rooms, whose shade reaches over here
    size_t next_ = 0;
};

}  // namespace beyond
