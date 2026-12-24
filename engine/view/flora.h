// The plants of every area. The game draws one bush and one kind of flowers for all of them. Here each area has its own kind and its own
// green, in the family of its colours (docs/DIRECTION.md): clipped, dark and cool in the castle, moss below it, reeds in the sewers, lush in
// the village, thick leaves in the desert, dry ones in the ruins, wet ones in the water temple, pale ones in the mines.
//
// Plants beside the ways of an area are in here as well (wayside.cpp). What only one area has, like the hedges of the village, keeps the
// colours of plants.cpp.
#pragma once

#include "view/meadow.h"
#include "view/plants.h"

namespace beyond {

struct Flora {
    // Some of the colours of all plants (kPlantPalette) are others in this area.
    struct Tint {
        PlantColours colours = kBushColours;
        float shades[kColoursOfPlant][3] = {};
        float width = 0;  // half that of a leaf. 0: no tint
    };
    static constexpr int kTints = 4;
    // By the wayside: how much there is (0: nothing), and in which part of all places dry grass, green grass and moss. In the others lie stones,
    // or nothing.
    struct Wayside {
        double much = 0, straw = 0, green = 0, moss = 0;
        MeadowCard::Moss tone = MeadowCard::kFresh;
        double hue = 0.5;     // of green grass, from a cool to a warm one
        bool cracks = false;  // grass grows between the slabs of a floor as well
        bool stones = false;
        bool leaves = false;  // here and there one that the wind has brought
    };
    Tree bush, flowers;
    Tint tints[kTints];
    Wayside wayside;
    float calm = 0;  // so much closer together all colours of plants are. Beside plain walls and floors the green of the forest is too loud.
};

const Flora& flora_of(int floor);

}  // namespace beyond
