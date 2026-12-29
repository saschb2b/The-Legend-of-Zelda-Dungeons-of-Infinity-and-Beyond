// What glows by itself in the upper storey of a floor and lights the stone beside it (StoreyMason::glow, StoreyMason::lit): veins, coals, cracks over lava. It is
// alike at any time, or the floor lets it beat: its light swells, sinks more slowly, and may run through the room from the north to the south.
//
// All rooms of a floor keep the same time, so it goes on where he comes into the next one. The game knows nothing of it, and it means nothing.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/mood.h"

namespace beyond {

class StoreyGlow {
public:
    // All that a beat may depend on
    struct Clock {
        int steps = 0;        // since he has come to this floor, 60 in a second
        float calm = 1;       // 0 while somebody fights in his room, and where the boss of the floor lives. From one to the other it goes softly
        int boss_gone = -1;   // so many steps ago that one has died, or -1
        bool is_still = false;  // He wants no light that comes and goes (Lighting::stands_still)
    };
    // How bright it is at such a moment, from 0 to 1. The numbers are those of the corner shader (body_shaders.h).
    struct Beat {
        static constexpr float kAcross = 2.4f;  // A swell takes this many rows to cross a column.
        static constexpr float kUp = 0.13f, kDown = 0.36f;  // Up to this part of the period it swells in one place, and up to that one it sinks again.
        float part = 0, per_row = 0;  // what has gone by of the period at the row 0 of the room, and how far every row is behind the one before it
        float rest = 1, swell = 0;    // so much of its light is always there, and so much more in the middle of a swell
        float at(double row) const;
        float at(double x, double y) const { return at(y + kAcross * x); }
    };
    // How a floor has it (hall.h)
    struct Habit {
        Colour hue;                                    // of its light on the stone beside it
        Beat (*beats)(const Clock& clock) = nullptr;  // nullptr: it is alike at any time
    };

    struct Here {
        int floor = -1;
        bool is_calm = true;   // nobody fights in the room where he is
        bool is_lair = false;  // The boss lives there. Once that one has been awake and is not any more, it is dead.
        bool is_still = false;
    };
    void update(const Here& here, int passed);
    Beat beat(const Habit& habit) const { return habit.beats ? habit.beats(clock_) : Beat{}; }

private:
    int floor_ = -1;
    Clock clock_;
    bool has_fought_ = false;  // with the boss
};

}  // namespace beyond
