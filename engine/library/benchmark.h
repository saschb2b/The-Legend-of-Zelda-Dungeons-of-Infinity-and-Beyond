// The journey through the game that shows a player how fast it runs on this device (NovaBench.gml): what was counted on the way, and what follows
// from it.
//
// The scripts say which place the pictures show, the program when each of them has come to the display. What lies between two places does not count:
// there a room is made, in the dark. A display never shows more pictures than the game makes, so they alone cannot tell what the device has left. For
// that the last picture of every place is drawn again and again (view/steady_time.h).
//
// A display that cannot show 60 pictures a second evenly, like one with 165 Hz, shows some of them a little longer than others. That says nothing
// about the device. So all that came in time count as equally long where the slowest ones are looked for.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <string>
#include <vector>

#include "library/time_spent.h"
#include "view/quality.h"

namespace beyond {

class Benchmark {
public:
    // All times are in seconds.
    struct Place {
        std::string name;
        int pictures = 0;    // that came after another one of this place,
        double seconds = 0;  // in so much time.
        double longest = 0;  // The longest that one of them took to come,
        std::string why;     // and what the program did then, if that was very long (TimeSpent::text).
        double busy = 0;     // So long it was at work for all of them.
        double drawing = 0;  // So long the device needs to draw one. 0 if nobody has measured it
        double speed() const { return seconds > 0 ? pictures / seconds : 0; }  // pictures a second
        double work() const { return pictures > 0 ? busy / pictures : 0; }     // for one of them
    };

    // From now on the pictures show this place, until it is left.
    void enter(const std::string& name);
    void leave() { is_there_ = false; }
    // One has come to the display, by any clock that counts seconds. It is late if it comes more than so many seconds after the one before.
    void shown(double now, double late_after, const TimeSpent& spent);
    // Nobody could see the game for a while.
    void interrupt() { last_ = -1; }
    // How long the device needs for a picture of the last place.
    void set_drawing(double seconds);

    const std::vector<Place>& places() const { return places_; }
    Place all() const;         // of them together. For drawing it is the mean
    double slowest() const;    // pictures a second, if all took as long as the slowest hundredth of them
    double late() const;       // the part of them that came late, from 0 to 1
    double hardest() const;    // the longest time for drawing that a place needs

private:
    struct Time {
        float seconds;
        bool is_late;
    };
    std::vector<Place> places_;
    std::vector<Time> times_;  // of all pictures
    bool is_there_ = false;    // at the last place
    double last_ = -1;         // when a picture of it came last
};

// How it was drawn.
struct Drawn {
    bool in_hd = false;  // or flat
    Quality quality = Quality::kSmallest;
    int scale = 1;  // pixels in a row for one of the game (view/fitting.h),
    int plain = 1;  // and with how many another quality would begin
};

// What that means for a player: a sentence about a quality, and what would be better for this device, 1 to 4 for a quality as in the options, 0 for the
// flat view, -1 if everything is right as it is.
struct Verdict {
    int text = -1;  // the number of the sentence (language/texts.h), one of options.benchmark.verdict
    Quality quality = Quality::kSmallest;
    int better = -1;
};
Verdict judge(const Benchmark& benchmark, const Drawn& drawn);

}  // namespace beyond
