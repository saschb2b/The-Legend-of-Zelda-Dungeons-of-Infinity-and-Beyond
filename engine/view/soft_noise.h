// Numbers that change softly from place to place.
#pragma once

#include <cstddef>
#include <vector>

#include "view/chance.h"

namespace beyond {

// Numbers from 0 to 1 at the corners of cells, and what lies softly between them. Places count in cells and are never below 0.
class NoiseField {
public:
    NoiseField(int across, int down, int which) : across_(across), down_(down), numbers_(static_cast<size_t>(across * down)) {
        for (int y = 0; y < down; y++) {
            for (int x = 0; x < across; x++) numbers_[static_cast<size_t>(y * across + x)] = static_cast<float>(chance(x, y, which));
        }
    }
    double at(double x, double y) const {
        const int column = static_cast<int>(x), row = static_cast<int>(y);
        const double right = ease(x - column), below = ease(y - row);
        const double upper = number(column, row) * (1 - right) + number(column + 1, row) * right;
        const double lower = number(column, row + 1) * (1 - right) + number(column + 1, row + 1) * right;
        return upper * (1 - below) + lower * below;
    }

private:
    static double ease(double part) { return part * part * part * (part * (part * 6 - 15) + 10); }
    double number(int column, int row) const { return numbers_[static_cast<size_t>(row % down_ * across_ + column % across_)]; }

    const int across_, down_;
    std::vector<float> numbers_;
};

// Three of them over each other: the first two channels of the noise in made_pictures.h, whose picture is 256 pixels wide and goes on past
// its edges. `which` is 11 for red and 18 for green.
class SoftNoise {
public:
    explicit SoftNoise(int which) : fields_{NoiseField(8, 8, which), NoiseField(16, 16, which + 1), NoiseField(32, 32, which + 2)} {}
    // Below 0 or above 1 now and then. Places are never below 0.
    double at(double x, double y) const {
        const double sum = fields_[0].at(x / 32, y / 32) * 0.55 + fields_[1].at(x / 16, y / 16) * 0.30 + fields_[2].at(x / 8, y / 8) * 0.15;
        return (sum - 0.5) * 1.45 + 0.5;
    }

private:
    const NoiseField fields_[3];
};

}  // namespace beyond
