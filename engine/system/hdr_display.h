// What the display can do beyond white, and how it shows the pictures of ordinary programs, as Steam's Game Mode tells it.
//
// The compositor there, gamescope, says it with properties of the X display and with a file that has the display's own words (EDID). On all other
// systems nothing of it is known yet, and `on` stays false.
#pragma once

#include <cstdint>
#include <vector>

struct SDL_Window;

namespace beyond {

// A colour without its brightness: a place in the diagram CIE 1931.
struct ColourPlace {
    float x = 0, y = 0;
};

struct HdrDisplay {
    bool on = false;          // the display can do HDR, and it is switched on
    // In candelas for a square metre:
    float white = 203;        // that of ordinary programs, as delivered that of ITU-R BT.2408
    float brightest = 800;    // the most that a small spot can have
    float whole = 400;        // the most for all of the picture at once
    bool measured = false;    // whether the display said the last two itself
    // The colours it is built with, or those of ordinary displays if it does not say.
    ColourPlace red{0.640f, 0.330f}, green{0.300f, 0.600f}, blue{0.150f, 0.060f}, neutral{0.3127f, 0.3290f};
    float spread = -1;        // how far ordinary colours are pulled apart towards those, from 0 to 1. Below 0 if nobody has chosen
};
bool operator==(const HdrDisplay& one, const HdrDisplay& other);
inline bool operator!=(const HdrDisplay& one, const HdrDisplay& other) { return !(one == other); }

// What the player wants of it (game/scripts/NovaHDR.gml), and what came of that.
struct HdrChoice {
    enum State { kNowhere, kPossible, kShown };  // there is no such display, there is one, and the picture is made for it

    bool wanted = true;
    float white = 0;          // in candelas for a square metre. 0 for that of ordinary programs
    State state = kNowhere;
    bool may_come = false;    // Somebody could show it here, now or later. Said before anything is drawn
};

// Asks for all of it. It takes a tenth of a millisecond, so once a second is often enough.
HdrDisplay look_at_hdr_display(SDL_Window* window);

// Fills in what the display's own words say. Nothing changes where they are no EDID.
void read_edid(const std::vector<uint8_t>& words, HdrDisplay& display);

// Nine numbers, row after row, that make the red, green and blue of an ordinary picture in linear light those of ITU-R BT.2020, so that they look as they
// do when the compositor shows the picture itself.
struct ColourChange {
    float rows[9];
};
ColourChange ordinary_colours(const HdrDisplay& display);

}  // namespace beyond
