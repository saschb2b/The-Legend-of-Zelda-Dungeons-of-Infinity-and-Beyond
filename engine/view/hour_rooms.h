// The hours of the village (hours.h) behind its windows: what falls into a house, what one sees in the glass, and how its own lamps take over.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/hours.h"

namespace beyond {

// How the sun comes into a house. In the morning it stands in the east, so its light falls through other windows (in_the_morning) and to the left. Around ten it is
// behind the wall in the south that nobody ever sees, and none gets in: then one set of windows takes the place of the other.
struct SunInside {
    bool east = false;
    float stands = 1;            // how far it stands behind its windows by now, from 0 to 1,
    float much = 1;              // and how much of its light gets in, beside noon
    float across = 1, down = 1;  // so many times as far that falls to the side and to the front
};
SunInside sun_inside(const Hour& hour);

// What the light of a house is then, if it looks like this at noon and like that when it is dark outside. At night nothing falls in.
Mood mood_inside(const Mood& noon, const Mood& evening, const Hour& hour);
// How much light the open door lets in, beside that of noon, and what a window lets in where the sun is not.
Colour daylight_at(const Hour& hour);

// The sky in a window, at its foot and at its top: where the light comes from, and in the other walls.
struct Glass {
    Colour low, high, low_aside, high_aside;
};
Glass glass_at(const Glass& noon, const Hour& hour);

}  // namespace beyond
