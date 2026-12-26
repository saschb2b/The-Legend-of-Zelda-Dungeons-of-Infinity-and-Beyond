// When there are pictures between two steps, and when they stay away (app/extra_pictures.h, system/clock.h), on displays and devices that are not there. It
// looks at what a player would see: whether the picture of a whole step is later because of them, whether all of them keep an even distance, and whether they
// come and go. Prints one line for each device.
#include "app/extra_pictures.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "system/clock.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

struct Chance {
    uint64_t state = 1;
    double next() {  // 0 to 1, the same in every run
        state = state * 6364136223846793005u + 1442695040888963407u;
        return static_cast<double>(state >> 40) / static_cast<double>(1 << 24);
    }
    double between(double low, double high) { return low + (high - low) * next(); }
};

struct Device {
    double rate = 120;       // of the display, in refreshes a second
    double picture = 0.004;  // seconds for the graphics chip,
    double step = 0.001;     // and for the processor before that
    double told = -1;        // what the start has measured of a picture, if that was something else. 0 for nothing
    double seconds = 60;
    double slow_from = 0, slow_to = 0, slower = 1;  // for a while a picture takes so many times as long
    double hiccups = 0;      // how often something else keeps the computer busy for some milliseconds
    int queue = 1;           // finished pictures that may wait in front of the display
};

struct Seen {
    double rate = 0;            // new pictures a second
    std::vector<double> delays;  // of each step, in seconds from there until its first picture came
    double uneven = 0;          // seconds: how much sooner or later one of them came than what it shows, after the one before
    std::vector<double> more, fewer;  // when they came or went. The first two are there from the start
};

constexpr double kStart = 100;  // seconds

// The program's loop. The chip draws one picture after the other, and each is on the display at the first refresh after it is finished.
Seen play(const Device& device, bool between) {
    Seen seen;
    Clock clock;
    ExtraPictures extra;
    Chance chance;
    clock.set_display(device.rate);
    const double refresh = 1 / device.rate, end = kStart + device.seconds;
    double time = kStart, chip = 0, last_game = 0, last_new = 0, game = 0, taken = 0;
    std::vector<double> shown;
    int step = 0, pictures = 0;
    while (time < end) {
        const double told = device.told >= 0 ? device.told : device.picture;
        const int before = clock.every(), every = between && clock.is_faster() ? extra.every(time, clock.refresh(), clock.steps_per_refresh(), device.step, told) : 0;
        clock.set_every(every);
        if (every != before) (before == 0 || (every > 0 && every < before) ? seen.more : seen.fewer).push_back(time - kStart);
        const int steps = clock.steps(time);
        if (clock.missed() > 0) extra.miss(time);
        if (steps == 0 && clock.rest() > 0) {
            time += clock.rest();
            continue;
        }
        const bool is_new = steps > 0 || clock.wants_picture();
        step += steps;
        if (steps > 0) taken = time;
        if (is_new) game = step - 1 + (every > 0 ? clock.part() : 1);
        Chance own{static_cast<uint64_t>(step) * 7919 + 1};  // this step takes as long with them as without them
        const bool is_slow = time > kStart + device.slow_from && time < kStart + device.slow_to;
        if (steps > 0) time += device.step * own.between(0.8, 1.2);
        time += 0.0005;
        chip = std::max(chip, time) + (is_new ? device.picture * own.between(0.95, 1.05) * (is_slow ? device.slower : 1) : 0.0002);
        double at = (std::floor(chip / refresh + 1e-6) + 1) * refresh;
        if (!shown.empty()) at = std::max(at, shown.back() + refresh);
        shown.push_back(at);
        if (const size_t queue = static_cast<size_t>(device.queue); shown.size() > queue) time = std::max(time, shown[shown.size() - 1 - queue]);
        time += chance.next() < device.hiccups ? chance.between(0.001, 0.006) : chance.between(0, 0.0003);
        if (!is_new) continue;
        seen.delays.resize(static_cast<size_t>(step), at - taken);
        constexpr double kFirst = 2;  // seconds, for the clock to find its way
        if (at > kStart + kFirst) seen.uneven = std::max(seen.uneven, std::fabs(at - last_new - (game - last_game) / 60)), pictures++;
        last_new = at;
        last_game = game;
        if (at < kStart + kFirst) seen.rate = at;
    }
    seen.rate = pictures / (last_new - seen.rate);
    return seen;
}

