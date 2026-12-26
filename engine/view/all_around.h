// Whether what is built now is to be seen from all sides, for an eye that goes around the player (follower.h). All others look at a room from the
// south, and what looks away from there is left out of its walls and of everything in it.
#pragma once

namespace beyond {

class AllAround {
public:
    static bool is_on() { return on_; }
    static void set(bool on) { on_ = on; }

private:
    static inline bool on_ = false;
};

}  // namespace beyond
