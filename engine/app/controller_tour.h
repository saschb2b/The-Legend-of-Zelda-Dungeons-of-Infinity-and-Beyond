// `beyond --controllers FILE`: no game, but one question after the other about the controller in the player's hands, on the first page. The file gets
// what came of each on its way from the device to the game (system/controller_report.h). App::ask_about_controllers() does the rest.
// With --hidden and --steps nobody has to answer: then the file tells whether the controller can be opened and what it sends by itself.
#pragma once

#include <string>

#include "app/first_start.h"

namespace beyond {

class ControllerTour {
public:
    // The file's name is for the last page.
    explicit ControllerTour(std::string file) : file_(std::move(file)) {}

    // The question as a player reads it, and the page with it.
    const char* question() const;
    FirstStart::Page page() const;
    // Whether the controller has to shake now.
    bool shakes() const;
    // Whether nothing is asked any more.
    bool is_over() const;

    // Goes on when everything that it has asked for has been pressed and a moment has passed, after a while if some of it is missing, or when the player
    // leaves it out. True if there is another question then. `now` are seconds of any clock, `pressed` is whether something begins to be pressed.
    bool update(double now, bool pressed, bool leaves_out);

private:
    const std::string file_;
    int number_ = 0, presses_ = 0;
    double begin_ = 0, last_ = -1;  // when the question came, and the last press
};

}  // namespace beyond
