// What the benchmark counts, and what it says about that: library/benchmark.h with pictures at made up times.
#include "library/benchmark.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "language/keys.h"
#include "language/texts.h"
#include "library/time_spent.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

constexpr double kStep = 1.0 / 60, kLate = 1.5 * kStep, kWork = 0.004;

void check_near(double is, double should_be, const std::string& what) {
    check(std::fabs(is - should_be) <= 1e-5 * std::fabs(should_be), what + ": " + std::to_string(is) + " instead of " + std::to_string(should_be));
}

struct Display {
    Benchmark benchmark;
    double now = 1000;  // the clock begins anywhere

    void show(double seconds, double late_after = kLate, double work = kWork) {
        TimeSpent spent;
        spent.add(TimeSpent::kDrawing, work);
        benchmark.shown(now += seconds, late_after, spent);
    }
    void show(int count, double seconds) {
        for (int i = 0; i < count; i++) show(seconds);
    }
};

// 10, 10, 10 and 50 milliseconds
void check_numbers() {
    Display display;
    display.show(3, kStep);
    check(display.benchmark.places().empty() && display.benchmark.slowest() <= 0 && display.benchmark.all().speed() <= 0, "nothing counts before the first place");
    display.benchmark.enter("The valley");
    display.show(5);  // still dark before
    for (const double seconds : {0.010, 0.010, 0.050, 0.010}) display.show(seconds, kLate, seconds / 5);
    const Benchmark::Place place = display.benchmark.places().front();
    check_same(place.pictures, 4, "the first one has none before it");
    check_near(place.speed(), 50, "4 pictures in 80 ms");
    check_near(place.longest, 0.050, "the longest wait");
    check_near(place.work(), 0.004, "the mean of the work");
    check_near(display.benchmark.slowest(), 20, "the slowest hundredth of a few is the slowest one");
    check_near(display.benchmark.late(), 0.25, "one of four came late");

    // What lies between two places
    display.benchmark.leave();
    display.show(20, 0.3);
    display.benchmark.enter("The hall");
    display.show(9);
    display.show(100, 0.010);
    check_same(display.benchmark.places().size(), size_t{2}, "two places");
    check_near(display.benchmark.places().front().longest, 0.050, "the time in the dark belongs to no place");
    check_near(display.benchmark.places().back().longest, 0.010, "nor to the next one");
    const Benchmark::Place all = display.benchmark.all();
    check_same(all.pictures, 104, "all together");
    check_near(all.speed(), 104 / 1.08, "their mean is that of all pictures, not of the places");
    check_near(all.longest, 0.050, "and the longest wait of all");

    display.show(0.2, kLate, 0.15);
    display.show(0.1, kLate, 0.09);
    check_same(display.benchmark.places().back().why, "drawing 150; elsewhere 50", "why the longest one took so long");
}

void check_slowest() {
    Display display;
    display.benchmark.enter("A village");
    display.show(1, kStep);
    display.show(989, kStep);
    display.show(11, 0.1);
    check_near(display.benchmark.slowest(), 10, "10 of 1000");
    check_near(display.benchmark.late(), 0.011, "11 were late");

    Display less;
    less.benchmark.enter("A village");
    less.show(1, kStep);
    less.show(996, kStep);
    less.show(4, 0.1);
    check_near(less.benchmark.slowest(), 10 / (4 * 0.1 + 6 * kStep), "fewer than a hundredth were late, and the others count with them");

    // With 165 refreshes a second a picture stays for two or three of them. None of them is late, so none is slow.
    Display fast;
    fast.benchmark.enter("A village");
    fast.show(kStep);
    for (int i = 0; i < 400; i++) fast.show((i % 4 == 3 ? 2 : 3) / 165.0, 3.5 / 165);
    check_near(fast.benchmark.slowest(), 60, "a display with 165 Hz");
    check_near(fast.benchmark.all().longest, 3 / 165.0, "the longest one all the same");

    // Somebody looked at something else.
    Display away;
    away.benchmark.enter("A village");
    away.show(50, kStep);
    away.benchmark.interrupt();
    away.show(30);
    away.show(50, kStep);
    check_near(away.benchmark.all().longest, kStep, "that nobody could see it for half a minute does not count");
    check_same(away.benchmark.all().pictures, 99, "all the others do");
}

