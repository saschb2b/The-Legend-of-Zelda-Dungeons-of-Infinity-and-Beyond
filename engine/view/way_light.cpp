#include "view/way_light.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"

namespace beyond {

void WayLight::add(const Door& door, const Level::Room& place) {
    constexpr float kBeside = 1.5f * kTile, kShortest = 2 * kTile;  // the walls of it, and what is too short to get dark in
    const bool beside = door.across != 0;
    const float begin = static_cast<float>(beside ? door.y : door.x) - kBeside, end = begin + Door::kWide + 2 * kBeside;
    const float from = half > 0 ? std::min(begin, middle - half) : begin, to = half > 0 ? std::max(end, middle + half) : end;
    across = door.across;
    down = door.down;
    border = static_cast<float>(across > 0 ? place.right() : across < 0 ? -place.x : down > 0 ? place.bottom() : -place.y);
    const float outside = static_cast<float>(across > 0 ? door.x + Door::kDeep : across < 0 ? -door.x : down > 0 ? door.y + Door::kDeep : -door.y);
    const float goes = std::max(border - outside, kShortest);
    length = half > 0 ? std::min(length, goes) : goes;
    middle = (from + to) / 2;
    half = (to - from) / 2;
}

void WayLight::light_up(float own, float other, float passed) {
    constexpr float kGoes = 0.15f, kComes = 0.07f;  // in a step
    const float left = own > 0 ? std::min(other / own, 1.0f) : 1;
    light += std::clamp(left - light, -kGoes * passed, kComes * passed);
}

float WayLight::at(double x, double y) const {
    const float beside = static_cast<float>(across != 0 ? y : x), out = static_cast<float>(x * across + y * down);
    if (std::fabs(beside - middle) >= half) return 1;
    return light + (1 - light) * std::clamp((border - out) / length, 0.0f, 1.0f);
}

}  // namespace beyond
