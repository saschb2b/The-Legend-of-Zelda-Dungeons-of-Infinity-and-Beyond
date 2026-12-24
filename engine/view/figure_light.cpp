#include "view/figure_light.h"

#include <algorithm>
#include <cmath>

#include "view/lighting.h"

namespace beyond {

namespace {

float highest(const Colour& colour) { return std::max({colour.red, colour.green, colour.blue}); }
float sum(const Colour& colour) { return colour.red + colour.green + colour.blue; }

// Too much of one colour would hide a figure's own ones.
Colour soften(const Colour& colour, float least) {
    const float low = highest(colour) * least;
    return {std::max(colour.red, low), std::max(colour.green, low), std::max(colour.blue, low)};
}

}  // namespace

FigureLight::Way way_on_card(const TiltedCamera& camera, float x, float y, float z) {
    const float cosine = static_cast<float>(camera.cosine()), sine = static_cast<float>(camera.sine());
    return {x, y * cosine - z * sine, y * sine + z * cosine};
}

FigureLight light_on(const Lighting& lighting, const TiltedCamera& camera, double x, double y, double z, float shade) {
    constexpr float kBody = 8;  // so high above its feet
    const Mood& mood = lighting.room_at(x, y).mood;
    constexpr float kFromAside = 0.6f;
    const float least = 0.05f + 0.20f * mood.night;
    FigureLight light;
    light.around = mood.ambient * (1 - 0.25f * shade) + Colour{least, least, least};
    light.key = mood.key * ((1 - 0.75f * shade) * lighting.moonlight(x, y));
    float best = 0;
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = lighting.lamps().at(i);
        const Lamp::Arrival arrival = lamp.arrive(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z) + kBody);
        if (arrival.part <= 0) continue;
        const float up = lamp.z - static_cast<float>(z) - kBody, far = std::max(std::hypot(arrival.across, arrival.down, up), 1.0f);
        const Colour arrives = lamp.colour * arrival.part;
        const bool strongest = sum(arrives) > best;
        light.around = light.around + (strongest ? light.lamp : arrives) * kFromAside;
        if (!strongest) continue;
        light.lamp = arrives;
        light.lamp_way = way_on_card(camera, arrival.across / far, arrival.down / far, up / far);
        best = sum(arrives);
    }
    light.around = soften(light.around, 0.85f);
    // Too much light at one place would only turn everything white.
    const float most = highest(light.around + light.key * 0.8f + light.lamp * 0.8f), scale = mood.exposure / (1 + 0.72f * std::max(most - 1, 0.0f));
    light.around = light.around * scale;
    light.key = light.key * scale;
    light.lamp = light.lamp * scale;
    return light;
}

}  // namespace beyond
