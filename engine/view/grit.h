// Uneven numbers for every texel of a painted surface. They are made once, are read as whole rows, and repeat after a while.
#pragma once

#include <cmath>
#include <cstddef>
#include <vector>

#include "view/chance.h"

namespace beyond {

class Grit {
public:
    static constexpr int kSide = 256;           // texels until they repeat
    enum Kind { kFine, kRough, kWide, kKinds };  // they change from texel to texel, every few texels, and slowly

    Grit() {
        for (int kind = 0; kind < kKinds; kind++) {
            numbers_[kind].resize(static_cast<size_t>(2 * kSide * kSide));
            // Two sizes of cells over each other
            const int cells = kind == kFine ? 256 : kind == kRough ? 64 : 16;
            const Cells large(cells, kind * 2), small(cells / 2, kind * 2 + 1);
            float sum = 0;
            for (int y = 0; y < kSide; y++) {
                for (int x = 0; x < kSide; x++) {
                    const float own = 0.65f * large.at(x, y) + 0.35f * small.at(x, y);
                    numbers_[kind][place(x, y)] = own;
                    sum += own * own;
                }
            }
            // They go from -1 to 1 mostly.
            const float scale = 0.45f / std::sqrt(sum / (kSide * kSide));
            for (int y = 0; y < kSide; y++) {
                for (int x = 0; x < 2 * kSide; x++) numbers_[kind][place(x, y)] = x < kSide ? numbers_[kind][place(x, y)] * scale : numbers_[kind][place(x - kSide, y)];
            }
        }
    }
    // kSide of them, from this texel to the right
    const float* row(Kind kind, int x, int y) const { return &numbers_[kind][place(x & (kSide - 1), y & (kSide - 1))]; }

private:
    static size_t place(int x, int y) { return static_cast<size_t>(y * 2 * kSide + x); }

    // So many numbers side by side and below each other, a power of two, and what lies between them
    class Cells {
    public:
        Cells(int cells, int which) : cells_(cells) {
            for (int row = 0; row < cells; row++) {
                for (int column = 0; column < cells; column++) numbers_.push_back(static_cast<float>(chance(column, row, 700 + which)) - 0.5f);
            }
            const float step = static_cast<float>(cells) / kSide;
            for (int i = 0; i < kSide; i++) {
                const float way = (static_cast<float>(i) + 0.5f) * step, part = way - static_cast<float>(static_cast<int>(way));
                places_[i] = {static_cast<int>(way), (static_cast<int>(way) + 1) % cells, part * part * (3 - 2 * part)};
            }
        }
        float at(int x, int y) const {
            const Place &across = places_[x], &down = places_[y];
            const float *const above = &numbers_[static_cast<size_t>(down.first * cells_)], *const below = &numbers_[static_cast<size_t>(down.next * cells_)];
            const float upper = above[across.first] + (above[across.next] - above[across.first]) * across.part;
            const float lower = below[across.first] + (below[across.next] - below[across.first]) * across.part;
            return upper + (lower - upper) * down.part;
        }

    private:
        struct Place {
            int first, next;
            float part;  // of the way from one to the other
        };
        int cells_;
        std::vector<float> numbers_;
        Place places_[kSide];
    };

    std::vector<float> numbers_[kKinds];
};

}  // namespace beyond
