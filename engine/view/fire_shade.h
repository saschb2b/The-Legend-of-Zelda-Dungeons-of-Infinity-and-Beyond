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

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "view/height_map.h"
#include "view/lamps.h"

namespace beyond {

struct FireShade {
    static constexpr float kHighest = 64;   // nobody asks further up,
    static constexpr float kSoft = 5;       // and in so many pixels of height the light of a lamp comes
    static constexpr float kFalls = 0.4f;   // A shadow gets lower by so much of its way at least, so it ends at two and a half times the height of its owner,
    static constexpr float kEndless = 32;   // if that is no wall. Behind what is so high it gets as long as the light reaches.
    // What the canvases have of a height, from 0 to 1. Half of their numbers are for the lowest pixels, because the edges of shadows lie on the floor. The shaders know
    // it, too (kKeptThere).
    static float coded(float high) { return std::min(high * (1 / (2 * kSoft)), 0.5f) + std::max(high - kSoft, 0.0f) * (1 / (2 * (kHighest - kSoft))); }
    static float high_of(float coded) { return coded <= 0.5f ? coded * 2 * kSoft : kSoft + (coded - 0.5f) * 2 * (kHighest - kSoft); }
    int apart = 1;                          // pixels of the room from one place to the next
    int size = 0;                           // places in a row and in a column, with the lamp in the middle
    float x = 0, y = 0;                     // where the first one begins in the room
    std::vector<uint8_t> dark;              // row by row, 255 times that
    // A flame is never still. This is the same while it leans to the right, and while it leans to the front. So far the middle of its light has gone then, and what is between is
    // between these. As no part of it gets into a wall, the edges of walls stay where they are, and so does the foot of every shadow. Nothing for a lamp that never strays.
    std::vector<uint8_t> leaning[2];
    float leans[2] = {};

    float side() const { return static_cast<float>(size * apart); }
    float until(double at_x, double at_y) const;  // that height, between the places around
};

// The same at one place for all lamps of a picture, as parts of the greatest height.
struct ShadeOfLamps {
    float until[Lamps::kMost] = {};
    // How much of the light of one does not arrive so high above the floor there.
    float kept(int lamp, float high) const;
    // Such a part for who stands where it is dark up to that height and so much of the flame is covered, so for something that a shadow climbs (kKeptUntil).
    static float until_there(float high, float covered);
    static constexpr float kForFigures = 0.8f;  // of that is missing on who stands there: some light gets around him from all sides
};

// Where the light of a lamp begins. One that hangs on a wall which leans back, or that somebody carries close to a wall, would be in there. Then it is right before it, if that
// is no further away than this. `over` says how much higher than the lamp something at a place gets.
template <typename Over> void come_out(float& x, float& y, const Over& over) {
    constexpr float kClear = 4, kMostAside = 14;
    const bool is_in = over(x, y) > 0;
    // So far to that side until nothing stands right behind it. The stones of a rough wall have gaps, so one that is in there has to be out of the stone itself as well.
    const auto push = [&](float across, float down) {
        const auto at = [&](float by) { return over(x + across * by, y + down * by); };
        float before = at(-kClear);
        if (before <= 0) return 0.0f;
        if (is_in) before = std::max(before, at(0));
        for (float by = 1; by <= kMostAside; by++) {
            const float now = is_in ? std::max(at(by - kClear), at(by)) : at(by - kClear);
            if (now <= 0) return by - 1 + before / (before - now);
            before = now;
        }
        return 2 * kMostAside;
    };
    const float east = push(1, 0), west = push(-1, 0), south = push(0, 1), north = push(0, -1);
    if (!is_in) {
        if (std::max({east, west, south, north}) > kMostAside) return;
        x += east - west;
        y += south - north;
        return;
    }
    // One with nothing behind it on a side would only get further into the wall that way.
    float least = 2 * kMostAside;
    for (const float by : {east, west, south, north}) least = by > 0 ? std::min(least, by) : least;
    if (least <= kMostAside) {
        if (least == south || least == north) y += least == south ? least : -least;
        else x += least == east ? least : -least;
    }
}

// Works that out for one lamp after the other, and keeps the memory for the next one.
class FireRays {
public:
    FireRays();
    // `z` is its height above the floor of these heights, `stands` that of the floor below it, and `apart` 2 or 4. `around` is that of the lamp.
    FireShade shine(const HeightMap& heights, float x, float y, float z, float reach, int apart, float stands = 0, bool leans = false, float around = 0);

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
    void free_own(const HeightMap& heights, int left, int top, float z, float stands, float around);
    void go(bool turned, int from_column, int from_row, int outwards, int lines, float up, const float (&counts)[3]);
    void put(int way, float part, std::vector<uint8_t>& to) const;

    std::vector<Distance> distances_;  // for every line behind the first one
    int half_ = 0, size_ = 0, apart_ = 1;
    // The greatest height in each place, and what the rays found, summed up: from all of a flame, and as much more from its right and its front as less from its left and its back.
    // Everything is there twice, once with rows and columns exchanged.
    std::vector<float> high_[2], sums_[3][2];
    std::vector<int16_t> pixels_[2];  // of a row of places: bodies, and walls
    std::vector<Place> own_;
};

}  // namespace beyond
