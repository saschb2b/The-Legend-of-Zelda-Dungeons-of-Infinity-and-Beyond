// How much time there is before a picture for work that nobody waits for, and how much of that work fits into it on this computer.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <functional>

namespace beyond {

// Work is counted in the time that it takes on a PC, in thousandths of a millisecond. This learns how long it takes here.
class WorkPace {
public:
    float work_in(double seconds) const { return static_cast<float>(seconds * 1e6) * counted_ / took_; }
    // That much was done, in so many seconds.
    void add(float counted, double seconds) {
        constexpr float kKept = 0.9f, kSlowest = 50;  // times as slow as the PC. One long wait says little about the others
        if (counted <= 0) return;
        counted_ = counted_ * kKept + counted;
        took_ = took_ * kKept + std::clamp(static_cast<float>(seconds * 1e6), counted / kSlowest, counted * kSlowest);
    }

private:
    float counted_ = 50, took_ = 500;  // of the last times, the latest one counts most. It begins as slow as a small handheld
};

// What is left of a picture's time. The game wants sixty of them in a second.
class SpareTime {
public:
    static constexpr double kPicture = 1.0 / 60, kLeast = 0.0015;  // seconds

    // Before a picture: the steps since the last one took so long.
    void begin(double steps) { steps_ = steps; }
    // And after it: that took so long, without this work.
    void pass(double drawing) { last_[next_++ % kLast] = drawing; }
    // What the picture takes with its steps. Single ones take much longer than all others, so the second longest one of the last few counts.
    double busy() const {
        double sorted[kLast];
        std::copy(last_, last_ + kLast, sorted);
        std::nth_element(sorted, sorted + 1, sorted + kLast, std::greater<double>());
        return steps_ + sorted[1];
    }
    // So much of one that takes no longer than this. Where nothing is left of it, because the pictures are slower, the display shows only every second
    // one of the game's anyway, or every third, and then there is time until the next of these.
    double left(double longest) const {
        constexpr double kReserve = 0.002;
        double left = longest - busy() - kReserve;
        while (left < kLeast) left += kPicture;
        return left;
    }

private:
    static constexpr int kLast = 5;
    double last_[kLast] = {0.01, 0.01, 0.01, 0.01, 0.01}, steps_ = 0;
    unsigned next_ = 0;
};

}  // namespace beyond
