// What an effect leaves on the floor for a while, like the black spot of an explosion. It is painted into the flat picture of that floor,
// pixel by pixel, so it lies in the same light and between the same stones as everything there.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

class Marks {
public:
    void clear() { all_.clear(); }
    // A burnt spot around a place of the room, so many pixels wide to each side.
    void burn(double x, double y, bool low, int half, int life);
    void step();                       // one of the game's
    void fade(int steps);              // all of them are gone then
    void draw(Graphics& graphics, bool low) const;  // onto the picture of a floor, which is the target

private:
    struct Run {                       // pixels side by side
        int x = 0, y = 0, wide = 0;
        uint8_t dark = 0;
    };
    struct Mark {
        bool low = false;
        int age = 0, life = 1;
        std::vector<Run> runs;
    };
    static constexpr size_t kMost = 12;
    std::vector<Mark> all_;
};

}  // namespace beyond
