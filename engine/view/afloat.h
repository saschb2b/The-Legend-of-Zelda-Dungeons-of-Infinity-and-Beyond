// Pictures that hang in the air of a room and face the eye: smoke, drops, flakes. They are drawn flat over the whole picture. An eye that goes around the
// player sees them between everything else, so there each has to be as far away as it is (in_depth.h), and the furthest come first.
#pragma once

#include <vector>

#include "draw/graphics.h"

namespace beyond {

class TiltedCamera;

class Afloat {
public:
    // What is closer to the eye than that is not drawn, and what is not much further away only a little: nothing passes right before one's nose.
    static constexpr double kNearest = 14;
    static float there(double far);
    // After Graphics::set_view: all that comes now is so far away.
    static void put(Graphics& graphics, double far);
    static void put_on_floor(Graphics& graphics, const TiltedCamera& camera, double height);  // or as far as the floor at this height in its row of the picture

    void clear() { all_.clear(); }
    Vertex* add(double far);          // four corners
    void draw(Graphics& graphics, int texture);  // after set_view and its shader. Then it is empty

private:
    struct Quad {
        double far = 0;
        Vertex corners[4];
    };
    std::vector<Quad> all_;
    std::vector<int> order_;
};

}  // namespace beyond
