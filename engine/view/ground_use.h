// How a floor has been used: how far the walls are, and where one walks from door to door. One number for every few pixels, and what lies
// softly between them.
#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

#include "view/ground.h"

namespace beyond {

class GroundUse {
public:
    static constexpr int kStep = 4;                // pixels between two numbers

    explicit GroundUse(const GroundPlan& ground);
    int across() const { return across_; }         // numbers in a row
    int down() const { return down_; }
    size_t node(float x, float y) const {          // the nearest number to a place in pixels
        return static_cast<size_t>(std::clamp(static_cast<int>(y / kStep + 0.5f), 0, down_ - 1) * across_ + std::clamp(static_cast<int>(x / kStep + 0.5f), 0, across_ - 1));
    }
    const std::vector<float>& near() const { return near_; }      // pixels to the next wall, up to kFar
    const std::vector<float>& walked() const { return walked_; }  // from 0 to 1
    static constexpr float kFar = 96;
    // How much of everything around it is wall, from 0 to 1: a half beside a straight one, and more in a corner
    const std::vector<float>& shut() const { return shut_; }

private:
    void measure_walls(const GroundPlan& ground);
    void walk(const GroundPlan& ground);
    void soften(std::vector<float>& field, int passes, int reach) const;

    int across_, down_;
    std::vector<float> near_, walked_, shut_;
};

// Pixels to the edge of what `inside` marks with 1, from pixel to pixel and up to `most`: above 0 inside of it and below 0 outside.
std::vector<float> distance_to_edge(const std::vector<uint8_t>& inside, int width, int height, float most);

}  // namespace beyond
