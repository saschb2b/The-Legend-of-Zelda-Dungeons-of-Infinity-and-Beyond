// Time: how many steps the game takes before each picture, and the time that the game sees.
//
// The game runs 60 steps a second whatever the display does. Dividing the time that has passed by the length of a step is not
// enough for that, because the program never wakes up at exactly the same moment: some pictures would bring two steps and
// others none, which the eye sees as stutter. So the clock counts the refreshes of the display. A picture always lasts a whole
// number of them, one if nothing went wrong, and each refresh is worth the same part of a step. A display whose rate is within
// 5 % of the game's speed brings exactly one step with each picture.
#pragma once

#include <cstdint>

namespace beyond {

class Clock {
public:
    // Seconds since some moment in the past, as exact as the system can tell.
    static double now();
    // Lets other programs work for this long. Does nothing in the browser, which must never be blocked.
    static void sleep(double seconds);

    // The refreshes per second that the system reports, 0 if it does not know. To be called again whenever the window or its
    // display changed. The clock notices by itself when the display is slower than that, or when swapping does not wait for it.
    void set_display(double rate);
    // For the browser, which calls the program at each refresh and does not tell its rate. Then the rate is measured, nothing
    // ever has to wait, and set_display() does nothing.
    void set_called_by_display();

    void set_speed(double steps_per_second);
    double speed() const { return speed_; }
    // The game runs this many times as fast, 1 is normal.
    void set_fast_forward(double times) { fast_forward_ = times; }

    // How many steps the game has to take now. To be called once for each turn of the program's loop, with now().
    // After 0 there are two cases. Either rest() is not 0, then there is nothing to do for that many seconds. Or it is 0, then
    // the last picture has to be shown again, so that the display goes on setting the pace.
    // After more than a quarter of a second, or when the steps do not keep up, the missing time is forgotten.
    int steps(double now);
    void interrupt() { last_ = -1; }  // The time until the next call does not count.
    double rest() const { return rest_; }
    // Whether the picture that belongs to these steps may have to be shown again.
    bool repeats() const { return !called_ && (trying_ || steps_per_refresh() < 0.99); }
    // The display's refreshes per second, for messages: as the system reports them. A browser does not, so there it is the highest rate at
    // which it has called us regularly, because a slow device misses some of them. 0 if nobody knows.
    double refresh_rate() const { return called_ ? called_at_best_ : reported_ > 0 ? 1 / reported_ : 0; }
    // A picture that comes so many seconds after the one before is late: more than half a refresh later than such a display wants it.
    double late_after() const;

    // --- The time that the game sees -----------------------------------------------------------------------------------------
    // From now on the game's time is the number of its steps, so that a test always gives the same result.
    void count_steps() { counted_ = true; }
    // To be called at the beginning of the program and at the beginning of every step.
    void start(double now);
    void begin_step(double now);
    // The game waits, and its time stands still from now on until the next step.
    void stand_still(double now);
    // Since start().
    int64_t microseconds() const;
    // Between the beginnings of the present step and the one before.
    int64_t step_microseconds() const;

private:
    static constexpr int kIntervals = 15;
    static constexpr int kFirstTry = 120;

    double steps_per_refresh() const;
    void count_refreshes(double period);
    void go_by_time();
    void measure(double passed);

    double speed_ = 60;
    double fast_forward_ = 1;
    double reported_ = 0;       // seconds from one refresh to the next. 0 if unknown
    double base_ = 1.0 / 60;    // the same if the report was wrong
    double period_ = 1.0 / 60;  // the same exactly, always close to base_
    bool called_ = false;       // by the display
    double called_at_best_ = 0;  // so many times a second

    // When the display does not set the pace, or not yet, steps are due by the time. From time to time the clock then tries
    // whether it does after all.
    bool by_time_ = false;
    bool trying_ = false;
    int pictures_ = 0;          // since the last try
    int next_try_ = kFirstTry;

    double last_ = -1;          // time of the last call
    double late_ = 0;           // refreshes that have passed but are not counted yet. Below 0 when pictures came early
    double due_ = 0;            // steps
    double rest_ = 0;
    double intervals_[kIntervals] = {};
    int interval_count_ = 0;

    bool counted_ = false;
    double start_ = 0;
    double step_begin_ = -1, step_length_ = 0;
    double stands_since_ = -1;  // below 0 while it does not
    double counted_time_ = -1;
};

}  // namespace beyond
