#include "view/ground_carving.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace beyond {

namespace {

struct Corner {
    float x, y;
};
// Without hollows, its corners the way a clock goes, y downwards
struct Field {
    int corners;
    Corner at[8];
};
constexpr Field kFields[] = {
    // Two beside each other and one below them,
    {7, {{4, 6}, {7, 6}, {7, 9.9f}, {5, 10.8f}, {4, 11}, {2, 9.9f}, {2, 8}}},
    {6, {{8, 6}, {10.2f, 6}, {13.8f, 9.2f}, {13, 10.9f}, {11.5f, 11.8f}, {8, 9.9f}}},
    {6, {{6, 11.2f}, {8, 11.2f}, {10, 12.2f}, {10, 13.8f}, {8, 15}, {6, 15}}},
    // and in the next row a triangle, a slanted band and a small one with six corners between their feet
    {5, {{13, 15}, {14, 15}, {14, 18.8f}, {9.2f, 18.8f}, {9.2f, 18.1f}}},
    {6, {{15, 13}, {17, 13}, {21, 18.1f}, {20.6f, 19}, {19.2f, 19}, {15, 15.4f}}},
    {7, {{15.3f, 18}, {17, 18}, {18, 19.3f}, {17.2f, 20.9f}, {16, 22}, {14.2f, 22}, {13.2f, 20.9f}}},
};
struct Line {
    Corner from, to;
};
constexpr Line kJoints[] = {
    {{3.5f, 4.5f}, {10.5f, 4.5f}}, {{3.5f, 4.5f}, {0.5f, 7.5f}}, {{10.5f, 4.5f}, {12.5f, 7.5f}}, {{12.5f, 7.5f}, {16.5f, 7.5f}}, {{15.5f, 7.5f}, {15.5f, 11.5f}},
    {{14.5f, 11.5f}, {18.5f, 11.5f}}, {{18.5f, 11.5f}, {20.5f, 14.5f}}, {{20.5f, 14.5f}, {21.5f, 16.5f}}, {{14.5f, 11.5f}, {10.5f, 16}}, {{5.5f, 16.5f}, {10.5f, 16.5f}}, {{7.5f, 16.5f}, {7.5f, 20.5f}},
};

// Of the two plates
constexpr Corner kMiddles[] = {{7, 10}, {15, 17}};

// How far it is from `middle` to there, on the shortest way in a pattern that repeats
float way(float from, float to) { return to - from - 16 * std::round((to - from) * (1 / 16.0f)); }

}  // namespace

GroundCarving::GroundCarving(const GroundPlan& ground, const GroundStyle& style, int phase, int fine)
    : fine_(fine), right_(phase & 1 ? 8 : 0), down_(phase & 2 ? 8 : 0), across_(ground.width() / kSide + 3), cuts_(static_cast<size_t>(kSide * fine * kSide * fine)),
      plates_(static_cast<size_t>((ground.height() / (kSide / 2) + 5) * across_)) {
    const GroundStyle::Tint& tint = style.tint;
    for (const Corner& first : kMiddles) {
        for (int y = static_cast<int>(first.y) - down_ - kSide; y < ground.height() + kSide; y += kSide) {
            for (int x = static_cast<int>(first.x) - right_; x < ground.width() + kSide; x += kSide) {
                if (y < -kSide || x < -kSide) continue;
                const auto roll = [&](int which) { return static_cast<float>(chance(ground.left + x, ground.top + y, which + ground.whole * 64)); };
                plates_[plate_at(x, y)] = {kin({1, 1, 1}, tint.kin[roll(47) < 0.5f ? 0 : 1], tint.apart * roll(48)), style.shape.lean * (roll(4) * 2 - 1), style.shape.lean * (roll(5) * 2 - 1)};
            }
        }
    }
}

void GroundCarving::prepare(int row) {
    row = (row + down_) % kSide;
    if (is_ready_[row]) return;
    is_ready_[row] = true;
    for (int texel = 0; texel < fine_ * kSide * fine_; texel++) {
        const float x = (static_cast<float>(texel % (kSide * fine_)) + 0.5f) / static_cast<float>(fine_), y = static_cast<float>(row) + (static_cast<float>(texel / (kSide * fine_)) + 0.5f) / static_cast<float>(fine_);
        Cut cut{-9, 9, 9, 0, 0};
        for (const Field& field : kFields) {
            Corner middle{0, 0};
            for (int i = 0; i < field.corners; i++) middle.x += field.at[i].x / static_cast<float>(field.corners), middle.y += field.at[i].y / static_cast<float>(field.corners);
            const float at_x = middle.x + way(middle.x, x), at_y = middle.y + way(middle.y, y);
            float in = 9, below = 9;
            for (int i = 0; i < field.corners; i++) {
                const Corner &a = field.at[i], &b = field.at[(i + 1) % field.corners];
                const float across = b.x - a.x, down = b.y - a.y, one = 1 / std::sqrt(across * across + down * down), far = ((at_y - a.y) * across - (at_x - a.x) * down) * one;
                in = std::min(in, far);
                if (across * one > 0.35f) below = std::min(below, far);
            }
            if (in > cut.in) cut.in = in, cut.below = below;
        }
        for (const Line& line : kJoints) {
            const float across = line.to.x - line.from.x, down = line.to.y - line.from.y, from_x = 0.5f * across + way(line.from.x + 0.5f * across, x), from_y = 0.5f * down + way(line.from.y + 0.5f * down, y);
            const float part = unit((from_x * across + from_y * down) / (across * across + down * down));
            cut.joint = std::min(cut.joint, std::hypot(from_x - part * across, from_y - part * down));
        }
        float least = 99;
        for (const Corner& middle : kMiddles) {
            const float across = way(middle.x + 0.5f, x), down = way(middle.y + 0.5f, y), far = std::max({std::fabs(across) / 8, std::fabs(down) / 6, (std::fabs(across) + std::fabs(down)) / 10.5f});
            if (far >= least) continue;
            least = far;
            const auto pixels = [](float from, float to) { return static_cast<int>(std::floor(to) - std::floor(from)); };
            cut.right = pixels(x, x - across), cut.down = pixels(y, y - down);
        }
        cuts_[static_cast<size_t>(row * fine_ * kSide * fine_ + texel)] = cut;
    }
}

}  // namespace beyond
