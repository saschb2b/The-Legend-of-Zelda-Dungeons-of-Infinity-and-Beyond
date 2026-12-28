// Tries the clock against simulated displays: many rates, noise, hiccups, dropped pictures, queues in front of the display,
// wrong reports, displays that nothing waits for, and all of that changing while the program runs. It looks at what a player
// would see: how many steps each picture brings, and how long it stays. And against a game that waits.
//
//   test_system_clock           names the cases that are worse than they may be, and returns 1 if there are any
//   test_system_clock all       prints one line for each case
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "system/clock.h"

using namespace beyond;

namespace {

// The same chances in every run.
struct Chance {
    uint64_t state = 1;
    double next() {  // 0 to 1
        state = state * 6364136223846793005u + 1442695040888963407u;
        return static_cast<double>(state >> 40) / static_cast<double>(1 << 24);
    }
    double between(double low, double high) { return low + (high - low) * next(); }
    double seldom_large(double middle) { return -middle * std::log(1 - next()); }
};

struct Display {
    double rate = 60;
    double reported = 60;
    enum Kind { kWaits, kDoesNotWait, kBrowser } kind = kWaits;
    int queue = 0;            // finished pictures that may wait in front of the display before swapping has to wait
    double noise = 0.0003;    // seconds that a call comes back late, on average
    double hiccups = 0.01;    // how often it is 1 to 6 ms late
};

struct Work {
    double low = 0.002, high = 0.004;  // seconds for each picture with its steps
    double drops = 0;                  // how often it takes longer, and how much
    double least = 0.010, most = 0.050;
};

// A stretch of time with the same conditions. Its first two seconds do not count, for the clock to find its way, and a short
// one does not count at all.
struct Phase {
    double seconds = 0;
    Display display;
    Work work;
};

struct Picture {
    double at = 0;  // seconds, when the display begins to show it
    int step = 0;
};

// Plays the program's loop.
std::vector<Picture> play(const std::vector<Phase>& phases, Clock& clock) {
    Chance chance;
    std::vector<Picture> shown;
    double time = 100, end = 100;
    int step = 0;
    double reported = -1;
    if (phases[0].display.kind == Display::kBrowser) clock.set_called_by_display();
    for (const Phase& phase : phases) {
        end += phase.seconds;
        const Display& display = phase.display;
        const Work& work = phase.work;
        const double period = 1 / display.rate;
        if (display.kind != Display::kBrowser && display.reported != reported) clock.set_display(reported = display.reported);

        const auto refresh_after = [&](double at) { return (std::floor(at / period + 1e-6) + 1) * period; };
        const auto late = [&] {
            double value = chance.seldom_large(display.noise);
            if (chance.next() < display.hiccups) value += chance.between(0.001, 0.006);
            return value;
        };
        while (time < end) {
            const int steps = clock.steps(time);
            const double called_at = time;
            if (steps == 0 && clock.rest() > 0) {
                if (display.kind == Display::kBrowser) time = refresh_after(time) + late();
                else time += clock.rest() + 0.00007 + chance.seldom_large(0.0001);
                continue;
            }
            step += steps;
            if (steps > 0) time += chance.between(work.low, work.high);
            else time += 0.0003;  // the last picture again
            if (steps > 0 && chance.next() < work.drops) time += chance.between(work.least, work.most);

            double at = refresh_after(time);
            if (display.kind == Display::kBrowser) {
                shown.push_back({at, step});
                time = std::max(at, refresh_after(called_at)) + late();
            } else if (display.kind == Display::kDoesNotWait) {
                if (!shown.empty() && shown.back().at > at - period / 2) shown.back().step = step;
                else shown.push_back({at, step});
                time += 0.0002;
            } else {
                if (!shown.empty()) at = std::max(at, refresh_after(shown.back().at));
                shown.push_back({at, step});
                const size_t queue = static_cast<size_t>(display.queue);
                if (shown.size() > queue) time = std::max(time, shown[shown.size() - 1 - queue].at);
                time += late();
            }
        }
    }
    return shown;
}

struct Result {
    double speed = 0;                  // steps per second
    std::map<int, int> steps;          // of each new picture
    std::map<int, int> refreshes;      // that it stayed
    double uneven = 0;                 // part of the pictures that came a whole refresh or more too early or too late
    int repeated = 0;                  // pictures that were shown again
    double pictures = 0;               // new ones a second
};

Result judge(const std::vector<Picture>& shown, double begin, double end, double rate, double speed) {
    Result result;
    const double refreshes_per_step = rate / speed;
    const Picture* first = nullptr;
    const Picture* last = nullptr;
    int pictures = 0, uneven = 0, before = 0;
    for (const Picture& picture : shown) {
        const bool is_again = std::exchange(before, picture.step) == picture.step;
        if (picture.at < begin || picture.at > end || (!last && is_again)) continue;
        if (last && picture.step == last->step) {
            result.repeated++;
            continue;
        }
        if (last) {
            const int stayed = static_cast<int>(std::lround((picture.at - last->at) * rate)), brought = picture.step - last->step;
            result.steps[brought]++;
            result.refreshes[stayed]++;
            uneven += std::fabs(stayed - brought * refreshes_per_step) >= 1 - 1e-9;
            pictures++;
        } else {
            first = &picture;
        }
        last = &picture;
    }
    if (pictures == 0) return result;
    result.speed = (last->step - first->step) / (last->at - first->at);
    result.pictures = pictures / (last->at - first->at);
    result.uneven = static_cast<double>(uneven) / pictures;
    return result;
}

// The most steps that the display showed within half a second.
int fastest_half_second(const std::vector<Picture>& shown) {
    int most = 0;
    size_t begin = 0;
    for (const Picture& picture : shown) {
        while (picture.at - shown[begin].at > 0.5) begin++;
        most = std::max(most, picture.step - shown[begin].step);
    }
    return most;
}

std::string list(const std::map<int, int>& counts) {
    std::string text;
    for (const auto& [value, count] : counts) text += " " + std::to_string(value) + ":" + std::to_string(count);
    return text;
}

std::string rate_text(double rate) {
    char text[32];
    snprintf(text, sizeof text, "%g Hz", rate);
    return text;
}

bool print_all = false;
int cases = 0, failures = 0;

// `slower` and `faster` say how far the speed may be from the wanted one, `uneven` which part of the pictures may be uneven.
struct Limits {
    double slower = 0, faster = 0, uneven = 0;
};

void report(bool good, const std::string& name, const Result& result, double wanted) {
    cases++;
    failures += !good;
    if (good && !print_all) return;
    printf("%s %-46s speed %+6.2f %%  uneven %5.2f %%  steps in a picture%s  refreshes%s  repeated %d\n", good ? "ok   " : "WRONG",
           name.c_str(), (result.speed / wanted - 1) * 100, result.uneven * 100, list(result.steps).c_str(),
           list(result.refreshes).c_str(), result.repeated);
}

bool within(const Result& result, const Limits& limits, double wanted) {
    const double speed = result.speed / wanted - 1;
    return speed >= -limits.slower && speed <= limits.faster && result.uneven <= limits.uneven;
}

void check(const std::string& name, const Display& display, const Work& work, const Limits& limits, double wanted = 60) {
    Clock clock;
    clock.set_speed(wanted);
    const Result result = judge(play({{122, display, work}}, clock), 102, 222, display.rate, wanted);
    const bool each_new = display.kind == Display::kWaits && std::fabs(display.rate / wanted - 1) < 0.05;
    report(within(result, limits, wanted) && !(each_new && result.repeated > 0), name, result, wanted);
}

// The player wants at most so many pictures a second. The game is as fast as without that.
void check_limit(double limit, const Display& display, const Work& work, const Limits& limits) {
    static const char* const kKinds[] = {"", " that nothing waits for", " in a browser"};
    Clock clock;
    clock.set_limit(limit);
    const Result result = judge(play({{122, display, work}}, clock), 102, 222, display.rate, 60);
    report(within(result, limits, 60) && std::fabs(result.pictures - limit) < 0.006 * limit,
           "at most " + std::to_string(std::lround(limit)) + " on " + rate_text(display.rate) + kKinds[display.kind] + ", queue " + std::to_string(display.queue), result, 60);
}

void check_changes(const std::string& name, const std::vector<Phase>& phases, const Limits& limits, int most_in_half_second) {
    Clock clock;
    const std::vector<Picture> shown = play(phases, clock);
    double time = 100;
    for (size_t i = 0; i < phases.size(); i++) {
        const Result result = judge(shown, time + 2, time + phases[i].seconds, phases[i].display.rate, 60);
        time += phases[i].seconds;
        if (phases[i].seconds > 5) report(within(result, limits, 60), name + ", part " + std::to_string(i + 1), result, 60);
    }
    const int most = fastest_half_second(shown);
    if (most > most_in_half_second) {
        failures++;
        printf("WRONG %s: %d steps within half a second\n", name.c_str(), most);
    } else if (print_all) {
        printf("      %s: at most %d steps within half a second\n", name.c_str(), most);
    }
}

// What it tells about the display.
void check_rate(const std::string& name, const std::vector<Phase>& phases, double wanted) {
    Clock clock;
    play(phases, clock);
    const double told = clock.refresh_rate();
    const bool good = std::fabs(told - wanted) <= 0.01 * wanted;
    cases++;
    failures += !good;
    if (!good || print_all) printf("%s %-46s told as %s\n", good ? "ok   " : "WRONG", name.c_str(), rate_text(told).c_str());
}

void check_late(const char* name, double rate, double wanted, double limit = 0) {
    Clock clock;
    clock.set_display(rate);
    clock.set_limit(limit);
    const double is = clock.late_after();
    const bool good = std::fabs(is - wanted) < 1e-9;
    cases++;
    failures += !good;
    if (!good || print_all) printf("%s %-46s after %.1f ms\n", good ? "ok   " : "WRONG", name, is * 1000);
}

// The game waits from 0.03 to 1.03 s, in the middle of a step (App::linger). Its own time knows nothing of it.
void check_waiting(bool counted) {
    Clock clock;
    if (counted) clock.count_steps();
    clock.start(100);
    clock.begin_step(100);
    clock.begin_step(100.02);
    const auto is = [&](const char* name, int64_t time, int64_t wanted) {
        cases++;
        failures += time != wanted;
        if (time != wanted || print_all) {
            printf("%s %s, %s: %lld instead of %lld microseconds\n", time == wanted ? "ok   " : "WRONG", name, counted ? "counted" : "measured",
                   static_cast<long long>(time), static_cast<long long>(wanted));
        }
    };
    constexpr int64_t kStep = 16667;
    for (const double now : {100.03, 100.5, 101.0}) {
        clock.stand_still(now);
        is("while it waits", clock.microseconds(), counted ? kStep : 30000);
    }
    clock.begin_step(101.03);
    is("the step after it", clock.step_microseconds(), counted ? kStep : 10000);
    clock.stand_still(101.05);
    is("the time after it", clock.microseconds(), counted ? 2 * kStep - 1 : 50000);
    clock.begin_step(102.05);
    is("a second time", clock.step_microseconds(), counted ? kStep : 20000);
}

void title(const char* text) {
    if (print_all) puts(text);
}

// A display near 60 Hz sets the speed itself.
Limits limits_for(double rate, double off, double uneven) {
    if (std::fabs(rate / 60 - 1) < 0.05) off += std::fabs(rate / 60 - 1);
    return {off, off, uneven};
}

}  // namespace

