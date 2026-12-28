// How the houses of the village build their walls (wall_courses.h). Three kinds, as the game draws them: plaster over a panelled foot and below a hewn beam,
// blocks of blue stone below a row with a ring on each, and rough red stones below a bar of painted wood. What the game draws as wood is wood.
//
// `house` counts them from 0, wall_styles.h from kHouseWalls on. Whoever has a kind of wall asks that.
#pragma once

#include <cstdint>

#include "core/png.h"
#include "view/wall_styles.h"

namespace beyond {

WallStyle house_style(int house, WallPart part);
TonePlace house_tone(int house, int tone);
uint32_t house_colour(int house, int tone);
bool has_house_line(int house);  // around the whole room (has_outer_line)
StoneVariety house_variety(int house);
float house_roughness(int house);
float house_swept(int house);

// The tops of walls in the colours of such a house, in the picture that all rooms have for them (WallStones::colour)
void colour_house_tops(int house, Pixels& stones);

}  // namespace beyond
