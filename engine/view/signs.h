// What the game's scripts write beside things and people, over the finished picture: a price, the word for a button, what somebody says. It belongs to a
// place in the rooms, and so it goes with that in the pictures between two steps (between.h). It does so by whole pixels of the window. Then its letters
// are as sharp as ever, and it is never more than half of one away from where it should be.
#pragma once

#include <cstddef>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

class Signs {
public:
    void clear();
    // The next step, so many after the last one, in a window that has so many pixels for one of the game.
    void begin(int passed, double pixel);
    // Another one of this step, which fills this box of the window. `whose` and `which` tell it from the others. Gives how far it is to be moved in a picture that
    // lies so many steps before the newest one.
    struct Box {
        double left = 0, top = 0, width = 0, height = 0;
    };
    Graphics::Shift add(int whose, int which, const Box& box, float early);
    // The same for all of them, in their order.
    const std::vector<Graphics::Shift>& look_back(float early);
    size_t memory() const;

private:
    struct Sign {
        int whose = 0, which = 0;
        double left = 0, top = 0;     // where it is drawn, before that is rounded,
        double middle = 0, row = 0;   // its middle, which stays when it gets longer,
        double across = 0, down = 0;  // and how far this has come in a step
    };
    static Graphics::Shift shift_of(const Sign& sign, float early);

    std::vector<Sign> signs_, last_;
    std::vector<Graphics::Shift> shifts_;
    int passed_ = 1;
    double pixel_ = 0;
};

}  // namespace beyond