struct Both {
    Seen without, with;
    int late = 0;       // so many steps are seen later with them than any without,
    double most = 0;    // by so many seconds at most
};

Both compare(const char* name, const Device& device) {
    Both both{play(device, false), play(device, true)};
    const double usual = *std::max_element(both.without.delays.begin(), both.without.delays.end());
    for (const double delay : both.with.delays) {
        both.late += delay > usual + 0.001;
        both.most = std::max(both.most, delay - usual);
    }
    printf("%-34s %3.0f Hz, %d may wait: %5.1f pictures a second, uneven by %4.1f ms (%4.1f), %d steps later by %4.1f ms. They come at", name, device.rate, device.queue, both.with.rate,
           both.with.uneven * 1000, both.without.uneven * 1000, both.late, both.most * 1000);
    for (const double at : both.with.more) printf(" %.1f", at);
    printf(" and go at");
    for (const double at : both.with.fewer) printf(" %.1f", at);
    printf("\n");
    return both;
}

// They come once and stay, as often as the display shows one.
void have_time(const Device& device, double pictures) {
    const Both both = compare("enough time", device);
    const std::string of = std::to_string(std::lround(device.rate)) + " Hz with enough time: ";
    check(std::fabs(both.with.rate - pictures) < 0.01 * pictures, of + "there are as many as there can be");
    check(both.with.uneven < 0.001, of + "all have the same distance");
    check(both.late == 0, of + "no step is seen later");
    check(both.with.more.size() == 1 && both.with.fewer.empty(), of + "they come at once and stay");
}

// They are tried less and less often, and each time only for a moment.
void have_none(const char* name, const Device& device) {
    const Both both = compare(name, device);
    const std::string of = std::string(name) + " on " + std::to_string(std::lround(device.rate)) + " Hz: ";
    const std::vector<double>&more = both.with.more, &fewer = both.with.fewer;
    check(both.with.rate > both.without.rate - 0.1, of + "there are as many pictures as without them");
    check(more.size() == fewer.size() && more.size() <= 8, of + "they stay away");
    check(both.late <= 3 * static_cast<int>(more.size()), of + "hardly any step is seen later");
    double away = 4.9;
    for (size_t i = 0; i < std::min(more.size(), fewer.size()); i++) {
        check(fewer[i] - more[i] < 0.5, of + "a try that fails is short");
        if (i == 0) continue;
        check(more[i] - fewer[i - 1] > away, of + "and the next one comes later than the last");
        away = std::min((more[i] - fewer[i - 1]) * 1.9, 110.0);
    }
}

// With plain numbers: what was tried with one quality says nothing about another one.
void begin_anew() {
    ExtraPictures extra;
    const double refresh = 1.0 / 120;
    double now = 0;
    const auto ask = [&](double picture) { return extra.every(now, refresh, 0.5, 0.001, picture); };
    int given = 0;
    for (; now < 400; now += refresh) {
        given = ask(0.009);
        if (given > 0) extra.miss(now);
    }
    check(given == 0, "there is no time for them");
    check(ask(0.0091) == 0, "nor when that is measured again");
    check(ask(0.003) == 1, "with a lighter quality they come at once");
    check(ask(0.05) == 0, "and with another one they go at once");
    check(ExtraPictures().every(0, 1.0 / 60, 1, 0.001, 0.001) == 0, "a display like the game has none");
}

