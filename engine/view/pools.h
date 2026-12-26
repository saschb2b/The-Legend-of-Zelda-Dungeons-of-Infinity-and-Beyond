// Where a picture shows water. It is asked before something gets a place whose reflection has to be seen: the castle behind the forest
// (far_castle.h) and the fireworks at New Year.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace beyond {

// How well the ground shows the sky, for all parts of the picture: water does, and in lightning wet earth, too.
class Pools {
public:
    enum Shows : uint8_t { kNothing, kInLightning, kAlways };

    Pools(float width, float height);
    void set(float x, float y, Shows shows);
    Shows at(float x, float y) const;
    bool has(Shows shows) const { return std::find(cells_.begin(), cells_.end(), shows) != cells_.end(); }
    float width() const { return width_; }

    static constexpr float kCell = 6;  // so large is a part

private:
    int index_of(float x, float y) const;  // -1 outside

    float width_;
    int columns_, rows_;
    std::vector<Shows> cells_;
};

}  // namespace beyond
