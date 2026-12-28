// What carpets look like at one place, and the inlays that run along the walls.
//
// A carpet is as thick as a finger: its tiles are raised by GroundForm::kCloth (relief_builder.h), and here it has a pile that lies one way, two
// cords along its edge, a hem with the ornament of the drawing, and an edge that is round. To give another room a carpet of this kind, give its
// tiles a kind among GroundStyle::kCloths and kHems (ground_reader.cpp) and its colours a line in ground_styles.cpp.
#pragma once

#include <cstdint>

#include "view/ground_paint.h"
#include "view/ground_styles.h"
#include "view/grit.h"

namespace beyond {

// `ornament` is how much of the hem's drawing lies there, from 0 to 1.
GroundTexel shade_cloth(const GroundPlace& here, const Grit& grit, const GroundStyle& style, float ornament);

struct GroundPlan;
// Water against the edge of a rug travels a few pixels along the threads.
void soak_hem(const GroundPlace& here, const GroundPlan& ground, GroundTexel& texel);

// The loose ends of its threads on the floor beside it, that far from its edge
constexpr float kTassel = 2.7f;
void add_fringe(const GroundPlace& here, const GroundStyle& style, GroundTexel& texel);

// An inlay of three things: what it is set in, a frame around each piece, and the piece.
constexpr int kKerbPieces = 3;
// Which of them the game's drawing shows with this colour, red in the lowest byte
uint8_t kerb_piece(int area, uint32_t drawn);
// `votes` is how much of each lies around that place. On the lower floor it is darker, as in the game.
GroundTexel shade_kerb(const GroundPlace& here, int area, bool lower, const float (&votes)[kKerbPieces]);

}  // namespace beyond
