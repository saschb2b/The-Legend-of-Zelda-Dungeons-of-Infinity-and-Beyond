// The mouse that turns an eye behind the player (game/scripts/NovaThird.gml). It is caught in the window for as long as a script asks for its way in every step:
// then it comes to no edge, and nobody clicks beside the game. As soon as none does it is free, as on a page, or when the window loses the focus.
#pragma once

#include <cstdint>

union SDL_Event;

namespace beyond {

// For tests: in every step from the first one until before the second one it goes so far, or one of its buttons is down (Pointers::Button).
struct ScriptedMouse {
    int64_t begin = 0;
    int x = 0, y = 0, button = 0;
    int64_t end = 0;
};

class MouseLook {
public:
    struct Way {
        double x = 0, y = 0;
    };
    // How far it has gone before the present step, to the right and down, in units of the mouse
    Way take();
    bool catches() const { return catches_; }

    // For Input.
    bool handle(const SDL_Event& event);  // true if it belongs to nobody else
    void move(double x, double y);
    void begin_step();
    void let_go();

private:
    Way next_, now_;
    bool asked_ = false, catches_ = false;
};

}  // namespace beyond
