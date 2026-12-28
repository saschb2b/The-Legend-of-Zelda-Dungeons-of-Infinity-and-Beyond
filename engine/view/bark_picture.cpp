#include "view/bark_picture.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <vector>

#include "view/chance.h"
#include "view/soft_noise.h"

namespace beyond {

namespace {

constexpr int kWide = kBarkAround * kBarkFine, kHigh = kBarkAlong * kBarkFine;  // of the picture
constexpr double kDeepest = 1.6;  // the height, in pixels of the game, that is 1 while it is being made

double smooth(double from, double to, double at) {
    const double part = std::clamp((at - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}
uint8_t byte_of(double value) { return static_cast<uint8_t>(std::clamp(value, 0.0, 1.0) * 255 + 0.5); }

// All of it counts in pixels of the game: x around the wood, y along it.
class Bark {
public:
    struct Texel {
        double high = 0, tone = 0;
    };
    Texel at(double x, double y) const;

private:
    // Softly changing numbers, so many around and along on the whole piece
    struct Field {
        NoiseField numbers;
        double around, along;
        Field(int across, int down, int which) : numbers(across, down, which), around(static_cast<double>(across) / kBarkAround), along(static_cast<double>(down) / kBarkAlong) {}
        double at(double x, double y) const { return numbers.at(x * around, y * along); }           // from 0 to 1
        double swing(double x, double y) const { return numbers.at(x * around, y * along) * 2 - 1; }  // from -1 to 1
    };
    // Plates of about the same size, each with a place of its own in its cell, and every other column moved by a half of one.
    class Plates {
    public:
        Plates(int columns, int rows, double narrow, int which) : columns_(columns), rows_(rows), which_(which), wide_(static_cast<double>(kBarkAround) / columns), long_(static_cast<double>(kBarkAlong) / rows), narrow_(narrow) {}
        struct Near {
            int column = 0, row = 0;       // which one it is
            double edge = 0;               // how far it is to its edge,
            double beside = 0;             // whether the next one lies beside it, 1, or beyond its end, 0,
            double across = 0, along = 0;  // and how far to its middle, measured by its size
        };
        Near near(double x, double y) const;

    private:
        const int columns_, rows_, which_;
        const double wide_, long_, narrow_;
    };
    const Field bend_{5, 7, 501}, twist_{12, 14, 502}, shift_{8, 9, 503}, width_{9, 11, 504}, streaks_{46, 13, 505}, fibres_{120, 44, 506}, patches_{6, 7, 507}, flakes_{26, 21, 508}, torn_{71, 88, 509},
        cracked_{8, 10, 510}, floor_{84, 24, 511}, ragged_{34, 40, 512};
    const Plates plates_{12, 9, 0.85, 520}, strips_{28, 15, 0.75, 530}, pieces_{16, 42, 1.3, 540};
};

// How far a place is from the line between the two nearest middles, in real pixels of the game: so a furrow is as wide along the wood as across it.
Bark::Plates::Near Bark::Plates::near(double x, double y) const {
    const int column = static_cast<int>(std::floor(x / wide_));
    struct Middle {
        double x = 0, y = 0, far = 1e9;
        int column = 0, row = 0;
    } first, second;
    // Along the wood they count less: that makes them long.
    const double longer = long_ / wide_ / narrow_;
    for (int right = -1; right <= 1; right++) {
        const int there = column + right, own = ((there % columns_) + columns_) % columns_;
        const double half = own % 2 ? 0.5 : 0;
        const int row = static_cast<int>(std::floor(y / long_ - half));
        for (int down = -1; down <= 1; down++) {
            const int below = row + down, line = ((below % rows_) + rows_) % rows_;
            Middle middle;
            middle.x = (there + 0.5 + 0.62 * (chance(own, line, which_) - 0.5)) * wide_ - x;
            middle.y = (below + 0.5 + half + 0.70 * (chance(own, line, which_ + 1) - 0.5)) * long_ - y;
            middle.far = middle.x * middle.x + middle.y * middle.y / (longer * longer);
            middle.column = own;
            middle.row = line;
            if (middle.far < first.far) second = first, first = middle;
            else if (middle.far < second.far) second = middle;
        }
    }
    // The line lies across the way from one to the other, where both are as far.
    const double across = second.x - first.x, along = (second.y - first.y) / longer, apart = std::hypot(across, along);
    const double measured = (second.far - first.far) / (2 * std::max(apart, 1e-6));
    const double steep = std::hypot(across, along / longer) / std::max(apart, 1e-6);
    return {first.column, first.row, measured / std::max(steep, 1e-6), std::fabs(across) / std::max(std::hypot(across, along / longer), 1e-6), -first.x / wide_, -first.y / long_};
}

Bark::Texel Bark::at(double x, double y) const {
    // Everything winds a little.
    double across = x + 1.5 * bend_.swing(x, y) + 0.55 * twist_.swing(x, y), along = y + 1.8 * shift_.swing(x, y);
    // Their edges are torn.
    const double torn = 0.30 * ragged_.swing(x, y) + 0.13 * torn_.swing(x, y);
    across += kBarkAround + torn;
    along += kBarkAlong + 0.8 * torn;
    const Plates::Near plate = plates_.near(across, along);
    const auto own = [&](int which) { return chance(plate.column, plate.row, 550 + which); };

    // Some furrows are broad and deep, others only cracks in which two plates still hold together. Those across the wood are the smallest.
    const double open = smooth(0.15, 0.70, width_.at(x, y)) * (0.25 + 0.75 * smooth(0.55, 0.95, plate.beside)), half = 0.05 + 0.30 * open, edge = 0.22 + 0.26 * own(1);
    const double stands = smooth(half, half + edge, plate.edge), inside = smooth(half, half + 1.4, plate.edge);
    const double deep = 0.62 + 0.38 * open;
    double high = 0.14 * floor_.at(x, y) * (1 - stands) + (1 - deep) * 0.7;
    high += deep * stands * (0.56 + 0.20 * own(2)) + 0.22 * inside * stands;
    // A plate lifts at one of its ends, and its back is split and ribbed along the wood.
    const Plates::Near strip = strips_.near(across + 0.35 * twist_.swing(y, x), along);
    const double split = stands * (1 - smooth(0.02, 0.24, strip.edge)) * smooth(0.45, 0.85, strip.beside) * smooth(0.30, 0.62, flakes_.at(y, x) + 0.12 * own(6));
    high += stands * (0.26 * (own(3) - 0.35) * plate.along + 0.18 * (own(4) - 0.5) * plate.across + 0.13 * streaks_.swing(x, y) + 0.055 * fibres_.swing(x, y) + 0.14 * (chance(strip.column, strip.row, 561) - 0.5));
    const Plates::Near piece = pieces_.near(across, along + 0.7 * shift_.swing(y, x));
    const double crack = stands * smooth(0.50, 0.66, cracked_.at(x, y)) * (1 - smooth(0.02, 0.14, piece.edge)) * (1 - 0.8 * piece.beside) * smooth(0.35, 0.65, chance(piece.column, piece.row, 562));
    const double flaked = stands * smooth(0.60, 0.64, 0.72 * flakes_.at(x, y) + 0.28 * torn_.at(x, y));
    high -= 0.26 * split + 0.20 * crack + 0.12 * flaked;

    double tone = 0.50 + 0.22 * (own(5) - 0.5) + 0.14 * (chance(strip.column, strip.row, 563) - 0.5) + 0.26 * (patches_.at(x, y) - 0.5) + 0.12 * streaks_.swing(x, y) + 0.10 * fibres_.swing(x, y) + 0.13 * flaked - 0.20 * crack - 0.18 * split;
    return {std::max(high, 0.0), tone};
}

}  // namespace

// While it is being made red and green are the high and the low half of the height.
void make_bark(Pixels& picture, int part) {
    constexpr int kRows = kHigh / (kBarkParts - 1);
    static_assert(kRows * (kBarkParts - 1) == kHigh);
    if (part == 0) picture = {kWide, kHigh, std::vector<uint8_t>(static_cast<size_t>(4 * kWide * kHigh))};
    if (part < kBarkParts - 1) {
        const Bark bark;
        uint8_t* pixel = picture.rgba.data() + part * kRows * kWide * 4;
        for (int y = part * kRows; y < (part + 1) * kRows; y++) {
            for (int x = 0; x < kWide; x++, pixel += 4) {
                const Bark::Texel texel = bark.at((x + 0.5) / kBarkFine, (y + 0.5) / kBarkFine);
                const int high = static_cast<int>(std::clamp(texel.high / kDeepest, 0.0, 1.0) * 0xffff + 0.5);
                pixel[0] = static_cast<uint8_t>(high >> 8);
                pixel[1] = static_cast<uint8_t>(high & 0xff);
                pixel[3] = byte_of(texel.tone);
            }
        }
        return;
    }
    std::vector<float> heights(static_cast<size_t>(kWide * kHigh));
    for (size_t i = 0; i < heights.size(); i++) heights[i] = static_cast<float>((picture.rgba[i * 4] << 8 | picture.rgba[i * 4 + 1]) * kDeepest / 0xffff);
    const auto high_at = [&](int x, int y) { return static_cast<double>(heights[static_cast<size_t>((y + kHigh) % kHigh * kWide + (x + kWide) % kWide)]); };
    uint8_t* pixel = picture.rgba.data();
    for (int y = 0; y < kHigh; y++) {
        for (int x = 0; x < kWide; x++, pixel += 4) {
            constexpr double kSlope = kBarkFine / 2.0 / kBarkSteep * 0.5;
            pixel[0] = byte_of(0.5 + (high_at(x + 1, y) - high_at(x - 1, y)) * kSlope);
            pixel[1] = byte_of(0.5 + (high_at(x, y + 1) - high_at(x, y - 1)) * kSlope);
            pixel[2] = byte_of(high_at(x, y) / 1.15);
        }
    }
}

Pixels make_small_bark(const Pixels& bark) {
    Pixels small{bark.width / 2, bark.height / 2, std::vector<uint8_t>(bark.rgba.size() / 4)};
    for (size_t i = 0; i < small.rgba.size(); i++) {
        const size_t wide = static_cast<size_t>(small.width) * 4, first = i / wide * wide * 4 + (i % wide / 4 * 8 + i % 4), below = static_cast<size_t>(bark.width) * 4;
        small.rgba[i] = static_cast<uint8_t>((bark.rgba[first] + bark.rgba[first + 4] + bark.rgba[first + below] + bark.rgba[first + below + 4] + 2) / 4);
    }
    return small;
}

}  // namespace beyond
