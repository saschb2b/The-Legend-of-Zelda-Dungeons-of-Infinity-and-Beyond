// What somebody is like for the light: skin and cloth, shells and armour, jelly, or whatever the moment makes of them.
#pragma once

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

}  // namespace beyond
