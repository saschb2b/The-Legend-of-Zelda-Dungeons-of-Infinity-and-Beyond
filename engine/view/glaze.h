// What shines near a pot is on its glaze once more: small, with a firm edge, on the side that is towards it. So it wanders over the pot while somebody carries that past
// a lamp. The game draws the main light there as two white pixels.
//
// No shader has to know of it. It is a small piece that lies on the body and is drawn right after that.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/mood.h"
#include "view/things.h"
#include "view/turn.h"
#include "view/vector.h"

namespace beyond {

class Glaze {
public:
    explicit Glaze(Graphics& graphics) : graphics_(graphics) {}

    // What shines on a pot whose middle is there. `kept` is how much of the main light something keeps from it.
    struct Light {
        Vector way;            // to it, 1 long
        Colour colour;         // its brightest part is 1
        float strength = 0;    // from 0 to 1
        bool is_window = false;  // which has corners, and is larger than a flame
        bool is_lamp = false;
    };
    static std::vector<Light> lights_on(const Frame& frame, const Vector& middle, bool low, float kept);

    // Where one of them is seen on a pot that is turned like this: the middle of that place, from the corner where its body begins, and half of it along
    // the rim and up towards that.
    struct Spot {
        Vector at, along, up;
        float clear = 0;  // from 0, where the pot itself hides it, to 1
    };
    enum Part { kShoulder, kMouth };
    static Spot spot_on(Part part, const Turn& turn, const Vector& to_eye, const Light& light);

    // Everything on a pot that has just been drawn, for a camera that looks at the room itself. The corner is that of its body.
    void draw(const Frame& frame, const Stand& stand, const Vector& corner, const std::vector<Light>& lights) const;

    static constexpr Vector kMiddle{8, -3.9, 5.8};  // of a pot, from there

private:
    void lay(const Spot& spot, const Vector& corner, const Turn& turn, const Light& light) const;

    Graphics& graphics_;
};

}  // namespace beyond
