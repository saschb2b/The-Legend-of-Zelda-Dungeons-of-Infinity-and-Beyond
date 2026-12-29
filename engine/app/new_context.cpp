// A new OpenGL context in place of one that was lost, and in it everything again that the last picture was drawn with.
//
// Phones and browsers take one away. On Windows the program asks for another one itself when the player switches HDR on for the first time
// (system/hdr_windows.h), and then it is not only the same again (other_light.cpp). A driver that has never seen the shaders for that light needs some seconds for
// them. So all of it is made in portions, and in between the window answers. The picture from before stays for a moment and says already what goes on, and after that
// the light waits in the dark, as it does before the title.
#include <algorithm>
#include <cmath>
#include <utility>

#include "app/app.h"
#include "core/log.h"
#include "system/clock.h"

namespace beyond {

// Until there is a new one, and everything is in it again, the game stands still, and so does its sound.
bool App::waits_for_context() {
    constexpr double kPart = 0.012;  // of a picture's time
    constexpr double kNextTry = 1;   // seconds. A driver that has just begun anew may refuse the first one, and whoever plays would wait for ever.
    const bool is_there = window_.has_context(), is_new = window_.context() != context_;
    if (is_there && !is_new && renewed_ == 0) return false;
    note_silence();
    sound_.pause(true);
    interrupt();
    if (!is_there) return true;
    const double begin = Clock::now();
    if (is_new || (!is_whole_ && begin > renewed_ + kNextTry)) {
        context_ = window_.context();
        renewed_ = begin;
        is_whole_ = renew();
    }
    if (!is_whole_) return Clock::sleep(0.05), true;  // Another one may come and be better.
    bool goes_on = true;
    while ((goes_on = play_.prepare_again()) && (options_.counted() || Clock::now() - begin <= kPart)) {}
    if (goes_on) return show_light(), true;
    light_.stop();
    is_for_hdr_ = false;
    return false;
}

// Since the last question the window has not answered for so long.
void App::note_silence() {
    const double now = Clock::now();
    if (renewed_ > 0 && asked_ > 0) longest_silence_ = std::max(longest_silence_, now - asked_);
    asked_ = now;
}

// Makes everything again.
bool App::renew() {
    std::string error;
    touch_picture_.forget();
    head_start_.lose();
    light_.stop();  // It has begun in one that is gone as well, and comes back by itself.
    if (screen_.renew(error) && opening_.renew(error) && play_.renew(error)) {
        if (!is_for_hdr_) return true;
        begin_picture();  // Only now anybody knows whether the display takes that light.
        play_.change_light(screen_.framebuffer(), screen_.is_bright());
        return true;
    }
    if (is_whole_) log_line("beyond: the new OpenGL context cannot be used: %s", error.c_str());  // and not once for every try
    return false;
}

// Where the driver knows the shaders from an earlier start all of it takes half a second, and nobody sees this.
void App::show_light() {
    constexpr double kStays = 0.7, kEvery = 1.0 / 30;  // seconds
    constexpr int64_t kSays = 120;                     // steps of the light, after which its word is there. Here it has been from the beginning
    const double now = Clock::now();
    if (!is_for_hdr_ || !window_.visible() || now < renewed_ + kStays || now < lit_ + kEvery) return;
    lit_ = now;
    begin_picture();
    std::string error;
    if (!light_.started() && !light_.start(pack_.bytes(), error, false, languages_.texts.language())) {
        log_line("beyond: nobody can see that HDR is on its way: %s", error.c_str());
        is_for_hdr_ = false;
        return;
    }
    const TouchControls::Part& game = window_.game();
    light_.set_canvas(screen_.framebuffer());
    light_.draw({window_.whole_width(), window_.whole_height()}, {game.x, game.y, game.width, game.height}, kSays + std::llround((now - renewed_) * 60),
                languages_.texts.say(text::start_hdr), play_.made());
    screen_.show();
}

}  // namespace beyond
