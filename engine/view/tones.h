// The colours of an area. Whatever belongs to its world passes through them before light falls on it: stone, wood, cloth, plants, glaze and
// furniture. So a barrel, a hedge or a wall fits as soon as it stands there. Who moves by himself, items, flames, crystals and glass keep
// their own colours, and so does what has to be told apart by them.
//
// Whoever makes a new shader asks in three steps (tone_shaders.h): Look::put_matter and Look::put_room put the numbers, the corner takes
// `family_of(number of the matter)` along, and the pixel is `toned(colour, family)`. On the processor it is toned(room.tone, colour, matter).
#pragma once

#include "view/matter.h"
#include "view/mood.h"

namespace beyond {

// What becomes of white and of the six full colours. All others lie between three of them, and what is darker stays as much darker.
struct Tone {
    Colour white, red, green, blue, yellow, cyan, magenta;
    float pale = 0.32f;  // how much darker what is white gets: only what shines shall be as light as that
    float much = 1;      // 0: nothing changes at all
};
// How much of an area's tone a matter takes on, and how full and how light it is after that, everywhere in the same way.
struct Family {
    float much, full, light;
};
extern const Family kFamilies[Matter::kKinds];

Tone tone_of(int floor);  // the game's number, 0 to 13
Tone tone_of_a_house();
Tone plain_tone();        // everything keeps its colours, like in the night before the castle

Colour toned(const Tone& tone, const Colour& colour, Matter::Kind matter = Matter::kStone);

}  // namespace beyond
