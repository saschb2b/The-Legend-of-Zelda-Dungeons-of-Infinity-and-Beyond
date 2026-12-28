// Small things that fly through a room for a moment: sparks, splinters, drops, puffs of smoke. They are only there to be looked at, and
// the game knows nothing of them. Their random numbers are their own, so that nothing of the game's depends on them.
//
// Plain data in and out, so it can be tested by itself. particle_drawing.h draws them.
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "view/chance.h"
#include "view/mood.h"

namespace beyond {

struct Particle {
    enum Shape : uint8_t {
        kGrain,   // small and round, or a small light if it shines
        kShard,   // of a pot, or a long splinter, which both turn over
        kStone,   // with edges
        kPuff,    // smoke or dust: a few balls
        kFire,    // the same, burning
        kFlame,   // a tongue of fire that stands on its place
        kBlaze,   // a whole fire, or a column of it
        kIce,     // crystals that stand on their place
        kSoftLight,
        kGlint,   // a light in something polished, or a flash like that: four fine rays run out of a white core (gleam.h)
        kStreak,  // from where it was to where it is
        kLeaf,    // or a twig, which both turn over in the wind
        // The signs by which one knows an effect in the game (sign_shaders.h)
        kStar,    // four points: a cross, or as plump as a clover
        kOrb,     // a ball of light, or a clear one like a bubble
        kBurst,   // a ball with teeth, or with four long flares
        kBolt,    // a small one that flies with its tip first
        kHoop,    // it opens, and gets thinner
        kSkull,   // on crossed bones: the end of an enemy
        kRing,    // opens on the floor
        kPool,    // soft light on the floor
        kSoot,    // of a fire that was there
        kShapes,
    };
    // In which part of the picture it is drawn. What is in front of what is decided by `row`, or else by its place.
    struct Depth {
        uint8_t level = 2;     // ThingLevel
        bool low = false;      // the floor below it is the lower one
        bool tall = false;     // and the only one of its room
        float row = 0;         // more than its own: it is in front of what stands there
        // Where it is when it lies on the floor. What blows up may be above all things, but its soot is not.
        uint8_t on_floor() const { return low ? 0 : 2; }
    };

    Shape shape = kGrain;
    Depth depth;
    enum Light : uint8_t {
        kLit,     // takes the light of the room
        kBurns,   // has its own colour everywhere
        kShines,  // and covers nothing
    };
    Light light = kLit;
    static constexpr uint8_t kWave = 63, kBlock = 48, kGlazed = 32, kSplinter = 40, kUpright = 32;
    static uint8_t turned(float turn);  // the seed of a glint that is turned by so many radians, 0.37 at most
    uint8_t seed = 0;          // tells it from others of its shape. For a ring kWave: on water. For a stone kBlock or more: with few sides.
                               // For a shard kGlazed or more: large and round, with the two glazes of a pot, and kSplinter or more: long.
                               // For the shade of a pool more than 0: a wet spot, without an edge. For a hoop: how many dots are left of it.
                               // For a glint: how far it is turned, with kUpright or 0 not at all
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
    float torn = 0;            // for a column of fire: how much of it has left the floor. 0 is no column. For ice: how much of it has grown.
                               // Of a star how plump it is, of an orb how clear, of a burst how long its flares are. Of a burning puff how far
                               // it falls apart in its life, with more than 1 so much of it at once, and below 0 it stays as far as it is.
                               // Of a glint how much of their length its rays have. 0: as its age says
    Colour colour, last;       // at the beginning and at the end
    float cools = 1;           // the part of its life after which it has the last one
    float strength = 1;        // how much of what is behind it is covered, or how bright it is
    float shades = 0;          // how dark its shadow is on the floor below
    float under = 0;           // the height of that floor
    bool dims = false;         // it shines, but not where the game keeps a room dark
    bool rests = false;        // it lies there now
    uint8_t stays = 0;         // more than 0: where it comes to rest somebody else goes on with it, and with this number, and it is gone soon
    bool waits = true;         // when the game does
    // For a picture between two steps (between.h): how far it came in the last one, whether it also got older in that, and in such a picture how long
    // before its age that is.
    float came_x = 0, came_y = 0, came_z = 0, early = 0;
    bool goes = false;

    float now() const { return static_cast<float>(age) - early; }
    float part() const { return now() / static_cast<float>(life); }  // of its life
    float there() const;       // how much of it is there now, from 0 to 1
    float over() const;        // how much one sees of a side of what turns over, up to 1. Below 0 that is its lower one
    Colour tint() const;       // its present colour
    Particle before(float steps) const;  // as it was so many steps ago, 1 at most
    // Lets it fly so that it comes down at that place after so many steps and stays there. In each of them it loses `pull` of its speed upwards.
    void land_at(float to_x, float to_y, float to_z, int steps, float pull);
};

class Particles {
public:
    explicit Particles(int most = 400) : most_(most) {}
    void allow(int most) { most_ = most; }  // so many at a time
    void clear() {
        all_.clear();
        landed_.clear();
    }
    // Everything there now is gone after so many steps.
    void fade(int steps);

    // One more. With too many already, those that would stay longest without mattering are not made at all: `matters` is from 0 to 1. What the
    // game itself draws to tell the player something always comes, and the others make room for it.
    static constexpr float kTells = 2;
    void add(const Particle& particle, float matters = 1);
    // Of all that have come after so many others, the first ones that are small enough get this number to stay.
    void let_stay(size_t first, int count, uint8_t number);
    std::vector<Particle> take_landed() { return std::exchange(landed_, {}); }  // those of them that have come to rest since the last time

    // What they fall on: gives the height of what is solid at a place, seen from the floor that they belong to. And whether water is there,
    // and the colour of its rings.
    struct Ground {
        float (*height)(const void* self, float x, float y, bool& low) = nullptr;
        const void* self = nullptr;
        bool (*water)(const void* self, float x, float y, Colour& ring) = nullptr;
    };
    // How much wind there is in the room, and the time of its gusts (wind.h).
    struct Air {
        float wind = 0, time = 0;
    };
    void step(const Ground& ground, const Air& air, bool game_waits = false);
    void stand_still();  // instead of a step

    const std::vector<Particle>& all() const { return all_; }

    // --- Chance ------------------------------------------------------------------------------------------------------
    float chance() { return dice_.roll(); }  // from 0 to 1
    float between(float least, float most) { return dice_.between(least, most); }
    float around(float middle, float far) { return dice_.around(middle, far); }

private:
    static bool move(Particle& particle, const Ground& ground, const Air& air);
    static void slide(Particle& particle, const Ground& ground, float x, float y);
    static void sink(Particle& particle, const Colour& colour);

    int most_;
    std::vector<Particle> all_, landed_;
    Dice dice_;
};

}  // namespace beyond
