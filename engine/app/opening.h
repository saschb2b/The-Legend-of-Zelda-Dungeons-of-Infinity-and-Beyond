// What comes before the game when a player opens the app. If the original game is there, that is only the dark in which the title begins, with its small
// light (app/waiting_light.h), and the title goes on with it. If the original has to come first, or something has to be said, it is our first page
// (app/first_page.h). That one lies over the first pictures of the game as well: its place gets dark, and its name stays there until the title has its own
// at the same place.
//
//   opening.start(pack, texts, request);    … and opening.refuse(what, help) if this device cannot play it
//   in every turn of the program's loop, while (opening.goes_on()):
//       opening.work(seconds);
//       if (!opening.step(input)) …      the player wants to end the program
//       opening.draw(window, input, canvas, now);
//       if (opening.ready()) …           the game is opened, which takes a while. Only draw() goes on, where that is possible. Then
//                                        opening.end(), or opening.failed(reason) if the game cannot be used
//   if (opening.covers()) opening.cover(window, input, canvas, now, step);      over every picture of the game
//   opening.renew(error);            whenever there is a new OpenGL context in place of one that was lost
#pragma once

#include <optional>
#include <string>

#include "app/arrival.h"
#include "app/first_page.h"
#include "app/waiting_light.h"
#include "system/input.h"
#include "system/window.h"

namespace beyond {

class Opening {
public:
    // The bytes of our additions and the texts have to stay. A page that cannot be drawn is only missing, and the log says why.
    void start(Bytes pack, const Texts& texts, const Arrival::Request& request, bool can_lose_context);
    void stop();
    bool renew(std::string& error) { return page_.renew(error) && light_.renew(error); }
    bool goes_on() const { return goes_on_; }

    // Brings the original for so many seconds, if it is not there.
    void work(double seconds);
    bool waits_for_original() const { return arrival_.has_value(); }
    // What the player has pressed. False if that is the end of the program.
    bool step(const Input& input);
    // Into the framebuffer that is bound and stands for the window, `canvas`. `now` are seconds that go on evenly, also from here to cover().
    void draw(Window& window, const Input& input, uint32_t canvas, double now);
    // Whether the original is there, the page has nothing more to say, and the window has found its size.
    bool ready() const;
    bool has_failed() const { return failed_; }

    // Instead of a start: something is missing here that the game cannot do without. The page says so until the player presses something. Both are text::…
    void refuse(int what, int help);

    void end() { goes_on_ = false; }
    // If the file of the game is damaged, it comes once more. Otherwise the page says the reason until the player presses something.
    void failed(const std::string& reason);

    // How the original came here in this start, for the statistics. Nothing if it was there already.
    const std::optional<Arrival::Story>& story() const { return story_; }

    bool covers() const { return !goes_on_ && draws(); }
    // Over the picture after this step of the game, counted from 0.
    void cover(Window& window, const Input& input, uint32_t canvas, double now, int64_t step);
    // For how many steps of the game the player has seen the light that waits. 0 if it was not there.
    int64_t waited(double now) const;
    // Whether they have seen the finished title instead.
    bool has_shown_title() const { return page_.started(); }

private:
    bool draws() const { return page_.started() || light_.started(); }
    void draw_page(Window& window, uint32_t canvas, double now, float darkness = 0, float name = 1);
    void draw_light(const Window& window, const Input& input, uint32_t canvas, double now);
    void say_what_goes_on(double now);

    Bytes pack_;
    const Texts* texts_ = nullptr;
    bool can_lose_context_ = false;
    Arrival::Request request_;
    bool is_quiet_ = false;           // nothing has to come, and there is nothing to say
    bool is_missing_ = false;         // it cannot be drawn
    FirstPage page_;
    WaitingLight light_;
    double lit_ = 0;                  // when that was drawn for the first time
    double silent_ = 0;               // The page says nothing since then,
    bool is_preparing_ = false;       // and at last that the game is being prepared.
    std::optional<Arrival> arrival_;  // as long as the original is not there
    std::optional<Arrival::Story> story_;
    bool goes_on_ = false;
    bool failed_ = false;             // for good
    Size window_;                     // at the last picture
    int pictures_ = 0;                // since the window has this size
};

}  // namespace beyond
