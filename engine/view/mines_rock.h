// The raw rock of the mines: what its rooms are cut out of, broken and never level, and what closes over the one hall there that is older than the town. For the line
// of a floor (hall.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/modeller.h"
#include "view/upper_storey.h"

namespace beyond {

constexpr int kMinesWalls = 9;  // Relief::wall_kind of all rooms of that floor but one
Modeller::Paint rock_of_the_mines(double light, int tone = 2);  // The tones are those of the drawing, from dark to light

// Around a room, as low as its walls in the south, one band after the other (wall_mass.h)
bool lay_broken_rock(const StoreySite& site, int part, std::vector<Corner>& to);
// Down along the ends of its walls: nothing there is cut to size, so they have no ledge.
void break_edges(const StoreySite& site, std::vector<Corner>& to);
// Over the wall with this number, up into the dark, and whether there is another one. In the north it leans over the room.
bool raise_raw_rock(const StoreySite& site, int wall, std::vector<Corner>& to);
// Where along such a wall they have broken in, to the right as one sees it from the room (storey_mason.h). Some of the rock lies on the crown there.
std::vector<double> find_breaks(const StoreySite& site, const UpperStorey::Run& run);

}  // namespace beyond
