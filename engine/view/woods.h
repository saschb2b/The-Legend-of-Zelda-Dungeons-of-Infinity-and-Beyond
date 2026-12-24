// Where the trees stand around the two rooms that the title shows, and what each of them looks like (grove_looks.h).
//
// They stand in bands that bend down from the slopes to the path, and between two of these lie glades with mist: so one sees one row of crowns
// behind the other, and how far the wood goes on. In every band there are groups with old trees in the middle and young ones at the edges, gaps,
// and here and there a high one that rises over all others.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "view/camera.h"
#include "view/props.h"

namespace beyond {

struct GroveTree {
    double x = 0, y = 0, z = 0;  // its foot
    double size = 1;             // times its look
    double tone = 0;             // how much lighter it is than others, from -1 to 1
    double leans = 0;            // so far to the east for every pixel of its height
    int look = 0;                // LookNumber
    bool beside = false;         // the camera comes close to it on its way to the hero
    double stands = 0;           // so far north of its foot the trunk is, as with the trees of the rooms
    bool of_room = false;        // whether it is one of those
};

// Grows those that stand between the trees of the rooms, some of them at a time.
class WoodsBuilder {
public:
    explicit WoodsBuilder(const std::vector<Props::Trunk>& rooms);
    ~WoodsBuilder();
    // False if nothing was left to do.
    bool step();
    std::vector<GroveTree> take();  // from the north to the south

private:
    class Taken;
    void add(GroveTree tree);
    void try_one(int number);

    std::unique_ptr<Taken> taken_;
    std::vector<GroveTree> trees_;
    int next_ = 0;
};

class Woods {
public:
    // All of them at once
    static std::vector<GroveTree> grow(const std::vector<Props::Trunk>& rooms);
    // Those of the rooms themselves, with their twins beyond the edges.
    static std::vector<GroveTree> of_rooms(const std::vector<Props::Trunk>& rooms);

    // Whether something of it is in the picture of this camera, or could be, in the wind.
    static bool is_seen(const GroveTree& tree, const TiltedCamera& camera);

    // Whether a place lies in one of the bands, 1 in its middle and 0 in the middle of a glade.
    static double band(double x, double y);
};

}  // namespace beyond
