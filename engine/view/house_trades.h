// What hangs on the walls of houses and tells of somebody's work, like the leather apron of a smith or the net of an old sailor. All of it is flat, has been used for years, and does not look as if one could take it.
#pragma once

#include "view/hand_made.h"

namespace beyond {

void add_apron(const HandMade& by);          // of linen, with clay on it
void add_leather_apron(const HandMade& by);  // with what sparks have done to it
void add_bowls(const HandMade& by);          // a shelf on which some dry
void add_rope(const HandMade& by);           // in rings on a peg, and a hat with a wide brim
void add_tackle(const HandMade& by);         // a heavy rope with its block and hook
void add_net(const HandMade& by);            // between two nails, with its corks
void add_crutch(const HandMade& by);         // it leans in a corner
void add_slate(const HandMade& by);          // wiped clean
void add_pointed_hat(const HandMade& by);    // and the robe below it
void add_horseshoes(const HandMade& by);     // three of them
void add_mugs(const HandMade& by);           // on their hooks

}  // namespace beyond
