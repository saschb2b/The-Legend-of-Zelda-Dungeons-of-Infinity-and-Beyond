// The title fills the whole window, and the rooms of the game only a part of it: on an upright phone a third. One choice of a quality counts for both
// (quality_choice.h), and it is the game that is played. So this says what a picture of the rooms takes where one of the title took so long. Where the title
// itself has no time for so many pixels it gets fewer. Its name and all words are drawn over it afterwards, as sharp as ever. In the two lower qualities an
// upright one never has more than a phone of 1080 x 2400 shows: the finest displays have 1440 in a row, and nobody sees that in his hand.
//
// In windows up to 16:9 the title's own time has always been the measure for both: there it has 1.3 to 2.3 times as many pixels as the scene of the rooms.
// Only where a chip has no time for more than a single one for one of the game does it get no more in any of them than one of 4:3 has.
//
// The rooms go on in the whole window (window_picture.h), but that may not cost them their quality. So the choice hears what they take alone, and how much
// larger the window is, and asks for the rest by itself.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include "view/fitting.h"
#include "view/quality.h"

namespace beyond {

class TitleTime {
public:
    // Before every picture
    void begin(const Size& window);
    bool is_usual() const { return is_usual_; }
    // So many times as large as the game's picture is the window. 0 in a usual one, where the title's own time counts for all of it.
    double larger() const { return is_usual_ ? 0 : larger_; }

    // A picture in this quality took so many seconds with so many pixels. Gives what counts for the choice, if the rooms are drawn with `steps` pixels in a
    // row for one of the game.
    double judge(Quality quality, const Size& drawn, int steps, double seconds);
    // As much of the whole canvas as there is time for, after that, but never less than what has been judged.
    Size fit(Quality quality, const Size& whole, int steps) const;

    // The title has about the shape of the rooms.
    static bool is_usual(const Size& window) { return window.width >= window.height && 9 * window.width <= 16 * window.height; }
    // So many pixels of a title count in such a window, with as many for one of the game as every start begins with (kPlainSteps).
    static double count(const Size& window, Quality quality);

private:
    bool is_usual_ = true, is_upright_ = false;
    double larger_ = 1;
    double each_ = 0;  // seconds for one unit of work in the light quality. 0 as long as nothing has been measured
};

}  // namespace beyond
