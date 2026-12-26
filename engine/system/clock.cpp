#include "system/clock.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <ctime>
#endif

namespace beyond {

namespace {

constexpr double kPause = 0.25;              // seconds. After this the clock starts anew
constexpr double kPicturesPerSecond = 60.2;  // when the display does not set the pace. Why not 60, see go_by_time()
constexpr double kFastestDisplay = 250;      // refreshes per second
constexpr int kMostSteps = 4;                // before one picture. More would only make a slow device slower

}  // namespace

double Clock::now() {
    return static_cast<double>(SDL_GetPerformanceCounter()) / static_cast<double>(SDL_GetPerformanceFrequency());
}

void Clock::sleep([[maybe_unused]] double seconds) {
#if defined(_WIN32)
    if (seconds > 0) SDL_Delay(static_cast<Uint32>(std::lround(seconds * 1000)));
#elif !defined(__EMSCRIPTEN__)
    if (seconds <= 0) return;
    const double whole = std::floor(seconds);
    timespec time;
    time.tv_sec = static_cast<time_t>(whole);
    time.tv_nsec = static_cast<long>((seconds - whole) * 1e9);
    nanosleep(&time, nullptr);
#endif
}

void Clock::set_display(double rate) {
    if (called_) return;
    const double reported = rate > 0 ? 1 / rate : 0;
    next_try_ = kFirstTry;
    if (reported == reported_ && last_ >= 0) {
        trying_ = by_time_;
        return;
    }
    reported_ = reported;
    count_refreshes(reported > 0 ? reported : 1.0 / 60);
}

void Clock::set_called_by_display() {
    called_ = true;
    go_by_time();
}

void Clock::set_speed(double steps_per_second) {
    if (steps_per_second > 0) speed_ = steps_per_second;
}

// Rates near a simple relation are meant to be exactly that: a display that reports 59 or 119 has 59.94 or 119.88 Hz.
double Clock::steps_per_refresh() const {
    const double ratio = period_ * speed_;
    if (std::fabs(ratio - 1) < 0.05) return fast_forward_;
    for (int below = 1; below <= 6; below++) {
        const double whole = std::round(ratio * below);
        if (std::fabs(whole / below - ratio) < 0.01 * ratio) return whole / below * fast_forward_;
    }
    return ratio * fast_forward_;
}

// A picture comes after every p/q of a step, in lowest terms. Gives q, or 0 if there is no such simple relation.
int Clock::parts() const {
    const double each = every_ * steps_per_refresh();
    for (int below = 1; below <= 6; below++) {
        if (std::fabs(each * below - std::round(each * below)) < 1e-6) return below;
    }
    return 0;
}

void Clock::set_every(int refreshes) {
    if (refreshes == every_) return;
    every_ = refreshes;
    waited_ = 0;
}

// Where the display and the game meet again and again, one of the pictures shows just what the game has. Otherwise none of them must come too early.
double Clock::part() const {
    const int below = parts();
    return std::min(due_ + (below > 0 ? 1.0 / below : 0), 1.0);
}

// With 60 steps a second a display with 144 Hz has two or three refreshes for each picture, and one with 50 Hz always one.
double Clock::late_after() const {
    const double rate = refresh_rate() > 0 ? refresh_rate() : speed_;
    return (std::max(std::ceil(rate / speed_ - 0.05), 1.0) + 0.5) / rate;
}

std::string Clock::describe() const {
    char text[120];
    if (by_time_) std::snprintf(text, sizeof text, "The display has %.4g Hz but does not set the pace", refresh_rate());
    else std::snprintf(text, sizeof text, "The display has %.4g Hz, and %.4g a second are counted", refresh_rate(), 1 / period_);
    return text;
}

void Clock::count_refreshes(double period) {
    base_ = period_ = period;
    by_time_ = trying_ = false;
    late_ = 0;
    interval_count_ = 0;
}

// The clock waits itself. A little too short on purpose: if the display does wait after all, the pictures soon queue up in front
// of it, and then it sets the pace.
void Clock::go_by_time() {
    base_ = period_ = 1 / kPicturesPerSecond;
    by_time_ = true;
    trying_ = called_;
    late_ = 0;
    interval_count_ = 0;
    pictures_ = 0;
}

// Looks for a display whose pictures come regularly, but at another rate than the one that is counted.
void Clock::measure(double passed) {
    intervals_[interval_count_++] = passed;
    if (interval_count_ < kIntervals) return;
    interval_count_ = 0;
    std::sort(intervals_, intervals_ + kIntervals);
    const double middle = intervals_[kIntervals / 2];
    const bool regular = intervals_[kIntervals * 3 / 4] - intervals_[kIntervals / 4] < 0.1 * middle;
    const double refreshes = middle / base_;
    const bool known = !by_time_ && refreshes > 0.5 && std::fabs(refreshes - std::round(refreshes)) < 0.1;
    if (regular && known && 1 / period_ > 0.95 * called_at_best_) called_at_best_ = 1 / period_;
    // Faster than the system reports are only pictures that nothing waits for.
    const double fastest = called_ || reported_ <= 0 ? 1 / kFastestDisplay : reported_;
    if (regular && !known && middle > 0.9 * fastest) {
        count_refreshes(std::max(middle, fastest));
    } else if (trying_ && !called_) {
        trying_ = false;
        pictures_ = 0;
        next_try_ *= 2;
    }
}

int Clock::steps(double now) {
    const double passed = now - last_;
    const bool first = last_ < 0;
    last_ = now;
    rest_ = 0;
    missed_ = 0;
    if (first || passed > kPause) {
        late_ = due_ = 0;
        waited_ = 0;
        return 1;
    }

    if (!by_time_ || trying_) measure(passed);
    late_ += passed / period_;
    if (by_time_) {
        if (late_ < (called_ ? 0.75 : 0.995)) {
            if (called_ || !trying_) rest_ = (1 - late_) * period_;
            return 0;
        }
        if (!called_ && ++pictures_ == next_try_) trying_ = true;
    } else if (late_ < -3.5) {
        // Pictures came several refreshes too early, more than the queue in front of a display takes. So the display was thought
        // to be too slow, or it does not hold the program back at all.
        if (!called_ && reported_ > 0 && base_ != reported_) count_refreshes(reported_);
        else go_by_time();
        rest_ = period_;
        return 0;
    }

    const int refreshes = late_ < 1.75 ? 1 : static_cast<int>(late_ + 0.25);
    late_ -= refreshes;
    // Whole refreshes below 0 are pictures that wait in front of the display. They stay, because the next delay uses them up
    // without being seen. The rest comes from waking up early or late, and from the display not running exactly as thought. It
    // is forgotten in small pieces, and the period follows them.
    const double forgotten = std::clamp(0.1 * (late_ - std::min(std::round(late_), 0.0)), -0.02, 0.02);
    late_ -= forgotten;
    if (!by_time_) period_ = std::clamp(period_ * (1 + 0.05 * forgotten), 0.95 * base_, 1.05 * base_);

    waited_ += refreshes;
    if (waited_ < every_) return 0;
    missed_ = every_ > 0 ? waited_ - every_ : 0;
    due_ += std::exchange(waited_, 0) * steps_per_refresh();
    const int steps = static_cast<int>(due_ + 1e-6);
    due_ -= steps;
    if (const int below = every_ > 0 ? parts() : 0) due_ = std::floor(due_ * below + 1e-6) / below;  // after another pace it may be beside them
    if (steps == 0 && called_) rest_ = period_;  // the browser itself goes on showing the last picture
    return std::min(steps, std::max(kMostSteps, static_cast<int>(2 * steps_per_refresh())));
}

void Clock::start(double now) {
    start_ = now;
    step_begin_ = counted_time_ = stands_since_ = -1;
}

void Clock::stand_still(double now) {
    if (stands_since_ < 0) stands_since_ = now;
}

void Clock::begin_step(double now) {
    if (stands_since_ >= 0) {
        const double stood = now - stands_since_;
        start_ += stood;
        if (step_begin_ >= 0) step_begin_ += stood;
        stands_since_ = -1;
    }
    const double step = 1 / speed_;
    step_length_ = counted_ || step_begin_ < 0 ? step : now - step_begin_;
    step_begin_ = now;
    counted_time_ = counted_time_ < 0 ? 0 : counted_time_ + step;
}

int64_t Clock::microseconds() const {
    return std::llround((counted_ ? std::max(counted_time_, 0.0) : (stands_since_ >= 0 ? stands_since_ : now()) - start_) * 1e6);
}

int64_t Clock::step_microseconds() const { return std::llround(step_length_ * 1e6); }

}  // namespace beyond
