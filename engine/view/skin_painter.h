// Makes a surface out of a drawing in pixels: round clean outlines, shades that run into each other, and what stands out or lies deep.
//
// It does not paint a picture but a map, a few times as fine as the pixels of the game. That says for every place from where the flat
// picture is read, how high the surface is there, and how much brighter or darker it is than the drawing. So the picture stays the one that
// the game draws, with its darkness, its palettes and everything that happens on it (skins.h, structure.h).
//
// It is painted a cell at a time, one tile large, and from the pixels around it, so that outlines go on from cell to cell. Plain data in and
// out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/cells.h"
#include "view/fine_structures.h"

namespace beyond {

class SkinPainter {
public:
    static constexpr int kAround = 4;                     // so many pixels of the drawing count on each side of a cell
    static constexpr int kSide = kTile + 2 * kAround;
    static constexpr int kPixels = kSide * kSide;
    static constexpr double kReach = 1.75;                // the furthest that a place is read from, in pixels
    static constexpr int kPeriod = 4;                     // tiles after which chance begins again
    static constexpr int kMostFine = 4;                   // texels side by side in a pixel, at most,
    static constexpr int kBestFine = 3, kLightFine = 2;   // and in the best and in the lighter qualities

    struct Patch {
        uint32_t colours[kPixels];                        // red in the lowest byte, then green, blue and alpha
        uint8_t lines[kPixels] = {};                      // how much darker it is in the middle of a line there (outlines.h)
        uint8_t hands[kPixels] = {};                      // how each of them is treated (skin_hands.h)
        uint8_t crack = 0;                                // the number of the one that runs through it. 0: none
    };
    static constexpr int kCracks = 24;
    // One texel: from where the picture is read, across and down, how high it is, and how bright. 128 changes nothing.
    static constexpr uint32_t kLevel = 0x80808080;

    // So many texels lie side by side in a pixel. With `is_lit` there is light from the top left on what stands out, for those who don't ask how high
    // it is.
    explicit SkinPainter(int fine, bool is_lit = false);
    int fine() const { return fine_; }
    int side() const { return fine_ * kTile; }            // of a cell in texels

    // `column` and `row` tell apart cells with the same drawing, up to kPeriod. `to` gets side() x side() texels, a row every `stride`.
    void paint(const Patch& patch, int column, int row, uint32_t* to, int stride);
    // A cell in which every pixel stays the square that it is.
    void paint_squares(uint32_t* to, int stride) const;
    // One texel of such a pixel, which has so many side by side: the way to its middle.
    static uint32_t square(int x, int y, int fine);

private:
    static constexpr int kMargin = 2;                     // texels around a cell that its heights are made with
    static constexpr int kMost = 24;                      // kinds of colour in a patch
    static constexpr int kAcross = kMostFine * kTile + 2 * kMargin, kTexels = kAcross * kAcross;
    static constexpr int kFar = 3, kRow = 2 * kFar + 2, kVoters = kRow * (kRow - 1);  // the pixels that have a say at a texel, and one more a row
    static constexpr int kWays = 32, kSure = 3;           // directions in which a drawing can run, and how surely it does
    static constexpr int kNodes = kSide - 1;              // corners between pixels
    static constexpr int kTaps = 6;                       // of which so many in a row say something about a texel
    struct Kind {
        float red = 0, green = 0, blue = 0, alpha = 0, bright = 0;
    };
    struct Taps {
        int first = 0;
        float say[kTaps] = {};
    };
    void sort_colours(const Patch& patch);
    void find_ways(const Patch& patch);
    void find_wide();
    void cast_votes(const float* wobble);
    void cast_votes_in(int column, int row, const float* wobble);
    void clean(const uint8_t* here, const float* shades, float& x, float& y) const;
    void smooth_wood(const Patch& patch, float* high) const;
    void lay_structure(const Patch& patch, int column, int row, float* high, float* tones) const;
    void wear_edges(const Patch& patch, int column, int row, float* high, float* tones) const;
    void crack(int number, float* high, float* tones) const;
    void light(const float* high, float* tones) const;
    float like(int one, int other) const;

    const int fine_, across_;                             // texels in a cell with its margin
    const bool is_lit_;
    std::vector<int16_t> says_;                           // how much every pixel around has to say, for each place in a pixel and each way,
    std::vector<float> whole_;                            // and 1 / of what all of them have there
    Taps nodes_[kAcross], wide_taps_[kAcross];
    float far_[kAround + 1];                              // and a pixel so much in how bright it is around another one
    const FineStructures structures_;
    std::vector<float> wobble_;                           // how edges sway, for every texel of the pattern,
    std::vector<float> chips_, worn_;                     // and for those of stone where a piece has broken off, and where they are lighter

    // Of the patch in hand. What belongs to texels lies on its side: those of a column follow each other.
    Kind kinds_[kMost];
    int count_ = 0;
    bool is_wood_ = false;                                // some of it
    uint8_t kind_[kPixels + 1];                           // the last one is none of them
    int way_[kTexels];                                    // the part of says_ for a texel, without its place in a pixel
    float say_[kMost], lean_[kMost];                      // how much every kind has to say at all, and more or less where an edge wobbles
    float shades_[kMost][kMost];                          // how much one is like another one
    float bright_[kTexels], wide_[kTexels];               // how bright it is there, and all around
    float line_[kTexels], deep_[kTexels];                 // how much of a line comes to it, and how dark that is
    int16_t lines_[kPixels];
    float aside_[2][kTexels];                             // how far away the picture is read
};

}  // namespace beyond
