// The heads that lie in the catacombs, hundreds of them (storey_catacombs.h). There is one form, that of the prisoner whom the game has drawn on the same walls: its crown
// is round, from there down to the cheekbones it is equally wide, then half as wide down to the chin, and the two sockets and the hole of its nose are black in every
// light. It is written as a body that knows how far away its skin is, and the net of its faces lies on that.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/vector.h"

namespace beyond {

struct SkullForm {
    // How much of it one can see: close by, from further away, as little more than a shape in the dark, that far up, and in the smallest picture
    enum Detail { kNear, kMiddle, kFar, kLeast, kBare, kDetails };
    struct Point {
        Vector at, way;     // to the right as one sees its face, down, and out of the face. It is about as wide as 1 to both sides
        double open = 1;    // how much light gets there past the rest of it
    };
    struct Face {
        Point around[4];
        bool is_hollow = false;  // It goes in there. No light shows what is inside, and `open` says how much of it a hollow swallows.
    };
    std::vector<Face> faces;  // What lies over another one in the picture comes later.
    // For an eye that goes around (AllAround) the nearest face counts, whatever comes later. There what is hollow lies so far before the net itself, each in one flat face of it.
    static constexpr double kBefore = 0.02;

    static const SkullForm& of(Detail detail, bool all_around = false);

    // How far a place is from its skin, below 0 inside of it. The sockets are not cut out.
    static double way_to(const Vector& place);

private:
    SkullForm(Detail detail, bool all_around);
};

}  // namespace beyond
