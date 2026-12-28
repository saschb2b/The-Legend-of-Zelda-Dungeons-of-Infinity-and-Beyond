// Rock as it breaks: flat faces with sharp edges between them, each a little lighter or darker than those beside it. Boulders are made of
// it (furniture_heavy.cpp), and the crystals of the mines grow out of it (crystals.h).
#pragma once

#include <vector>

#include "view/modeller.h"

namespace beyond {

// What lies beside embers has their light on the faces that look there.
struct Fireside {
    Vector middle;
    Modeller::Paint paint;  // of those faces
};

// It stands on `foot`, `half` is half as wide and as deep as it is, and all of its height. One that `is_small` has fewer faces.
void add_rock(Modeller& to, const Vector& foot, const Vector& half, const Modeller::Paint& paint, int seed, bool is_small = false, const Fireside* fire = nullptr);

// A rock projecting from a wall has a visible underside.
void add_wall_rock(Modeller& to, const Vector& facing, const Vector& foot, const Vector& half, const Modeller::Paint& paint, int seed);

// One whose faces somebody has chosen: what lies before a plane, so far from its middle, is broken off. `edge` is on the edges that lie above.
struct RockFace {
    Vector way;
    double far;
    Modeller::Paint paint;
};
void add_rock(Modeller& to, const Vector& foot, const Vector& half, const std::vector<RockFace>& faces, const Modeller::Paint& edge, int seed);

}  // namespace beyond
