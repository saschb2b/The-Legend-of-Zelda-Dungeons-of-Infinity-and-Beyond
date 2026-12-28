#include "view/cloud_banks.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "view/chance.h"

namespace beyond {

namespace {

constexpr int kWidth = 1024, kHeight = 64;

struct Face {
    float depth = -20, right = 0, up = 0, high = 0;
};

unsigned char channel(float value) {
    return static_cast<unsigned char>(std::clamp(value * 255 + 0.5f, 0.0f, 255.0f));
}

}  // namespace

// A tall shoot with shoulders, two competing ones, a ragged ridge or a very broad crown. Small buds grow on the
// outer sides of the larger billows. These are groups, including the little detached heaps in their wake.
void CloudBanks::grow(int group) {
    int which = 0;
    const auto between = [&](float from, float to) {
        return from + (to - from) * static_cast<float>(chance(group, ++which, 41));
    };
    const float left = static_cast<float>(group % 8 * 256), floor = static_cast<float>(group / 8 * 128 + 13);
    const auto lobe = [&](float x, float y, float w, float h) {
        w = std::min({w, x - 5, 250 - x});
        h = std::min(h, 108 - y);
        if (w > 0.8f && h > 0.8f) billows_.push_back({left + x, floor + y, w, h, floor});
    };
    const auto shoot = [&](float x, float tall, float radius) {
        const float reach = between(0.73f, 1.11f) * radius;
        const float stem = std::max(tall * 0.51f, reach);
        lobe(x, tall - stem, radius, stem);
        lobe(x, tall - reach, radius, reach);
        for (int bud = 0; bud < 6; ++bud) {
            const float across = between(-1.0f, 1.0f), r = between(0.19f, 0.47f) * radius;
            const float y = tall - reach * (0.26f + across * across * between(0.56f, 1.21f));
            lobe(x + across * radius, y, r, r * between(0.86f, 1.20f));
        }
    };
    const float centre = between(95, 138), width = between(52, 78);
    const float summit = between(-0.54f, 0.53f), height = between(67, 99);
    lobe(centre, 3, width, between(9, 17));
    for (int i = 0; i < 10; ++i) {
        const float side = i ? between(-1, 1) : summit;
        const float away = std::abs(side - summit);
        float profile = std::max(0.18f, 1 - away * 0.89f);
        if (group % 4 == 1) profile = 0.97f - 1.1f * std::abs(std::abs(side) - 0.46f);
        if (group % 4 == 2) profile = between(0.43f, 0.74f) * (1 - 0.38f * std::abs(side));
        if (group % 4 == 3) profile = 0.88f - 0.52f * side * side;
        const float tall = height * profile * (i ? between(0.56f, 1.07f) : 1);
        shoot(centre + side * width, tall, std::min(tall * 0.64f, between(13, 30)));
    }
    for (int i = 0; i < 6; ++i) {
        const float x = i < 2 ? between(12, 38) : between(198, 243);
        const float tall = between(4, i < 3 ? 26 : 12);
        shoot(x, tall, tall * between(0.58f, 1.23f));
    }
}

void CloudBanks::row(int y, unsigned char* pixels) const {
    // The units of the shapes above are half a texel. Keep a little depth beyond the edge for filtering.
    const float line = static_cast<float>(y * 2) + 0.5f;
    std::array<Face, kWidth> faces;
    for (const Billow& b : billows_) {
        const float above = line - b.floor, up = (line - b.y) / b.height;
        if (above < -6 || above > 111 || std::abs(up) > 1.6f) continue;
        const int left = static_cast<int>((b.x - 1.6f * b.width) / 2), right = static_cast<int>((b.x + 1.6f * b.width) / 2);
        for (int x = left; x <= right; ++x) {
            Face& face = faces[static_cast<size_t>(x & (kWidth - 1))];
            const float across = (static_cast<float>(x * 2) + 0.5f - b.x) / b.width;
            const float depth = (1 - up * up - across * across) * std::min(b.height, b.width) * 0.5f;
            // Blend the slopes where the rounded faces meet. The foot flattens out before it meets the clear air.
            const float thickness = std::min(depth, above);
            const float part = std::clamp(0.5f + 0.22f * (thickness - face.depth), 0.0f, 1.0f);
            face.right += (across - face.right) * part;
            face.up += (up - face.up) * part;
            face.high += (above - face.high) * part;
            face.depth = std::max(thickness, face.depth);
        }
    }
    for (const Face& face : faces) {
        *pixels++ = channel(0.4f + std::min(face.depth, face.high) * 0.060f);
        *pixels++ = channel(0.5f + face.right * 0.5f);
        *pixels++ = channel(0.5f + face.up * 0.5f);
        *pixels++ = channel(face.high / 56);
    }
}

bool CloudBanks::prepare(Graphics& graphics) {
    if (rows_ == 2 * kHeight) {
        if (showing_ == kFade) return false;
        ++showing_;
        return true;
    }
    if (!texture_) {
        texture_ = graphics.add_empty_texture(kWidth, 2 * kHeight, false);
        billows_.reserve(8 * 132);
        return true;  // The driver can take a whole step just to allocate the picture.
    }
    if (rows_ % kHeight == 0) {
        billows_.clear();
        for (int i = 0; i < 8; ++i) grow(rows_ / kHeight * 8 + i);
    }
    std::array<unsigned char, kWidth * 4> pixels;
    row(rows_, pixels.data());
    graphics.fill_texture(texture_, rows_, 1, pixels.data());
    ++rows_;
    if (rows_ == 2 * kHeight) billows_.clear();
    return true;
}

void CloudBanks::close(Graphics& graphics) {
    if (texture_) graphics.remove_texture(texture_);
    texture_ = rows_ = showing_ = 0;
    billows_.clear();
}

}  // namespace beyond