// The clock may take the display for a slower one for a moment, because the program is late again and again. What had to go must not come back by that.
void count_another_display() {
    ExtraPictures extra;
    double now = 0;
    const auto ask = [&](double rate) { return extra.every(now, 1 / rate, 60 / rate, 0.001, 0.004); };
    ask(120);
    for (int i = 0; i < 12; i++) extra.miss(now += 0.01);
    check(ask(120) == 0, "too many are missing");
    check(ask(90) == 0 && ask(120) == 0, "and they stay away on what looks like another display");
}

void busy_for_once() {
    OwnWork own;
    int64_t step = 0;
    const auto go_on = [&](int steps, double work, double rooms) {
        for (; steps > 0; steps--) own.add(++step, work, rooms), own.add(step, 0.001, 0);
        return own.was_long(step);
    };
    check(!go_on(100, 0.002, 0), "the program has as much to do as always");
    check(go_on(1, 0.010, 0.008), "a room gets ready, and that is true for all pictures of this step");
    check(!go_on(1, 0.002, 0), "but not for the next one");
    check(go_on(100, 0.010, 0.008), "however long it goes on");
    check(go_on(1, 0.010, 0), "the driver sees something new");
    check(!go_on(100, 0.010, 0), "and what always takes so long is nothing special");
}

// The first pictures may be late for other reasons.
int after_three_misses(double picture) {
    ExtraPictures extra;
    const double refresh = 1.0 / 120;
    int given = extra.every(0, refresh, 0.5, 0.001, picture);
    for (int i = 1; i <= 3; i++) {
        extra.miss(i * refresh);
        given = extra.every(i * refresh, refresh, 0.5, 0.001, picture);
    }
    return given;
}

}  // namespace

int main() {
    for (const int queue : {1, 0}) {
        const auto of = [&](double rate, double picture, double told = -1, double seconds = 60) {
            Device device;
            device.rate = rate, device.picture = picture, device.told = told, device.seconds = seconds, device.queue = queue;
            return device;
        };
        for (const Device& device : {of(120, 0.0043), of(165, 0.0035), of(144, 0.004), of(90, 0.007), of(75, 0.006), of(240, 0.002)}) have_time(device, device.rate);
        have_none("a display like the game", of(59.94, 0.004));
        for (const Device& device : {of(120, 0.009, -1, 600), of(90, 0.0125, -1, 600), of(165, 0.0125, -1, 600), of(120, 0.014, -1, 600)}) have_none("too slow", device);
        have_none("too slow, and nobody knows", of(120, 0.009, 0));
        have_none("time for every second refresh", of(165, 0.008));  // a step lasts 2.75 of them

        Both both = compare("time for every second refresh", of(240, 0.0055));  // and here four
        check(std::fabs(both.with.rate - 120) < 1.5 && both.late <= 6, "a very fast display has two for a step");
        both = compare("the start has measured too much", of(120, 0.0043, 0.0096));
        check(both.with.more.size() == 1 && both.with.fewer.empty() && both.with.more[0] < 6 && both.late == 0, "there was time after all: they are tried, and stay");

        Device device = of(120, 0.0043);
        device.slow_from = 20, device.slow_to = 30, device.slower = 2.2;
        both = compare("slower for ten seconds", device);
        const bool is_right = both.with.more.size() == 2 && both.with.fewer.size() == 1;
        check(is_right && both.with.fewer[0] < 21 && both.with.more[1] > 30 && both.with.more[1] < 45 && both.late < 10, "they are the first to go, and come back");
        device = of(120, 0.0043);
        device.hiccups = 0.003;
        both = compare("something else now and then", device);
        check(both.with.more.size() == 1 && both.with.fewer.empty() && both.late < 5, "a few that are missing do no harm");
    }
    begin_anew();
    check(after_three_misses(0.004) == 1, "where a picture is known to be quick enough the beginning is no try");
    check(after_three_misses(0) == 0, "and where nobody knows it is one");
    count_another_display();
    busy_for_once();
    return result();
}
