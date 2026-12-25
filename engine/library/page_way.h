// Where a page is asked to go: one direction at a time, however the thumb lies.
//
// A thumb that wants to go down often lands on the corner of a cross, and then the side comes a few steps before the down. A stick comes
// past the side on its way down, too. So a stick is read as a cross first, and a press only counts when it is clear which one was meant:
//
//   In a list, up and down choose a row and the sides change what stands in it. Up and down count at once. A press to the side waits for a
//   moment or until it is let go, and up or down in that time takes it away. After up or down the sides do nothing until all is let go.
//   In a grid all four go to the next field. The first one waits, and if another one comes meanwhile, only that one counts.
//
// A stick that is still turning keeps the press waiting. A button that does something ends the waiting, and the press before it counts first.
#pragma once

#include <cstdint>

namespace beyond {

class PageWay {
public:
    enum class To { kNowhere, kRight, kUp, kLeft, kDown };  // NovaWay() in game/scripts/NovaWay.gml goes by these numbers

    struct Thumb {
        double x = 0, y = 0;                // to the right and down, at most 1 long. A stick begins at 0 behind its dead zone
        bool new_x = false, new_y = false;  // pressed in this step
        bool button = false;                // and one of the buttons that do something
    };

    // What the thumb wants in this step. Whoever asks again in the same step gets the same answer. If nobody asked in the step before, a
    // page has just come, and what has been held down since then was not meant for it.
    To ask(int64_t step, const Thumb& thumb, bool grid);

private:
    struct Rule;
    static const Rule kList, kGrid;

    void read(const Thumb& thumb, const Rule& rule);
    To in_list(To side, To row);
    To in_grid(To side, To row, bool side_is_nearer);
    To wait(const Rule& rule, bool button);
    bool let_go() const { return across_ == To::kNowhere && along_ == To::kNowhere; }

    int64_t step_ = -2;                               // the last one in which somebody asked,
    To answer_ = To::kNowhere;                        // and what the answer was
    To across_ = To::kNowhere, along_ = To::kNowhere;  // the sides of the cross that are down
    double x_ = 0, y_ = 0;                            // where the stick points, 1 long
    bool turning_ = false;
    bool rows_ = false;                               // up or down has been pressed since all was let go
    To waiting_ = To::kNowhere;                       // the press that does not count yet,
    int waited_ = 0;                                  // and for how many steps
};

}  // namespace beyond
