// The large one that lives in the lake over the temple. Rarely (rare.h) it comes: behind the panes of one wall it gets dark, one after the other, and its shadow goes
// over the whole room, slowly, through one wall and out through the other. More than that nobody ever sees of it. It is no enemy, it means nothing, and it never stops.
//
// Where it is follows from how long ago it has come, and nothing is kept. Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/lamps.h"
#include "view/passing_shade.h"
#include "view/upper_storey.h"

namespace beyond {

struct LakeLife {
    // Twelve seconds, 60 steps in each. It swims past the panes so long, and comes over the room so soon after that.
    static constexpr int kLasts = 720, kPasses = 330, kTurns = 0;
    static constexpr double kLong = 170;  // from its nose to the end of its tail
    static constexpr double kHigh = 24;   // above the sill, seen between the two crossbars through the water
    static constexpr double kBeyond = 100;  // So far beside the room its shadow begins and ends (passing_shade.h).

    // Behind the panes: along the walls of one side it is there, going up along them (1) or down (-1), or 0 while it is not there
    struct Behind {
        WallFrame::Side side = WallFrame::kNorth;
        double along = 0;
        float way = 0, bend = 0;
    };
    // Over the room: from one place to the other, and so much of that, from 0 to 1, or below 0 while it is not there
    struct Over {
        double from_x = 0, from_y = 0, to_x = 0, to_y = 0;
        float part = -1;
        int steps = kLasts - kPasses - kTurns;
    };
    // `times` it has come before on this floor, and `age` steps ago it has come now.
    static Behind behind(const UpperStorey& storey, int times, double age);
    static float clear(double along);  // the share that comes through the weed and silt
    // What reaches the coloured foot of an arch a little after the great fish has crossed its head.
    static float daylight(const Behind& fish, WallFrame::Side side, double along);
    static Over over(const UpperStorey& storey, int times, double age);

    // StoreyMoment::Habit::goes: it has no light. False: it is gone
    static bool goes(const UpperStorey& storey, int times, int age, Lamp& lamp);
    static void shadow(const UpperStorey& storey, int times, int age, PassingShade& shade);  // Habit::shadow: what is over the room of it
};

}  // namespace beyond
