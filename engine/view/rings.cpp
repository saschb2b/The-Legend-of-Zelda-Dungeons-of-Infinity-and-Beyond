#include "view/rings.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

float fraction(float value) { return value - std::floor(value); }

float byte_at(const Pixels& picture, int column, int row, int channel) {
    const auto around = [](int at, int length) { return (at % length + length) % length; };
    const int place = (around(row, picture.height) * picture.width + around(column, picture.width)) * 4 + channel;
    return static_cast<float>(picture.rgba[static_cast<size_t>(place)]) / 255;
}

}  // namespace

int Rings::cell_of(float at) { return static_cast<int>(std::floor(at / kCell)); }

// What the graphics processor reads there, between four pixels.
float Rings::noise_at(float u, float v, int channel) const {
    const float across = u * static_cast<float>(noise_->width) - 0.5f, down = v * static_cast<float>(noise_->height) - 0.5f;
    const int column = static_cast<int>(std::floor(across)), row = static_cast<int>(std::floor(down));
    const float right = fraction(across), below = fraction(down);
    const auto at = [&](int x, int y) { return byte_at(*noise_, column + x, row + y, channel); };
    return (at(0, 0) * (1 - right) + at(1, 0) * right) * (1 - below) + (at(0, 1) * (1 - right) + at(1, 1) * right) * below;
}

float Rings::water_at(float x, float y) const { return 0.55f * noise_at(x / 230, y / 150, 0) + 0.45f * noise_at(x / 96, y / 64, 1); }

float Rings::pool_at(float x, float y) const {
    const float across = x / 230, down = y / 150, right = x / 96, below = y / 64;
    return 0.55f * noise_at(0.80f * across - 0.60f * down, 0.60f * across + 0.80f * down, 0) + 0.45f * noise_at(0.92f * right + 0.39f * below, 0.92f * below - 0.39f * right, 1);
}

float Rings::space_at(float x, float y) const {
    for (const float far : {4.2f, 3.2f, 2.2f, 1.2f}) {
        if (is_puddle(x - far, y) && is_puddle(x + far, y) && is_puddle(x, y - far) && is_puddle(x, y + far)) return far;
    }
    return 0;
}

float Rings::sky_at(float x, float y, float time) const {
    const float part = std::clamp((noise_at(x / 150 + time * 0.0004f, y / 80, 1) - 0.30f) / 0.42f, 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

// The next one in a cell. False if it is not yet time for its drop, or no longer.
bool Rings::find_next(int column, int row, float time, bool turned, Ring& ring) const {
    const float pace = (turned ? kSlower : 1) / kLasts, chance = byte_at(*noise_, column, row, 3);
    const float turn = time * pace + chance * 7, count = std::floor(turn) + 1;
    ring.left = (count - turn) / pace;
    ring.part = fraction(chance * 71.3f + count * 0.17f);
    const float falls = 9 + 15 * fraction(ring.part * 7.7f);
    if (ring.left > falls || ring.left <= falls - 1) return false;
    ring.x = (static_cast<float>(column) + 0.3f + 0.4f * fraction(chance * 91.7f + count * 0.37f)) * kCell;
    ring.y = (static_cast<float>(row) + 0.3f + 0.4f * fraction(chance * 37.3f + count * 0.61f)) * kCell;
    ring.much = fraction(chance * 53.3f + count * 0.73f);
    return true;
}

}  // namespace beyond
