// While an eye goes around the player the scene has depths (TiltedCamera::Follow, Graphics::set_depth). What hides nothing says so here for as long as it
// is drawn: light and smoke are only tested, and what lies on a floor or a wall comes a little nearer. Without depths this does nothing.
#pragma once

#include "draw/graphics.h"

namespace beyond {

class InDepth {
public:
    InDepth(Graphics& graphics, uint32_t how) : graphics_(graphics), before_(graphics.depth()) {
        if (before_) graphics_.set_depth(how);
    }
    ~InDepth() { graphics_.set_depth(before_); }
    InDepth(const InDepth&) = delete;
    InDepth& operator=(const InDepth&) = delete;

private:
    Graphics& graphics_;
    const uint32_t before_;
};

constexpr uint32_t kSeenThrough = Graphics::kTested, kLyingOn = Graphics::kTested | Graphics::kNearer, kFixedTo = Graphics::kTested | Graphics::kHiding | Graphics::kNearer;
// What is less of a pixel than this is none (`CutAt` in shader_set.cpp): of what stands there, and of what has soft edges
constexpr float kOfSolid = 0.45f, kOfSoft = 0.004f;

// Something of which less than all is there: `draw` is called for its depths first, so that nobody sees into it, and then for as much of it as is left. What is
// fixed to a wall comes a little nearer both times.
template <typename Draw>
void draw_as_one(Graphics& graphics, bool is_fixed, Draw&& draw) {
    const uint32_t nearer = is_fixed ? Graphics::kNearer : 0;
    for (const bool seen : {false, true}) {
        const InDepth how(graphics, Graphics::kTested | nearer | (seen ? Graphics::kSameDepth : Graphics::kHiding));
        graphics.set_colour_writes(seen, seen, seen, seen);
        draw();
    }
    graphics.set_colour_writes(true, true, true, true);
}

}  // namespace beyond
