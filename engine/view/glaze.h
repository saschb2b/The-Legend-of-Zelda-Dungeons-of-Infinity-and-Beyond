// What shines near a pot is on its glaze once more: a soft spot with a small bright heart, on the side that is towards it. So it wanders over the pot while somebody
// carries that past a lamp. The game draws the main light there as two white pixels on the belt, and only there it is here: not on the lip, and not on the raw clay below.
//
// No shader has to know of it. It is a small piece that lies on the body and is drawn right after that.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/mood.h"
#include "view/pot_form.h"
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
        bool is_window = false;  // which is larger than a flame
    };
    static std::vector<Light> lights_on(const Frame& frame, const Vector& middle, bool low, float kept);
    // Whatever stands in the main light shows it in the same place: before the room and a little to the left, as the game draws it.
    static constexpr Vector kAsDrawn{-0.17, 0.30, 0.94};

    // Where one of them is seen on a pot that is turned like this: the middle of that place, from the corner where its body begins, and half of it along
    // the belt and up over that.
    struct Spot {
        Vector at, along, up;
        float clear = 0;  // from 0, where the pot itself hides it, to 1,
        float heart = 0;  // and how much it has of the one white heart that a pot shows
    };
    static Spot spot_on(const PotForm& form, const Turn& turn, const Vector& to_eye, const Light& light);
    static std::vector<Spot> spots_on(const PotForm& form, const Turn& turn, const Vector& to_eye, const std::vector<Light>& lights);  // of each of them, with its share of the heart

    // Everything on a pot that has just been drawn, for a camera that looks at the room itself from there. The corner is that of its body.
    void draw(const PotForm& form, const Turn& turn, const Vector& corner, const Vector& eye, const std::vector<Light>& lights) const;

    static constexpr Vector kMiddle{8, -3.9, 5.8};  // of a pot, from there

private:
    void lay(const Spot& spot, const Vector& corner, const Turn& turn, const Light& light) const;

    Graphics& graphics_;
};

}  // namespace beyond
