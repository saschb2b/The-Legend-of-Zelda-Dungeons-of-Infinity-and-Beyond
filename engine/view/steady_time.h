// How long a picture takes once the graphics chip is awake. With little to do it runs slowly to save energy, and it notices only after a while that
// there is more: on one laptop a picture took 10 ms at first and 2.8 a moment later. So as many are drawn one right after the other as it takes until
// they no longer get faster.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <vector>

namespace beyond {

class SteadyTime {
public:
    // One more picture took so many seconds.
    void add(double seconds) {
        times_.push_back(seconds);
        spent_ += seconds;
        part_ += seconds;
        if (part_ < kPart) return;
        // Other programs can only make a picture slower, so one of the faster ones counts.
        std::sort(times_.begin(), times_.end());
        const double time = times_[times_.size() / 4];
        steady_ = parts_.empty() || time < this->seconds() * kFaster ? 0 : steady_ + 1;
        parts_.push_back(time);
        is_known_ = (spent_ >= kLeast && steady_ >= kSteady) || spent_ >= kMost;
        times_.clear();
        part_ = 0;
    }
    bool is_known() const { return is_known_; }
    double seconds() const { return *std::min_element(parts_.begin(), parts_.end()); }  // for a picture, as soon as that is known
    const std::vector<double>& parts() const { return parts_; }  // what one took in each of them, for the log

private:
    static constexpr double kPart = 0.05, kLeast = 0.3, kMost = 0.9;  // seconds. A chip looks every tenth of one or so whether it has to run faster
    static constexpr double kFaster = 0.93;  // of the time in the parts before: this is still a difference
    static constexpr int kSteady = 3;        // parts without one

    std::vector<double> times_;  // of the present part
    std::vector<double> parts_;
    double part_ = 0, spent_ = 0;
    int steady_ = 0;  // parts since one was faster than all before
    bool is_known_ = false;
};

}  // namespace beyond
