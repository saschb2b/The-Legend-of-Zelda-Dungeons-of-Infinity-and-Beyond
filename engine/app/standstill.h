// The longest times for which the picture stood still in the first seconds of the game, for --time and log.txt. That is where most is read,
// made and translated, and what a player sees first.
#pragma once

#include <algorithm>
#include <iterator>

namespace beyond {

class Standstill {
public:
    static constexpr double kFirst = 20;  // so many seconds, from the first picture on
    struct Still {
        double length = 0, at = 0;  // seconds, and when that began: so long after the first picture
    };

    // A picture has come to the display now, by any clock that counts seconds.
    void shown(double now) {
        if (begin_ < 0) begin_ = now;
        if (!is_over_ && last_ >= 0) add({now - last_, last_ - begin_});
        last_ = now;
        is_over_ = is_over_ || now - begin_ >= kFirst;
    }
    // Nobody could see it for a while.
    void interrupt() { last_ = -1; }

    bool is_over() const { return is_over_; }  // these seconds are
    const Still (&longest() const)[3] { return longest_; }

private:
    void add(const Still& still) {
        Still* const shorter = std::find_if(std::begin(longest_), std::end(longest_), [&](const Still& other) { return other.length < still.length; });
        if (shorter == std::end(longest_)) return;
        std::move_backward(shorter, std::end(longest_) - 1, std::end(longest_));
        *shorter = still;
    }

    double begin_ = -1, last_ = -1;
    Still longest_[3];
    bool is_over_ = false;
};

}  // namespace beyond
