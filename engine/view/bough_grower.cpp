#include "view/bough_grower.h"

#include <algorithm>
#include <cmath>

namespace beyond {

void BoughGrower::bough(Point at, float angle, float length, float thick, bool has_twigs) {
    const float bend = dice_.around(0, 0.05f);
    int side = dice_.roll() < 0.5f ? -1 : 1;
    for (float along = 0; along < length; along += habit_.apart) {
        const Point next{at.x + std::cos(angle) * habit_.apart, at.y + std::sin(angle) * habit_.apart};
        const float left = 1 - along / length;
        add({(at.x + next.x) / 2, (at.y + next.y) / 2}, angle, habit_.apart * 0.9f, std::max(thick * left, habit_.thin));
        if (has_twigs && along > length * habit_.twigs_from && left > 0.18f && dice_.roll() < habit_.twigs_often) {
            bough(next, angle + static_cast<float>(side) * dice_.between(0.55f, 0.95f), dice_.between(habit_.shortest, habit_.longest) * (0.6f + 0.6f * left), 1.6f, false);
        }
        // Leaves stand in pairs, but some are missing.
        for (const int beside : {-1, 1}) {
            if (along > length * (has_twigs ? habit_.bare : 0.0f) && dice_.roll() < habit_.leafy) leaf(next, angle + static_cast<float>(beside) * dice_.between(0.6f, 1.15f), habit_.large);
        }
        at = next;
        angle += bend + dice_.around(0, 0.07f);
        side = -side;
    }
    leaf(at, angle, habit_.large);
}

void BoughGrower::leaf(const Point& stem, float angle, float size) {
    const float half = dice_.between(5.4f, 7.4f) * size, gap = half + 0.8f;
    add({stem.x + std::cos(angle) * gap, stem.y + std::sin(angle) * gap}, angle, half, half * dice_.between(0.46f, 0.60f));
}

// Half as long and half as wide as given. Red is for whoever hangs it somewhere, blue says how soft its edge is.
void BoughGrower::add(const Point& middle, float angle, float length, float wide) {
    const float x = std::cos(angle), y = std::sin(angle);
    const uint32_t colour = 0xff00ffffu | static_cast<uint32_t>(std::lround(255 * std::min(habit_.edge / wide, kSoftest))) << 16;
    constexpr float kCorners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (const auto& [u, v] : kCorners) {
        corners_.push_back({middle.x + x * u * length - y * v * wide, middle.y + y * u * length + x * v * wide, 0, colour, u, v});
    }
}

}  // namespace beyond
