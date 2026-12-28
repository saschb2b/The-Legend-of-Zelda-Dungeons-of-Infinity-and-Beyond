// What falls out of the running screens of the arcade: a patch of light on the carpet before each, an edge of it on head and shoulders of whoever
// stands there, and a little on the machine itself, around its glass. No lamp of the shaders is so small, and they have only eight.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/mood.h"
#include "view/shader_set.h"
#include "view/thing_shapes.h"
#include "view/vector.h"

namespace beyond {

class TiltedCamera;
struct Stand;

class ScreenLight {
public:
    // Where the screen of a machine is, as its body has it (arcade_machines.h): its middle and half its size, from the lower left corner of the
    // picture. Its light falls on the floor south of a line, so wide to both sides and so far.
    struct Glass {
        ThingShape shape;
        Vector middle, half;
        double front, wide, far;
        float patch = 1;   // how bright it is there. With 0 none of it falls so far
        float own = 1;     // and on the machine itself,
        double over = 0;   // where so much around the screen has all of it
        double grows = 0;  // so much higher with every field of the tower that has light. Its middle is that of nothing yet
    };
    static const Glass* glass_of(ThingShape shape);  // nullptr if it has none, or one that looks up

    // Before a picture. `time` counts the pictures, and `open` is how much light there is without the screens (Lighting::open): the more, the less
    // one sees of theirs
    void update(const std::vector<Stand>& stands, double time, float open);
    void clear() { all_.clear(); }
    bool empty() const { return all_.empty(); }
    // How much of all that falls on somebody whose feet are there
    Colour on(double x, double y) const;
    // The patches on one of the two floors
    void draw(Graphics& graphics, const ShaderSet& shaders, const TiltedCamera& camera, double floor) const;
    // Tells the present shader about the screen of the machine that it draws next. Without one it gets none
    void put(Graphics& graphics, const Stand& stand) const;

private:
    struct Screen {
        int instance = 0;
        double x = 0, y = 0, z = 0;  // the middle of that line
        const Glass* glass = nullptr;
        Colour colour;
    };
    std::vector<Screen> all_;
};

}  // namespace beyond
