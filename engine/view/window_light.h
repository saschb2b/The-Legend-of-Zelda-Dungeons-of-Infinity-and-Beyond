// What the light of a window does on its way through a room, in one line of numbers for each style of them (windows.h): how strong it is, how soft it gets, whether
// water runs down the glass (wet_glass.h), how much of it one sees in the air (shafts.h), and what is left of all other light beside it.
//
// With tall windows the storm outside lights the room, and torches are warm islands in that. Plain data, so it can be tested by itself.
#pragma once

#include "view/mood.h"
#include "view/windows.h"

namespace beyond {

struct WindowLight {
    float strong;   // so many times as bright as the mood of an area has it (Mood::panes),
    Colour hue;     // and in this colour.
    Colour on_warm;  // Cold light would turn red cloth violet and yellow stone green, and in the castle nothing is: so much more of each of its own colours has it there
    float spread;   // so much softer it gets for every pixel that it falls,
    float fades;    // and so much of it is gone after a hundred of them
    float water;    // how much of the light the water on the glass breaks, from 0 to 1. Below 0 it stands behind that as a lake, whose waves gather light into a net
    float flares;   // how much more of it there is while lightning is in the clouds far away (Night::far)
    float air;      // so much of it one sees in the air. 0: it has sheets of light instead (sunbeams.h), and below 0 one sees none of it there
    float around_it;  // and so much of the light of its panes on the stone around them.
    float on_edges;   // This much of it lies on the head and the shoulders of who stands in it (Lighting::behind_figure),
    float around;   // this much is left of the light from everywhere,
    float pool;     // and of that in the middle of the room
};
const WindowLight& light_through(RoomWindow::Style style);
// What comes through one where no light falls in straight, because the sun stands on the other side of the house or something is in the way: that of the sky, of the yard or of
// the water that one sees in it. It lies softly on all that is near.
Colour soft_through(RoomWindow::Style style);
const WindowLight& light_through(const RoomWindows& windows);  // of the windows of a room, which are all of one style where that matters

}  // namespace beyond
