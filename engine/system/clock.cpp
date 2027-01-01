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
constexpr double kFastestDisplay = 500;      // refreshes per second
constexpr int kMostSteps = 4;                // before one picture. More would only make a slow device slower

}  // namespace

double Clock::now() {
    return static_cast<double>(SDL_GetPerformanceCounter()) / static_cast<double>(SDL_GetPerformanceFrequency());
}

void Clock::sleep([[maybe_unused]] double seconds) {
#if defined(_WIN32) || defined(__WIIU__)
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

static bool is_whole(double number) { return std::fabs(number - std::round(number)) < 1e-6; }

double Clock::steps_per_picture() const {
    const double refresh = steps_per_refresh(), least = limit_ > 0 ? speed_ / limit_ * fast_forward_ : 0;
    return least > 1.01 * refresh ? least : refresh;
}

double Clock::least_time() const { return std::floor(steps_per_picture() / steps_per_refresh() + 1e-6) * period_; }

bool Clock::is_uneven() const {
    const double least = steps_per_picture();
    return least > 0.99 && is_faster() && !is_whole(least / steps_per_refresh());
}

// Where the pictures belong to their steps there are never more of them than steps.
double Clock::pace() const {
    const double least = steps_per_picture();
    return least > steps_per_refresh() && (every_ > 0 || least > 0.99) ? least * std::max(every_, 1) : 0;
}

// The first picture after a change is due at once. All of them are due where the steps are, or a simple part of the way between two, so that one of them can
// show just what the game has.
void Clock::keep_pace() {
    const double wanted = pace();
    if (std::exchange(pace_, wanted) == wanted || wanted == 0) return;
    if (const int below = parts()) due_ = std::floor(due_ * below + 1e-6) / below;
    next_ = due_;
}

// Steps from one picture to the next
double Clock::between() const { return pace_ > 0 ? pace_ : every_ * steps_per_refresh(); }

double Clock::refreshes_for(bool least) const {
    const double refreshes = pace_ > 0 ? pace_ / steps_per_refresh() : std::max(every_, 1);
    return least ? std::floor(refreshes + 1e-6) : std::ceil(refreshes - 1e-6);
}

// A picture comes after every p/q of a step, in lowest terms. Gives q, or 0 if there is no such simple relation.
int Clock::parts() const {
    const double each = between();
    for (int below = 1; below <= 6; below++) {
        if (is_whole(each * below)) return below;
    }
    return 0;
}

void Clock::set_every(int refreshes) {
    if (refreshes == every_) return;
    every_ = refreshes;
    waited_ = 0;
}

// Where the display and the game meet again and again, one of the pictures shows just what the game has. Otherwise none of them must come too early. With a
// limit that does not meet the display one comes up to a refresh after it was due.
double Clock::part() const {
    const int below = parts();
    const double refresh = steps_per_refresh(), after = pace_ > 0 && !is_whole(pace_ / refresh) ? refresh : 0;
    return std::min(due_ + (below > 0 ? std::max(1.0 / below - after, 0.0) : 0), 1.0);
}

bool Clock::goes_on() const {
    const double refresh = steps_per_refresh();
    return every_ > 0 && due_ + (pace_ > 0 ? std::ceil((next_ - due_) / refresh - 1e-6) : every_) * refresh < 1 - 1e-6;
}

double Clock::step_stays() const {
    const double each = between();
    return each > 0 ? std::ceil(std::ceil(1 / each - 1e-6) * each / steps_per_refresh() - 1e-6) * period_ : longest();
}

// With 60 steps a second a display with 144 Hz has two or three refreshes for each picture, and one with 50 Hz always one.
double Clock::late_after() const {
    const double rate = refresh_rate() > 0 ? refresh_rate() : speed_, pictures = limit_ > 0 ? std::min(limit_, speed_) : speed_;
    return (std::max(std::ceil(rate / pictures - 0.05), 1.0) + 0.5) / rate;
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

// A swap that does not block tells us nothing about the refresh rate. Time the reported refreshes ourselves on a fast display.
// Otherwise wait a little less than a step, so if the display does wait after all it soon sets the pace.
void Clock::go_by_time() {
    base_ = period_ = reported_ > 0 && reported_ * speed_ < 0.95 ? reported_ : 1 / kPicturesPerSecond;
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

// Without a blocking swap the last picture stays on the screen by itself. Wait until the next refresh.
int Clock::skip_picture() {
    if (called_) rest_ = period_;
    else if (by_time_ && !trying_) rest_ = std::max(1 - late_, 0.1) * period_;
    return 0;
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
        pace_ = next_ = pace();
        return 1;
    }

    // A probe normally repeats the last picture without sleeping. With pictures in between there may be no copy,
    // and measuring our own sleeps would mistake the timer for the display.
    if (by_time_ && !called_ && every_ > 0 && trying_) {
        trying_ = false;
        pictures_ = interval_count_ = 0;
    }
    if (!by_time_ || trying_) measure(passed);
    late_ += passed / period_;
    if (by_time_) {
        if (late_ < (called_ ? 0.75 : 0.995)) {
            if (called_ || !trying_) rest_ = (1 - late_) * period_;
            return 0;
        }
        if (!called_ && every_ == 0 && ++pictures_ == next_try_) trying_ = true;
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
    // For timed refreshes keep the entire remainder. Discarding even a fraction of each oversleep slows the game.
    if (!by_time_ || period_ != reported_) late_ -= forgotten;
    if (!by_time_) period_ = std::clamp(period_ * (1 + 0.05 * forgotten), 0.95 * base_, 1.05 * base_);

    waited_ += refreshes;
    keep_pace();
    const double refresh = steps_per_refresh();
    if (pace_ > 0) {
        const double over = (due_ + waited_ * refresh - next_) / pace_;
        if (over < -1e-6) return skip_picture();
        missed_ = every_ > 0 ? static_cast<int>(over * pace_ / refresh + 1e-6) : 0;
        next_ += pace_ * (std::floor(over + 1e-6) + 1);
    } else {
        if (waited_ < every_) return skip_picture();
        missed_ = every_ > 0 ? waited_ - every_ : 0;
    }
    due_ += std::exchange(waited_, 0) * refresh;
    const int steps = static_cast<int>(due_ + 1e-6);
    due_ -= steps;
    next_ -= steps;
    if (const int below = every_ > 0 && pace_ == 0 ? parts() : 0) due_ = std::floor(due_ * below + 1e-6) / below;  // after another pace it may be beside them
    if (steps == 0 && !wants_picture()) return skip_picture();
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
