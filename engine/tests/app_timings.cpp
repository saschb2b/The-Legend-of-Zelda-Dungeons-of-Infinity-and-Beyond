// What --time says at the end: app/timings.h.
#include "app/timings.h"

#include "tests/system_checks.h"

using namespace beyond;

namespace {

void check_lines(const std::vector<std::string>& lines, const std::vector<std::string>& wanted, const std::string& what) {
    check_same(lines.size(), wanted.size(), what + ", so many lines");
    for (size_t i = 0; i < lines.size() && i < wanted.size(); i++) check_same(lines[i], wanted[i], what);
}

// 300 steps on a slow device, which leaves out every third picture. Of the others three are bad.
void check_table() {
    Timings timings;
    timings.switch_on();
    timings.set_start(1.5);
    double now = 100;
    for (int step = 0; step < 300; step++) {
        timings.begin_step();
        timings.add(Timings::kSteps, step == 7 ? 0.050 : step >= 297 ? 0.004 : 0.001);
        timings.add(Timings::kScripts, 0.0005);
        now += step == 20 ? 0.9 : step == 100 ? 0.040 : step == 250 ? 0.125 : 0.010;
        if (step % 3 == 2) continue;
        timings.add(Timings::kDrawing, 0.002);
        timings.add(Timings::kDrawing, 0.002);
        timings.shown(now);
    }
    check_lines(timings.lines(0.025),
                {"the start took 1500 milliseconds",
                 "300 steps, in ms           average    median  1 in 100   slowest",
                 "steps                        1.193     1.000     4.000    50.000 in step 7",
                 "their scripts                0.500     0.500     0.500     0.500 in step 0",
                 "their collisions             0.000     0.000     0.000     0.000 in step 0",
                 "drawing                      4.000     4.000     4.000     4.000 in step 0",
                 "from picture to picture     20.176    20.000   125.000   910.000 in step 21",
                 "3 of 199 pictures came late, more than 25 ms after the one before. The longest took 910 ms in step 21 (elsewhere 910), "
                 "125 ms in step 250 (elsewhere 125), 40 ms in step 100"},
                "a slow device");
}

void check_nothing() {
    Timings timings;
    timings.begin_step();
    timings.add(Timings::kSteps, 1);
    timings.shown(1);
    check_lines(timings.lines(0.025), {}, "without --time");
    timings.switch_on();
    check_lines(timings.lines(0.025), {}, "before the first step");
}

void check_pictures() {
    Timings timings;
    timings.switch_on();
    double now = 0;
    const auto show = [&](double later) {
        timings.begin_step();
        timings.shown(now += later);
    };
    show(0);
    for (int i = 0; i < 10; i++) show(1.0 / 60);
    const auto last = [&] { return timings.lines(0.025).back(); };
    check_same(last(), "0 of 10 pictures came late, more than 25 ms after the one before", "an even game");
    timings.interrupt();
    show(20);
    show(1.0 / 60);
    check_same(last(), "0 of 11 pictures came late, more than 25 ms after the one before", "nobody saw it in between");
    for (int i = 0; i < 90; i++) {
        timings.wait();
        timings.add(Timings::kDrawing, 0.5);
        timings.shown(now += 1.0 / 60);
    }
    show(1.0 / 60);
    check_same(last(), "0 of 12 pictures came late, more than 25 ms after the one before", "nor is it late when the game waits");
    for (int i = 1; i <= 7; i++) show(0.030 + i * 0.001);
    check_same(last(), "7 of 19 pictures came late, more than 25 ms after the one before. The longest took 37 ms in step 20, 36 ms in step 19, "
                       "35 ms in step 18, 34 ms in step 17, 33 ms in step 16", "only the worst have their steps");
    check_same(timings.lines(0.025).size(), size_t{7}, "without a line for the drawing, so many lines");
}

}  // namespace

int main() {
    check_table();
    check_nothing();
    check_pictures();
    return result();
}
