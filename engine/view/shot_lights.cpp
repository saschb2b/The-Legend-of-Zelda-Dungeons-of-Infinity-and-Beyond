#include "view/shot_lights.h"

#include <algorithm>

namespace beyond {

void ShotLights::carry(int name, const Lamp& lamp, float dark) {
    const auto held = std::find_if(all_.begin(), all_.end(), [&](const Light& one) { return one.name == name; });
    Light& light = held != all_.end() ? *held : all_.emplace_back();
    light.name = name;
    light.lamp = lamp;
    light.dark = dark;
    light.said = true;
}

void ShotLights::step(int passed) {
    constexpr float kGrows = 4, kGoes = 10, kMost = 1.5f;  // steps, and how many of them a room has
    float sum = 0;
    for (Light& one : all_) {
        one.flies = one.said;
        one.said = false;
        one.there = std::clamp(one.there + static_cast<float>(passed) / (one.flies ? kGrows : -kGoes), 0.0f, 1.0f);
        sum += one.there;
    }
    all_.erase(std::remove_if(all_.begin(), all_.end(), [](const Light& one) { return !one.flies && one.there <= 0; }), all_.end());
    share_ = sum > kMost ? kMost / sum : 1;
}

Lamp ShotLights::in(const Light& light, float open) const {
    constexpr float kStrong = 3, kFar = 1.8f;  // in a lit room
    Lamp lamp = light.lamp;
    lamp.reach *= 1 + (kFar - 1) * open;
    lamp.colour = lamp.colour * ((light.flies ? light.dark * (1 - open) : 0) + kStrong * open * light.there * share_);
    return lamp;
}

}  // namespace beyond
