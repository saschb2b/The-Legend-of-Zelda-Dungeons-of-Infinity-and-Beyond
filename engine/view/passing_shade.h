// The shadow of something large that swims far above a room: in the long hall one sees it through the glass as well. It is one soft shape, a catfish as long as the
// room, with fins and feelers, and a slow bend runs from its head to its tail while it goes by.
//
// It lies on the canvas of the shadows (shadows.h) in what takes the main light. So it lies on floors, walls and bodies by itself, the net of light from the water is gone in it
// as well, a lamp stays as bright as it is, and a picture asks for nothing more. Whoever lives there says where it is (Lighting::passing_shade), from the clock (`swim`).
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"

namespace beyond {

class ShaderSet;

struct PassingShade {
    float strength = 0;              // So much of the main light does not get through its middle. 0: there is none
    float x = 0, y = 0;              // the place on the floor below its middle,
    float across = 1, down = 0;      // the way it goes, 1 long,
    float speed = 0;                 // and so many pixels in a step
    float length = 170, width = 50;  // from its nose to the end of its tail, and of its body
    float soft = 9;                  // pixels of its edge
    float bend = 0, bends = 0;       // how far on its way from the head (0) to the tail (1) its bend is, and so much further in a step. After that the next one begins.
    float early = 0;                 // so many steps before that the picture is (between.h)

    // On its way from one place to another, which takes it so many steps: where it is after `part` of that, from 0 to 1. Its bend goes through it once.
    void swim(double from_x, double from_y, double to_x, double to_y, float part, int steps);
    // How much of the main light its body takes at a place. Its fins and feelers are too narrow for whoever stands there.
    float at(double at_x, double at_y) const;
    // Onto the canvas that is set, whose view shows the room. Where another shadow lies it is not darker than one.
    void draw(Graphics& graphics, const ShaderSet& shaders) const;

private:
    // A place on the middle line of one of its parts: pixels behind its nose and aside, a way across that line, 1 long, half of its width, how far inside of its edge the
    // middle is, and how much of it is there.
    struct Rib {
        float back, aside, over_back, over_aside, wide, inside, there;
    };
    float sways(float on) const;     // so many pixels aside it is there, from its nose (0) to its tail (1)
    void add_body(std::vector<Rib>& ribs) const;
    void add_fin(std::vector<Rib>& ribs, float on, float out, float deep, float thick, float side) const;
    void add_feeler(std::vector<Rib>& ribs, float side) const;
};

}  // namespace beyond
