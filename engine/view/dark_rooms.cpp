#include "view/dark_rooms.h"

#include <algorithm>

namespace beyond {

Colour in_a_dark_room(const Colour& ambient) {
    constexpr float kLifted = 1.35f, kOwn = 0.45f;
    const float grey = 0.30f * ambient.red + 0.59f * ambient.green + 0.11f * ambient.blue;
    return ambient * (kLifted * kOwn / std::max(grey, 0.01f)) + Colour{1, 1, 1} * (kLifted * (1 - kOwn));
}

InTheDark in_the_dark(float open, float bright) {
    const float dark = 0.92f * (1 - open), part = std::clamp(bright / 0.36f, 0.0f, 1.0f), near = part * part * (3 - 2 * part);
    const float lamps = (0.70f + 0.50f * bright) * near / std::max(bright, 0.02f);
    return {1 - 0.72f * dark * near, 1 + (lamps - 1) * dark};
}

Colour limited(const Colour& light, float exposure) {
    const float most = std::max({light.red, light.green, light.blue});
    return light * (exposure / (1 + 0.72f * std::max(most - 1, 0.0f)));
}

}  // namespace beyond
