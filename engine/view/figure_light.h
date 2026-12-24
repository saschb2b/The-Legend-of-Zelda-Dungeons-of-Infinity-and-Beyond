// The light on someone who stands in a room, in few numbers: for the quality that does not work it out for every pixel.
#pragma once

#include "view/camera.h"
#include "view/mood.h"

namespace beyond {

class Lighting;

struct FigureLight {
    // A way in the picture of a card that faces the eye: across and down it, and ahead of it.
    struct Way {
        float across = 0, down = 0, ahead = 1;
    };
    Colour around;     // from everywhere,
    Colour key, lamp;  // from the main light and from the strongest lamp
    Way lamp_way;      // towards that
    float limit = 1;   // what that has to be multiplied with where every pixel works out its own light, so that much of it is not too much

    // What reaches something without a side, like smoke.
    Colour on_all_sides() const { return around + (key + lamp) * 0.6f; }
};

// `shade` is how much of the main light walls keep from it.
FigureLight light_on(const Lighting& lighting, const TiltedCamera& camera, double x, double y, double z, float shade);
FigureLight::Way way_on_card(const TiltedCamera& camera, float x, float y, float z);  // of a way in the room

}  // namespace beyond
