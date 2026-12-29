// How a fire burns at this moment. Every one has a course of its own, and one number of it is behind all that one sees of it: how high its flame is,
// how strong its light and its glow are, and how far it has wandered. So when a flame jumps, the wall behind it answers.
//
// It is no wave. Mostly it changes a little and quickly. Now and then, every few seconds and never at the same time, it ducks for a moment or flares up,
// and then it is calm again. All of it comes from the clock of the view and the fire's own number, so title, menu and game agree, it can be asked for any
// moment between two steps, and nobody throws the game's dice. Only what goes through the air is remembered for a moment (`push`).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/mood.h"

namespace beyond {

class Burning {
public:
    // What it is that burns, which says how restless it is.
    enum Kind : uint8_t {
        kCandle, kWallLamp, kBowl, kHearth, kStove, kPlate, kForge, kLava,
        kBehindGlass,  // a lantern, or a window with somebody at home
        kInWind,       // outside, in rain and storm
        kInHand,       // Link's own light
        kKinds
    };
    struct Moment {
        float light = 1;                     // what it throws into the room, so many times as strong as in calm air,
        float high = 1;                      // its flame, so many times as high,
        float across = 0, down = 0, up = 0;  // so many pixels it wanders, and its light a little with it (Lamp::wander),
        float restless = 1;                  // how much it moves by itself, compared with the liveliest of its kind,
        float caught = 1;                    // how much of what it stands on burns by now,
        float leans = 0;                     // and how far what goes through the air bends its flame to the right, in parts of its height
        // The colour of that light. While it is weak it is redder.
        Colour of(const Colour& colour) const { return {colour.red * light, colour.green * light * (0.7f + 0.3f * light), colour.blue * light * (0.4f + 0.6f * light)}; }
    };

    // The number that a fire at a place has by itself. Two bowls side by side have different ones.
    static int own_at(double x, double y);
    // Behind the windows of a village and in its lanterns burn only so many, because a shader has to know each of them (hour_shaders.h). Which one that is goes by who
    // sleeps there (House::sleeps), and none of two windows side by side has the lamp of the other. `last_with` is whoever of those with such a lamp is awake the longest.
    static constexpr int kHomes = 8;
    static int home_of(double sleeps);
    static double last_with(int home);
    static int own_of_home(int home) { return (1 << 20) + 2 * home; }  // among all fires, behind those of places
    // Its course alone. `wind` is that at its place, from 0 to 1, which only counts for those outside.
    static Moment course(Kind kind, int own, float time, float wind = 0);
    // And with what goes through the air there. Where its light shall be steadier, so much of its changes is left.
    Moment at(Kind kind, int own, float time, float wind = 0, float left = 1) const;

    // The light of all fires in a picture together changes by 5 % at most, however many duck at the same moment, and so does that of one which is alone there. For such
    // a change of all of them it says how much each has to keep of its own.
    static float left_of(float change);

    // Over coals no flame stays. Small ones come out of them here and there, run a little way and are gone. Such a one is at this moment there in its bed, from
    // -1 to 1, and so much of it is left, from 0. A bed has some of them at once, and `which` counts them.
    struct Tongue {
        float across = 0, down = 0, much = 0;
    };
    static Tongue tongue(int own, int which, float time);

    // One that somebody lights grows out of a spark in a quarter of a second, flares up a little too high, and after another one it is like all others.
    void light_up(int own);
    bool is_new(int own) const;

    // Somebody runs past, a blade cuts through the air, something bursts: a flame ducks, leans away and burns up for a moment when it comes back. Before each
    // picture `begin` lets all that is remembered go on, and then `push` says how the air goes at one of them (draughts.h), for those where it does.
    void begin(float time, int passed);
    void push(int own, float across, float down);
    // A draught that stays bends it for as long as somebody says so before each picture: from its foot up so far to the right, in parts of its height, or below 0 to
    // the left. Its heart stays where it is.
    void lean(int own, float much);
    void clear() {
        answers_.clear();
        new_.clear();
    }
    // For whoever wants less movement: the part of it that is left.
    bool steady() const { return part_ == 0; }
    void calm(float part) { part_ = part; }

private:
    // How far down it is, and how far aside, as something on a spring. Both flames of a lamp have one together.
    struct Answer {
        int own;
        float low = 0, sinks = 0, aside = 0, swings = 0, was_low = 0, was_aside = 0, push = 0, side = 0;
        float leans = 0, was_leaning = 0, draught = 0;
    };
    Answer& answer_of(int own);
    struct New {
        int own;
        float age = 0;  // in steps
    };
    std::vector<Answer> answers_;
    std::vector<New> new_;
    float time_ = 0, part_ = 1;
};

}  // namespace beyond
