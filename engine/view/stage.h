// What a turning point of the game does to the picture: numbers for the light of the rooms, for the lens and for the camera, and light
// that only this moment has. Staging fills it before every picture (staging.h).
//
// Plain data, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <array>
#include <vector>

#include "view/draught.h"
#include "view/lamps.h"
#include "view/mood.h"
#include "view/particles.h"
#include "view/stir.h"

namespace beyond {

inline float softly(float part) { return part * part * (3 - 2 * part); }
// How far a number is on its way from one to another, from 0 to 1.
inline float part_of(float value, float from, float to) { return std::clamp((value - from) / (to - from), 0.0f, 1.0f); }

// Goes evenly from 0 to 1 and back, and begins and ends softly.
struct Ease {
    float part = 0;
    void go(bool there, float in, float out) { part = std::clamp(part + (there ? 1 / in : -1 / out), 0.0f, 1.0f); }  // in so many steps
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

// Light in the air or on the floor, which is only added. The last one takes light away instead.
struct Glow {
    enum Shape {
        // On the floor
        kPool,    // round
        kRing,    // the same with nothing in its middle
        kCarpet,  // falls through an opening and gets wider and weaker: how much brighter it makes the floor
        kHole,    // falls straight down through a hole in the vault and has its outline: the same measure
        // Upright
        kShaft,   // what one sees of that in the air. Light never falls from above without a hole
        kRise,    // comes up from an opening
        kRays,    // to all sides, turning slowly. They leave the one who holds up what is in their middle in peace (`high` 1), or that itself (2)
        kSpark,   // a small light that hangs in the air
        kInside,  // the floor behind a hole in a wall
        kMouth,   // and the dark in that hole, when somebody fills it: how much of all light there is gone
    };
    Shape shape = kPool;
    Place at;                    // its foot or its middle
    float wide = 16, high = 40;  // half its width, and how far a ring is empty (from 0 to 1), whether stones have fallen out of the vault (0) or
                                 // it has a round grate (1), how high a shaft, a rise or a hole in a wall is, or how far a carpet reaches to
                                 // the south. Below 0: to the north
    Colour colour;
    int on = 0;                  // the thing right over whose picture it is drawn, by the game's number. 0: over everything
    bool behind = false;         // right before that thing instead, which covers it and keeps its colours
    int light = -1;              // the lamp that is the same light, by its name: whoever stands in it throws his shadow over a carpet, too
    float over = 0;              // so many rows of the flat picture its middle is over its place
    bool aside = false;          // a carpet that reaches to the east instead, and below 0 to the west
    float begins = 0.30f;        // such a part of a carpet's width is the opening that it comes from
    bool spared = false;         // the lowest quality does without it
    int chest = 0;               // the chest out of which this comes. It covers most of that, so one sees how its lid is made
    float soft = 0;              // of a rise: its foot begins so much of its height further up, and has no edge
};

// A light that the scripts themselves ask for (library/sight.h): what it falls on, and the small light in the air that it comes from.
struct Shine {
    int name = 0;                // the same in every picture, from 0 on
    float x = 0, y = 0;          // in the room, on its lower floor if it is `low`, and so far over that
    bool low = false;
    float over = 0;
    float reach = 60;
    Colour colour;
    float spark = 0;             // half as wide as that small light is, 0 without one
};

struct Stage {
    // --- The rooms ---------------------------------------------------------------------------------------------------
    float back = 0;              // how far they step back into the dark, 1 as far as behind something found
    Colour light{1, 1, 1};       // what their own light is multiplied with,
    float lamps = 1;             // and that of the game's lamps
    static constexpr float kEverywhere = 100000;
    float fires = kEverywhere;   // so far from the place of the spotlight its fires burn. Further away they are out
    static constexpr int kGlows = 130;  // steps, in which what they stand on gets dark when they are out
    std::vector<float> burnt;    // how far they burnt in these steps, the last one last. Before that they burnt everywhere
    // A lamp of the game that this moment has a better light for: it is out if it hangs so close to this place of the flat picture.
    struct Instead {
        float x = 0, y = 0, near = 0;
    } instead;
    struct Light {
        int name;                // the same in every picture, from 0 on
        Lamp lamp;
    };
    // Which shadows there are in such a light. What it stands on may have none, and in one that comes through a door or a hole that is the whole wall.
    enum Shades { kNoShades, kAllShades, kShadesOfThings, kThroughWalls };
    std::vector<Light> lights;
    struct Way {
        int door;                // the game's number
        Colour light;            // that comes through it from the next room
        Colour threshold = {};   // the light on the floor alone, all the way to its spill in the room
    };
    std::vector<Way> ways;
    // The lamps that the game itself has at a place are grey. This is the colour of what shines there, as bright as grey.
    struct Tint {
        float x, y;
        Colour colour;
    };
    std::vector<Tint> tints;
    Draught draught;             // through a wall, beside which he stands,
    int in_draught = -1;         // and which of two who play together that is (world/party.h). -1: whoever plays
    std::vector<Glow> glows;
    // Who floats over the pool of the fairies and lights it (fairy_pool.h): the great one, or some small ones
    static constexpr int kFairies = 4;  // at most
    struct Fairy {
        Place at;
        float light = 0;
    };
    std::vector<Fairy> fairies;
    std::vector<Pour> pours;     // cold air that runs out over the floor now (ground_fog.h)
    float castle = 0;            // how large the castle behind the forest is, which water on the ground shows (far_castle.h). 0: it is not there
    int found = 0;               // the thing that is held up, by the game's number. It keeps its own colours,
    float brought_out = 0;       // and has them even where the game draws it in the dark, if this is 1. What a boss leaves lies where he fell
    // Something that has just been shown comes out of light, which sinks from its top to its foot.
    struct Comes {
        int thing = 0;           // the game's number
        float part = 1;          // how far it has sunk
    } comes;
    std::vector<Particle> sparks;  // that belong to this moment alone
    // Between two floors one sees the hero on a stair instead (stairwell.h).
    struct Stair {
        float light = 0;         // how much of its light is there. 0: the rooms are to be seen
        float walked = 0;        // how far he has come on it, in pixels of the game
        float side = 1;          // 1 if it leads down to the right, -1 to the left
        float next = 0;          // how far he has come, from 0 to 1
        std::array<float, 4> behind = {};  // so far each hero is behind the first one of them, in pixels too (world/party.h)
        int from = 1, to = 2;    // the game's numbers of both
        Colour above, below;     // and the light that comes from there
    } stair;
    float morning = 0;  // After the last fight, before the game fades out.
    // --- The finished picture ----------------------------------------------------------------------------------------
    Colour tint{1, 1, 1};        // all of it is multiplied with this,
    float saturation = 1;        // its colours are so strong,
    float corners = 0;           // and its corners so much darker
    Spotlight spot;
    Veil veil;                   // around the same place
    // It falls into squares around the place of the spotlight, as the flat one does in a warp or under a shock. What is at that place stays whole.
    struct Squares {
        float much = 0;          // from 0 to 1
        float wide = 1;          // in pixels of the game. While they get twice as wide, four of them become one
        float gone = 0;          // how many of them have gone out, the furthest first
        // So many of them lie beside and above each other in a picture of this size, and so far four of them are one already.
        struct Count {
            float across, down, halfway;
        };
        Count in(float width, float height) const;
    } squares;
    // Its edges dissolve in mist, and what is in the air there drifts past (fringe.h).
    struct Edges {
        float much = 0;
        int area = 0;            // the game's number of the floor, one more than the last for a room between two of them, two for a house
        Colour shine;            // of what happens, which the mist has some of
        Colour light{1, 1, 1};   // that it lies in
        float closes = 0;        // how far the mist comes in: at 1 only the place of the spotlight is free of it, at 2 nothing is
        float whirls = 0;        // and how much it turns around that place
    } edges;
    // --- The camera --------------------------------------------------------------------------------------------------
    float near = 1;              // everything is so much larger around that place, 1 and more,
    float low = 0;               // or around one below it, at 1 on the lower edge of the picture. Then all rises, and a message has room below him
    // The picture goes down to something small, which is in the middle of the game's own part of it in the end.
    struct Close {
        Place at;
        float times = 1;         // so much larger is everything there,
        float part = 0;          // and how far the picture is on its way
        double south = 0;        // when set, keep this much ground south of the centre in the picture
    } close;

