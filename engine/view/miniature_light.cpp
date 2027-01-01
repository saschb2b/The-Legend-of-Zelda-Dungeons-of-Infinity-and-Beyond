#include "view/miniature.h"

#include <algorithm>
#include <cstring>

#include "view/camera.h"
#include "view/mood.h"

namespace beyond {

namespace {

uint32_t rgb(int red, int green, int blue) {
    return 0xff000000u | static_cast<uint32_t>(std::min(red, 255) | (std::min(green, 255) << 8) | (std::min(blue, 255) << 16));
}

int channel(uint32_t pixel, int shift) { return static_cast<int>((pixel >> shift) & 255); }

}  // namespace

void MiniatureLight::aim(const TiltedCamera& camera) {
    const auto back = camera.project(128, 0, 0), front = camera.project(128, kHeight, 0);
    step = static_cast<float>((front.size - back.size) / (front.y - back.y));
    scale = static_cast<float>(back.size - back.y * step);
}

// The end of the line has no more light than the last stone. The near and far ends go out of focus.
void MiniatureLight::project(int row, uint32_t* pixels) {
    const int stride = static_cast<int>(4096 / width_at(static_cast<float>(row)) + 0.5f);
    const int width = kWidth / 2;
    int at = width * (4096 - stride) + stride / 2;
    const auto mean = [](uint32_t a, uint32_t b) { return (a & b) + (((a ^ b) & 0xfefefefeu) >> 1); };
    const int blur = std::clamp((std::abs(row - kHeight / 2) - 78) / 11, 0, 3);
    for (int x = 0; x < kWidth; ++x, at += stride) {
        const int from = std::clamp(at >> 12, 0, kWidth - 1);
        uint32_t value = pixels[from];
        if (blur) {
            const uint32_t beside = mean(pixels[std::max(0, from - blur)], pixels[std::min(kWidth - 1, from + blur)]);
            value = mean(value, beside);
        }
        line[x] = value;
    }
    std::copy(line, line + kWidth, pixels);
}

void MiniatureLight::begin(int floor, bool night, bool dark, int lift, float flash) {
    const Mood& mood = night ? mood_of_the_rain() : mood_of(floor);
    const auto shade_of = [&](float key) {
        const float amount = std::min(1.05f, key * 0.29f + 0.67f);
        return static_cast<int>(amount * static_cast<float>(dark ? 16 + 10 * std::clamp(lift, 0, 10) : 129));
    };
    const Colour stroke = mood_of_a_stroke().key * (flash * 34);
    const int red = night ? 41 + static_cast<int>(stroke.red) : shade_of(mood.key.red);
    const int green = night ? 77 + static_cast<int>(stroke.green) : shade_of(mood.key.green);
    const int blue = night ? 116 + static_cast<int>(stroke.blue) : shade_of(mood.key.blue);
    if (red != base_red_ || green != base_green_ || blue != base_blue_) {
        base_red_ = red;
        base_green_ = green;
        base_blue_ = blue;
        for (int row = 0; row < kDown; ++row) {
            const int y = 2 * row + 1 - kDown;
            for (int column = 0; column < kAcross; ++column) {
                const int x = 2 * column + 1 - kAcross;
                const int loss = std::min(234, (2 * x * x + 2 * y * y) / 54);
                base_[row][column] = rgb(red * (256 - loss) >> 8, green * (256 - loss) >> 8, blue * (256 - loss * 3 / 4) >> 8);
            }
        }
    }
    std::memcpy(light, base_, sizeof light);
}

// Light goes to zero at the rim. Only the part of its disc on screen costs anything, including for a lamp in a neighbouring room.
void MiniatureLight::lamp(int x, int y, int radius, int red, int green, int blue) {
    if (radius <= 0 || x + radius < 0 || y + radius < 0 || x - radius >= kWidth || y - radius >= kHeight) return;
    const int square = radius * radius, reciprocal = (1 << 20) / square;
    const int left = std::max(0, (x - radius) / kStep), right = std::min(kAcross, (x + radius) / kStep + 1);
    const int top = std::max(0, (y - radius) / kStep), bottom = std::min(kDown, (y + radius) / kStep + 1);
    for (int row = top; row < bottom; ++row) {
        const int dy = kStep * row + kStep / 2 - y;
        for (int column = left; column < right; ++column) {
            const int dx = kStep * column + kStep / 2 - x, rest = square - dx * dx - dy * dy;
            if (rest <= 0) continue;
            const int distance = (rest * reciprocal) >> 12, amount = (distance * distance) >> 8;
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
    constexpr int kFade[] = {55, 96, 142, 189, 215, 241};
    for (int row = 0; row < 6; ++row) {
        const int keep = kFade[row];
        for (const int at : {row, kDown - row - 1}) {
            for (auto& pixel : light[at]) {
                pixel = rgb(channel(pixel, 0) * keep >> 8, channel(pixel, 8) * keep >> 8, channel(pixel, 16) * (keep + 9) >> 8);
            }
        }
    }
}

// Stretch the field by four with bilinear sampling at pixel centres. Between two samples the weights are
// 1, 3, 5 and 7 eighths. Red and blue have room for the intermediate sums in their separate halfwords.
void MiniatureLight::illuminate(int row, uint32_t* pixels) const {
    static_assert(kStep == 4);
    const auto mix = [](uint32_t a, uint32_t b, uint32_t part) {
        constexpr uint32_t rb = 0xff00ff, g = 0xff00;
        const uint32_t both = ((a & rb) * (8 - part) + (b & rb) * part) >> 3;
        const uint32_t green = ((a & g) * (8 - part) + (b & g) * part) >> 3;
        return (both & rb) | (green & g);
    };
    const int next = (row + 2) / 4;
    const auto* above = light[std::max(0, next - 1)];
    const auto* below = light[std::min(kDown - 1, next)];
    uint32_t field[kAcross + 2];
    for (int i = 0; i < kAcross; ++i) field[i + 1] = mix(above[i], below[i], static_cast<uint32_t>((row + 2) % 4 * 2 + 1));
    field[0] = field[1];
    field[kAcross + 1] = field[kAcross];
    for (int x = 0; x < kWidth; ++x) {
        const int left = (x + 2) / 4;
        const uint32_t amount = mix(field[left], field[left + 1], static_cast<uint32_t>((x + 2) % 4 * 2 + 1));
        const uint32_t source = pixels[x];
        const auto lit = [source, amount](int shift) {
            const uint32_t product = ((source >> shift) & 255) * ((amount >> shift) & 255);
            return std::min<uint32_t>(product >> 7, 255) << shift;  // Half the range is for highlights.
        };
        pixels[x] = (source & 0xff000000u) | lit(0) | lit(8) | lit(16);
    }
}

}  // namespace beyond
