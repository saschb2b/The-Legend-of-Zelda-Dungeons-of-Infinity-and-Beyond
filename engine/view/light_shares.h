// Whose the light at a place is. Light adds up: a shadow is where one of all lights is missing, so it takes what this one gives there and no more. In the light of a window a torch far away
// gives hardly any of it, and nobody sees its shadow. Right before that torch it gives most, and there is one, up to where the light of the window begins.
//
// Only what an eye can tell counts as a shadow. Gregory Ward, "Adaptive Shadow Testing for Ray Tracing" (1991): what stimulates it is contrast, so a light that adds little needs none.
//
// A bright floor throws its light on all that is around it, so the day has its part there as well. Far from the light of any window, and in a room without one, a flame has its shadow as
// if there were no day. So it has where all light was settled by eye (RoomModel::is_settled).
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include "view/mood.h"
#include "view/sunlight.h"

namespace beyond {

// So many times as much as it shows on a floor counts the light of a window beside that of a fire (kShining has it as well). The day is hundreds of times as bright as one, and no picture
// has room for that.
constexpr float kDaylight = 5;

// Where the light of one window lies on a level floor: its middle, from a way on that floor to one across the window and to one down it, and half its size there.
struct SunPicture {
    float x = 0, y = 0, turn[4] = {}, half = 0, tall = 0;
    float part = 0;  // of its light that gets so far. 0: none falls on this floor
    float size() const;
    float outside(float at_x, float at_y) const;  // so far beside it lies this place. Below 0: in it
};
SunPicture picture_of(const Sunlight& light, int window, float floor);

// All of them on one floor of a room. The lighter qualities ask this for the end of a shadow, and the shaders of the others know the windows themselves (kInPicture).
struct SunOnFloor {
    SunPicture pictures[Sunlight::kMost];
    float light[Sunlight::kMost] = {};  // how bright each is there
    int count = 0;
    float thrown = 0;                   // thrown_around
    void add(const Sunlight& sunlight, const Colour& sun, float floor);
    // The soft light of a room comes from no side, because its walls and its floor have thrown it back. Around the light of a window it is the day's, and close to a fire that of the
    // fire. This is the part of the fires at a place where so much of their own light gets to: 1 far from any window.
    float by_fires(float x, float y, float flames) const;
};
// So much of that light such a floor throws back on all around it: 1 beside a high window of floor 1, and little beside a small or a pale one, or where only a lamp stands behind a grating.
float thrown_around(const Sunlight& light, const Colour& sun);

// Somebody who stands in that light himself is as bright as it is, and throws it on all around him. Next to that a lamp far away gives nothing that anyone would miss, so there is no
// shadow of him behind it. Right before a flame there still is one. So much of it is left, if that lamp gives this `share` of the light there is without the window, so much of him is
// in the light of that, and it is so bright.
float left_by_day(float share, float light, float part, float day);

// Where the day has all of the soft light, somebody has to keep so much of all light away before anyone sees his shadow, and so much until all of it is to be seen (is_plain in shaders.h).
constexpr float kFaintShare = 0.06f, kPlainShare = 0.14f;

}  // namespace beyond
