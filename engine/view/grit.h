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
            float sum = 0;
            for (int y = 0; y < kSide; y++) {
                for (int x = 0; x < kSide; x++) {
                    const float own = 0.65f * between(x, y, cells, kind * 2) + 0.35f * between(x, y, cells / 2, kind * 2 + 1);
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
    static float between(int x, int y, int cells, int which) {
        const float step = static_cast<float>(cells) / kSide, across = (static_cast<float>(x) + 0.5f) * step, down = (static_cast<float>(y) + 0.5f) * step;
        const int column = static_cast<int>(across), row = static_cast<int>(down);
        const auto number = [&](int right, int below) { return static_cast<float>(chance((column + right) % cells, (row + below) % cells, 700 + which)) - 0.5f; };
        const auto ease = [](float part) { return part * part * (3 - 2 * part); };
        const float right = ease(across - static_cast<float>(column)), below = ease(down - static_cast<float>(row));
        const float upper = number(0, 0) + (number(1, 0) - number(0, 0)) * right, lower = number(0, 1) + (number(1, 1) - number(0, 1)) * right;
        return upper + (lower - upper) * below;
    }

    std::vector<float> numbers_[kKinds];
};

}  // namespace beyond
