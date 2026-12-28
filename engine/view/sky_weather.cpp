#include "view/sky_weather.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/lighting.h"
#include "view/stage.h"
#include "view/wind.h"

namespace beyond {

namespace {

// Match the bearing of the light on the houses. Compress its elevation to fit the narrow strip above the hills.
SkyWeather::Light position(const Hour::Orb& orb, bool winter, float strength) {
    static const Hour kNoon[] = {hour_at(12), hour_at(12, 0, true)};
    const float* const from = (winter ? Lighting::kLowWinter : Lighting::kLowEvening).from;
    const auto side = [&](int i) { return orb.way[i] / kNoon[winter].sun.way[i] * from[i]; };
    const float up = std::max(-0.6f, 0.26f * (1 - std::exp(-orb.way[2] / 0.26f)));
    const float flat = std::sqrt(1 - up * up) / std::max(std::hypot(side(0), side(1)), 0.00001f);
    return {side(0) * flat, side(1) * flat, up, strength};
}

// A day's prevailing weather, independent of how often the sky is drawn. The old one lingers until one o'clock.
SkyWeather::Kind kind_of(const Hour& hour, int before) {
    const int run = static_cast<int>(std::fmod(hour.adventure, 1000000000));
    const int date = static_cast<int>(std::fmod(hour.date, 1000000000)) - before;
    return static_cast<SkyWeather::Kind>(static_cast<int>(chance(run, date, 97) * 8));
}

void formation(SkyWeather& sky, const Hour& hour, Season season) {
    struct Field {
        float heaps, towers, flakes, feathers, anvil, veil, mist;
    };
    constexpr Field days[] = {
        {0.53f, 0.89f, 0,     0,     0, 0.04f, 0},  // open blue
        {1.00f, 1.07f, 0,     0,     0, 0.05f, 0},  // streets of cumulus
        {0.41f, 0.49f, 1.00f, 0,     0, 0.09f, 0},  // banks of flakes
        {0.26f, 0.51f, 0,     1.00f, 0, 0.09f, 0},  // cirrus
        {0.32f, 0.29f, 0,     0,     1, 0.10f, 0},  // one distant thunderhead
        {0.92f, 0.49f, 0.70f, 0,     0, 0.16f, 0},  // broken rolls
        {0.26f, 0.42f, 0,     0.38f, 0, 0.67f, 0},  // thin ice
        {0.62f, 0.71f, 0,     0,     0, 0.12f, 1}   // lifting mist
    };
    sky.kind = kind_of(hour, 0);
    const Field& was = days[kind_of(hour, 1)];
    const Field& now = days[sky.kind];
    const auto at = [&](float Field::*value) { return mix(was.*value, now.*value, softly(part_of(hour.clock, 0, 1))); };
    const auto since = [&](float a, float b) { return softly(part_of(hour.clock, a, b)); };
    const float dawn = since(3, 5) * (1 - since(6, 9));
    const float rising = since(7, 11) * (1 - since(15, 19));
    // Give the whole night one draw, including the hours after midnight. Showers still bring their own clouds.
    const int run = static_cast<int>(std::fmod(hour.adventure, 1000000000));
    const int night = static_cast<int>(std::fmod(hour.date + (hour.clock >= 12 ? 1 : 0), 1000000000));
    const float awake = since(3.75f, 5.5f) * (1 - since(19.25f, 21));
    sky.clouds = chance(run, night, 100) < 0.25 ? 1 : std::max(awake, sky.cover);
    const float summer = season.is(Season::kSummer) ? 1 : 0;
    sky.heaps = at(&Field::heaps) * (0.68f + 0.32f * rising - 0.25f * dawn) + 0.20f * sky.cover;
    sky.towers = at(&Field::towers) * (0.37f + rising * (0.63f + 0.13f * summer) - 0.13f * dawn) + 0.24f * sky.cover;
    sky.flakes = at(&Field::flakes) * sky.clouds;
    sky.feathers = std::min(1.0f, at(&Field::feathers) + (season.is(Season::kAutumn) ? 0.28f : 0) + 0.38f * sky.cover) * sky.clouds;
    sky.anvil = at(&Field::anvil) * rising;
    sky.veil = (at(&Field::veil) + 0.08f * summer) * sky.clouds;
    sky.mist = dawn * 0.40f + at(&Field::mist) * (0.30f + 0.66f * (1 - since(7, 11))) * awake;
}

}  // namespace

SkyWeather sky_weather(const Hour& hour, Season season, bool forest, float time) {
    SkyWeather sky{};
    const float height = hour.sun.way[2];
    const auto rises = [height](float low, float high) { return softly(part_of(height, low, high)); };
    sky.day = rises(-0.22f, 0.32f);
    sky.twilight = rises(-0.30f, -0.035f) * (1 - rises(0.10f, 0.48f));
    sky.evening = sky.twilight * (hour.clock > 12 ? 1 : 0);
    sky.sun = position(hour.sun, hour.winter, rises(-0.045f, 0.03f));
    sky.moon = position(hour.moon, hour.winter, hour.moon.much);
    sky.stars = std::max(hour.stars, 0.23f * (1 - rises(-0.13f, 0.045f)));
    sky.storm = forest ? 1 : 0;
    sky.snow = hour.winter ? 1 : 0;
    sky.cover = forest ? 1 : part_of(hour.clouds, 0.30f, 1);
    sky.rain = forest ? 1 : hour.rain;
    sky.clearing = hour.wet * (1 - sky.rain) * softly(part_of(sky.cover, 0, 0.20f));
    formation(sky, hour, season);

    // The clock wraps after 100000 steps. Whole turns keep the wind continuous there, even at a change of weather.
    const double passed = time;
    const double gusts = Wind::gusts(0, 0, passed) - Wind::gusts(0, 0, 0);
    const double all = Wind::gusts(0, 0, 100000) - Wind::gusts(0, 0, 0);
    const float drift = static_cast<float>(0.62 * passed / 100000 + 0.38 * gusts / all);
    // One generation lasts about a minute and a half. Both clocks count, so even a day seen in seconds has its course.
    const float hours = hour.clock / 24;
    const int run = static_cast<int>(std::fmod(hour.adventure, 1000000000));
    const float first = static_cast<float>(chance(run, 0, 98) * 16);
    sky.age = first + time * 0.00016f + (hours + static_cast<float>(std::fmod(hour.date, 4))) * 4;
    sky.near_turn = drift * (forest ? 7 : 2) + hours;
    sky.far_turn = drift * (forest ? 3 : 1) + hours - 0.060f * std::sin(hours * 6.2831853f);
    sky.wisps = drift * (forest ? 16 : 4) + hours;

    const Colour blue = hour.winter ? Colour{0.24f, 0.46f, 0.79f} : Colour{0.15f, 0.40f, 0.86f};
    sky.high = mix(Colour{0.022f, 0.043f, 0.137f}, blue, sky.day);
    sky.low = mix(Colour{0.125f, 0.18f, 0.39f}, {0.82f, 0.91f, 1}, sky.day);
    sky.high = mix(sky.high, {0.16f, 0.18f, 0.44f}, 0.70f * sky.twilight);
    sky.low = mix(sky.low, {0.78f, 0.54f, 0.62f}, 0.68f * sky.twilight);
    sky.white = mix(Colour{0.17f, 0.23f, 0.37f}, {1, 0.987f, 0.94f}, sky.day);
    sky.shade = mix(Colour{0.048f, 0.069f, 0.15f}, {0.54f, 0.65f, 0.82f}, sky.day);
    sky.shade = mix(sky.shade, {0.41f, 0.31f, 0.48f}, sky.twilight * 0.60f);
    return sky;
}

}  // namespace beyond
