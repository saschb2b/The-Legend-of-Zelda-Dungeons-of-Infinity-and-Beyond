// The colours of an area. Whatever belongs to its world passes through them before light falls on it: stone, wood, cloth, plants, glaze and
// furniture. So a barrel, a hedge or a wall fits as soon as it stands there. Who moves by himself, items, flames, crystals and glass keep
// their own colours, and so does what has to be told apart by them.
//
// Whoever makes a new shader asks in three steps (tone_shaders.h): Look::put_matter and Look::put_room put the numbers, the corner takes
// `find_family(number of the matter)` along, and the pixel is `toned(colour, family)`. On the processor it is toned(room.tone, colour, matter).
#pragma once

#include "view/matter.h"
#include "view/mood.h"

namespace beyond {

// What becomes of white and of the six full colours. All others lie between three of them, and what is darker stays as much darker.
struct Tone {
    Colour white, red, green, blue, yellow, cyan, magenta;
    float pale = 0.32f;  // how much darker what is white gets: only what shines shall be as light as that
    float much = 1;      // 0: nothing changes at all
    float plaster = 1;   // how much lighter painted walls are than that
};
// How much of an area's tone a matter takes on, and how full and how light it is after that, everywhere in the same way. Below 0 it takes on none,
// and coloured light is white on it (blade_shaders.h). And how far it keeps its colour in light that has one: what a player can cut, lift, light or
// open shall not be as blue or green as the wall behind it. Below 0 that holds for the light of a flame, too.
struct Family {
    float much, full, light, own = 0;
};
Family family_of(const Tone& tone, Matter::Kind matter);

Tone tone_of(int floor);  // the game's number, 0 to 13
Tone tone_of_a_house();
Tone tone_of_the_winter();  // the village under snow, which is white there
Tone tone_of_the_arcade();  // cold, and full of colour
Tone plain_tone();        // everything keeps its colours, like in the night before the castle

Colour toned(const Tone& tone, const Colour& colour, Matter::Kind matter = Matter::kStone);
Colour toned(const Tone& tone, const Colour& colour, const Family& family);
// What that has to be in such a light: near a flame stone is warm in every area, and in cool light clay stays clay.
Colour warmed(const Tone& tone, const Colour& colour, const Colour& light, Matter::Kind matter = Matter::kStone);

}  // namespace beyond
