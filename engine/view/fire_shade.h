// What everything that stands still keeps from a lamp that does so, too: for every place around that the height up to which nothing of its light
// arrives. So a shadow begins at the foot of a thing, dark and sharp, gets lighter towards its end, and is known for whatever stands in it as well.
//
// A flame has a size. From some points of it rays go out over the heights of the room (height_map.h) and rise as far as these want it. One place takes
// over from the one before it on the same ray, so all that a lamp reaches is found in one go.
//
// All lamps of a room come into the picture at once when somebody goes through its door, so this has to be quick: places that lie equally far out stand
// beside each other in memory, and a processor takes several of them at a time.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "view/height_map.h"
#include "view/lamps.h"

namespace beyond {

struct FireShade {
    static constexpr float kHighest = 64;   // the height that the number 255 means. The shaders know it, too (kBetweenWalls)
    int apart = 1;                          // pixels of the room from one place to the next
    int size = 0;                           // places in a row and in a column, with the lamp in the middle
    float x = 0, y = 0;                     // where the first one begins in the room
    std::vector<uint8_t> dark;              // row by row

    float side() const { return static_cast<float>(size * apart); }
    float until(double at_x, double at_y) const;  // that height, between the places around
};

// The same at one place for all lamps of a picture, as parts of the greatest height.
struct ShadeOfLamps {
    float until[Lamps::kMost] = {};
    // How much of the light of one does not arrive so high above the floor there.
    float kept(int lamp, float high) const;
};

// Works that out for one lamp after the other, and keeps the memory for the next one.
class FireRays {
public:
    FireRays();
    // `z` is its height above the floor of these heights, `stands` that of the floor below it, and `apart` 2 or 4.
    FireShade shine(const HeightMap& heights, float x, float y, float z, float reach, int apart, float stands = 0);

private:
    static constexpr int kPlaces = 80;  // from a lamp to the edge of its map at most
    // A number for each place of a line, from the last one on its left to the last one on its right.
    struct Line {
        static constexpr int kHalf = kPlaces + 2;
        float places[2 * kHalf + 1];
        float* middle() { return places + kHalf; }
        const float* middle() const { return places + kHalf; }
    };
    // So many places are those of one away from where the rays begin, and one part of that.
    struct Distance {
        Line far, part;
    };

    // Counted from the lamp
    struct Place {
        int across, down;
    };

    size_t index(int column, int row) const { return static_cast<size_t>(row) * static_cast<size_t>(size_) + static_cast<size_t>(column); }
    void read(const HeightMap& heights, int left, int top);
    void free_own(const HeightMap& heights, int left, int top, float z, float stands);
    void go(bool turned, int from_column, int from_row, int outwards, int lines, float up);

    std::vector<Distance> distances_;  // for every line behind the first one
    int half_ = 0, size_ = 0, apart_ = 1;
    // The greatest height in each place, and what the rays found, summed up. Everything is there twice, once with rows and columns exchanged.
    std::vector<float> high_[2], sums_[2];
    std::vector<int16_t> pixels_;
    std::vector<Place> own_;
};

}  // namespace beyond
