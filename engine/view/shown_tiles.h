// Which tiles of the flat pictures of a room its model shows from close by. The others need no skin (skins.h): walls of stones, furniture and
// houses have bodies of their own, which take no more than the colours of single pixels from their drawings.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/atlas.h"
#include "view/props.h"
#include "view/relief.h"

namespace beyond {

// The picture that a pass shows
constexpr Atlas::Place place_of(Relief::Pass pass) {
    return pass <= Relief::kLower ? Atlas::kLower : pass <= Relief::kBetween ? Atlas::kUpper : pass == Relief::kHigher ? Atlas::kHigher : Atlas::kRoof;
}

class ShownTiles {
public:
    ShownTiles() = default;
    // Of a room with so many tiles that begins there
    ShownTiles(int columns, int rows, double left, double top);

    // As long as these have their corners.
    void add(const Relief& relief);
    void add(const Props& props);
    bool has(Atlas::Place place, int column, int row) const;

private:
    void add(Atlas::Place place, const Corner* quad, float from_u, float from_v, double beside);
    void add_edge(Atlas::Place place, const Corner* quad);

    int columns_ = 0, rows_ = 0;
    double left_ = 0, top_ = 0;
    std::vector<uint8_t> places_;  // of each tile, a bit for every picture
};

}  // namespace beyond
