// What goes by in the upper storeys of a floor by itself, with a light: somebody walks past behind the bars with a lantern, or a cart rolls through the dark. It is
// no thing of the game, nobody can reach it, and it means nothing. When it comes `Rare` says (rare.h): soon after he has entered the first room of a floor that
// suits it, and then rarely, never while somebody fights or where a boss is.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/lamps.h"
#include "view/rare.h"

namespace beyond {

struct UpperStorey;

class StoreyMoment {
public:
    // How a floor has it (hall.h)
    struct Habit {
        // Where its light is so many steps after it has come, and how it shines there. It has come `times` before on this floor. False: it has gone by
        using Goes = bool (*)(const UpperStorey& storey, int times, int age, Lamp& lamp);
        // What one sees of it, around the place of that light
        using Body = void (*)(bool fine, std::vector<Corner>& to);
        Goes goes = nullptr;                    // nullptr: nothing does on this floor
        Body body = nullptr;                    // nullptr: one only sees the light
        int apart = 3600, more = 900;           // from where it comes to where it comes again (Rare::Kind), 60 steps in a second and never below 2400
        bool in_light = true, in_dark = false;  // the rooms that suit it
        bool enters = false;                    // Its light falls into the room, too, and not only on what rises over its walls.
    };
    // The room that he is in, by the game's numbers
    struct Here {
        int floor = -1, room = -1;
        bool is_dark = false;
        bool is_calm = true;  // nobody fights there
    };
    void update(const Here& here, const UpperStorey* storey, const Habit& habit, int passed);  // `storey` is that of this room, or nullptr
    void look_back(float early);  // to a picture between two steps, less than 1

    int where() const { return clock_.age() < 0 ? -1 : clock_.where(); }  // the room in which it is, or -1. Only in one it has a light:
    const Lamp& lamp() const { return shown_; }  // where it is in this picture.
    bool enters() const { return enters_; }      // Habit::enters

private:
    Rare clock_;
    bool enters_ = false;
    Lamp lamp_, shown_;  // at the last step, and as it is now
    float way_[3] = {};  // that it goes in a step
};

}  // namespace beyond
