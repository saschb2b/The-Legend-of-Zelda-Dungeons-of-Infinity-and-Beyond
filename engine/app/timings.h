// How long the work of each step took, and how regularly the pictures came to the display, for --time.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "library/time_spent.h"

namespace beyond {

class Timings {
public:
    enum Part { kSteps, kScripts, kCollisions, kDrawing, kDrawingScripts, kGraphicsChip, kBetweenPictures, kParts };

    void switch_on() { on_ = true; }
    bool on() const { return on_; }

    // From the beginning of the program until the first step.
    void set_start(double seconds) { start_ = seconds; }
    void begin_step();
    // More time that the present step spent with a part. kSteps is everything but the drawing, kScripts and kCollisions are
    // parts of it. The drawing counts for the last step before the picture, kDrawingScripts is a part of that. kGraphicsChip is
    // how long the chip went on drawing after the program was done.
    void add(Part part, double seconds);
    // The picture of the present step is on the display now, by any clock that counts seconds. What the player sees is the time from
    // one to the next. Nothing for a program that runs as fast as it can.
    void shown(double now, const TimeSpent& spent = {});
    // Nobody could see the game, so the time until the next picture does not count.
    void interrupt() { shown_ = -1; }
    // The next picture comes without a step (App::linger). It belongs to none, so nothing of it is counted.
    void wait() { waits_ = true; }

    // A table in milliseconds: the average, the median, what one step in a hundred takes or exceeds, and the slowest one. From the drawing
    // on pictures are counted and not steps. Below it are the pictures that came more than this many seconds after the one before, and why.
    std::vector<std::string> lines(double late_after) const;
    // The same to the log.
    void print(double late_after) const;

private:
    std::string late_pictures(double late_after) const;

    bool on_ = false;
    bool waits_ = false;  // until the next step
    double start_ = 0;
    double shown_ = -1;
    std::vector<float> steps_[kParts];  // seconds
    std::map<size_t, std::string> why_;  // the picture of this step came late
};

}  // namespace beyond
