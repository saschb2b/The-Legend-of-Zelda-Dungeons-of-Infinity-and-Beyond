// Every stone of a wall, every board and every tile of a roof has a tone of its own, and leans a little to some side. And where a surface is
// larger than that, the years have left soft stains on it. In the game's drawings all of it is the same tile again and again, and that is what
// makes a wall look printed. Two tables that look the same stay the same, and nobody has spilled anything on them.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#if defined(__3DS__)
#include <algorithm>
#include <memory>
#endif
#include <cstddef>
#include <cstdint>
#include <vector>

#include "view/thing_tiles.h"
#if defined(__3DS__)
#include "view/outlines.h"
#endif

namespace beyond {

class OwnTones {
public:
    static constexpr uint8_t kSame = 128;  // twice that is twice as bright

    OwnTones();
    // Where a picture is from: the number of a room, and how many pixels away from its corner it begins. Or it shows these things.
    struct Origin {
        int number = 0, left = 0, top = 0;
        const ThingTiles* things = nullptr;
    };
    // Finds the parts of a picture by what is thin between them: `seams` comes from Outlines, and `hands` says what everything is made of.
    // `tones` gets how bright every pixel is compared with the drawing.
    void find(const std::vector<uint8_t>& seams, const std::vector<uint8_t>& hands, int width, const Origin& origin, std::vector<uint8_t>& tones);
#if defined(__3DS__)
    void find(const ByteBands& seams, const ByteBands& hands, int width, const Origin& origin, ByteBands& tones);
#endif

private:
    static constexpr int kStains = 128;    // pixels after which they begin again

    std::vector<int8_t> stains_;           // how much brighter or darker, for a whole tone 100
    // Pixels of a part beside each other. The first of all runs that touch each other stands for the part.
    struct Run {
        int line, from, to, first;
    };
    int first_of(int run);

    std::vector<Run> runs_;
    std::vector<int> owners_;              // of every pixel: 1 + the run that it belongs to, 0 for a seam, or kFree
#if defined(__3DS__)
    // Banded 16-bit owner table (32-row strips, <= 33 KiB at width=528) avoids >500 KiB contiguous allocations.
    struct OwnerBands {
        static constexpr size_t kBand = 32;
        std::vector<std::unique_ptr<uint16_t[]>> bands;
        size_t stride = 0, rows = 0;

        void clear() {
            std::vector<std::unique_ptr<uint16_t[]>>().swap(bands);
            stride = rows = 0;
        }
        void assign(size_t w, size_t h, uint16_t value) {
            clear();
            stride = w;
            rows = h;
            bands.reserve((h + kBand - 1) / kBand);
            for (size_t y = 0; y < h; y += kBand) {
                const size_t n = std::min<size_t>(kBand, h - y) * w;
                auto block = std::make_unique<uint16_t[]>(n);
                std::fill_n(block.get(), n, value);
                bands.push_back(std::move(block));
            }
        }
        uint16_t* row(size_t y) { return bands[y / kBand].get() + (y % kBand) * stride; }
        const uint16_t* row(size_t y) const { return bands[y / kBand].get() + (y % kBand) * stride; }
        uint16_t& at(size_t index) { return row(index / stride)[index % stride]; }
    };
    OwnerBands owners16_;
#endif
    std::vector<uint32_t> left_, late_;    // places that have no part yet, and what has just found one
};

}  // namespace beyond
