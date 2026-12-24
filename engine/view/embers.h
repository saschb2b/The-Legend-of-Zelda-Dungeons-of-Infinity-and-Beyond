// What flies up from every flame, in the game and over the title's place alike.
#pragma once

#include "view/chance.h"
#include "view/lamps.h"
#include "view/particles.h"

namespace beyond {

// In one step. `much` is from 0 to 1, for the lighter qualities.
void rise_embers(const Lamps& lamps, float much, Dice& dice, Particles& particles);

}  // namespace beyond
