// What a turning point of the game does to the picture: numbers for the light of the rooms, for the lens and for the camera, and light
// that only this moment has. Staging fills it before every picture (staging.h).
//
// Plain data, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <vector>

#include "view/lamps.h"
#include "view/mood.h"

namespace beyond {

inline float softly(float part) { return part * part * (3 - 2 * part); }
// How far a number is on its way from one to another, from 0 to 1.
inline float part_of(float value, float from, float to) { return std::clamp((value - from) / (to - from), 0.0f, 1.0f); }

// Goes evenly from 0 to 1 and back, and begins and ends softly.
struct Ease {
    float part = 0;
    void go(bool there, float in, float out) { part = std::clamp(part + (there ? 1 / in : -1 / out), 0.0f, 1.0f); }  // in so many pictures
    float soft() const { return softly(part); }
};

inline float mix(float from, float to, float part) { return from + (to - from) * part; }
inline Colour mix(const Colour& from, const Colour& to, float part) {
    return {mix(from.red, to.red, part), mix(from.green, to.green, part), mix(from.blue, to.blue, part)};
}
inline Colour both(const Colour& a, const Colour& b) { return {a.red * b.red, a.green * b.green, a.blue * b.blue}; }

struct Place {
    float x = 0, y = 0, z = 0;  // in the room, z over the upper floor
};

// Around a place everything stays as it is. Further away the finished picture is darker, softer and greyer.
struct Spotlight {
    Place at;
    float reach = 400;           // to where the light ends, in pixels of the game to both sides
    float high = 0.8f;           // how high it is for its width
    float edge = 0.65f;          // the part of its reach in which it fades
    float inside = 1;            // what the colours are multiplied with in the light,
    Colour outside{1, 1, 1};     // and outside of it
    float blur = 0, grey = 0;    // from 0 to 1
    float warm = 0;              // how much longer red stays than blue where it fades
};
Spotlight mix(const Spotlight& from, const Spotlight& to, float part);

// Light that swallows the picture from a place on. At 1 nothing else is to be seen.
struct Veil {
    Colour colour{1, 1, 1};
    float much = 0;
    float from = 1000, to = 2000;  // it gets less between these two distances
};

// Light in the air or on the floor, which is only added.
struct Glow {
    enum Shape {
        // On the floor
        kPool,    // round
        kRing,    // the same with nothing in its middle
        kCarpet,  // falls through an opening and gets wider and weaker: how much brighter it makes the floor
        // Upright
        kShaft,   // falls from above and gets wider
        kRise,    // comes up from an opening
        kRays,    // to all sides, turning slowly
        kSpark,   // a small light that hangs in the air
        kInside,  // the floor behind a hole in a wall
    };
    Shape shape = kPool;
    Place at;                    // its foot or its middle
    float wide = 16, high = 40;  // half its width, and how far a ring is empty (from 0 to 1), how high a shaft, a rise or a hole is, or how
                                 // far a carpet reaches to the south. Below 0: to the north
    Colour colour;
    int on = -1;                 // the object right over whose picture it is drawn. -1: over everything
    int light = -1;              // the lamp that is the same light, by its name: whoever stands in it throws his shadow over a carpet, too
};

struct Stage {
    // --- The rooms ---------------------------------------------------------------------------------------------------
    float back = 0;              // how far they step back into the dark, 1 as far as behind something found
    Colour light{1, 1, 1};       // what their own light is multiplied with,
    float lamps = 1;             // and that of the game's lamps
    struct Light {
        int name;                // the same in every picture, from 0 on
        Lamp lamp;
    };
    // Which shadows there are in such a light. In that of a hole in a wall the wall itself has none.
    enum Shades { kNoShades, kAllShades, kShadesOfThings };
    std::vector<Light> lights;
    std::vector<Glow> glows;
    float castle = 0;            // how large the castle behind the forest is, which water on the ground shows (far_castle.h). 0: it is not there
    // --- The finished picture ----------------------------------------------------------------------------------------
    Colour tint{1, 1, 1};        // all of it is multiplied with this,
    float saturation = 1;        // its colours are so strong,
    float corners = 0;           // and its corners so much darker
    Spotlight spot;
    float turn = 0;              // how far it is twisted around the place of the spotlight
    Veil veil;                   // around the same place
    // --- The camera --------------------------------------------------------------------------------------------------
    float near = 1;              // everything is so much larger around that place, 1 and more

    void clear();
    void step_back(float part) { back = std::max(back, part); }
    // Of several the one that takes more light away counts.
    void show(const Spotlight& spotlight);
    // Nothing comes of a light that is too weak to be seen.
    void add(int name, const Place& at, float over, float reach, const Colour& colour, float halo = 0, Shades shades = kNoShades);
    // Whether the lens has more to do than in every other picture.
    bool is_plain() const;
};

}  // namespace beyond
