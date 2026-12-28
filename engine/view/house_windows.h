// What a joiner and the people of a house have put around its windows: a frame of eight pieces of oak, a sill that hands have worn, and beside it a cloth on a rod or
// a trough with herbs. The panes are a picture of their own (window_drawing.h). All of this lies around them, so none of their light is lost.
#pragma once

#include "view/house_rooms.h"
#include "view/windows.h"

namespace beyond {

class PropBuilder;

void trim_windows(PropBuilder& to, const RoomWindows& windows, const HouseRoom& home);

}  // namespace beyond
