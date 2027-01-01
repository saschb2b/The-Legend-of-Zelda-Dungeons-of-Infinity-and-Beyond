// The number in the corner of the picture: library/frame_rate.h with pictures at made up times.
#include "library/frame_rate.h"

#include <cmath>

#include "tests/system_checks.h"

using namespace beyond;

namespace {

constexpr double kStep = 1.0 / 60, kLate = 1.5 * kStep;

struct Display {
    FrameRate rate;
    double now = 1000;  // the clock begins anywhere

    void show(double seconds, double late_after = kLate) { rate.shown(now += seconds, late_after); }
    void show_for(double seconds, double each) {
        for (const double end = now + seconds - each / 2; now < end;) show(each);
    }
};

void check_even() {
    Display display;
    check(display.rate.speed() < 0, "nobody knows anything yet");
    display.show(0);
    check(display.rate.speed() < 0, "a single picture says nothing");
    display.show_for(0.45, kStep);
    check(display.rate.speed() < 0, "less than half a second says nothing");
    // No clock is quite even. The number is
    for (int i = 0; i < 600; i++) {
        const double off = 0.002 * std::sin(i * 2.7);
        display.show(kStep + off);
        display.show(kStep - off);
        if (i > 20) check(display.rate.speed() == 60, "60 in step " + std::to_string(i) + ": " + std::to_string(display.rate.speed()));
    }
    check(display.rate.longest() < 0.019 && display.rate.longest() > kStep, "the longest is a little longer than the others");

    // A display with 144 refreshes a second shows a picture two or three times, and both are in time (Clock::late_after).
    Display fast;
    for (int i = 0; i < 300; i++) fast.show((i % 5 < 2 ? 3 : 2) / 144.0, 3.5 / 144);
    check_same(fast.rate.speed(), 60, "a display with 144 Hz");
    FrameRate::Strokes strokes;
    const int count = fast.rate.strokes(strokes);
    for (int i = 0; i < count; i++) check(!strokes[static_cast<size_t>(i)].is_late, "none of them is late");

    Display slow;
    slow.show_for(5, 1 / 30.0);
    check_same(slow.rate.speed(), 30, "half of them");
    check(std::fabs(slow.rate.longest() - 1 / 30.0) < 1e-9, "each of these takes two steps");

    for (const int hz : {90, 120, 240, 360, 500}) {
        Display quicker;
        quicker.show_for(3, 1.0 / hz);
        check_same(quicker.rate.speed(), hz, "each new picture counts");
        check_same(quicker.rate.strokes(strokes), FrameRate::kPlaces, "two seconds of pictures at " + std::to_string(hz) + " Hz");
    }
}

void check_waits() {
    Display display;
    display.show_for(3, kStep);
    display.show(0.4);
    display.show_for(0.55, kStep);
    check(display.rate.speed() > 34 && display.rate.speed() < 40, "a second with a long wait in it: " + std::to_string(display.rate.speed()));
    check(std::fabs(display.rate.longest() - 0.4) < 1e-9, "and that wait");
    display.show_for(1.5, kStep);
    check(display.rate.speed() == 60 && display.rate.longest() < 0.017, "later it is forgotten");

    // For longer than the second itself
    display.show(3);
    check_same(display.rate.speed(), 0, "nothing in the last second");
    check(std::fabs(display.rate.longest() - 3) < 1e-9, "the whole wait, not only what lies in that second");
    display.show_for(0.51, kStep);
    check(display.rate.speed() > 28 && display.rate.speed() < 33, "half a second later there were 30: " + std::to_string(display.rate.speed()));

    // Two numbers a second, however many pictures there are
    int changes = 0;
    long long before = -2;
    for (int i = 0; i < 600; i++) {
        display.show(i % 7 == 0 ? 0.03 : 0.012 + i * 1e-6);
        const long long number = std::llround(display.rate.longest() * 1e9);
        changes += number != before;
        before = number;
    }
    check(changes <= 22, "they change twice a second: " + std::to_string(changes) + " times in 9 seconds");
}

void check_line() {
    Display display;
    FrameRate::Strokes strokes;
    check_same(display.rate.strokes(strokes), 0, "no line yet");
    display.show(0);
    for (int i = 0; i < 10; i++) display.show(kStep);
    display.show(4 * kStep);
    display.show(kStep);
    check_same(display.rate.strokes(strokes), 12, "a stroke for each picture but the first");
    check(strokes[0].place == 119 && strokes[1].place == 118 && strokes[2].place == 114 && strokes[3].place == 113, "one that took four steps has four places");
    check(!strokes[0].is_late && strokes[1].is_late && !strokes[2].is_late, "and is late");
    display.show_for(5, kStep);
    check_same(display.rate.strokes(strokes), 120, "two seconds and no more");
    check_same(strokes[119].place, 0, "the oldest one");
    display.show(9);
    check_same(display.rate.strokes(strokes), 1, "one that took longer than the line");
}

void check_interrupt() {
    Display display;
    display.show_for(2, kStep);
    display.rate.interrupt();
    display.now += 100;
    display.show(0);
    FrameRate::Strokes strokes;
    check_same(display.rate.strokes(strokes), 0, "nobody could see the time before");
    check_same(display.rate.speed(), 60, "the number stays until there is another one");
    display.show_for(0.6, 1 / 20.0);
    check_same(display.rate.speed(), 20, "which knows nothing of the time before");
}

}  // namespace

int main() {
    check_even();
    check_waits();
    check_line();
    check_interrupt();
    return result();
}
