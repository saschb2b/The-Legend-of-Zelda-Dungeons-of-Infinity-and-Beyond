// A picture that is laid over another one: as much stays of that as alpha says, and the colour is added to it. So it can darken, brighten
// and cover, and all of that is drawn at once.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "core/png.h"

namespace beyond {

class Paint {
public:
    // It lets everything through until something is painted.
    Paint(int width, int height) : picture_{width, height, std::vector<uint8_t>(static_cast<size_t>(4 * width * height))} {
        for (size_t alpha = 3; alpha < picture_.rgba.size(); alpha += 4) picture_.rgba[alpha] = 255;
    }

    int width() const { return picture_.width; }
    int height() const { return picture_.height; }
    // Nothing outside of it is painted on. A colour has red in the highest of three bytes, and all other numbers go from 0 to 1.
    void darken(int x, int y, double much) { mix(x, y, 0, 1 - much, 0); }
    void brighten(int x, int y, uint32_t colour, double much) { mix(x, y, colour, 1, much); }
    void cover(int x, int y, uint32_t colour, double much) { mix(x, y, colour, 1 - much, much); }

    Pixels take() { return std::move(picture_); }

private:
    void mix(int x, int y, uint32_t colour, double kept, double added) {
        if (x < 0 || y < 0 || x >= picture_.width || y >= picture_.height) return;
        uint8_t* const pixel = &picture_.rgba[static_cast<size_t>((y * picture_.width + x) * 4)];
        for (int i = 0; i < 4; i++) {
            const double more = i < 3 ? (colour >> (16 - 8 * i) & 0xff) * added : 0;
            // The game's shader leaves out what has no alpha at all.
            pixel[i] = static_cast<uint8_t>(std::clamp(pixel[i] * kept + more, i < 3 ? 0.0 : 1.0, 255.0) + 0.5);
        }
    }

    Pixels picture_;
};

}  // namespace beyond
