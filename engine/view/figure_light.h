// The light on someone who stands in a room, in few numbers: for the quality that does not work it out for every pixel.
#pragma once

#include "view/camera.h"
#include "view/mood.h"

namespace beyond {

class Lighting;
struct ShadeOfLamps;

struct FigureLight {
    // A way in the picture of a card that faces the eye: across and down it, and ahead of it.
    struct Way {
        float across = 0, down = 0, ahead = 1;
    };
    Colour around;     // from everywhere,
    Colour key, lamp;  // from the main light and from the strongest lamp
    Way lamp_way;      // towards that
    float limit = 1;   // what that has to be multiplied with where every pixel works out its own light, so that much of it is not too much
    float no_lamp = 1;  // the part of all that which no lamp gives

    // What reaches something without a side, like smoke.
    Colour on_all_sides() const { return around + (key + lamp) * 0.6f; }
};

// `shade` is how much of the main light something keeps from it, and `kept` what the lamps lack there.
FigureLight light_on(const Lighting& lighting, const TiltedCamera& camera, double x, double y, double z, float shade, const ShadeOfLamps* kept = nullptr);
FigureLight::Way way_on_card(const TiltedCamera& camera, float x, float y, float z);  // of a way in the room
FigureLight::Way key_on_card(const Lighting& lighting, const TiltedCamera& camera);     // and that towards the main light
// The main light stands behind everybody and lies on their heads and shoulders, but one must see their faces. So much of it the ground throws back
// at what faces the eye. The moon leaves them dark.
float thrown_back(const Lighting& lighting, const TiltedCamera& camera);

}  // namespace beyond