int main(int count, char** arguments) {
    print_all = count > 1 && strcmp(arguments[1], "all") == 0;
    const Work light, medium{0.006, 0.010, 0}, dropping{0.002, 0.004, 0.02};

    title("Displays that report their rate, rounded down to a whole number");
    for (const double rate : {50.0, 57.5, 59.94, 60.0, 60.6, 62.0, 75.0, 90.0, 119.88, 120.0, 143.9, 144.0, 165.0, 240.0, 30.0}) {
        for (const int queue : {0, 1, 2, 3}) {
            // From about 120 Hz on a hiccup or the work itself may make a picture miss its refresh.
            check(rate_text(rate) + ", queue " + std::to_string(queue), {rate, std::floor(rate), Display::kWaits, queue}, light,
                  limits_for(rate, 0.002, rate < 100 ? 0 : rate < 200 ? 0.02 : 0.25));
        }
    }
    title("Browsers");
    for (const double rate : {50.0, 59.94, 60.0, 75.0, 90.0, 120.0, 144.0, 240.0}) {
        check(rate_text(rate), {rate, 0, Display::kBrowser}, light, limits_for(rate, 0.002, rate < 200 ? 0.02 : 0.25));
        if (rate > 200) continue;
        check(rate_text(rate) + ", noisy", {rate, 0, Display::kBrowser, 0, 0.001, 0.05}, light,
              limits_for(rate, 0.002, rate < 100 ? 0.002 : 0.1));
    }
    title("Wrong reports");
    struct Report {
        double rate, reported;
    };
    for (const Report& wrong : {Report{60, 144}, {60, 75}, {60, 90}, {60, 165}, {60, 240}, {60, 120}, {75, 144}, {50, 60}, {50, 0},
                                {55, 60}, {60, 0}, {75, 60}, {90, 60}, {120, 60}, {144, 60}, {120, 0}, {144, 0}}) {
        for (const int queue : {0, 1}) {
            // Pictures that are only held back by the time do not meet each refresh of a faster display.
            check(rate_text(wrong.rate) + " reported as " + rate_text(wrong.reported) + ", queue " + std::to_string(queue),
                  {wrong.rate, wrong.reported, Display::kWaits, queue}, light, {0.004, 0.004, wrong.rate > 100 ? 0.1 : 0.002});
        }
    }
    title("Nothing waits for the display");
    for (const double rate : {50.0, 59.94, 60.0, 120.0, 144.0}) {
        check(rate_text(rate), {rate, std::floor(rate), Display::kDoesNotWait}, light, {0.002, 0.004, 0.1});
        check(rate_text(rate) + ", more work", {rate, std::floor(rate), Display::kDoesNotWait}, medium, {0.002, 0.004, 0.2});
    }
    title("One picture in 50 takes 10 to 50 ms longer");
    for (const double rate : {50.0, 59.94, 60.0, 75.0, 90.0, 120.0, 144.0}) {
        for (const int queue : {0, 1}) {
            check(rate_text(rate) + ", queue " + std::to_string(queue), {rate, std::floor(rate), Display::kWaits, queue}, dropping,
                  {0.005, 0.008, 0.07});
        }
        check(rate_text(rate) + ", browser", {rate, 0, Display::kBrowser}, dropping, {0.005, 0.005, 0.07});
    }
    title("A busy computer: one picture in 10 takes 5 to 30 ms longer. Pictures that wait in front of the display hide much of it");
    for (const double rate : {50.0, 57.5, 59.94, 60.0, 62.0, 75.0, 90.0, 120.0, 144.0}) {
        for (const int queue : {0, 1, 2, 3}) {
            const double uneven[] = {0.25, 0.15, 0.08, 0.03};
            check(rate_text(rate) + ", queue " + std::to_string(queue), {rate, std::floor(rate), Display::kWaits, queue},
                  {0.002, 0.004, 0.1, 0.005, 0.030}, limits_for(rate, 0.002, uneven[queue]));
        }
    }
    title("Much noise: 1.5 ms on average, one picture in 20 is up to 6 ms late");
    for (const double rate : {50.0, 57.5, 59.94, 60.0, 62.0, 75.0, 90.0, 120.0, 144.0}) {
        for (const int queue : {0, 1}) {
            check(rate_text(rate) + ", queue " + std::to_string(queue), {rate, std::floor(rate), Display::kWaits, queue, 0.0015, 0.05},
                  light, limits_for(rate, 0.004, rate < 100 ? 0.005 : 0.15));
        }
    }
    title("Much work");
    check("60 Hz, 8 to 15 ms", {60, 60, Display::kWaits, 0}, {0.008, 0.015, 0}, {0.002, 0.002, 0.02});
    check("60 Hz, 18 to 22 ms", {60, 60, Display::kWaits, 0}, {0.018, 0.022, 0}, {0.002, 0.002, 0.01});
    check("60 Hz, 18 to 22 ms, queue 1", {60, 60, Display::kWaits, 1}, {0.018, 0.022, 0}, {0.02, 0.02, 1});
    check("60 Hz, 25 to 30 ms, queue 1", {60, 60, Display::kWaits, 1}, {0.025, 0.030, 0}, {0.02, 0.02, 1});
    check("120 Hz, 10 to 14 ms", {120, 120, Display::kWaits, 0}, {0.010, 0.014, 0}, {0.002, 0.002, 0.01});
    check("60 Hz, 40 to 45 ms", {60, 60, Display::kWaits, 0}, {0.040, 0.045, 0}, {0.002, 0.002, 0.01});
    title("Another speed of the game");
    check("60 Hz, 30 steps", {60, 60, Display::kWaits, 0}, light, {0.002, 0.002, 0.001}, 30);
    check("60 Hz, 90 steps", {60, 60, Display::kWaits, 0}, light, {0.002, 0.002, 0.001}, 90);
    check("144 Hz, 30 steps", {144, 144, Display::kWaits, 0}, light, {0.002, 0.002, 0.02}, 30);
    check("60 Hz, 30 steps, nothing waits", {60, 60, Display::kDoesNotWait}, light, {0.002, 0.004, 0.1}, 30);

    title("At most so many pictures a second");
    for (const double limit : {30.0, 60.0}) {
        for (const double rate : {59.94, 60.0, 75.0, 90.0, 119.88, 120.0, 143.9, 144.0, 165.0, 240.0}) {
            if (rate < limit * 1.05) continue;
            for (const int queue : {0, 1, 2}) check_limit(limit, {rate, std::floor(rate), Display::kWaits, queue}, light, limits_for(rate, 0.002, rate < 100 ? 0 : rate < 200 ? 0.02 : 0.25));
            check_limit(limit, {rate, 0, Display::kBrowser}, light, limits_for(rate, 0.002, rate < 200 ? 0.02 : 0.25));
        }
    }
    for (const double rate : {60.0, 144.0, 165.0}) check_limit(30, {rate, std::floor(rate), Display::kDoesNotWait}, light, {0.002, 0.005, 0.1});

    title("Changes while the program runs");
    for (const double rate : {59.94, 62.0, 90.0, 120.0}) {
        for (const int queue : {0, 1, 2}) {
            Phase before{1, {rate, std::floor(rate), Display::kDoesNotWait}, light};
            Phase after{60, {rate, std::floor(rate), Display::kWaits, queue}, light};
            check_changes(rate_text(rate) + " that waits after a second, queue " + std::to_string(queue), {before, after},
                          limits_for(rate, 0.004, 0.02), 36);
        }
    }
    for (const double rate : {50.0, 59.94, 60.0, 120.0, 144.0}) {
        for (const double other : {60.0, 144.0}) {
            if (rate == other) continue;
            const Phase one{20, {rate, 0, Display::kBrowser}, light}, two{20, {other, 0, Display::kBrowser}, light};
            check_changes("Browser from " + rate_text(rate) + " to " + rate_text(other) + " and back", {one, two, one},
                          limits_for(rate, 0.004, 0.02), 50);
        }
    }
    for (const int queue : {0, 1, 2}) {
        for (const double rate : {59.94, 75.0, 120.0}) {
            const Display display{rate, std::floor(rate), Display::kWaits, queue};
            for (const Work& heavy : {Work{0.018, 0.022, 0}, Work{0.0195, 0.0205, 0}, Work{0.025, 0.030, 0}}) {
                check_changes(rate_text(rate) + ", some time with " + std::to_string(std::lround(heavy.high * 1000)) + " ms, queue " +
                                  std::to_string(queue), {{10, display, light}, {10, display, heavy}, {10, display, light}},
                              {0.055, 0.055, 1}, 40);
            }
        }
    }

    title("What it tells about the display");
    for (const double rate : {50.0, 60.0, 90.0, 120.0}) {
        const Phase quick{10, {rate, 0, Display::kBrowser}, light}, slow{30, {16, 0, Display::kBrowser}, light};
        check_rate(rate_text(rate) + " in a browser that soon is slow", {quick, slow}, rate);
        check_rate(rate_text(rate) + " in a browser that was slow", {slow, quick}, rate);
        check_rate(rate_text(rate) + " reported, slow", {{30, {rate, rate}, {0.03, 0.09, 0}}}, rate);
    }
    check_rate("60 Hz, and nobody knows it", {{10, {60, 0}, light}}, 0);

    title("When a picture is late");
    check_late("60 Hz", 60, 1.5 / 60);
    check_late("59.94 Hz", 59.94, 1.5 / 59.94);
    check_late("50 Hz, which shows some steps together", 50, 1.5 / 50);
    check_late("30 Hz", 30, 1.5 / 30);
    check_late("75 Hz, which shows one in four pictures twice", 75, 2.5 / 75);
    check_late("120 Hz", 120, 2.5 / 120);
    check_late("144 Hz", 144, 3.5 / 144);
    check_late("nobody knows", 0, 1.5 / 60);
    check_late("60 Hz with at most 30", 60, 2.5 / 60, 30);
    check_late("165 Hz with at most 30", 165, 6.5 / 165, 30);
    check_late("165 Hz with at most 60", 165, 3.5 / 165, 60);
    check_late("165 Hz with at most 120", 165, 3.5 / 165, 120);

    title("When the game waits");
    check_waiting(false);
    check_waiting(true);

    printf("%d cases, %d wrong\n", cases, failures);
    return failures != 0;
}