    void clear();
    void step_back(float part) { back = std::max(back, part); }
    // What a moment takes away from the rooms, so that somebody else in them can have it back: only this part of it is kept, and nothing comes closer.
    struct Rooms {
        float back, lamps, saturation, corners, mist, near, low;
        Colour light, tint;
        Spotlight spot;
    };
    Rooms rooms() const { return {back, lamps, saturation, corners, edges.much, near, low, light, tint, spot}; }
    void give_back(const Rooms& before, float kept);
    float fire_at(double x, double y) const;  // how strongly one burns at this place, from 0 to 1,
    float glow_at(double x, double y) const;  // and how much its coals still glow, also when it is out
    bool has_better(double x, double y) const;  // whether the game's lamp there is out
    Colour tint_at(double x, double y) const;   // white if it has none
    // Of several the one that takes more light away counts.
    void show(const Spotlight& spotlight);
    // Nothing comes of a light that is too weak to be seen. The halo is over whoever stands there and makes him pale, so there is little of it.
    // `own` is the number of the fire that it comes from (burning.h), or it does not flicker.
    void add(int name, const Place& at, float over, float reach, const Colour& colour, float halo = 0, Shades shades = kNoShades, int own = -1);
    // Whether the lens has more to do than in every other picture.
    bool is_plain() const;
    // Whether nothing at all is to be seen of the rooms, because it is dark or because one sees the stair instead
    bool hides_rooms() const { return is_black() || stair.light > 0; }
    bool is_black() const;
    // How much of its light goes on beside the picture, on black bars, if its edge is so far from the place of the spotlight, in lengths of
    // its reach. Nothing beside mist, and nothing beside the dark, or a light would stay there after its picture has gone.
    float beside(float edge) const;
};

}  // namespace beyond
