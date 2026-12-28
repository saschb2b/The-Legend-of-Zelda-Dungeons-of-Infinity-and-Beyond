// Fog in sheets, one behind the other, each rising from the ground to the north. They are drawn in order with everything else, so what stands further back sinks
// deeper into it, and one sees how far the wood goes on.
//
// It lies in the valley around the first floor (valley.h), whose far end one sees in the title, and at first light in the village (hours.h): over the river, and
// thinner between the houses. What lies on the ground of the forest while somebody walks there is another one (ground_fog.h).
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/shader_set.h"
#include "view/water_near.h"

namespace beyond {

class Fog {
public:
    Fog(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), near_(rooms) {}

    // A picture, with all sheets that it has among what stands on that floor. False: none lies there.
    bool begin(const Frame& frame, int level);
    double next() const { return next_; }  // the row of the ground on which the next one begins, or infinity
    void draw(const Frame& frame);         // that one

private:
    struct Place {
        double x, y;
    };
    double strength_at(const Frame& frame, double x, double y) const;
    double in_the_village(const Frame& frame, double x, double y);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    std::vector<Place> clear_;     // where figures stand in this picture
    std::vector<Vertex> corners_;  // of a sheet
    WaterNear near_;
    bool is_village_ = false;
    double next_ = 0;
};

}  // namespace beyond
