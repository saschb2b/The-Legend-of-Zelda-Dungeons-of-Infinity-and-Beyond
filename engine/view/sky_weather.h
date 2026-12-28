// What an observer outside can see. Hour already includes the showers of this adventure.
// All distances in the moving sky are in turns, all directions are in the axes of the village.
#pragma once

#include "view/hours.h"
#include "view/season.h"

namespace beyond {

struct SkyWeather {
    enum Kind { kFair, kStreets, kFlakes, kFeathers, kAnvil, kRolls, kVeil, kMist };
    Kind kind;
    struct Light {
        float x, y, up, strength;
    };
    Light sun, moon;
    Colour low, high, shade, white;
    float day, twilight, evening, stars;
    float cover, rain, clearing, snow, storm;
    float clouds, heaps, towers, flakes, feathers, anvil, veil, mist;
    float near_turn, far_turn, wisps, age;
};

SkyWeather sky_weather(const Hour& hour, Season season, bool forest, float time);

}  // namespace beyond
