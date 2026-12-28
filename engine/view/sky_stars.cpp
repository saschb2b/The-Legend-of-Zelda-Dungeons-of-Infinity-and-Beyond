#include "view/sky_stars.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr int kSide = 256, kWidth = 2 * kSide, kRadius = 124;
constexpr int kStars = 32790, kFade = 30;
constexpr float kTurn = 6.283185307f;

}  // namespace

SkyStars::Motion SkyStars::motion(const Hour& hour, float time) {
    const float turn = hour.clock * (kTurn / 24);
    Motion at{std::cos(turn), std::sin(turn), 0, 0, 0, 0};
    // Four chances in the 100000 steps of the view clock. Even the closest pair are over four minutes apart.
    const int part = static_cast<int>(time / 25000), run = static_cast<int>(std::fmod(hour.adventure, 1000000000));
    const float since = time - static_cast<float>(part * 25000) - 7300 - 10000 * static_cast<float>(chance(run, part, 201));
    if (since > 0 && since < 36) {
        const float toward = kTurn * static_cast<float>(chance(run, part, 202));
        at.east = std::sin(toward);
        at.south = -std::cos(toward);
        at.height = 0.21f + 0.19f * static_cast<float>(chance(run, part, 203));
        at.falling = since / 36;
    }
    return at;
}

// Store positions instead of painted dots. The nearest point in each small patch stays sharp as it travels
// across a pixel. Copy a point at the equator onto both discs, so its light continues across the join.
void SkyStars::add(float x, float y, int half, int light, int tint) {
    const float radius = x * x + y * y;
    for (int face = 0; face < 2; ++face) {
        if (face != half && radius < 0.98f) continue;
        const float scale = face == half ? kRadius : kRadius * std::sqrt((2 - radius) / radius);
        const float u = x * scale + static_cast<float>(face * kSide + kSide / 2), v = y * scale + kSide / 2;
        for (int j = static_cast<int>(v) - 1; j <= static_cast<int>(v) + 1; ++j) {
            for (int i = static_cast<int>(u) - 1; i <= static_cast<int>(u) + 1; ++i) {
                Point& at = points_[static_cast<size_t>(j * kWidth + i)];
                const int dx = static_cast<int>(std::round((u - static_cast<float>(i) - 0.5f) * 80));
                const int dy = static_cast<int>(std::round((v - static_cast<float>(j) - 0.5f) * 80));
                const int a = at.x - 128, b = at.y - 128;
                if (at.light && a * a + b * b - at.light * 6 <= dx * dx + dy * dy - light * 6) continue;
                at = {static_cast<uint8_t>(128 + dx), static_cast<uint8_t>(128 + dy), static_cast<uint8_t>(light), static_cast<uint8_t>(tint)};
            }
        }
    }
}

void SkyStars::groups() {
    // At arm's length the gaps inside each of these are only a finger or two wide.
    add(-0.733f, -0.059f, 1, 255, 196);
    add(0.581f, -0.683f, 1, 253, 113);
    add(0.324f, 0.648f, 1, 238, 29);
    add(0.300f, 0.668f, 1, 142, 125);
    add(0.276f, 0.672f, 1, 196, 128);
    add(0.268f, 0.644f, 1, 157, 128);
    add(0.288f, 0.628f, 1, 215, 132);
    add(0.312f, 0.628f, 1, 172, 125);
    add(0.344f, 0.612f, 1, 182, 128);
    add(0.360f, 0.588f, 1, 215, 133);
    add(0.384f, 0.592f, 1, 133, 129);
    add(0.891f, -0.328f, 1, 237, 255);
    add(0.878f, -0.297f, 1, 157, 124);
    add(0.841f, -0.291f, 1, 188, 135);
    add(0.873f, -0.265f, 1, 192, 132);
    add(0.879f, -0.232f, 1, 140, 123);
    add(0.903f, -0.262f, 1, 212, 125);
    add(0.934f, -0.271f, 1, 166, 122);
    add(0.906f, -0.292f, 1, 178, 130);
    add(0, 0, 0, 184, 128);
}

void SkyStars::scatter(int index) {
    // Roughly three times as many at each fainter step. A share of the faintest belong to loose associations.
    constexpr int kCounts[] = {30, 90, 270, 810, 2430, 7290, 21870};
    constexpr int kFlux[] = {237, 186, 144, 105, 75, 51, 29};
    int rank = 0, left = index;
    while (left >= kCounts[rank]) left -= kCounts[rank++];
    const auto pick = [index](int which) { return static_cast<float>(chance(index, 54, which)); };
    const int light = kFlux[rank] + static_cast<int>((pick(1) - 0.5f) * (rank < 4 ? 29 : 18));
    const int tint = index == 18 ? 18 : index == 21 ? 242 : 117 + static_cast<int>(23 * pick(2));
    if (rank == 6 && pick(9) < 0.35f) {
        // The extra dust lies along the same great circle as the broken band in sky_star_shaders.h.
        const float turn = pick(10) * kTurn, width = (pick(11) + pick(12) - 1) * 0.275f;
        const float a = std::cos(turn), b = std::sin(turn);
        const float x = 0.823f * a - 0.486f * b + 0.29f * width;
        const float y = 0.569f * a + 0.705f * b - 0.42f * width;
        const float z = 0.510f * b + 0.86f * width;
        const float length = std::sqrt(x * x + y * y + z * z);
        const float size = std::sqrt(length * (length + std::abs(z)));
        add(x / size, y / size, z < 0 ? 1 : 0, light, tint);
        return;
    }
    const int group = rank >= 3 && pick(3) < 0.37f ? index / 32 : index;
    const int half = chance(group, 54, 4) < 0.5 ? 0 : 1;
    const float angle = kTurn * static_cast<float>(chance(group, 54, 5)) + (group == index ? 0 : 0.13f * (pick(6) - 0.5f));
    float radius = std::sqrt(static_cast<float>(chance(group, 54, 7)));
    if (group != index) radius = 1 - std::abs(1 - radius - 0.091f * (pick(8) - 0.5f));
    add(radius * std::cos(angle), radius * std::sin(angle), half, light, tint);
}

void SkyStars::prepare(Graphics& graphics) {
    if (!texture_) {
        texture_ = graphics.add_empty_texture(kWidth, kSide, false);
        return;
    }
    if (made_ < kStars) {
        if (!made_) {
            points_.resize(kWidth * kSide);
            groups();
            made_ = 4;
        }
        const int end = std::min(made_ + 640, kStars);
        while (made_ < end) scatter(made_++);
    } else if (rows_ < kSide) {
        constexpr int kRows = 16;
        graphics.fill_texture(texture_, rows_, kRows, points_.data() + rows_ * kWidth);
        rows_ += kRows;
        if (rows_ == kSide) std::vector<Point>().swap(points_);
    } else if (fade_ < kFade) ++fade_;
}

void SkyStars::put_in_sky(Graphics& graphics, const Motion& at, float pixel, float time, int fallback) const {
    put(graphics, "Vault", {at.cosine, at.sine, pixel, static_cast<float>(fade_) / kFade});
    put(graphics, "Fall", {at.east, at.south, at.height, at.falling});
    put(graphics, "Pulse", time * 0.0025f);
    put_texture(graphics, "Stars", fade_ ? texture_ : fallback, 0);
}

void SkyStars::close(Graphics& graphics) {
    if (texture_) graphics.remove_texture(texture_);
    texture_ = made_ = rows_ = fade_ = 0;
    std::vector<Point>().swap(points_);
}

}  // namespace beyond
