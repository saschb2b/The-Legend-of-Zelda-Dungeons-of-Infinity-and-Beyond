// The stones that the floors of dungeons are laid with. The game draws every floor as a pattern of 16x16 pixels that repeats. This
// knows where its joints are, and so which pixels make up one stone, also across the edge of the pattern.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>

namespace beyond {

// What the pattern of a floor looks like.
struct Paving {
    static constexpr int kSide = 16, kMostSeeds = 4;
    uint16_t joints[kSide];  // a bit for each pixel, the first one highest
    // Where stones begin whose joints have gaps: they grow from here at the same pace. Without any every closed piece is a stone.
    struct Seed {
        int8_t x = -1, y = -1;
    } seeds[kMostSeeds] = {};
};

class Stones {
public:
    static constexpr int kSide = Paving::kSide;
    // Where another stone or a joint begins, and whether this is a corner
    enum Edge : uint8_t { kWest = 1, kNorth = 2, kEast = 4, kSouth = 8, kCorner = 16 };
    static constexpr uint8_t kJoint = 0xff;

    struct Pixel {
        uint8_t stone = kJoint;       // its number in the pattern
        uint8_t edges = 0;
        int8_t right = 0, down = 0;   // so many patterns further it began
    };

    Stones() = default;
    explicit Stones(const Paving& paving);
    const Pixel& at(int x, int y) const { return pixels_[y & (kSide - 1)][x & (kSide - 1)]; }
    int count() const { return count_; }

private:
    void grow(const Paving& paving, const Paving::Seed* seeds, int count);
    bool is_same(int x, int y, int right, int down) const;

    Pixel pixels_[kSide][kSide];
    int count_ = 0;
};

// The floors of dungeons, as the game's sheet has them: two for each kind of dungeon, bright ones for the upper floor and dark ones for
// the lower one.
struct FloorPattern {
    const Paving* paving = nullptr;  // nullptr where there are no stones
    uint32_t colour = 0;             // its mean one, red in the highest of three bytes
    int kind = 0;                    // of dungeon, 0 to 11
    bool is_lower_half = false;      // of the pattern
    bool is_kerb = false;            // the border along a wall, which goes with both floors of a kind
};
// Counted in tiles of the sheet. False for any other tile, and for caves and mines.
bool find_floor(int column, int row, FloorPattern& pattern);

}  // namespace beyond
