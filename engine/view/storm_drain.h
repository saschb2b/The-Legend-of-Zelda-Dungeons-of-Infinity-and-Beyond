// The water of the storm in the upper storey of the sewers (storey_sewers.h). It comes over the sill of an inlet and out of pipes, falls into the channel behind the
// ledge and foams there, never in the room itself. At rest it is grey and calm. After a flash over the street all of it comes harder for a while, in streaks of blue and with foam.
//
// Its shapes and its clock are plain data, so they can be tested by themselves.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/storey_sewers.h"

namespace beyond {

struct StormDrain {
    // What a corner is of, in the last part of its colour (drain_shaders.h). Of foam and of what falls it is so much more if the day stands behind that.
    enum Part : uint8_t { kVeil = 20, kChannel = 60, kNet = 110, kFoam = 160, kFalls = 240 };
    static constexpr int kDaylit = 10;
    static constexpr double kWidth = 6;     // Its third part says how wide that fall or that inlet is: half of it, so many times. Of the channel it is how much of the day falls on it.
    static constexpr double kSpreads = 7;   // The foam goes so far around the line where it lands.
    static constexpr double kReaches = 40;  // So far up the channel throws its net of light on the stone behind it.
    // Four corners for each quad, around it: the inlets with the day behind their bars, the channel, its net of light if the storey shall be fine, the foam, and what falls.
    static void build(const StoreySite& site, std::vector<Corner>& to);

    // How much harder it comes so many steps after a flash: 0 as at rest, 1 at the height of it. Before the flash it is 0 as well.
    static float surge(double since);
    static constexpr double kWaits = 180, kSwells = 50, kStays = 250, kCalms = 170;  // steps, 60 in a second
    // So much earlier one hears it in the pipes. Whether that is so for the first time in the last `passed` steps (engine/tools/sewer_sounds.py makes the sound)
    static constexpr double kGrowls = 30;
    static bool roars(double since, double passed) { return since >= kWaits - kGrowls && since - passed < kWaits - kGrowls; }
};

}  // namespace beyond
