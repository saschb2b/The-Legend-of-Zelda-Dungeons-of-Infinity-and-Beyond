// The weathercock on the square of the village: a heavy bird of copper that gives way to the wind on its pole, and behind its tail a wheel that shows how
// strong that is.
//
// It is scenery like the pedestal below it, and is built once. Whatever turns says so in its corners (Modeller::moving), and the shader of bodies turns
// them (kBodyCorner). A blade never leaves its quarter of the wheel: when it gets to the end of that the next one is where it began, and all four are
// alike. So those further away always come before the others.
#pragma once

#include "view/modeller.h"

namespace beyond {

class Weathercock {
public:
    enum Part { kPedestal, kBird, kWheel };  // the wheel turns with the bird, too

    // It stands on a pole in the piece of the sheet whose picture begins at this tile (pieces.h), and that ends here in the model of it.
    static bool is_drawn_at(int column, int row) { return column == 40 && row == 86; }
    static constexpr Vector kPole{16, 44, 36};
    static void add(Modeller& to);

    // How far the wind has turned both at a time that counts the steps of the game (Frame::time), in radians: the bird a little on its pole, and the wheel
    // around its axle, up to a quarter of a circle.
    struct Turn {
        float bird = 0, wheel = 0;
    };
    static Turn turn(float x, float y, float time);

    // Where the middle of the wheel is from the end of that pole, and the way of its axle, 1 long, in the room. Shaders have no room for more numbers that
    // change, so both are written into them (ShaderSet).
    static Vector hub();
    static Vector axle();
};

}  // namespace beyond
