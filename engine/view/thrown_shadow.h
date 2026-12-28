// The shadow that one lamp throws behind one body: which part of the floor it covers, and up to which height nothing of that light arrives there. fire_shadows.h draws them.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <cstdint>

#include "view/lamps.h"

namespace beyond {

// What stands in the light, as simple as moving_shade.h has it.
struct LitBody {
    enum Shape { kBox, kRound, kFigure } shape = kBox;
    float x = 0, y = 0, floor = 0;  // the middle of its foot
    float wide = 0, deep = 0, tall = 0;
    float lift = 0;                 // so far its foot is above that,
    float parted = 0;               // and so far it has parted from its shadows (ThrownShadow::left_of)
    float there = 1;                // less for a ghost
    float row = 0, reach = 0;       // where the outline of a figure is, from 0 to 1, and how far that goes to both sides
    bool low = false;               // on the lower floor
    int8_t whom = -1;               // this one of the players, or what goes with him: nothing for the lamp that he wears
    bool ware = false;              // for sale
    int whose = -1;
};

struct ThrownShadow {
    static constexpr float kFlame = 2.5f;  // half of its size
    static constexpr int kNumbers = 16;    // what the shader has to know (kFireShadowVertex)
    float numbers[kNumbers] = {};
    static constexpr int kBends = 14;      // the one of these that says something else in the lighter qualities (FireShadows::Taken)
    static constexpr int kStrong = 15;     // and how much there is of it
    float lift = 0, parted = 0;            // and LitBody's
    float corners[4][2] = {};              // of the part of the floor that it may cover
    int whose = -1;
    float takes = 0;                       // of the light of that lamp on the floor beside the body: pixels, each as much as it has of that (Lamp::thrown_back)

    // False if there is none. Light may arrive as far away as `reach`.
    bool fall(const Lamp& from, float reach, const LitBody& body);
    // Where nothing stands behind that body its shadow ends on the floor. So it gets lighter from the start, and no edge says where that is. If something does, from 0 to 1,
    // it goes on to there, so far from the lamp, and climbs it. Below who is in the air light gets through to the floor, so his begins further away, but not on what it climbs.
    void climb(float part, float from);
    // So high it is dark there, as a part of FireShade::kHighest. The shader does the same, but it sees the outline of a figure. Here he is as high in his middle as his
    // picture, and round at the top.
    float until(float x, float y) const;
    // How much of it is there of who has parted so far from the floor (leaps.h): all of it below `kLeaves`, and none above `kGone`, because his mark lies straight below him.
    // The canvas keeps no half of what climbs a wall. That gets lower instead while its strength falls to 0.71, and then the floor before it goes (kKeptUntil). So there the
    // first of it takes the most time, and neither of them is gone within a few pictures.
    static constexpr float kLeaves = 1, kGone = 6;
    static float left_of(float parted, float climbs);
};

}  // namespace beyond
