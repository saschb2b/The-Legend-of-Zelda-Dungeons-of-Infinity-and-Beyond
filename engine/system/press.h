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

    // --- What the game sees in the present step ----------------------------------------------------------------------
    bool down() const { return down_; }
    bool pressed() const { return pressed_; }
    bool released() const { return released_; }

    void begin_step() {
        const bool before = down_;
        down_ = (held_ && !ignored_) || began_;
        pressed_ = began_;
        released_ = before && (ended_ || !down_);
        began_ = ended_ = false;
    }

    // Counts as not touched, until it is let go and pressed again.
    void clear() {
        down_ = pressed_ = released_ = began_ = ended_ = false;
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
    bool down_ = false, pressed_ = false, released_ = false;
};

}  // namespace beyond
