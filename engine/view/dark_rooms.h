// The light in rooms that the game keeps dark. Its flat pictures are as bright there as its own white lamps make them. What this view does with
// them may give all that a colour, but no more darkness: whatever a player finds in the flat view has to be found here.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include "view/mood.h"

namespace beyond {

// What the flat picture of a dark room is multiplied with where no lamp reaches: so much that it is as bright as in the flat view, and the hue of
// the area. `ambient` is the light from everywhere as the mood has it for lit rooms.
Colour in_a_dark_room(const Colour& ambient);

// In a room that is so `open` (Lighting::Room): what stays of the light from everywhere, and what that of the lamps is multiplied with, where
// they are so bright. And how white it has become there, in lit rooms too: beside a flame all is golden, but further out its light has met walls
// and floors, so there everything shows its own colour. At night in the village it has not, and is more `golden`. The shaders work out the same (with_lamps in
// shaders.h).
struct InTheDark {
    float air, lamps, white;
    Colour of_lamps(const Colour& light) const;
};
InTheDark in_the_dark(float open, float bright, float golden = 0);

// How bright things get in such a light: more than enough of it no longer counts in full. As limited() in shaders.h.
Colour limited(const Colour& light, float exposure);

}  // namespace beyond
