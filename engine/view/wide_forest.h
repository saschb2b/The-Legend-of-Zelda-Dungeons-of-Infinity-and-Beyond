// The forest around the two rooms of the first floor, for a window that shows more of it than those have themselves: the same trees at the same
// places as around the title (grove.h), but painted for the game's camera, which looks down on them.
#pragma once

#include "draw/graphics.h"
#include "view/camera.h"
#include "view/grove.h"
#include "view/props.h"
#include "view/quality.h"
#include "view/shader_set.h"

namespace beyond {

class WideForest {
public:
    WideForest(Graphics& graphics, const ShaderSet& shaders) : grove_(graphics, shaders) {}

    // On this floor the window shows so much beside the game's picture, with so many pixels for one of the game. Where that needs no more than the rooms
    // have, or there is no forest, this gives back what it had.
    void open(int floor, Quality quality, double unit, const TiltedCamera::Sides& seen);
    void close();
    bool prepare(bool gently = false);  // a portion of what takes long, as in grove.h. False if nothing was left to do
    Grove* grove() { return is_ready_ ? &grove_ : nullptr; }  // as soon as all of it is there

private:
    Grove grove_;
    Props rooms_;  // of which it only knows where trees stand
    bool is_open_ = false, is_ready_ = false;
};

}  // namespace beyond
