// Where a player has put the buttons of a touch screen. One who holds a phone across has another layout than one who holds it upright.
//
// Plain data and its line in options.ini. TouchControls puts the buttons there (touch_places.cpp), TouchEditor changes it.
#pragma once

#include <string>
#include <string_view>

namespace beyond {

struct TouchLayout {
    static constexpr int kButtons = 10;  // in the order of TouchControls::Control

    // A button that somebody has moved keeps its distance from the corner of the window that is nearest to it, because there is the hand that holds the phone.
    struct Place {
        bool is_own = false;                      // otherwise it lies where it always does
        bool is_right = false, is_lower = false;  // the corner
        float across = 0, down = 0;               // from there to its middle, in units
        float wide = 0;                           // while Options > Controls says 100 %, in units, with an English word. 0: as wide as always

        bool operator==(const Place& other) const;
    };
    Place places[kButtons];
    bool is_swapped = false;  // the D-pad is on the right and the four round ones are on the left, on pages, too

    bool is_usual() const { return *this == TouchLayout(); }
    bool operator==(const TouchLayout& other) const;
    bool operator!=(const TouchLayout& other) const { return !(*this == other); }

    // "swapped; Pad left lower 96.5 104 158; A right lower 52 120", or nothing if everything is as always. What nobody can read stays as always.
    std::string text() const;
    static TouchLayout read(std::string_view text);
    // The numbers as they are in such a line, so that nothing moves when it is read again.
    static float round(float number);
};

}  // namespace beyond
