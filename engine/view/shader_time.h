// When a part of the work on shaders may be done that nobody waits for yet. A single one of them can stop everything on the screen for a tenth of a
// second and longer where the system does not translate them on the side. So the longer they take here, the calmer it has to be.
//
// Some systems say that they do it on the side and stand still for it all the same: in a browser the program goes on, but its picture comes late.
// So what a picture takes longer than usual counts as well, as long as some are under way.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <algorithm>

namespace beyond {

class ShaderTime {
public:
    enum Moment {
        kHeldUp,   // Nothing goes on until they are there.
        kCovered,  // A page lies still over everything and nobody does anything, so now and then a picture may come late.
        kAtRest,   // Little moves, and only a long standstill would be seen.
        kMoving,   // Every standstill would.
    };

    // Between two pictures, at this time in seconds, with so many of them under way on the side since the last time. False if nothing should be
    // done now.
    bool begin(Moment moment, double now, int under_way) {
        rule_ = kRules[moment];
        const double picture = now - last_;
        if (last_ > 0 && under_way > 0) {
            longest_ = std::max(longest_, picture - usual_);
            if (picture - usual_ > kSeen) pause_ = now + (picture - usual_) * rule_.pauses;
        } else if (last_ > 0) {
            usual_ += (std::min(picture, 2 * usual_) - usual_) * 0.1;
        }
        begun_ = last_ = now;
        return now >= pause_ && longest_ <= rule_.longest;
    }
    // After every part. False if that was enough for this picture.
    bool goes_on(double now) {
        constexpr double kKept = 0.97;
        longest_ = std::max(now - last_, longest_ * kKept);
        last_ = now;
        const double spent = now - begun_;
        if (spent > kSeen) pause_ = now + spent * rule_.pauses;
        return spent < rule_.most;
    }
    // So many the system may have on the side: one after the other where that is seen.
    int at_once() const { return rule_.pauses == 0 || longest_ < kSeen ? 6 : 1; }
    // Whether the player sees each one that he has to wait for.
    bool takes_long() const { return longest_ > kRules[kMoving].longest; }

private:
    struct Rule {
        double most;     // seconds for a picture. Only a part that takes longer by itself exceeds it,
        double pauses;   // and after that nothing is done for so many times as long.
        double longest;  // Nothing at all is done where the last parts have taken longer than this.
    };
    static constexpr Rule kRules[] = {{0.012, 0, 1e9}, {0.012, 1, 1e9}, {0.003, 9, 0.100}, {0.003, 9, 0.030}};
    static constexpr double kSeen = 0.008;  // so much later a picture comes one too late

    Rule rule_ = kRules[kHeldUp];
    double begun_ = 0, last_ = 0, pause_ = 0;
    double usual_ = 1.0 / 60;  // seconds from the end of this work to the next picture's, while nothing is under way
    double longest_ = 0;       // of the last parts, the latest one counts most
};

}  // namespace beyond
