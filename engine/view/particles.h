// Small things that fly through a room for a moment: sparks, splinters, drops, puffs of smoke. They are only there to be looked at, and
// the game knows nothing of them. Their random numbers are their own, so that nothing of the game's depends on them.
//
// Plain data in and out, so it can be tested by itself. particle_drawing.h draws them.
#pragma once

#include <cstdint>
#include <vector>

#include "view/chance.h"
#include "view/mood.h"

namespace beyond {

struct Particle {
    enum Shape : uint8_t {
        kSquare,  // of one colour
        kPiece,   // cut out of a picture
        kStone,   // with edges
        kPuff,    // smoke or dust: a few balls, in the game's pixels
        kFire,    // the same, burning
        kFlame,   // a tongue of fire that stands on its place
        kBlaze,   // a whole fire, or a column of it
        kLight,   // soft
        kGlint,   // a star with four points
        kStreak,  // from where it was to where it is
        kLeaf,    // or a twig, which both turn over in the wind
        kRing,    // opens on the floor
        kPool,    // soft light on the floor
        kShapes,
    };
    // In which part of the picture it is drawn. What is in front of what is decided by `row`, or else by its place.
    struct Depth {
        uint8_t level = 2;     // ThingLevel
        bool low = false;      // the floor below it is the lower one
        bool tall = false;     // and the only one of its room
        float row = 0;         // more than its own: it is in front of what stands there
    };

    Shape shape = kSquare;
    Depth depth;
    enum Light : uint8_t {
        kLit,     // takes the light of the room
        kBurns,   // has its own colour everywhere
        kShines,  // and covers nothing
    };
    Light light = kLit;
    uint8_t seed = 0;          // tells it from others of its shape
    float x = 0, y = 0, z = 0; // in the room, z over the upper floor
    float across = 0, down = 0, up = 0;  // how far it goes in a step
    float weight = 0;          // so much `up` loses in every step,
    float drag = 0;            // and all three this part of them
    float wind = 0;            // how much of the wind it goes with
    float bounce = -1;         // the part of its speed that it keeps on the floor and at walls. 0: it stays where it falls. Below 0 it
                               // does not notice them
    int age = 0;               // in steps. Below 0 it is not there yet
    int life = 30;
    float size = 0.5f;         // half as wide as it is, in the game's pixels
    float grows = 0;           // in a step
    float turn = 0, spin = 0;  // in radians, and in a step
    float flips = 0;           // the same for turning over, like a leaf that falls
    float sways = 0;           // so far it swings to one side and back in a step
    float opens = 0;           // so many steps until all of it is there
    float fades = 0.4f;        // the part of its life in which it goes away again
    float blinks = 0;          // how much of it comes and goes
    float torn = 0;            // for a column of fire: how much of it has left the floor. 0 is no column
    Colour colour, last;       // at the beginning and at the end
    float cools = 1;           // the part of its life after which it has the last one
    float strength = 1;        // how much of what is behind it is covered, or how bright it is
    float shades = 0;          // how dark its shadow is on the floor below
    float under = 0;           // the height of that floor
    bool rests = false;        // it lies there now
    struct Cut {               // for kPiece: where it is in the texture, and how much higher than wide
        int texture = 0;
        float u = 0, v = 0, wide = 0, high = 0;
        float tall = 1;
        bool thick = true;     // a splinter, and not a leaf
    } cut;

    float part() const { return static_cast<float>(age) / static_cast<float>(life); }  // of its life
    float there() const;       // how much of it is there now, from 0 to 1
    Colour tint() const;       // its present colour
};

class Particles {
public:
    explicit Particles(int most = 400) : most_(most) {}
    void allow(int most) { most_ = most; }  // so many at a time
    void clear() { all_.clear(); }
    // Everything there now is gone after so many steps.
    void fade(int steps);

    // One more. With too many already, those that would stay longest without mattering are not made at all: `matters` is from 0 to 1.
    void add(const Particle& particle, float matters = 1);

    // What they fall on: gives the height of what is solid at a place, seen from the floor that they belong to.
    struct Ground {
        float (*height)(const void* self, float x, float y, bool& low) = nullptr;
        const void* self = nullptr;
    };
    // How much wind there is in the room, and the time of its gusts (wind.h).
    struct Air {
        float wind = 0, time = 0;
    };
    void step(const Ground& ground, const Air& air);

    const std::vector<Particle>& all() const { return all_; }

    // --- Chance ------------------------------------------------------------------------------------------------------
    float chance() { return dice_.roll(); }  // from 0 to 1
    float between(float least, float most) { return dice_.between(least, most); }
    float around(float middle, float far) { return dice_.around(middle, far); }

private:
    static bool move(Particle& particle, const Ground& ground, const Air& air);
    static void slide(Particle& particle, const Ground& ground, float x, float y);

    int most_;
    std::vector<Particle> all_;
    Dice dice_;
};

}  // namespace beyond
