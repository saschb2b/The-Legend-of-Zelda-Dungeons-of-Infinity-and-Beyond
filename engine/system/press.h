// One key or button.
//
// The device reports changes at any time, the game looks once in each step. What happens in between is not lost: a press that
// begins and ends between two steps still counts as down for the next one, and so do release and press right after each other.
#pragma once

namespace beyond {

class Press {
public:
    // --- What the device reports -------------------------------------------------------------------------------------
    void set(bool held) {
        if (held == held_) return;
        held_ = held;
        if (held) began_ = true;
        else ended_ = true, ignored_ = false;
    }
    // Nobody can tell any more whether it is held.
    void let_go() {
        set(false);
        stays_ = false;
    }
    // A press that is over at once.
    void tap() {
        set(true);
        set(false);
    }

    // --- What the game sees in the present step ----------------------------------------------------------------------
    bool down() const { return down_; }
    bool pressed() const { return pressed_; }
    bool released() const { return released_; }

    void begin_step() {
        const bool before = down_;
        down_ = (held_ && !ignored_) || began_ || stays_;
        pressed_ = began_ || stays_;
        released_ = before && ((ended_ && (began_ || !stays_)) || !down_);
        began_ = ended_ = stays_ = false;
    }
    // A press that began in this step lasts through the next one, too, and that is the step in which it counts as pressed.
    void put_off() {
        stays_ = pressed_;
        pressed_ = false;
    }

    // --- Between two steps -------------------------------------------------------------------------------------------
    bool began() const { return began_; }
    bool is_held() const { return held_; }
    // Whether it goes on from the last one.
    bool goes_on() const { return held_ && !began_; }
    // A press that the game has not seen yet is taken away from it, and only counts again after it was let go. True if there was one.
    bool take_away() {
        if (!began_) return false;
        began_ = false;
        ignored_ = held_;
        return true;
    }
    bool is_ignored() const { return ignored_; }

    // Counts as not touched, until it is let go and pressed again.
    void clear() {
        down_ = pressed_ = released_ = began_ = ended_ = stays_ = false;
        ignored_ = held_;
    }
    // The same, but the game sees that it was released.
    void release() {
        const bool before = down_;
        clear();
        released_ = before;
    }

private:
    bool held_ = false;
    bool began_ = false, ended_ = false;  // since the last step
    bool ignored_ = false;                // until the device reports that it is let go
    bool stays_ = false;                  // for the next step, in which it is pressed
    bool down_ = false, pressed_ = false, released_ = false;
};

}  // namespace beyond
