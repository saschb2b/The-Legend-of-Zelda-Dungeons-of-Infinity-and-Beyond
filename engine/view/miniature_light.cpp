#include "view/miniature.h"

#include <algorithm>

#include "view/mood.h"

namespace beyond {

namespace {

uint32_t rgb(int red, int green, int blue) {
    return 0xff000000u | static_cast<uint32_t>(std::min(red, 255) | (std::min(green, 255) << 8) | (std::min(blue, 255) << 16));
}

int channel(uint32_t pixel, int shift) { return static_cast<int>((pixel >> shift) & 255); }

}  // namespace

void MiniatureLight::begin(int floor, bool night, bool dark, int lift) {
    const Mood& mood = night ? mood_of_the_rain() : mood_of(floor);
    const auto shade_of = [&](float key, float haze) {
        const float amount = night ? 0.70f + haze * 0.52f : std::min(1.0f, key * 0.24f + 0.77f);
        return static_cast<int>(amount * static_cast<float>(dark && !night ? 60 + 18 * std::clamp(lift, 0, 10) : 247));
    };
    const int red = shade_of(mood.key.red, mood.haze.red), green = shade_of(mood.key.green, mood.haze.green), blue = shade_of(mood.key.blue, mood.haze.blue);
    for (int row = 0; row < kDown; ++row) {
        const int y = 2 * row + 1 - kDown;
        for (int column = 0; column < kAcross; ++column) {
            const int x = 2 * column + 1 - kAcross;
            const int loss = (x * x + 2 * y * y) / 106;
            light[row][column] = rgb(red * (256 - loss) >> 8, green * (256 - loss) >> 8, blue * (256 - loss * 3 / 4) >> 8);
        }
    }
}

// Light goes to zero at the rim. Only the part of its disc on screen costs anything, including for a lamp in a neighbouring room.
void MiniatureLight::lamp(int x, int y, int radius, int red, int green, int blue) {
    if (radius <= 0 || x + radius < 0 || y + radius < 0 || x - radius >= kWidth || y - radius >= kHeight) return;
    const int square = radius * radius, scale = (1 << 20) / square;
    const int left = std::max(0, (x - radius) / kStep), right = std::min(kAcross, (x + radius) / kStep + 1);
    const int top = std::max(0, (y - radius) / kStep), bottom = std::min(kDown, (y + radius) / kStep + 1);
    for (int row = top; row < bottom; ++row) {
        const int dy = kStep * row + kStep / 2 - y;
        for (int column = left; column < right; ++column) {
            const int dx = kStep * column + kStep / 2 - x, rest = square - dx * dx - dy * dy;
            if (rest <= 0) continue;
            const int distance = (rest * scale) >> 12, amount = (distance * distance) >> 8;
            auto& at = light[row][column];
            at = rgb(channel(at, 0) + ((red * amount) >> 8), channel(at, 8) + ((green * amount) >> 8), channel(at, 16) + ((blue * amount) >> 8));
        }
    }
}

// A patch of blue shade on the floor where a raised edge keeps out the main light.
void MiniatureLight::shade(int x, int y, int width, int height, int amount) {
    const int right = std::min(kAcross, (x + width + kStep / 2) / kStep), bottom = std::min(kDown, (y + height + kStep / 2) / kStep);
    for (int row = std::max(0, (y + kStep / 2) / kStep); row < bottom; ++row) {
        for (int column = std::max(0, (x + kStep / 2) / kStep); column < right; ++column) {
            auto& at = light[row][column];
            at = rgb(channel(at, 0) * (256 - amount) >> 8, channel(at, 8) * (256 - amount) >> 8, channel(at, 16) * (256 - amount / 2) >> 8);
        }
    }
}

// Let the ends of the model recede into shade, even as the last row of tiles scrolls out of sight.
void MiniatureLight::edges() {
    constexpr int kFade[] = {32, 90, 150, 196, 228, 246};
    for (int row = 0; row < 6; ++row) {
        const int keep = kFade[row];
        for (const int at : {row, kDown - row - 1}) {
            for (auto& pixel : light[at]) {
                pixel = rgb(channel(pixel, 0) * keep >> 8, channel(pixel, 8) * keep >> 8, channel(pixel, 16) * (keep + 9) >> 8);
            }
        }
    }
}

}  // namespace beyond
