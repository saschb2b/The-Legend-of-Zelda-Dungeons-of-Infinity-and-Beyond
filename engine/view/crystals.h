// Crystals, as they grow in the rock of the mines and lie in the baskets of those who sell them (furniture_things.cpp): six sides and a
// point, each side cut flat, so that every one of them catches the light by itself.
//
// Plain functions, so they can be tested by themselves.
#pragma once

#include <vector>

#include "view/modeller.h"
#include "view/paint_box.h"

namespace beyond {

class PropBuilder;
struct Relief;
struct Small;

struct Crystal {
    double radius = 1.6, high = 6;
    double lean_x = 0, lean_y = 0;  // how far its point is beside its foot
    PaintBox::Colour colour = PaintBox::kAmethyst;
    double turned = 0;              // around itself, in radians
    PaintBox::Colour tip = colour;  // of its point, where that is in the light
    double shoulder = 0.70;         // where that begins, in parts of its height
    double spark = 0;               // half of the bright dot on its point
};
void add_crystal(Modeller& to, const Vector& foot, const Crystal& crystal);
// What one of the small pictures of crystals shows. Its foot is in the middle of the picture's lower edge, which is at 0.
void add_small_crystal(Modeller& to, const Small& small, int seed);
// The same on a wall whose surface goes along one way and faces another one: a few that have grown out of the rock together, away from it.
void add_grown_crystals(Modeller& to, const Small& small, const Vector& along, const Vector& facing, int seed);

// One that the level has on a wall.
struct RockCrystal {
    const Small* small = nullptr;
    int column = 0, row = 0;  // of its tile, from the room's corner
    bool lower = false;       // on a wall around the lower floor
    bool mirrored = false;
};
// `x` and `y` are the room's corner.
void add_rock_crystals(PropBuilder& to, const std::vector<RockCrystal>& crystals, const Relief& relief, double x, double y);

}  // namespace beyond
