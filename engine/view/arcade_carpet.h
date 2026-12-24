// The carpet of the arcade's hall. It is a thick cloth like every other (ground_cloth.h), into which somebody has sewn threads that shine.
#pragma once

#include "view/ground_paint.h"

namespace beyond {

// The ground, which is the pattern of the author's own carpet: a grey cord that runs aslant, and chips of coloured wool between
void weave_pattern(const GroundPlace& here, GroundTexel& texel);
// The threads over it. All lines come from tools/arcade_carpet.py, which draws the flat picture along the same ones.
void sew_threads(const GroundPlace& here, GroundTexel& texel);
// And beads of cut glass onto its hem, a rose one and a turquoise one by turns
void sew_beads(const GroundPlace& here, GroundTexel& texel);
// What lies on it: a mat inside of the door, and one of rubber below each of the racers, with a tube along its edge in the colour of that. They are
// at the places that NovaArcade_Mats() in game/scripts/NovaArcadeHall.gml names.
void lay_mats(const GroundPlace& here, GroundTexel& texel);

}  // namespace beyond
