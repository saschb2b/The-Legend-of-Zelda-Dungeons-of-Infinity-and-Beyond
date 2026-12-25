// What somebody is like for the light: skin and cloth, shells and armour, jelly, or whatever the moment makes of them.
#pragma once

#include "view/mood.h"

namespace beyond {

struct Stand;

struct FigureMatter {
    float gloss = 0, sharp = 0, metal = 0;  // as in matter.h
    float grain[4] = {};
    float clear = 0;                        // how far light goes through, from 0 to 1
    float glow = 0;                         // light of its own
    float grey = 0;                         // how much of its colours is gone,
    float whitens = 0;                      // and of those of the light on it
    bool in_ice = false;                    // a block of that is around it
    bool shines = false;                    // all of it, so that no light changes its colours
};
FigureMatter matter_of(const Stand& stand);

// The flat picture lies over black, and where something in it is only half there, that shines through. So it is darker there than what is behind
// it, and that is how one knows it. How much denser and how much darker it has to be here for that.
struct FigureGhost {
    float denser = 1, darker = 1;
    Colour shines;    // light that comes out of a ghost,
    float fades = 0;  // and how high above his lower end he is whole. Below that he gets lost in the air. 0: it is none
};
FigureGhost ghost_of(const Stand& stand, bool is_held_up);

}  // namespace beyond
