// The light of somebody who goes by with a lantern behind the openings of a wall in the north (storey_moment.h, openings.h). One never sees the lantern, only the
// light that comes through the bars: a fan for every opening, whose bars wander over the floor against the way of whoever carries it. It only adds light, so nothing
// gets darker by it.
//
// All openings of that wall are alike, so the shaders ask only once: through which place of the wall does the line from here to the lantern go, and how far is that
// from the next opening. The lighter qualities have it on the canvas of the shadows (Shadows::draw_sunlight).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/lamps.h"
#include "view/openings.h"
#include "view/upper_storey.h"

namespace beyond {

struct Rounds {
    static constexpr int kMost = 4;  // openings, those that are nearest to the lantern
    static constexpr float kNone = -100000;
    RoomWindow::Style style = RoomWindow::kNone;  // of all of them
    float x = 0, y = 0, z = 0;       // the lantern,
    float behind = 0;                // so far behind the openings, or 0 if nobody goes by,
    float above = 0;                 // and so far above their middle
    float row[kMost] = {kNone, kNone, kNone, kNone};  // where they are along the wall
    float far = 1;                   // from the lantern to the floor where its light begins there. Further away there is less of it,
    Colour colour;                   // and right there it is as bright as that

    bool is_there() const { return behind > 0; }
    // From 0 to 1: how much of it there would be at a place without the wall,
    float arrives(float at_x, float at_y, float at_z) const;
    float through(float at_x, float at_y, float at_z) const;  // and how much there is. Bars count little there
    RoomWindow opening(int number) const;  // one of the row
};
// The lantern goes by behind the openings that `storey` has in a wall in the north. `floor` is that of the room.
Rounds rounds_of(const Lamp& lamp, RoomWindow::Style style, const UpperStorey& storey, double floor);

}  // namespace beyond
