// How that moves which closes a door. The game swaps its picture twice, and here something heavy goes from one to the other: a shutter is pulled up, and
// falls when it closes behind him. The lock of a locked door snaps open and drops, while its two halves swing back.
//
// What counts is seen in the step in which the game has it: a shutter is down when he is locked in, and the halves move as soon as the key has turned.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "view/door.h"

namespace beyond {

class DoorMotion {
public:
    // The game's own shutter is half down for so many steps. One that shuts without that falls as long as well.
    static constexpr int kFalls = 9;
    // And a lock is on the floor after so many.
    static constexpr int kDrops = 7;

    explicit DoorMotion(Door::Status status);
    // The game has it like that now, so many steps after the last picture. 0: it waits, and so does this.
    void go(Door::Status status, int steps);

    bool is_locked() const { return is_locked_; }  // it has two halves
    bool is_open() const { return falls_ < 0 && open_ >= 1; }  // nothing is in the opening
    bool is_moving() const { return falls_ >= 0 || (open_ > 0 && open_ < 1); }  // The game has another picture of it.
    bool has_landed() const { return has_landed_; }  // since the last picture
    // How far it is open, from 0 to 1, so many steps before the newest one: a shutter goes up behind its lintel, and halves swing.
    float raised(float early = 0) const;
    float swung(float early = 0) const;

    // The lock on its way to the floor: pixels that it is further down, and how far it has turned around its upper corner, by which it still hung.
    struct Lock {
        double down = 0, turn = 0;
    };
    bool drops_lock() const { return drops_ >= 0; }
    bool has_dropped() const { return has_dropped_; }  // since the last picture
    Lock lock(float early = 0) const;

private:
    float fallen(float early) const;  // how much of its way

    Door::Status status_;
    bool is_locked_;
    float open_, last_;  // in this picture and in the one before, before it is eased,
    int steps_ = 1;      // which was so many steps earlier
    int falls_ = -1;     // for so many steps, or it does not,
    int drops_ = -1;     // and its lock
    bool has_landed_ = false, has_dropped_ = false;
};

}  // namespace beyond
