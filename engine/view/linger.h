// The view lingers on the stair, in the tent and over the last roof. It asks for
// pictures between two steps, and the program draws them (App::linger): the game stands still and never knows, while all that the view moves by itself
// goes on. Whoever presses anything has seen enough.
//
// Plain numbers, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <cstdint>

namespace beyond {

class Linger {
public:
    // While a picture is made: this moment takes so many sixtieths of a second more than the game gives it.
    void ask(int sixtieths) { left_ = is_on_ ? sixtieths : 0, flight_ = 0; }

    void fly(int sixtieths) {
        ask(sixtieths);
        flight_ = left_;
    }

    // Only the flight has a camera on an absolute timeline. The game caps catch-up at
    // four steps, but the camera can go straight to the right point even at ten pictures/s.
    // Recordings use their own step count. Unrecorded tests sample the turn in thirds.
    int advance(int steps, double seconds, bool sample) const {
        if (!flight_) return steps;
        if (sample) return std::min(left_, (flight_ + 2) / 3);
        if (seconds < 0) return steps;
        const double elapsed = std::min(seconds * 60, static_cast<double>(flight_));
        return std::max(0, static_cast<int>(elapsed + 0.5) - (flight_ - left_));
    }

    // Before the next picture: whether the game still waits. Then so many of them have passed until there.
    bool goes_on() const { return left_ > 0; }
    void pass(int sixtieths) {
        left_ = std::max(left_ - sixtieths, 0);
        passed_ += sixtieths;
    }
    void stop() { left_ = 0; }
    // From now on every moment is as short as in the game, as if somebody always pressed something at once.
    void switch_off() { is_on_ = false, stop(); }

    // All of them since the beginning. The view's clock is as much ahead of the game's steps.
    int64_t passed() const { return passed_; }

private:
    bool is_on_ = true;
    int left_ = 0, flight_ = 0;
    int64_t passed_ = 0;
};

}  // namespace beyond