void check_drawing() {
    Benchmark benchmark;
    benchmark.set_drawing(1);
    check(benchmark.places().empty() && benchmark.all().drawing <= 0, "no place, no time");
    benchmark.enter("One");
    benchmark.set_drawing(0.002);
    benchmark.enter("Two");
    benchmark.enter("Three");
    benchmark.set_drawing(0.004);
    check_near(benchmark.all().drawing, 0.003, "the mean of those that were measured");
    check_near(benchmark.hardest(), 0.004, "the hardest one");
}

// A display that shows `late` of a hundred pictures too late, and a device that needs so long to draw one and is at work so long for all of it.
Verdict judge_with(double drawing, int late, const Drawn& drawn, double work = kWork) {
    Display display;
    display.benchmark.enter("A place");
    display.show(1, kStep);
    for (int i = 0; i < 100; i++) display.show(i < late ? 2 * kStep : kStep, kLate, work);
    display.benchmark.set_drawing(drawing);
    return judge(display.benchmark, drawn);
}

void check_verdicts() {
    const Drawn flat, low = {true, Quality::kSmallest, 2, 4}, medium = {true, Quality::kLight, 4, 4}, high = {true, Quality::kFull, 4, 4}, best = {true, Quality::kBest, 4, 4};
    const Texts english;
    const auto is = [&](const Verdict& verdict, const char* text, int better, const std::string& what) {
        const auto name = [&](int quality) { return english.say(Texts::find_key("options.hd2d_quality." + std::to_string(quality + 1))); };
        const std::string quality = name(static_cast<int>(verdict.quality) + 1), other = name(std::max(verdict.better, 0));
        check_same(english.say(verdict.text, {{value::quality, quality}, {value::better, other}}), text, what);
        check_same(verdict.better, better, what);
    };
    is(judge_with(0.0030, 0, high), "High runs smoothly here. Best would, too.", 4, "time for more");
    is(judge_with(0.0045, 0, high), "High runs smoothly here.", -1, "no time for more");
    is(judge_with(0.0090, 2, high), "High runs smoothly here.", -1, "two of a hundred may be late");
    is(judge_with(0.0005, 0, medium), "Medium runs smoothly here. High would, too.", 3, "whether there is time for the best one shows only the full one");
    is(judge_with(0.0090, 0, medium), "Medium runs smoothly here.", -1, "just enough");
    is(judge_with(0.0005, 0, low), "Low runs smoothly here. High would, too.", 3, "from the smallest one, which has fewer pixels");
    is(judge_with(0.0015, 0, low), "Low runs smoothly here. Medium would, too.", 2, "less time");
    is(judge_with(0.0095, 0, low), "Low runs smoothly here.", -1, "none");
    is(judge_with(0.0095, 0, best), "Best runs smoothly here.", -1, "there is nothing better");
    is(judge_with(0, 0, high), "High runs smoothly here.", -1, "nobody has measured it");

    is(judge_with(0.0150, 30, best), "High would be smooth here.", 3, "one less");
    is(judge_with(0.0150, 30, high), "Medium would be smooth here.", 2, "one less than that");
    is(judge_with(0.0400, 90, best), "Medium would be smooth here.", 2, "two less");
    is(judge_with(0.0400, 90, medium), "Low would be smooth here.", 1, "it has fewer pixels, too");
    is(judge_with(0.2000, 100, high), "Low would be faster here.", 1, "nothing is enough");
    is(judge_with(0.0200, 100, low), "The flat view would be faster here.", 0, "below the smallest one");
    is(judge_with(0.0030, 30, high), "High is not too much for this device. Something else kept it busy.", -1, "the chip has time enough");
    is(judge_with(0.0030, 30, high, 0.030), "Low would be faster here.", 1, "but the processor has none");

    is(judge_with(0.0030, 0, flat), "The flat view runs smoothly here.", -1, "the flat view");
    is(judge_with(0.0300, 50, flat), "The flat view is the fastest one, but it is not quite smooth here.", -1, "there is nothing below it");
}

}  // namespace

int main() {
    check_numbers();
    check_slowest();
    check_drawing();
    check_verdicts();
    return result();
}
