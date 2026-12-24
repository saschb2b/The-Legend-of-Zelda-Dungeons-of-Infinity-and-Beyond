#include "view/atlas.h"

#include <cmath>

namespace beyond {

void Atlas::look_at(double camera_x, double camera_y) {
    x = static_cast<float>(std::floor(camera_x) - kLeft);
    y = static_cast<float>(std::floor(camera_y) - kTop);
    above = {x, y, x + kWidth, y + kHeight};
}

}  // namespace beyond
