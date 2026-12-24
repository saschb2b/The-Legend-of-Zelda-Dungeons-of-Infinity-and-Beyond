// Rock as it breaks: flat faces with sharp edges between them, each a little lighter or darker than those beside it. Boulders are made of
// it (furniture_heavy.cpp), and the crystals of the mines grow out of it (crystals.h).
#pragma once

#include "view/modeller.h"

namespace beyond {

// What lies beside embers has their light on the faces that look there.
struct Fireside {
    Vector middle;
    Modeller::Paint paint;  // of those faces
};

// It stands on `foot`, `half` is half as wide and as deep as it is, and all of its height. One that `is_small` has fewer faces.
void add_rock(Modeller& to, const Vector& foot, const Vector& half, const Modeller::Paint& paint, int seed, bool is_small = false, const Fireside* fire = nullptr);

}  // namespace beyond
