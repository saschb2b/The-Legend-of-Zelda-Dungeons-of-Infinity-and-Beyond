// What has fallen from the trees and hedges of the village: leaves in autumn, and petals in spring (season.h). The wind has carried most of it to the foot of walls and into corners, and
// below each tree lies what is its own. On the ways there is little of it, and before doors and stalls none: somebody sweeps there.
//
// Plain data. ground_leaves.h paints it on the ground, and life.h lets it fly up where somebody runs through it.
#pragma once

#include <cstdint>
#include <vector>

#include "view/ground.h"
#include "view/houses.h"
#include "view/props.h"
#include "view/season_leaves.h"

namespace beyond {

struct LeafFall {
    static constexpr int kStep = 4;    // pixels between two numbers
    static constexpr int kColours = 8;
    struct From {                        // a tree
        float x = 0, y = 0, radius = 0;  // its foot, in pixels from the corner of the room
        PlantColours colours[kColours] = {};
        float much = 1;                  // so much of it has fallen, beside others
    };
    Season season;
    int across = 0, down = 0;          // numbers in a row, and rows of them
    std::vector<float> much;           // how thick they lie there, from 0 to 1
    std::vector<uint8_t> hedges;       // and how much of that is from a hedge, from 0 to 255
    std::vector<From> trees;

    static bool can_lie_on(uint8_t ground);  // GroundStyle::Kind
    float at(float x, float y) const;        // in pixels from the corner of the room
    // Of one that lies there. The two numbers from 0 to 1 are its own.
    PlantColours colours_at(float x, float y, double first, double second) const;
};

// On one of the two floors of a room, which begins at this corner. Nothing in every other season.
LeafFall find_leaf_fall(const GroundPlan& ground, const std::vector<House>& houses, const std::vector<Rectangle>& stalls, const Props& props, double left, double top);

}  // namespace beyond
