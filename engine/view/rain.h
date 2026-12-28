// Rain. Every drop knows from the beginning where it will land, and when. It falls there, and in the moment in which it arrives something
// answers: water jumps up from earth and stone, a ring opens on water, spray flies from leaves and shoulders, and a wall sheds it. Nothing
// splashes without a drop.
//
// Rain comes in curtains with the gusts of the wind (wind.h), and so does its slant.
//
// Plain data in and out, so it can be tested by itself. rain_drawing.h draws it, and storm.h knows what is in its way.
#pragma once

#include <cstdint>
#include <vector>

#include "view/chance.h"
#include "view/cover.h"

namespace beyond {

class Rain {
public:
    // All lengths are pixels of the game, all times steps.
    struct Drop {
        Cover place;                          // where it lands
        float across = 0, down = 0, fall = 1; // how far it goes in a step
        float left = 0;                       // time until it lands. Below 0 only its tail is still on the way
        float age = 0;                        // since it was first seen
        float wide = 0.3f, strength = 1;
        float spark = 0;                      // how well it catches the light of a lamp, from 0 to 1
        bool large = false;
        bool opens = true;                    // a ring on water. If not, somebody else draws that
    };
    // Water that has jumped up, or that drips from something.
    struct Bead {
        float x = 0, y = 0, z = 0, across = 0, down = 0, up = 0;
        float floor = -100;                   // below this it is gone,
        Cover::On on = Cover::kNothing;       // and if it drips it hits this there
        float wide = 0.3f, strength = 1;
        float sky = 0;                        // how much of the sky one sees in it, as in a large drop
        int age = 0, life = 12;
        bool muddy = false;
    };
    // What is seen on the place itself.
    struct Trace {
        // A short light, a ring that opens on the ground, a wave that runs out on water, water that rises once, fine spray, and water that runs
        // down
        enum Kind : uint8_t { kTick, kRing, kWave, kColumn, kSpray, kRun };
        Kind kind = kTick;
        float x = 0, y = 0, z = 0;
        float size = 1, strength = 1;         // half its width
        int age = 0, life = 4;
        bool muddy = false;
    };

    // `rate` drops start in a step where it pours. `answers` is how much of what they do is shown, from 0 to 1.
    void allow(float rate, float answers) { rate_ = rate, answers_ = answers; }
    void clear();
    bool empty() const { return drops_.empty() && beads_.empty() && traces_.empty(); }

    // Somebody in the rain, as the flat picture shows them: the middle and the lowest row, half as wide as they are, and how tall.
    struct Body {
        float x = 0, foot = 0, half = 6, tall = 16;
        float y = 0, z = 0;                   // where that row is in the room,
        float leans = 0, rises = 1.65f;       // and the way from one pixel of the picture to the one above it, across and up (TiltedCamera::above)
    };

    // The part of the flat picture in which it rains, what is there, and the wind of the room.
    struct Sky {
        float left = 0, top = 0, wide = 0, high = 0;
        float time = 0, wind = 1;
        float much = 1;                       // of the rain that is allowed
        Cover (*cover)(const void* self, float x, float y) = nullptr;
        const void* self = nullptr;
        const std::vector<Body>* bodies = nullptr;
        bool draws_rings = false;             // somebody else does it on water for large drops, and tells where: aim()
    };
    void step(const Sky& sky);
    // As if it had rained for a while.
    void fill(const Sky& sky);

    // A drop for a certain place and time, large or small.
    void aim(const Sky& sky, const Cover& place, float left, float part);
    // One that falls from the edge of something onto what is below it.
    void drip(float x, float y, float z, float floor, Cover::On on, float wide, float sky = 0);
    // A drop bursts on somebody, so many pixels aside of their middle and over their foot.
    void spray(const Body& body, float aside, float up);

    const std::vector<Drop>& drops() const { return drops_; }
    const std::vector<Bead>& beads() const { return beads_; }
    const std::vector<Trace>& traces() const { return traces_; }
    const std::vector<Body>& bodies() const { return bodies_; }

    static constexpr float kOpen = 2;         // so long is a drop's way that is seen at once: a thirtieth of a second
    static constexpr float kRuns = 0.693f;    // so far down a wall does water run in a step

    // Whoever draws it sees it as it was so many steps before the last one, less than 1 (between.h).
    void look_back(float early) { early_ = early; }
    float early() const { return early_; }
    Bead before(const Bead& bead) const;      // where it was then

private:
    bool start(const Sky& sky, float x, float y, Drop& drop);
    void start_some(const Sky& sky);
    void slant(const Sky& sky, Drop& drop);
    void land(const Drop& drop);
    bool hit_body(const Cover& at);
    void splash(const Cover& at, bool large, float strength);
    void burst(const Cover& at, bool large, float strength);
    void hit_leaves(const Cover& at, bool large, float strength);
    void hit_water(const Drop& drop, float strength);
    void add_beads(const Cover& at, float count, float out, float up, float wide, float strength);
    void trace(Trace::Kind kind, const Cover& at, float size, int life, float strength);
    void move_beads();

    float rate_ = 0, answers_ = 1, waiting_ = 0, early_ = 0;
    std::vector<Body> bodies_;
    std::vector<Drop> drops_;
    std::vector<Bead> beads_;
    std::vector<Trace> traces_;
    Dice dice_;
};

}  // namespace beyond
