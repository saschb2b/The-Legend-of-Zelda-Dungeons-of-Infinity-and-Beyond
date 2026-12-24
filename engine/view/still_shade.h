// The shade of a whole forest, for the title's place. Its leaves were a third of all corners in every picture, and from so far away nobody sees
// their shadows move. So the shade is painted once, some rows of trees in each picture: that of the moon, and that of the next stroke of
// lightning, which comes from elsewhere, long before it strikes.
#pragma once

#include <functional>

#include "draw/graphics.h"
#include "view/lighting.h"

namespace beyond {

class StillShade {
public:
    explicit StillShade(Graphics& graphics) : graphics_(graphics) {}

    void close();
    // Before a picture: goes on with what is missing for this part of the land, on canvases that are so wide. `cast` lays down the shadows of all
    // that grows between two rows.
    using Cast = std::function<void(const Lighting::Sun& sun, double from, double to)>;
    void paint(const Rectangle& land, int width, const Lighting& lighting, const Cast& cast);
    // Lays the shade of this light where it falls. False if it is not finished.
    bool draw(const Lighting::Sun& sun);

    static constexpr double kPortion = 128;  // rows

private:
    struct Shade {
        int canvas = 0;
        float across = 0, down = 0;  // of its light
        double next = 0;             // the first row that is missing
    };
    enum { kMoon, kStroke, kShades };

    Graphics& graphics_;
    Rectangle land_;
    Shade shades_[kShades];
};

}  // namespace beyond
