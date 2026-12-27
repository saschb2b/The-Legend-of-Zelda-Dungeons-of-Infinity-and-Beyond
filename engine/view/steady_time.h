// How long a picture takes once the graphics chip is awake. With little to do it runs slowly to save energy, and it notices only after a while that
// there is more: on one laptop a picture took 10 ms at first and 2.8 a moment later. So as many are drawn one right after the other as it takes until
// they no longer get faster.
//
// While the first one is drawn a driver may still have work with its shaders, for a tenth of a second or for seconds. So its time decides nothing.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <optional>
#include <vector>

namespace beyond {

// Anything else on the computer can only make a picture slower, so one of the faster times counts. They get another order.
inline double typical(std::vector<double>& times) {
    std::sort(times.begin(), times.end());
    return times[times.size() / 4];
}

// What a picture asks for, if one alone took so long, and so many, one right after the other, took so long. Before it is finished the processor and the
// chip wait for each other, some thousandths of a second on a phone, but only once, however many there are. If something else has disturbed one of the two
// it is at least half of what several took in the mean, and at most what one took.
inline double without_waits(double one, double several, int count) { return std::min(std::max((several - one) / (count - 1), several / count / 2), one); }

// The same for somebody who has time for `most` seconds: draw(count) draws so many and gives the seconds. What takes so much longer that no wait can be the
// reason stays as it is, so nobody stands still for that where every picture takes long.
template <typename Draw>
double time_without_waits(double one, double most, const Draw& draw) {
    constexpr double kLongestWait = 0.025, kAtOnce = 0.05;  // seconds
    constexpr int kSeveral = 3, kSamples = 4;
    if (one > most + kLongestWait) return one;
    std::vector<double> times;
    for (int left = std::clamp(static_cast<int>(kAtOnce / (kSeveral * one)), 1, kSamples); left > 0; left--) times.push_back(draw(kSeveral));
    return without_waits(one, typical(times), kSeveral);
}

class SteadyTime {
public:
    // One more picture took so many seconds.
    void add(double seconds) { add(seconds, seconds); }
    // The same for pictures of different size: what one took in relation to its size, and the seconds that went by.
    void add(double seconds, double spent) {
        times_.push_back(seconds);
        if (!first_) return void(first_ = seconds);
        spent_ += spent;
        part_ += spent;
        if (part_ < kPart) return;
        const double time = typical(times_);
        steady_ = parts_.empty() || time < this->seconds() * kFaster ? 0 : steady_ + 1;
        parts_.push_back(time);
        is_known_ = (spent_ >= kLeast && steady_ >= kSteady) || spent_ >= kMost;
        times_.clear();
        part_ = 0;
    }
    bool is_known() const { return is_known_; }
    double seconds() const { return *std::min_element(parts_.begin(), parts_.end()); }  // for a picture, as soon as that is known
    const std::vector<double>& parts() const { return parts_; }  // what one took in each of them, for the log,
    double first() const { return first_.value_or(0); }          // and the first of all

private:
    static constexpr double kPart = 0.05, kLeast = 0.3, kMost = 0.9;  // seconds. A chip looks every tenth of one or so whether it has to run faster
    static constexpr double kFaster = 0.93;  // of the time in the parts before: this is still a difference
    static constexpr int kSteady = 3;        // parts without one

    std::optional<double> first_;
    std::vector<double> times_;  // of the present part
    std::vector<double> parts_;
    double part_ = 0, spent_ = 0;
    int steady_ = 0;  // parts since one was faster than all before
    bool is_known_ = false;
};

}  // namespace beyond
