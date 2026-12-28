// What a script draws over every picture, after everything else: the game, its pages, the film between two rooms (passage.h) and the black in
// between. It goes right onto the window, in its pixels, so no surface has it, and nothing that the game keeps as a picture.
// This changes nothing in the world except through the script.
#pragma once

#include <utility>

#include "draw/drawing.h"
#include "script/scripts.h"
#include "script/value.h"

namespace beyond {

class World;

class Overlay {
public:
    Overlay(World& world, Scripts& scripts, Drawing& drawing) : world_(world), scripts_(scripts), drawing_(drawing) {}

    void set(Value script) { script_ = std::move(script); }  // undefined for none
    void draw(int width, int height);

private:
    friend struct WholeState;
    World& world_;
    Scripts& scripts_;
    Drawing& drawing_;
    Value script_;
};

}  // namespace beyond
