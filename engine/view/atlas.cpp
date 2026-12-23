#include "view/atlas.h"

#include <algorithm>
#include <cmath>

namespace beyond {

void Atlas::look_at(double camera_x, double camera_y) {
    x = static_cast<float>(std::floor(camera_x) - kLeft);
    y = static_cast<float>(std::floor(camera_y) - kTop);
}

Atlas::Mapping Atlas::mapping(Place place) const {
    const float across = 1.0f / (kColumns * kWidth), down = 1.0f / (kRows * kHeight);
    const float left = static_cast<float>(place % kColumns * kWidth), top = static_cast<float>(place / kColumns * kHeight);
    return {{(left - x) * across, (top - y) * down, across, down}};
}

Atlas::Edges Atlas::edges(double left, double top, double right, double bottom, Place place) const {
    const float from_x = std::max(static_cast<float>(left), x), from_y = std::max(static_cast<float>(top), y);
    const float width = std::max(std::min(static_cast<float>(right), x + kWidth) - from_x, 1.0f);
    const float height = std::max(std::min(static_cast<float>(bottom), y + kHeight) - from_y, 1.0f);
    const Mapping map = mapping(place);
    return {{from_x, from_y, width, height},
            {map.numbers[0] + from_x * map.numbers[2], map.numbers[1] + from_y * map.numbers[3], map.numbers[2], map.numbers[3]}};
}

}  // namespace beyond
