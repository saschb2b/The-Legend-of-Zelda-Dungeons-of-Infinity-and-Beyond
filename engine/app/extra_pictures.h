// After how many refreshes of a fast display there is a new picture, if there can be some between the game's steps (view/between.h).
//
// The picture of a whole step never waits for one of them. So they come after every refresh, or on a very fast display after every second or third one if a
// step lasts a whole number of these, and only where the computer has time for them with a reserve. They are also the first to go: sixty at an even distance
// look better than ninety at an uneven one. Where too many are missing there are fewer, or none, and that stays so for some seconds. A few do no harm: a room
// that gets ready takes one or the other away, and then the last picture stays for as long as all of them do on a slower display.
//
// What a picture takes is measured at the start, where something else may have kept the computer busy. So if there should be no time for more of them,
// that is tried from time to time, unless it is far too much. So it is after they had to go, and at the beginning if nobody knows what a picture takes. A
// try is over with the second one that is missing, and the next one comes later.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <cstdint>

namespace beyond {

class ExtraPictures {
public:
    // Before every turn of the program. A refresh takes so many seconds and is worth so much of a step. A step takes so long, and its picture so long after it,
    // or 0 if nobody knows. Gives 0 for no such pictures.
    int every(double now, double refresh, double steps, double step, double picture);
    // There should have been a picture, and there was none.
    void miss(double now);

private:
    static constexpr double kReserve = 0.2;             // of the time for a picture. To go on, half of it is enough
    static constexpr double kFarTooMuch = 1.5;          // times this time
    static constexpr double kMany = 6;                 // so many must not be missing
    static constexpr double kStrict = 1.5;              // In a try only so many
    static constexpr double kMoment = 30, kShortest = 5, kLongest = 120;  // seconds. After the last two of them more are tried again

    void try_from(double now);
    void rest_from(double now);

    double picture_ = 0;       // for what the rest is true. Another quality begins anew
    int pace_ = 0;             // refreshes from one picture to the next. 0 at the beginning
    bool is_bold_ = false;     // By what is measured there is no time for that, but it was tried
    double next_ = 0;          // when there may be more pictures again,
    double wait_ = kShortest;  // after so long,
    double tried_ = 0;         // and when that was the last time
    double last_ = 0, missed_ = 0;  // when one was missing, and how many that are not forgotten yet
    double forgotten_ = 1;    // in a second, according to how many pictures there are
};

// What the program itself does for a picture. In some steps that is much more than as a rule: a room gets ready, or the driver sees something for the first
// time. That happens once and says nothing about the time for more pictures.
class OwnWork {
public:
    // After every picture of a step: the seconds of work, and how many of them were for rooms
    void add(int64_t step, double work, double rooms);
    bool was_long(int64_t step) const { return step == long_; }

private:
    double usual_ = 0;
    int64_t long_ = -1;
};

}  // namespace beyond
