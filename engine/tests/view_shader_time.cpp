// When there is time for shaders that nobody waits for yet (view/shader_time.h).
#include <algorithm>
#include <cmath>

#include "system_checks.h"
#include "view/shader_time.h"

using namespace beyond;

namespace {

constexpr double kPicture = 1.0 / 60;

// So many parts get done in ten seconds of such a moment, and how long the longest standstill is.
struct Work {
    int parts = 0;
    double longest = 0;
};

// Every part takes the program so many seconds.
Work work(ShaderTime& time, ShaderTime::Moment moment, double part, double& now) {
    Work work;
    for (const double end = now + 10; now < end;) {
        const double begun = now;
        if (time.begin(moment, now, 0)) {
            do {
                now += part;
                work.parts++;
            } while (time.goes_on(now));
        }
        work.longest = std::max(work.longest, now - begun);
        now = begun + kPicture * std::ceil((now - begun + 0.001) / kPicture);
    }
    return work;
}

// The system takes them at once and says that it translates them on the side, but the picture comes so much later for each.
Work beside(ShaderTime& time, ShaderTime::Moment moment, double later, double& now) {
    Work work;
    int under_way = 0;
    for (const double end = now + 10; now < end;) {
        const double begun = now;
        int more = 0;
        if (time.begin(moment, now, under_way)) {
            for (bool goes_on = true; goes_on && more < time.at_once(); more++) goes_on = time.goes_on(now += 0.0001);
            under_way = more;
        }
        work.parts += more;
        work.longest = std::max(work.longest, more * later);
        now = begun + kPicture + more * later;
    }
    return work;
}

void test_short() {
    double now = 1;
    ShaderTime time;
    const Work moving = work(time, ShaderTime::kMoving, 0.0004, now), waiting = work(time, ShaderTime::kHeldUp, 0.0004, now);
    check(moving.parts > 4000 && moving.longest < 0.0045, "short parts are done at any time, a few in every picture");
    check(waiting.parts > 3 * moving.parts, "and more of them if somebody waits");
    check(!time.takes_long(), "none of them is seen");
}

void test_long() {
    double now = 1;
    ShaderTime time;
    const Work waiting = work(time, ShaderTime::kHeldUp, 0.060, now);
    check(waiting.parts > 140 && time.takes_long(), "whoever waits gets the long ones one after the other");
    check(work(time, ShaderTime::kMoving, 0.060, now).parts == 0, "they do not come while everything moves");
    const Work at_rest = work(time, ShaderTime::kAtRest, 0.060, now), covered = work(time, ShaderTime::kCovered, 0.060, now);
    check(at_rest.parts > 12 && at_rest.parts < 20 && at_rest.longest < 0.061, "now and then one does while little moves");
    check(covered.parts > 60 && covered.parts < 90, "and behind a page they take half of the time");
}

void test_very_long() {
    double now = 1;
    ShaderTime time;
    work(time, ShaderTime::kHeldUp, 0.3, now);
    check(work(time, ShaderTime::kAtRest, 0.3, now).parts == 0, "what stops everything for longer than a tenth of a second only comes behind a page");
    check(work(time, ShaderTime::kCovered, 0.3, now).parts > 13, "where it does");
}

// Every start of the program is busy with other things too.
void test_first() {
    double now = 1;
    ShaderTime time;
    time.begin(ShaderTime::kHeldUp, now, 0);
    time.goes_on(now += 0.2);
    check(time.takes_long(), "one part took long");
    for (int part = 0; part < 100; part++) {
        time.begin(ShaderTime::kHeldUp, now, 0);
        time.goes_on(now += 0.001);
    }
    check(!time.takes_long() && time.begin(ShaderTime::kMoving, now, 0), "which is forgotten when the others do not");
}

void test_on_the_side() {
    double now = 1;
    ShaderTime time;
    const Work moving = beside(time, ShaderTime::kMoving, 0, now);
    check(moving.parts > 3500 && !time.takes_long(), "where they are really translated on the side there are always some under way");
}

void test_late_pictures() {
    double now = 1;
    ShaderTime time;
    const Work waiting = beside(time, ShaderTime::kHeldUp, 0.050, now);
    check(waiting.parts > 180 && time.takes_long(), "where the picture waits for them, there are as many as long as nobody sees it");
    check(beside(time, ShaderTime::kMoving, 0.050, now).parts == 0, "but none while everything moves");
    const Work covered = beside(time, ShaderTime::kCovered, 0.050, now), at_rest = beside(time, ShaderTime::kAtRest, 0.050, now);
    check(covered.parts > 60 && covered.longest < 0.051, "behind a page one after the other");
    check(at_rest.parts > 12 && at_rest.parts < 25 && at_rest.longest < 0.051, "and only now and then while little moves");
}

}  // namespace

int main() {
    test_short();
    test_long();
    test_very_long();
    test_first();
    test_on_the_side();
    test_late_pictures();
    return result();
}
