// The one wind that moves everything: what grows, rain, leaves in the air, mist and the surface of water. It blows from the east. Gusts of
// two to four seconds travel with it and cross the picture in about one and a half. They come quickly and go slowly, with lulls between
// them, and now and then there is a strong one.
// Everything asks for the wind at its own place, so that one sees a gust come, pass and go.
//
// The shaders work out the same (kGusts in shaders.h): whoever changes one changes the other.
#pragma once

namespace beyond {

struct Wind {
    static constexpr float kAcross = -0.96f, kDown = 0.28f;  // its direction in the room, 1 long
    static constexpr float kPace = 2.8f;                     // how far a gust gets in a step

    // How strong it is at a place, from 0 in a lull to 1 in the strongest gusts. Times the wind of a room's mood that is what moves.
    // `time` counts the pictures as in the shaders.
    static float gust(float x, float y, float time);
    // All gusts there from the first step to this one, so that something can turn as fast as they blow.
    static double gusts(float x, float y, double time);
    // How hard it rains there, up to 1. Rain comes with the gusts, and in curtains that follow each other.
    static float downpour(float x, float y, float time);
};

}  // namespace beyond
