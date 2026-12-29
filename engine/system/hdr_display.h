// What the display can do beyond white, and how it shows the pictures of ordinary programs, as Steam's Game Mode, Windows or a phone tells it.
//
// The compositor there, gamescope, says it with properties of the X display and with a file that has the display's own words (EDID). Windows has functions for
// it (hdr_display_windows.cpp). A phone says only how much there is above white, whatever that is just now (hdr_phone.cpp). On all other systems nothing of it
// is known yet, and `on` stays false.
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
    // Windows takes light itself for the numbers of a picture (scRGB): 1 stands for 80 candelas, and the colours are made of the lights of ordinary displays.
    bool takes_light = false;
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
    // Whether the system alone decides how bright white is, by the brightness bar of a phone.
#if defined(__ANDROID__)
    static constexpr bool kOnPhone = true;
#else
    static constexpr bool kOnPhone = false;
#endif

    bool wanted = kAtFirst;
    float white = 0, light = 0;  // in candelas for a square metre. 0 for that of ordinary programs, and for the brightest that the display says it can do
    State state = kNowhere;
    float says_white = 0, says_light = 0;  // those two, as the system has them. 0 for what nobody knows
    // So many pictures are still as bright as the game is anywhere, whatever the display says it can do. A fast display shows several of them for each step.
    static constexpr int kSome = 8;
    int whole = 0;
    bool may_come = false;       // Everything that is made in this OpenGL context expects a picture for it. Said before anything is drawn
    bool needs_context = false;  // It can come, but only in a new one (Window::lose_context), where everything is made again
    bool never = false;          // and there will be none in which it can, until the program starts anew
    // What says that somebody sees the picture (app/hdr_trial.h): so many steps Link has walked since the program looked last, or the player wants to keep it.
    int walked = 0;
    bool stays = false;
    bool looks = false;          // Nobody has said so yet. So the program looks for itself whether the pictures get to the display
    bool arrives = false;        // and has found that they do and that they move
    bool is_away = false;        // For tests: as if the window stood on a display without it just now
    bool is_black = false;       // For tests: as if nothing of the pictures got to the display
};

// Asks for all of it. It takes a tenth of a millisecond, some more when something has changed, so once a second is often enough.
HdrDisplay look_at_hdr_display(SDL_Window* window);

#if defined(_WIN32)
// Whether any display of this computer has it switched on, wherever the window is.
bool has_hdr_display();
#endif

// Fills in what the display's own words say. Nothing changes where they are no EDID.
void read_edid(const std::vector<uint8_t>& words, HdrDisplay& display);

// Nine numbers, row after row, that make the red, green and blue of an ordinary picture in linear light those of ITU-R BT.2020, or on a phone those of
// Display P3, so that they look as they do when the system shows the picture itself. On Windows they stay as they are.
struct ColourChange {
    float rows[9];
};
ColourChange ordinary_colours(const HdrDisplay& display);

}  // namespace beyond
