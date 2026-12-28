// Snow on what one walks on (snow.h). It fills joints first and covers what lies low, up to a level that differs from place to place: high on lawns,
// against walls and in corners, low where people walk, and nothing is left of it before a door that is used.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/ground.h"
#include "view/ground_paint.h"
#include "view/houses.h"

namespace beyond {

// How high it lies, in pixels over what one walks on: a number for every few pixels (GroundUse::kStep), in rows. For GroundPlan::snow.
// `stalls` are the rugs of those who sell something, who keep them free.
std::vector<float> find_snow(const GroundPlan& ground, const std::vector<House>& houses, const std::vector<Rectangle>& stalls, double left, double top);

class GroundSnow {
public:
    static constexpr float kKeeps = 0.85f;  // how deep a foot sinks into it (GroundStyle::keeps)

    GroundSnow(const GroundPlan& ground, int fine);  // The plan has to stay. So many texels lie side by side in a pixel.
    void find_row(int y, int begin, int end);        // of a row of texels, from one tile to another
    void lay(const GroundPlace& here, GroundTexel& texel) const;
    // How high it is there with all that wind, walls and feet have made of what find_snow() says, in pixels over what one walks on
    static float level_at(const GroundPlace& here, float found);

private:
    const GroundPlan& ground_;
    const int fine_;
    std::vector<float> levels_;                      // of every texel in that row
};

}  // namespace beyond
