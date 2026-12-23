// Fog between the things that stand in a room: one sheet behind the other, each rising from the ground to the north. They are drawn in
// order with everything else, so what stands further back sinks deeper into it, and one sees how far the wood goes on.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/shader_set.h"

namespace beyond {

class Fog {
public:
    Fog(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    void begin(const Frame& frame);        // a picture, with all sheets that it has
    double next() const { return next_; }  // the row of the ground on which the next one begins, or infinity
    void draw(const Frame& frame);         // that one

private:
    struct Place {
        double x, y;
    };
    double strength_at(const Frame& frame, double x, double y) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    std::vector<Place> clear_;     // where figures stand in this picture
    std::vector<Vertex> corners_;  // of a sheet
    double next_ = 0;
};

}  // namespace beyond
