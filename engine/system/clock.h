// Time: how many steps the game takes before each picture, and the time that the game sees.
//
// The game runs 60 steps a second whatever the display does. Dividing the time that has passed by the length of a step is not
// enough for that, because the program never wakes up at exactly the same moment: some pictures would bring two steps and
// others none, which the eye sees as stutter. So the clock counts the refreshes of the display. A picture always lasts a whole
// number of them, one if nothing went wrong, and each refresh is worth the same part of a step. A display whose rate is within
// 5 % of the game's speed brings exactly one step with each picture.
#pragma once

#include <cstdint>
#include <string>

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
    bool repeats() const { return !called_ && (trying_ || (pace_ > 0 && !by_time_) || steps_per_refresh() < 0.99); }

    // --- Fewer pictures, for a cooler and quieter device -------------------------------------------------------------------------
    // From now on there are at most so many of them a second, 0 for as many as the display shows. A picture still comes only at a refresh, the first one at
    // which it is due, and until the next one it is shown again. So the display goes on setting the pace, and the program waits for it as always.
    void set_limit(double pictures) { limit_ = pictures; }
    double limit() const { return limit_; }
    // As close as they may follow each other: in steps, and for so many seconds a picture stays at least. A refresh where the limit changes nothing.
    double steps_per_picture() const;
    double least_time() const;
    // Whether a picture for each step or for several of them stays now for more refreshes and now for fewer, because the display's rate is no multiple of the
    // limit. Then motion is only even if each one shows the moment at which it comes (set_every(1)).
    bool is_uneven() const;

    // --- Pictures between two steps (view/between.h) -------------------------------------------------------------------------
    // Whether there can be any: the display is faster than the game, and sets the pace.
    bool is_faster() const { return !called_ && !by_time_ && fast_forward_ == 1 && steps_per_refresh() < 0.99; }
    double steps_per_refresh() const;
    double refresh() const { return period_; }  // seconds
    // From now on there is a picture after every so many refreshes, and steps come only with one of them. 0: a picture belongs to its steps, as always.
    // With a limit it is so many times the distance that this allows.
    void set_every(int refreshes);
    int every() const { return every_; }
    // After steps() gave 0 and there is nothing to wait for: whether a new picture is due, or the last one has to be shown again.
    bool wants_picture() const { return every_ > 0 && waited_ == 0; }
    // So much of the way from the step before to the newest one belongs to a picture that comes now, from 0 to 1. This counts refreshes like the steps,
    // so all pictures have the same distance from each other.
    double part() const;
    // Whether the next picture is due before the next step.
    bool goes_on() const;
    // Whether every refresh has a picture of its own.
    bool is_full() const { return every_ == 1 && pace_ == 0; }
    // For so many seconds a picture stays at least, and at most. And as long it may take until one brings a new step.
    double shortest() const { return refreshes_for(true) * period_; }
    double longest() const { return refreshes_for(false) * period_; }
    double step_stays() const;
    // So many refreshes went by before the last call of steps() in which there should have been a picture.
    int missed() const { return missed_; }

    // The display's refreshes per second, for messages: as the system reports them. A browser does not, so there it is the highest rate at
    // which it has called us regularly, because a slow device misses some of them. 0 if nobody knows.
    double refresh_rate() const { return called_ ? called_at_best_ : reported_ > 0 ? 1 / reported_ : 0; }
    std::string describe() const;  // this and what is counted, for the log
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

    double pace() const;
    void keep_pace();
    double between() const;
    double refreshes_for(bool least) const;
    int parts() const;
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
    int every_ = 0, waited_ = 0, missed_ = 0;  // refreshes: between two pictures, since the last one, and too many before it
    double limit_ = 0;          // pictures a second
    double pace_ = 0;           // steps from one of them to the next, as the limit wants it. 0 where that changes nothing
    double next_ = 0;           // when the next one is due then. It counts from where due_ does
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
