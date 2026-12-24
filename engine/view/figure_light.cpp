#include "view/figure_light.h"

#include <algorithm>
#include <cmath>

#include "view/dark_rooms.h"
#include "view/lighting.h"

namespace beyond {

namespace {

float highest(const Colour& colour) { return std::max({colour.red, colour.green, colour.blue}); }
float sum(const Colour& colour) { return colour.red + colour.green + colour.blue; }
float grey_of(const Colour& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; }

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
    const Lighting::Room& room = lighting.room_at(x, y);
    const Mood& mood = room.mood;
    constexpr float kFromAside = 0.6f;
    const float least = 0.05f + 0.20f * mood.night;
    FigureLight light;
    light.key = mood.key * ((1 - 0.75f * shade) * lighting.moonlight(x, y));
    float best = 0;
    Colour all;
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = lighting.lamps().at(i);
        const Lamp::Arrival arrival = lamp.arrive(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z) + kBody);
        if (arrival.part <= 0) continue;
        const float up = lamp.z - static_cast<float>(z) - kBody, far = std::max(std::hypot(arrival.across, arrival.down, up), 1.0f);
        const Colour arrives = lamp.colour * arrival.part;
        all = all + arrives;
        const bool strongest = sum(arrives) > best;
        light.around = light.around + (strongest ? light.lamp : arrives) * kFromAside;
        if (!strongest) continue;
        light.lamp = arrives;
        light.lamp_way = way_on_card(camera, arrival.across / far, arrival.down / far, up / far);
        best = sum(arrives);
    }
    const InTheDark dark = in_the_dark(room.open, grey_of(all));
    light.lamp = dark.of_lamps(light.lamp);
    light.around = dark.of_lamps(light.around) + mood.ambient * ((1 - 0.25f * shade) * dark.air) + Colour{least, least, least};
    light.around = soften(light.around, 0.85f);
    // Too much light at one place would only turn everything white. But who turns his dark side to the eye, or stands in a dim place, is as light
    // as in the flat view all the same.
    const float (&from)[3] = lighting.sun().from;
    const float front = grey_of(light.around) + grey_of(light.key) * std::max(way_on_card(camera, from[0], from[1], from[2]).ahead, 0.0f) +
        grey_of(light.lamp) * (std::max(light.lamp_way.ahead + 0.25f, 0.0f) * 0.64f + 0.2f);
    const auto limit = [&](const Colour& whole) {
        constexpr float kEnough = 1.25f, kMost = 1.35f;
        const float most = mood.exposure / (1 + 0.72f * std::max(highest(whole) - 1, 0.0f));
        return most * std::clamp(kEnough / std::max(front * most, 0.01f), 1.0f, kMost);
    };
    light.limit = limit(light.around * 0.92f + (light.key + light.lamp) * 0.35f);
    const float scale = limit(light.around + light.key * 0.8f + light.lamp * 0.8f);
    light.around = light.around * scale;
    light.key = light.key * scale;
    light.lamp = light.lamp * scale;
    return light;
}

}  // namespace beyond
