// A clay pot breaks into itself: how its pieces go (pot_cuts.h), and what they look like after that. Cracks run through it from where it was hit, then it opens. What was
// hit goes first, and all of it away from there. Clay is heavy: it flies low, and not far.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/body_cuts.h"
#include "view/pot_cuts.h"
#include "view/pot_form.h"
#include "view/pots.h"
#include "view/shard_faces.h"
#include "view/shards.h"

namespace beyond {

// What breaks it
struct PotBlow {
    enum Kind : uint8_t { kStruck, kDropped, kThrown, kBlown };  // by something from the side, by the floor or a wall that it flew against, or by a bomb
    Kind kind = kStruck;
    Vector way{0, 1, 0};           // So the blow goes, 1 long, or so it flew
    double strong = 1;
    // How the pot went on in its last step
    Vector went, axis{0, 1, 0};
    double whirls = 0;
};

// One that breaks now, as somebody has seen it (Effects::break_up)
struct BrokenPot {
    PotForm form;
    Breaks what = Breaks::kClayPot;  // Or it is something else, and from its place comes only how that breaks,
    int which = 0;                 // and this one of its kind (body_cuts.h)
    PotBlow blow;
    Vector foot;                   // The middle of its foot was there if it was not turned,
    Turn turn;
    double middle = PotLine::profile().middle;    // and it was turned around a point so high over that.
    // Of the eight ways out of there, from the east over the south, one bit each: where a wall is or the plate of another one, and where the floor is free
    uint8_t blocked = 0, free = 0;
    static Vector way_out(int number);
    bool on_button = false;        // It stood on one, so nothing of it stays there.
    double floor = 0;              // how high the floor below it is,
    bool is_low = false;           // and whether that is the lower one
    double leans = 0, slants = 1.2;  // so far one saw it further away than it was (FlyingShard::leans),
    Vector back{0, 1, 0};          // and that way it comes back
    double order = FlyingShard::kAnywhere;  // the row by which it was drawn
    int maker = 0;                 // the instance that the game shows in its place
};
// All of these pieces of it, where they were in it. Near the place that was hit the edges of its cracks break off a little.
Breakage break_pot(const BrokenPot& pot, std::vector<Shard> pieces);
// What one of them looks like now: after it broke light falls into it, and then dust lies on it.
ShardLook look_of(const FlyingShard& piece);

}  // namespace beyond
