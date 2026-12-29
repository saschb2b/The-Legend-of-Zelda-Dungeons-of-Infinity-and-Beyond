// Some drivers do most of their work only on the first drawing, again on every start. Try the small shaders before asking for a large one.
#pragma once

#include <cstdlib>
#include <string>

namespace beyond {

class DriverTrial {
public:
    // Apple's slow translator took 4.4 seconds for all four on an M1. Leave room for a faster processor on the same path. Quick drivers take under a second.
    static constexpr double kLimit = 2.5;
    static constexpr int kCount = 4;

    // HD2DMeasured is a test of the chip. Only HD2DSlow records these drawings, including a zero for a quick driver.
    void read(const std::string* view, const std::string* slow) {
        flat_ = view && std::atof(view->c_str()) != 1;
        slow_ = slow && std::atoi(slow->c_str()) > 0;
        known_ = slow_ || (slow && (*slow == "0" || *slow == "0.000000"));
    }

    bool needs_picture() const { return !known_ && !slow_ && count_ < kCount; }
    void took(double work, double elapsed, bool drew = true) {
        work_ += work;
        elapsed_ += elapsed;
        ++count_;
        if (!drew || work_ >= kLimit) slow_ = flat_ = true;
    }
    bool slow() const { return slow_; }
    bool flat() const { return flat_; }
    double work() const { return work_; }
    double elapsed() const { return elapsed_; }
    int count() const { return count_; }

private:
    bool known_ = false, slow_ = false, flat_ = false;
    double work_ = 0, elapsed_ = 0;
    int count_ = 0;
};

}  // namespace beyond
