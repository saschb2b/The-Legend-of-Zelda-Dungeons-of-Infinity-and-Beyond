// Pictures between two steps, for a display that is faster than the game (view/between.h): when they come. The game knows nothing of them. The options and
// the log call this "smooth motion".
#include <algorithm>
#include <cmath>
#include <vector>

#include "app/app.h"
#include "core/log.h"
#include "system/platform.h"
#include "system/power.h"

namespace beyond {

// More pictures need more power. So as long as the player has not chosen they are only there while the device has a cable.
bool App::wants_between() {
    const SmoothChoice::Wish wish = window_.smooth.wish;
    if (wish != SmoothChoice::kAutomatic || options_.counted()) return wish != SmoothChoice::kOff;
    constexpr double kEvery = 10;  // seconds
    if (const double now = Clock::now(); now >= next_look_) {
        next_look_ = now + kEvery;
        const Power power = power_of_device();
        on_battery_ = power == Power::kBattery || (power == Power::kUnknown && !has_windows());
    }
    return !on_battery_;
}

// So many pictures a second at most from now on (NovaLimit.gml). What was found out about the time for them is about others then.
void App::limit_pictures(int limit) {
    if (limit == clock_.limit()) return;
    clock_.set_limit(limit);
    extra_ = {};
    if (!options_.reports()) return;
    if (limit > 0) log_line("Step %lld, at most %d pictures a second", static_cast<long long>(steps_), limit);
    else log_line("Step %lld, as many pictures as the display shows", static_cast<long long>(steps_));
}

// After how many refreshes there is a picture from now on, or after how many of the distances that the player's limit allows.
void App::set_pace_between() {
    // The benchmark says how fast a device is, so it has the same to do everywhere.
    const bool is_free = !options_.counted() && !(begun_ && play_.about().journey.is_on);
    limit_pictures(is_free ? window_.limit : 0);
    if (begun_) play_.about().pace.limit(clock_.limit() > 0 && clock_.limit() < clock_.speed());
    const double steps = clock_.steps_per_picture(), time = clock_.least_time();
    // In a test the display is only faster if it asks for that, and then the options know of it. How many pictures come is something else there (--between).
    const bool is_there = clock_.is_faster() && (options_.display > 0 || !options_.counted());
    const bool is_faster = is_there && steps < 0.99, wants = is_faster && wants_between();
    if (wants && window_.smooth.state == SmoothChoice::kPossible) extra_ = {};  // whoever switches it on begins anew
    window_.smooth.state = wants ? SmoothChoice::kShown : is_there ? SmoothChoice::kPossible : SmoothChoice::kNowhere;
    const bool title = play_.shows_title();
    if (title_ != title) {
        title_ = title;
        extra_ = {};
    }
    const bool moving = is_free && begun_ && !prepares_ && (title || play_.has_rooms()), can = wants && moving;
    const double picture = moving ? play_.picture_takes() : 0;
    const auto choose = [&] { return can ? extra_.every(Clock::now(), time, steps, step_takes_, picture) : 0; };
    const int before = clock_.every();
    int every = choose();
    if (can && !title && every != 1 && play_.draw_less()) {
        extra_ = {};
        every = choose();
        if (options_.reports()) log_line("Step %lld, smooth motion: the picture has fewer pixels now", static_cast<long long>(steps_));
    }
    // A limit may leave no more pictures than steps, and yet they stay for now more and now fewer refreshes. Then each shows the moment at which it comes. That
    // needs no more power than without it.
    if (moving && window_.smooth.wish != SmoothChoice::kOff && clock_.is_uneven()) every = 1;
    clock_.set_every(every);
    if (every == before || !options_.reports()) return;
    constexpr int kLines = 60;
    if (between_.changes++ >= kLines) return;
    const char* why = !is_faster ? steps > clock_.steps_per_refresh() ? "the player wants fewer pictures" : "the display does not come more often" : window_.smooth.wish == SmoothChoice::kOff ? "the player does not want it" :
                      !wants ? "the device runs on its battery" : !can ? "nothing glides here" : "there is no time for more pictures";
    if (every == 0) log_line("Step %lld, smooth motion: off, %s", static_cast<long long>(steps_), why);
    else log_line("Step %lld, smooth motion: %.4g pictures a second. One takes %.1f ms, a refresh %.2f", static_cast<long long>(steps_), clock_.speed() / (every * steps), (step_takes_ + picture) * 1000, clock_.refresh() * 1000);
}

// What the first picture of a step shows
ShownPart App::shown_part() const {
    if (options_.counted()) return {options_.between > 0, 1.0 / (options_.between + 1), options_.between > 0};
    const double waits = clock_.limit() > 0 ? std::max(clock_.step_stays() - 1 / clock_.speed(), 0.0) : 0;
    if (clock_.every() == 0) return {false, 1, false, waits};
    return {true, clock_.part(), clock_.goes_on(), waits};
}

// Another picture of the same step. False if there is none.
bool App::show_between() {
    if (!clock_.wants_picture() || !play_.glides() || opening_.covers()) return false;
    const double begin = Clock::now();
    screen_.begin();
    play_.set_canvas(screen_.framebuffer(), screen_.is_bright());
    if (!play_.draw_again(clock_.part())) return false;
    draw_touch(false);
    const double drawn = Clock::now();
    double ahead = 0;
    if (!clock_.goes_on()) {
        constexpr double kUsed = 0.7;  // of the time until the next one
        const double left = std::max(clock_.shortest() * kUsed - (drawn - begin), 0.0);
        screen_.start_chip();
        play_.work_ahead(left);
        ahead = std::min(Clock::now() - drawn, left);
    }
    spent_.add(TimeSpent::kDrawing, Clock::now() - begin);
    shows_ = static_cast<double>(steps_) - 1 + clock_.part();
    show_screen();
    play_.about().frame_rate.shown(Clock::now(), clock_.longest() + 0.5 * clock_.refresh());
    note_picture(ahead);
    between_.pictures++;
    between_.seconds += drawn - begin;
    return true;
}

// The last picture once more. False if it was not kept.
bool App::show_again() {
    if (!screen_.show_again()) return false;
    if (display_.rate() > 0) display_.show_again();
    return true;
}

// With --time and --between: how long it takes until the chip is through with such a picture, or with the first one of a step
void App::measure_between(double since, std::vector<double>& times) {
    if (!timings_.on() || !play_.glides()) return;
    screen_.wait();
    times.push_back(Clock::now() - since);
}

void App::tell_between() {
    if (display_.rate() > 0) log_line("The pretended display: %s", display_.tell().c_str());
    if (!options_.reports()) return;
    if (between_.pictures == 0) {
        if (!options_.counted()) log_line("Smooth motion: no pictures between two steps. %s", clock_.describe().c_str());
        return;
    }
    log_line("Smooth motion: %lld pictures between two steps, for %.2f ms of the processor each. %d refreshes went by without one that was due", static_cast<long long>(between_.pictures),
             between_.seconds * 1000 / static_cast<double>(between_.pictures), between_.missed);
    if (between_.chip.empty() || between_.first_chip.empty()) return;
    // Something else may keep the chip busy, too: then the quickest tenth says more than the middle.
    const auto one_of = [](std::vector<double> times, double part) {
        std::sort(times.begin(), times.end());
        return times[static_cast<size_t>(part * static_cast<double>(times.size()))] * 1000;
    };
    log_line("Smooth motion: with the graphics chip %.2f ms each (one in ten less than %.2f), and the first one of a step %.2f (%.2f). %.0f KB are kept", one_of(between_.chip, 0.5),
             one_of(between_.chip, 0.1), one_of(between_.first_chip, 0.5), one_of(between_.first_chip, 0.1), static_cast<double>(play_.between_memory()) / 1024);
}

}  // namespace beyond
