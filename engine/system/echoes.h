// Keys and clicks that come of a controller beside its buttons. Those by Valve are a keyboard and a mouse too until a program takes them, and as long as
// Steam runs it types keys and moves the mouse for them, whatever another program does. The same press must not count twice, and the prompts must not
// change to a keyboard that nobody touches.
#pragma once

#include <vector>

union SDL_Event;

namespace beyond {

class Echoes {
public:
    // Whether this event is one of them and does not count. `types`: somebody presses something on such a controller now, `points`: or has a thumb on its
    // pads. What began as one of them is one until it is let go.
    bool take(const SDL_Event& event, bool types, bool points);
    // Nobody can tell any more what is held.
    void forget() { held_.clear(); }

private:
    bool begin(int what, bool is_echo);
    bool end(int what);
    bool goes_on(int what) const;

    std::vector<int> held_;  // places of keys, and the buttons of the mouse below 0
};

}  // namespace beyond
