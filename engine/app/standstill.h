// The longest times for which the picture stood still in the first seconds of the game, for --time and log.txt. That is where most is read,
// made and translated, and what a player sees first.
#pragma once

#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "library/time_spent.h"

namespace beyond {

class Standstill {
public:
    static constexpr double kFirst = 20;  // so many seconds, from the first picture on
    explicit Standstill(double limit = kFirst) : limit_(limit) {}  // 0 until the caller stops
    struct Still {
        double length = 0, at = 0;  // seconds, and when that began: so long after the first picture
        std::string why;            // what the program did in that time (TimeSpent::text)
    };

    // A picture has come to the display now, by any clock that counts seconds, and that was done since the last one.
    void shown(double now, const TimeSpent& spent, const std::vector<std::string_view>& first = {}, bool count = true) {
        if (begin_ < 0) begin_ = now;
        if (count && !is_over_ && last_ >= 0) add(now - last_, last_ - begin_, spent, first);
        last_ = now;
        is_over_ = is_over_ || (limit_ > 0 && now - begin_ >= limit_);
    }
    // Nobody could see it for a while.
    void interrupt() { last_ = -1; }

    bool is_over() const { return is_over_; }  // these seconds are
    const Still (&longest() const)[3] { return longest_; }

private:
    void add(double length, double at, const TimeSpent& spent, const std::vector<std::string_view>& first) {
        Still* const shorter = std::find_if(std::begin(longest_), std::end(longest_), [&](const Still& other) { return other.length < length; });
        if (shorter == std::end(longest_)) return;
        std::move_backward(shorter, std::end(longest_) - 1, std::end(longest_));
        *shorter = {length, at, spent.text(length)};
        const char* between = shorter->why.empty() ? "first draws: " : ", first draws: ";
        for (const auto name : first) (shorter->why += std::exchange(between, ", ")) += name;
    }

    double limit_, begin_ = -1, last_ = -1;
    Still longest_[3];
    bool is_over_ = false;
};

}  // namespace beyond
