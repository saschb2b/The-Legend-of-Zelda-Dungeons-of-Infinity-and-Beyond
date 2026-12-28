// What the display can do beyond white, and how it shows the pictures of ordinary programs, as Steam's Game Mode or a phone tells it.
//
// The compositor there, gamescope, says it with properties of the X display and with a file that has the display's own words (EDID). A phone says only how
// much there is above white, whatever that is just now (hdr_phone.cpp). On all other systems nothing of it is known yet, and `on` stays false.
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
    // A phone counts in white: this many times white is the brightest that it shows at this moment, and nothing of the above is known. 0 for all others.
    float headroom = 0;
};
bool operator==(const HdrDisplay& one, const HdrDisplay& other);
inline bool operator!=(const HdrDisplay& one, const HdrDisplay& other) { return !(one == other); }

// What the player wants of it (game/scripts/NovaHDR.gml), and what came of that.
struct HdrChoice {
    // There is no such display, there is one, the picture is made for it, and the same on a phone, where only the phone decides how bright white is.
    enum State { kNowhere, kPossible, kShown, kShownOnPhone };
    // Whether a player who has not chosen gets it. On phones nobody has seen it yet.
#if defined(__ANDROID__)
    static constexpr bool kAtFirst = false;
#else
    static constexpr bool kAtFirst = true;
#endif

    bool wanted = kAtFirst;
    float white = 0;             // in candelas for a square metre. 0 for that of ordinary programs
    State state = kNowhere;
    bool may_come = false;       // Everything that is made in this OpenGL context expects a picture for it. Said before anything is drawn
    bool needs_context = false;  // It can come, but only in a new one (Window::lose_context), where everything is made again
};

// Asks for all of it. It takes a tenth of a millisecond, so once a second is often enough.
HdrDisplay look_at_hdr_display(SDL_Window* window);

// Fills in what the display's own words say. Nothing changes where they are no EDID.
void read_edid(const std::vector<uint8_t>& words, HdrDisplay& display);

// Nine numbers, row after row, that make the red, green and blue of an ordinary picture in linear light those of ITU-R BT.2020, or on a phone those of
// Display P3, so that they look as they do when the system shows the picture itself.
struct ColourChange {
    float rows[9];
};
ColourChange ordinary_colours(const HdrDisplay& display);

}  // namespace beyond
