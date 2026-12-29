// What the program says about itself in the log: what draws here, how long the start took, when the picture stood still, and how smoothly every place ran.
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>

#include "app/app.h"
#include "core/log.h"
#include "library/device_report.h"

namespace beyond {

// "It is slow" can only be judged with this, and most devices are not here.
void App::tell_graphics() {
    log_line("Graphics: %s, %s, %s, shaders in %s, window of %d x %d pixels, density %.3g, display with %.0f Hz", screen_.maker().c_str(),
             screen_.chip().c_str(), screen_.driver().c_str(), screen_.language(), window_.whole_width(), window_.whole_height(),
             static_cast<double>(window_.touch_screen().density), window_.refresh_rate());
    log_line("%s", window_.curve().describe().c_str());
}

// The game shows itself. How long that took, for the log and for what a player sends us.
void App::tell_start() {
    std::string text;
    const auto add = [&](const char* what, double moment) {
        char part[80];
        std::snprintf(part, sizeof part, "%s%s after %.1f s", text.empty() ? kStarted : ", ", what, moment - start_);
        if (moment > 0) text += part;
    };
    add("first page", page_shown_);
    add("original there", game_there_);
    if (const double waited = game_there_ - page_shown_; page_shown_ > 0 && waited > 1) {
        text += " with " + std::to_string(std::lround(page_pictures_ / waited)) + " pictures a second";
    }
    add("game read", game_read_);
    add("its first picture", Clock::now());
    play_.about().start = text;
    play_.about().opened = Clock::now() - start_;
    if (!options_.log.empty()) log_line("%s", text.c_str());
}

static std::string longest(const Standstill& times) {
    std::string text;
    for (const Standstill::Still& still : times.longest()) {
        if (still.length <= 0) break;
        char part[60];
        std::snprintf(part, sizeof part, "%s%.0f ms after %.1f s", &still == times.longest() ? "" : ", ", still.length * 1000, still.at);
        text += part;
        if (!still.why.empty()) text += " (" + still.why + ")";
    }
    return text;
}

// The title may have waited longer than the first twenty seconds. Keep the whole way to the castle separately.
void App::tell_passage() {
    if (std::exchange(told_passage_, true) || !options_.reports()) return;
    play_.graphics().note_first_drawings(false);
    const std::string text = longest(passage_);
    if (!text.empty()) log_line("The longest standstills since the title opened: %s", text.c_str());
    if (castle_.longest()[0].length > 0) log_line("Of those in the castle after the black stairs: %s", longest(castle_).c_str());
}

void App::tell_standstill() {
    if (std::exchange(told_standstill_, true) || !options_.reports()) return;
    std::string text = "The longest standstills in the first " + std::to_string(std::lround(Standstill::kFirst)) + " seconds: " + longest(standstill_);
    const char* between = ". Pictures waited for these shaders: ";
    for (const std::string_view name : play_.late_shaders()) (text += std::exchange(between, ", ")) += name;
    log_line("%s", text.c_str());
}

// The picture that is on the display now counts for the place that it shows. The log hears of every place that was left, because many
// handhelds end a program without telling it.
void App::keep_pace() {
    Pace& pace = play_.about().pace;
    const double time = now(), late_after = options_.counted() ? 1.5 / clock_.speed() : clock_.late_after();
    pace.shown(time, spent_);
    play_.about().frame_rate.shown(time, late_after);
    play_.about().journey.benchmark.shown(time, late_after, spent_);
    if (!options_.counted()) timings_.shown(time, spent_);
    if (options_.log.empty()) return;
    if (const Pace::Place* const left = pace.take_left(); left && left->seconds >= 1) log_line("%s", describe(*left).c_str());
    if (const Pace::Place* const here = pace.take_come()) {
        log_line("%s%s: %s, %d x %d, %s", kIsAt, here->name.c_str(), play_.looks().c_str(), window_.whole_width(), window_.whole_height(), play_.memory().c_str());
    }
    constexpr double kWhile = 60;
    if (told_pace_ || pace.played() < kWhile) return;
    told_pace_ = true;
    play_.log_report("After a minute of play");
    timings_.print(clock_.late_after());
}

}  // namespace beyond
