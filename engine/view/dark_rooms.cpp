#include "view/dark_rooms.h"

#include <algorithm>

namespace beyond {

Colour in_a_dark_room(const Colour& ambient) {
    constexpr float kLifted = 1.35f, kOwn = 0.45f;
    const float grey = 0.30f * ambient.red + 0.59f * ambient.green + 0.11f * ambient.blue;
    return ambient * (kLifted * kOwn / std::max(grey, 0.01f)) + Colour{1, 1, 1} * (kLifted * (1 - kOwn));
}

InTheDark in_the_dark(float open, float bright, float golden) {
    const auto rise = [](float from, float to, float at) {
        const float part = std::clamp((at - from) / (to - from), 0.0f, 1.0f);
        return part * part * (3 - 2 * part);
    };
    const float dark = 0.92f * (1 - open), near = rise(0, 0.36f, bright), lamps = (0.70f + 0.50f * bright) * near / std::max(bright, 0.02f);
    return {1 - 0.72f * dark * near, 1 + (lamps - 1) * dark, (0.58f + 0.32f * dark) * (1 - 0.65f * golden) * (1 - rise(0.6f, 2.7f, bright * (2 - dark)))};
}

Colour InTheDark::of_lamps(const Colour& light) const {
    const float grey = 0.30f * light.red + 0.59f * light.green + 0.11f * light.blue;
    return (light * (1 - white) + Colour{grey, grey, grey} * white) * lamps;
}

Colour limited(const Colour& light, float exposure) {
    const float most = std::max({light.red, light.green, light.blue});
    return light * (exposure / (1 + 0.72f * std::max(most - 1, 0.0f)));
}

}  // namespace beyond
