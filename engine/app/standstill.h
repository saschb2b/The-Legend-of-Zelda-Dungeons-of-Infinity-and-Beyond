// The longest times for which the picture stood still in the first seconds of the game, for --time and log.txt. That is where most is read,
// made and translated, and what a player sees first.
#pragma once

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>

#include "library/time_spent.h"

namespace beyond {

class Standstill {
public:
    static constexpr double kFirst = 20;  // so many seconds, from the first picture on
    struct Still {
        double length = 0, at = 0;  // seconds, and when that began: so long after the first picture
        std::string why;            // what the program did in that time (TimeSpent::text)
    };

    // A picture has come to the display now, by any clock that counts seconds, and that was done since the last one.
    void shown(double now, const TimeSpent& spent) {
        if (begin_ < 0) begin_ = now;
        if (!is_over_ && last_ >= 0) add(now - last_, last_ - begin_, spent);
        last_ = now;
        is_over_ = is_over_ || now - begin_ >= kFirst;
    }
    // Nobody could see it for a while.
    void interrupt() { last_ = -1; }

    bool is_over() const { return is_over_; }  // these seconds are
    const Still (&longest() const)[3] { return longest_; }

private:
    void add(double length, double at, const TimeSpent& spent) {
        Still* const shorter = std::find_if(std::begin(longest_), std::end(longest_), [&](const Still& other) { return other.length < length; });
        if (shorter == std::end(longest_)) return;
        std::move_backward(shorter, std::end(longest_) - 1, std::end(longest_));
        *shorter = {length, at, spent.text(length)};
    }

    double begin_ = -1, last_ = -1;
    Still longest_[3];
    bool is_over_ = false;
};

}  // namespace beyond
