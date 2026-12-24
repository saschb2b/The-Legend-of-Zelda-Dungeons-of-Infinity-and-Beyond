// The broad form of what one walks on, on one floor of a room: how high the wind has blown sand, which tiles lie under a carpet, and where
// spikes stand. All that is finer is painted (ground_painter.h).
//
// The relief lies this much over its floor (relief_builder.h), and whoever walks there stands on it. Plain data.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "view/ground.h"
#include "view/ground_use.h"

namespace beyond {

struct GroundForm {
    static constexpr float kCloth = 1.4f;  // how thick a carpet is, in pixels
    // Two blades stand on a tile with spikes, where the game draws them: the feet lie so far from its left and from its upper edge, the one further
    // back first. The pixel right above a foot has the colour of the steel (ground_looks.cpp), and the blade hides it.
    struct Blade {
        float across, down;
        int row() const { return static_cast<int>(down) - 1; }
    };
    static constexpr Blade kBlades[] = {{5.5f, 4.9f}, {1.5f, 6.6f}};
    static constexpr float kBladeHigh = 10.8f, kBladeQuad = 12.2f, kBladeHalf = 2.3f;  // what shows it is a little larger (blade_shaders.h)

    int columns = 0, rows = 0;             // tiles
    std::vector<float> heights;            // of sand at every corner of a tile, `columns` + 1 in a row. Empty: there is none
    std::vector<uint8_t> cloth;            // which tiles lie under a carpet. Empty: there is none
    std::vector<uint8_t> spikes;           // and which have spikes

    bool empty() const { return heights.empty() && cloth.empty() && spikes.empty(); }
    bool is_cloth(int column, int row) const {
        return !cloth.empty() && column >= 0 && row >= 0 && column < columns && row < rows && cloth[static_cast<size_t>(row * columns + column)];
    }
    bool has_spikes(int column, int row) const {
        return !spikes.empty() && column >= 0 && row >= 0 && column < columns && row < rows && spikes[static_cast<size_t>(row * columns + column)];
    }
    float height(int column, int row) const {  // at a corner
        return heights.empty() || column < 0 || row < 0 || column > columns || row > rows ? 0 : heights[static_cast<size_t>(row * (columns + 1) + column)];
    }
    // At a place in pixels from the room's corner. The edge of a carpet is soft for feet.
    float height_at(double x, double y) const;
    float round_at(float x, float y) const;  // of sand alone, which has no edges then, and is as high at the corners of tiles
};

GroundForm find_form(const GroundPlan& ground, const GroundUse& use);

}  // namespace beyond
