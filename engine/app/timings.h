// How long the work of each step took, for --time.
#pragma once

#include <vector>

namespace beyond {

class Timings {
public:
    enum Part { kSteps, kScripts, kCollisions, kDrawing, kDrawingScripts, kGraphicsChip, kParts };

    void switch_on() { on_ = true; }
    bool on() const { return on_; }

    // From the beginning of the program until the first step.
    void set_start(double seconds) { start_ = seconds; }
    void begin_step();
    // More time that the present step spent with a part. kSteps is everything but the drawing, kScripts and kCollisions are
    // parts of it. The drawing counts for the last step before the picture, kDrawingScripts is a part of that. kGraphicsChip is
    // how long the chip went on drawing after the program was done.
    void add(Part part, double seconds);

    // A table with average, median and the slowest step in milliseconds, to the log.
    void print() const;

private:
    bool on_ = false;
    double start_ = 0;
    std::vector<float> steps_[kParts];  // seconds
};

}  // namespace beyond
