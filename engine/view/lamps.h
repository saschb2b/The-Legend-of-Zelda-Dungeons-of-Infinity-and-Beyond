// The lamps of a picture. The game knows up to 48 in every room, and the graphics processor can only follow a few of them for each
// pixel. This picks the strongest near the picture. Which these are changes all the time, so every one fades in and out.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "view/mood.h"

namespace beyond {

struct Lamp {
    float x = 0, y = 0, z = 0;  // in the room, z over the upper floor
    // So far from there its light comes in this picture, across, down and up: a flame wanders, what hangs on a chain swings. Whoever makes a lamp sets it and leaves the place
    // itself alone, because what stands around that is only found once (lamp_shade.h). Lamps::at gives the place with it, Lamps::rests the one without.
    float strays[3] = {};
    float reach = 1;            // pixels to where nothing of it arrives any more
    float before = 0;           // so far south of its fire it is, because its light has to get out of a hearth. Whoever stands there stands before the fire all the same
    float around = 0;           // half as wide is the hearth that it burns in, which keeps nothing of it away
    Colour colour;
    float halo = 0;             // how much the air around it shines
    bool flame = false;         // has embers
    bool smokes = false;        // where it goes out a thread of smoke goes up (Staging::let_smoke)
    bool pair = false;          // of two flames that hang side by side
    bool casts = false;         // shadows
    bool on_scenery = false;    // stands on a table or the like, which must not throw a shadow then
    bool enters = false;        // comes in through a door or a hole, and nothing of the wall around that keeps it away
    bool fixed = false;         // stands still, so that walls can keep its light away (lamp_shade.h)
    bool wanders = false;       // but its light has strayed since it is there. Lamps says that,
    bool swings = false;        // and whether it does so as far that its shadows are found anew in every picture
    bool unseen = false;        // nobody sees where it comes from, so what stands in it throws weak shadows
    int8_t worn = -1;           // by this one of the players: nothing that is his throws a shadow in it, or a dark wedge would turn with him and hide who stands there
    bool broad = false;         // fills a whole room from nowhere, so nothing keeps it away. It stands still, too
    bool slow = false;          // was announced before it shines, so the one that has to make room for it can fade
    int own = -1;               // of a fire (burning.h): which one it is, or -1
    float burns = 1;            // and how strongly it burns in this picture. When all of them are known its colour gets that (Lighting::light_fires)

    // Its light goes with its flame, but never further than half a pixel, or all shadows of a room would tremble.
    void wander(float across, float down, float up);

    // How much of its light arrives at a point, from 0 to 1, and the way to it over the floor.
    struct Arrival {
        float part = 0, across = 0, down = 0;
    };
    Arrival arrive(float at_x, float at_y, float at_z) const;
    float sum() const { return colour.red + colour.green + colour.blue; }
    // Walls and floors throw back what they have of a flame, so a room has light from it further away as well (light_up in shaders.h). So far what stands before it keeps
    // some away, if walls are around it.
    static constexpr float kWide = 150;
    static float wide_of(float reach) { return std::max(reach, std::min(2 * reach, kWide)); }
    float wide() const { return flame ? wide_of(reach) : reach; }
    float thrown_back(float at_x, float at_y, float at_z) const;  // the part of its light that arrives in that way
    void sway(float time);  // lets one that has no fire of its own stray a little, each in its own time
};

class Lamps {
public:
    static constexpr int kMost = 8;     // that light a picture
    static constexpr int kShadows = 4;  // of these throw shadows, and stand in the first places
    enum Floors { kLower, kUpper, kBoth };  // of a room

    // At the beginning of a picture, so many steps after the last one. After a jump of the camera nothing fades.
    void begin(bool jumped, int passed = 1);
    // One that could be seen. The game keeps its lamps in the order of numbers, so `name` is the same in every picture. One without a weight is too far away to
    // be chosen, but others may want to know it.
    void add(int name, const Lamp& lamp, float weight);
    // When all are known.
    void choose();
    // Those that move are where they were so many steps before, less than 1, or with 0 where they are (between.h).
    void look_back(float early);

    // What has been chosen, with the colours faded. Places without a lamp are black.
    const Lamp& at(int place) const { return shown_[place]; }
    // The same with these in the places of the weakest, for whatever has light of its own that nothing else in the picture gets
    std::array<const Lamp*, kMost> with(const std::vector<Lamp>& others) const;
    struct Place {
        float x = 0, y = 0, z = 0;
    };
    const Place& rests(int place) const { return rests_[place]; }
    float shadow(int place) const { return shadows_[place]; }  // how strong the shadows of one of the first are

    // Every one, in its full colour
    struct Known {
        int name;
        Lamp lamp;
        float weight;
        int still;  // so many steps it must not move until it counts as fixed
        int calm;   // and so many it must not stray far until it no longer swings
    };
    const std::vector<Known>& all() const { return all_; }

private:
    struct Held {
        int name;
        Lamp lamp;
        float weight;
        float strength;       // from 0 to 1
        int channel = -1;     // of the shadows that it has
        float shadow = 0;     // and how strong they are
        bool wanted = true;
        bool sudden = true;   // was lit in this picture, so nothing of it fades in
        float across = 0, down = 0, up = 0;  // how far it came in the last step
    };
    struct Candidate {
        int name;
        Lamp lamp;
        float weight;
    };
    static Place light_of(const Lamp& lamp) { return {lamp.x + lamp.strays[0], lamp.y + lamp.strays[1], lamp.z + lamp.strays[2]}; }
    void hold();
    void give_channels();
    void place(float early = 0);

    std::vector<Known> all_, before_;  // in this picture and in the last one
    std::vector<Candidate> candidates_;
    std::vector<int> known_;  // the names of the last picture
    std::vector<Held> held_;
    bool jumped_ = true;
    int passed_ = 1;
    float fade_ = 0;          // so much of a lamp comes or goes in them
    Lamp shown_[kMost];
    Place rests_[kMost];
    float shadows_[kShadows] = {};
};

}  // namespace beyond
