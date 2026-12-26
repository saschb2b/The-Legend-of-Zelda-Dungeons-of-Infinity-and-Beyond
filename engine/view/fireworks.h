// The fireworks on the last and on the first day of the year (NovaSeasons.gml): a thin light rises, opens, hangs, sinks and goes out. What opens
// when and where, the way of every spark, the light that falls on the land and what one hears of it all follow from the view's clock. So the title,
// the menu and the game show one and the same evening, and nothing here throws the game's dice.
//
// It is an event and no carpet: one every few seconds, now and then two or three together, once in a minute a large one in the shape of three
// triangles or of a heart, and pauses. They open on the beats of the title's main theme, which begins with the first of them. No more than two
// open within a second, or three at once, which is one flash. So with lightning there are never more than three flashes in a second.
//
// At midnight, by the clock of the device, there are more of them for ten minutes: no pauses, and willows, triangles and hearts again and again.
//
// Plain numbers, so it can be tested by itself. The places of sparks are measured in the radius of their burst.
#pragma once

#include <cstdint>
#include <vector>

#include "view/mood.h"

namespace beyond {

class Fireworks {
public:
    // The step of the view's clock, and how many of them ago the year has begun: below 0 if it has not, or if that is another day (NovaFireworks.gml).
    struct Clock {
        int64_t time = 0, new_year = -1;
        Clock(int64_t step, int64_t steps_since = -1) : time(step), new_year(steps_since) {}
    };
    enum Kind : uint8_t { kBall, kRing, kWillow, kGoldenRain, kCrackle, kTriangles, kHeart, kKinds };
    struct Burst {
        int number = 0;             // no two have the same
        int64_t opens = 0;          // at this step of the clock
        Kind kind = kBall;
        float aside = 0, high = 0;  // where: from -1 in the west to 1, and from 0 to 1. Every place decides itself what that means there
        float size = 1;
        Colour first, second;       // of its sparks. The brightest part of each is 1
        float age = 0;              // in steps, below 0 while its rocket rises
        bool is_lamp = true;        // whether it can throw shadows. Where many are at once not all do
        Colour colour() const { return first * 0.7f + second * 0.3f; }  // of the light that all of them give together
        bool is_of_midnight() const { return number >= kOfMidnight; }
    };
    static constexpr int kOfMidnight = 0x3FFFFFFF;  // from here on they have the numbers of the first ten minutes of the year
    static constexpr int kRises = 62;     // steps from the ground until it opens
    static constexpr int kLongest = 176;  // and from there until nothing is left of any
    static int life(Kind kind);

    // Before a picture.
    void update(const Clock& clock, bool is_on);
    void look_back(float early);  // Every spark is where it was so many steps before that, less than 1, or with 0 where it is (between.h).
    const std::vector<Burst>& bursts() const { return bursts_; }  // those that are seen now, the oldest first
    // What falls on the land, from 0 to 1. It swells and goes softly: a wave of colour and no flash.
    Colour light() const { return light_; }
    static constexpr float kInAir = 0.08f;  // so much of it hangs in the air over the castle
    static float glow(const Burst& burst);  // how much of its light one of them has now, from 0 to 1

    // One spark of a burst. x is to the east, y towards whoever sees it from the south, and z up.
    struct Place {
        float x = 0, y = 0, z = 0;
    };
    struct Spark {
        Place way;               // so far it flies before it only falls
        float falls = 1;         // how much faster than others
        float tail = 0;          // how many steps of its way still shine
        float strength = 1;      // how bright it is among the others
        float ends = 1;          // the part of the burst's life at which it goes out
        float own = 0;           // from 0 to 1, for what no two do at the same time
        bool is_second = false;  // whether it has the other colour
    };
    static int sparks(Kind kind, bool is_plain);  // how many there are. Weak chips have fewer
    static Spark spark(const Burst& burst, int index, int count);
    static Place place(const Burst& burst, const Spark& spark, float age);
    static float shine(const Burst& burst, const Spark& spark);  // how bright it is now, from 0 to 1. It twinkles before it goes out
    static float cracks(const Burst& burst, const Spark& spark);  // Some end with a tiny star: how bright that is
    static float heat(float age);  // how white all of it still is
    // Of the rocket: how much of its way up is left, from 1 to 0, and where it is if it starts so many radii below the middle
    static float below(float age);
    static Place rocket(const Burst& burst, float age, float from);

    // What comes over the forest later than its light.
    struct Sound {
        enum Which { kNear, kFar, kFurther, kCrackling, kSounds };
        int which = kNear;
        float loud = 1, pitch = 1;
    };
    // Tells one after the other what has arrived since the last question. What nobody was there to hear is gone. `is_near` for whoever stands below them.
    class Ear {
    public:
        bool hear(const Clock& clock, Sound& sound, bool is_near = false);

    private:
        int64_t heard_ = -1;
        std::vector<Sound> waiting_;
    };

    // The evening in parts of two bars, and the bursts that open in one of them.
    static constexpr int kBegins = 565, kPart = 278;
    static constexpr float kBeat = kPart / 8.0f;
    static std::vector<Burst> plan(int64_t part);
    // The same for the first ten minutes of the year. In their first and last seconds not all of these are there.
    static std::vector<Burst> plan_of_midnight(int64_t part);
    static constexpr int kMidnight = 10 * 60 * 60;
    // All that open after `from` and until `last`, one after the other.
    static std::vector<Burst> opening(const Clock& clock, int64_t from, int64_t last);
    static int delay(const Burst& burst, bool is_near = false);  // steps until one hears it open

private:
    std::vector<Burst> bursts_;
    int64_t time_ = 0;
    Colour light_;
};

}  // namespace beyond
