// What happens to the window while the game runs: somebody closes it, and in a test turns or pulls it.
#include <SDL.h>

#include <algorithm>
#include <utility>

#include "app/app.h"
#include "core/log.h"

namespace beyond {

// Whoever closes the window is asked first, as in the menu of the game, if a part of the adventure would be lost. Then the game goes on until they answer.
bool App::asks_before_end() {
    if (!window_.closed_by_player() || !begun_ || !play_.asks_before_end()) return false;
    window_.stay();
    was_asked_ = true;
    return true;
}

// Only what the player does says whether they see the picture. That it gets to the display is worth something, too.
void App::judge_hdr() {
    HdrChoice& hdr = window_.hdr;
    if (std::exchange(hdr.stays, false)) hdr_trial_.trust();
    if (!hdr.wanted) hdr_trial_.leave();
    hdr_trial_.walk(std::exchange(hdr.walked, 0), hdr.state == HdrChoice::kShown);
    if (std::exchange(hdr.arrives, false)) hdr_trial_.see();
    hdr.looks = hdr_trial_.looks();
}

// A test window is already hidden. Send the events a phone gets when another app comes to the front.
void App::pretend_minimized() {
    const double now = Clock::now();
    if (now < restore_at_) return;
    const bool away = restore_at_ == 0;
    SDL_Event event{};
    event.type = SDL_WINDOWEVENT;
    event.window.event = away ? SDL_WINDOWEVENT_FOCUS_LOST : SDL_WINDOWEVENT_FOCUS_GAINED;
    SDL_PushEvent(&event);
    event.type = away ? SDL_APP_WILLENTERBACKGROUND : SDL_APP_DIDENTERFOREGROUND;
    SDL_PushEvent(&event);
    if (away) restore_at_ = now + minimize_seconds_;
    else minimize_at_ = -1;
    log_line("Window: %s at step %lld", away ? "minimized" : "restored", static_cast<long long>(steps_));
}

// For tests: the phone is turned now, or the window pulled or closed
void App::change_window() {
    const auto is_due = [this](int64_t step) { return step <= steps_; };
    if (const auto close = std::find_if(options_.closings.begin(), options_.closings.end(), is_due); close != options_.closings.end()) {
        options_.closings.erase(close);
        window_.click_cross();
    }
    const auto turn = std::find_if(options_.turns.begin(), options_.turns.end(), is_due);
    const auto pull = std::find_if(options_.pulls.begin(), options_.pulls.end(), [this](const Options::Pull& one) { return one.step <= steps_; });
    if (turn != options_.turns.end()) {
        options_.turns.erase(turn);
        window_.turn_phone();
    } else if (pull != options_.pulls.end()) {
        window_.pull(pull->width, pull->height);
        options_.pulls.erase(pull);
    } else {
        return;
    }
    take_events(window_, input_);
}

}  // namespace beyond
