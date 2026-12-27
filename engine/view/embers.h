// What flies up from every flame, in the game and over the title's place alike, and from one that goes out.
#pragma once

#include "view/chance.h"
#include "view/lamps.h"
#include "view/particles.h"
#include "view/vector.h"

namespace beyond {

// In one step. `much` is from 0 to 1, for the lighter qualities.
void rise_embers(const Lamps& lamps, float much, Dice& dice, Particles& particles);

// A thread of smoke from where a flame stood, whose puffs follow one another for three quarters of a second.
void rise_smoke(const Vector& from, Particles& particles);

}  // namespace beyond
