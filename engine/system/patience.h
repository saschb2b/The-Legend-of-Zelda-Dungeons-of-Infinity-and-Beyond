// How long somebody waits for a server that says nothing, or next to nothing. The other end decides how fast it sends: with a byte now and then
// it could keep the page with "Loading" up for days.
#pragma once

#include <algorithm>
#include <cstdint>

namespace beyond {

class Patience {
public:
    static constexpr uint64_t kLeast = 4096;  // bytes that have to come
    static constexpr double kFor = 30;        // in so many seconds, again and again
    static constexpr double kToBegin = 20;    // and so many more for the first ones, because the server has to be found and asked

    void begin(double now) { *this = Patience(kToBegin + kFor, now); }

    // So many bytes have come since the last call. False when it is over.
    bool lasts(uint64_t count, double now) {
        left_ -= std::clamp(now - before_, 0.0, kLongestTurn);
        before_ = now;
        count_ += count;
        if (count_ >= kLeast) *this = Patience(kFor, now);
        return left_ > 0;
    }

    Patience() = default;

private:
    static constexpr double kLongestTurn = 1;  // seconds between two calls that count. A device that has slept for an hour has not waited for one

    Patience(double left, double now) : left_(left), before_(now) {}

    double left_ = 0, before_ = 0;
    uint64_t count_ = 0;
};

}  // namespace beyond
