// Cuts something hollow into the pieces that it breaks into, whatever its form is. Its wall is given as it is drawn: closed, and every face as one sees it from outside. To
// each piece belongs what is nearest to a place of its own. It gets a raw inner side, and edges as thick as the wall. As long as nothing has moved they are the whole thing.
// Where the wall has a hole its edge is as thick.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "draw/graphics.h"
#include "view/shards.h"
#include "view/vector.h"

namespace beyond {

// A wall whose faces know which places they share
struct Shell {
    struct Point {
        size_t place = 0;
        Vector faces;
        double u = 0, v = 0, light = 1;
    };
    struct Face {
        std::array<Point, 4> points;  // around it
        size_t count = 0;
        bool is_bent = false;         // along the line from its first point to its third one
        int whole_of = -1;            // It is no wall but something that has grown on this piece, with a back of its own. -1: it is cut
        bool is_narrow = false;       // Something polished shows a small light there (find_small_light in solids.h).
    };
    std::vector<Face> faces;
    std::vector<Vector> places;

    Shell() = default;
    explicit Shell(const std::vector<Corner>& wall);  // It has four corners for each face, in rows as ShapeMaker leaves them.

private:
    Point point_of(const Corner& corner);
};

struct ShellCut {
    // Where a piece has its middle, more or less. `small`: so much nearer than to all others something has to be to it.
    struct Seed {
        Vector at;
        double small = 0;
        bool is_large = false, is_chip = false;
        bool is_deep = false;  // Something goes far into it, so its inner side follows its wall. All others are plain shells.
    };
    std::vector<Seed> seeds;
    double thick = 0.5;               // the wall
    double rough = 0.4;               // so far a crack may leave its straight way,
    int dice = 0;                     // and it does so in another way for each number
    float inner_u = 0, inner_v = 0;   // the place of its picture that all of its inner side shows,
    float edge_u = 0, edge_v = 0;     // and the one where it is broken
    // Of what its three sides are (Shard::Face::matter), and how much light the last two have once it is open
    int matter = Shard::kOwn, inner_matter = Shard::kOwn, edge_matter = Shard::kOwn;
    float inner_light = 0.92f, edge_light = 0.96f;
    bool is_clear = false;            // One sees through it, so its inner side has that light before it breaks, too.
};
// The piece around one of these. It has no faces if nothing of the wall belongs to it.
Shard cut_shell(const Shell& wall, const ShellCut& cut, size_t number);

}  // namespace beyond
