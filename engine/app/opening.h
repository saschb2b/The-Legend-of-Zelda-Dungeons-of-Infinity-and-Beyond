// What comes before the game when a player opens the app: the first page, and behind it the original game, which has to come first if it
// is not there yet. When the game is open, the page lies over its first pictures and goes over into the dark in which the title begins.
//
//   opening.start(pack, request);    … and opening.refuse(what, help) if this device cannot play it
//   in every turn of the program's loop, while (opening.goes_on()):
//       opening.work(seconds);
//       if (!opening.step(input)) …      the player wants to end the program
//       opening.draw(window, now);
//       if (opening.ready()) …           the game is opened, which takes a while. Only draw() goes on, where that is possible. Then
//                                        opening.end(), or opening.failed(reason) if the game cannot be used
//   if (opening.covers()) opening.cover(window, now, step);      over every picture of the game
//   opening.renew(error);            whenever there is a new OpenGL context in place of one that was lost
#pragma once

#include <optional>
#include <string>

#include "app/arrival.h"
#include "app/first_page.h"
#include "system/input.h"
#include "system/window.h"

namespace beyond {

class Opening {
public:
    // Needs the window's OpenGL context and the bytes of our additions, which have to stay. A page that cannot be drawn is only missing,
    // and the log says why.
    void start(Bytes pack, const Arrival::Request& request, bool can_lose_context);
    void stop();
    bool renew(std::string& error) { return page_.renew(error); }
    bool goes_on() const { return goes_on_; }

    // Brings the original for so many seconds, if it is not there.
    void work(double seconds);
    // What the player has pressed. False if that is the end of the program.
    bool step(const Input& input);
    // `now` are seconds that go on evenly, also from here to cover().
    void draw(Window& window, double now);
    // Whether the original is there, the page has nothing more to say, and the window has found its size.
    bool ready() const;

    // Instead of a start: something is missing here that the game cannot do without. The page says so until the player presses something.
    void refuse(const char* what, const char* help);

    void end() { goes_on_ = false; }
    // If the file of the game is damaged, it comes once more. Otherwise the page says the reason until the player presses something.
    void failed(const std::string& reason);

    // How the original came here in this start, for the statistics. Nothing if it was there already.
    const std::optional<Arrival::Story>& story() const { return story_; }

    bool covers() const { return !goes_on_ && page_.started(); }
    // Over the picture after this step of the game, counted from 0.
    void cover(Window& window, double now, int64_t step);

private:
    Arrival::Request request_;
    FirstPage page_;
    std::optional<Arrival> arrival_;  // as long as the original is not there
    std::optional<Arrival::Story> story_;
    bool goes_on_ = false;
    bool failed_ = false;             // for good
    Size window_;                     // at the last picture
    int pictures_ = 0;                // since the window has this size
};

}  // namespace beyond
