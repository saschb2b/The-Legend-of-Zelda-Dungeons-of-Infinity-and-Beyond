// The band of boulders that runs around everything that lies below a cliff in the game's drawing, on all sides of it. Of a cliff that falls away
// from us, or that we look along, the model shows no more than its upper edge, so there they lie on the turf along that.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/crags.h"
#include "view/growth.h"
#include "view/relief.h"
#include "view/vector.h"

namespace beyond {

class PropBuilder;

class Crest {
public:
    // Along such edges of a room, which it marks. Those where turf would lie below a boulder are gone.
    Crest(std::vector<GrassEdge>& edges, const Rectangle& room);
    // Adds them to the relief of a room, after everything else on the tops of its walls.
    void add_to(Relief& relief) const;
    void add_snow(PropBuilder& builder, bool fine, const Walls& walls) const;

private:
    // A straight piece of an edge, and how far its end moves for every pixel away from it
    struct Line {
        bool turned = false;       // it goes from north to south
        double at = 0, from = 0, to = 0, z = 0;
        int behind = 0;            // the way to the turf: 1 to the east or to the south
        Crag::End first, last;
    };
    struct Boulder {
        size_t line;
        Crag::Lump lump;
        double x, y, z, reach;     // its middle, and how far it goes from there
    };
    void find_lines(const std::vector<GrassEdge>& edges);
    void find_corners();
    static bool is_cut(const Line& line, const Crag::Lump& lump, const Rectangle& room);
    static Vector place(const Line& line, const Crag::Point& point);

    std::vector<Line> lines_;
    std::vector<Boulder> boulders_;  // from the north to the south
};

}  // namespace beyond
