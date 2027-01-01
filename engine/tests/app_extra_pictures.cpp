// When there are pictures between two steps, and when they stay away (app/extra_pictures.h, system/clock.h), on displays and devices that are not there. It
// looks at what a player would see: whether the picture of a whole step is later because of them, whether all of them keep an even distance, and whether they
// come and go. And how many there are in a second where the player has set a limit. Prints one line for each device.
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
    double limit = 0;        // so many pictures a second the player wants at most
};

struct Seen {
    double rate = 0;            // new pictures a second
    std::vector<double> delays;  // of each step, in seconds from there until its first picture came
    double uneven = 0;          // seconds: how much sooner or later one of them came than what it shows, after the one before
    std::vector<double> more, fewer;  // when they came or went. The first two are there from the start
    int least = 1000, most = 0;  // pictures within one of the seconds
};

constexpr double kStart = 100;  // seconds

// The program's loop. The chip draws one picture after the other, and each is on the display at the first refresh after it is finished.
Seen play(const Device& device, bool between) {
    Seen seen;
    Clock clock;
    ExtraPictures extra;
    Chance chance;
    clock.set_display(device.rate);
    clock.set_limit(device.limit);
    const double refresh = 1 / device.rate, end = kStart + device.seconds;
    double time = kStart, chip = 0, last_game = 0, last_new = 0, game = 0, taken = 0;
    std::vector<double> shown, came;
    int step = 0, pictures = 0;
    while (time < end) {
        const double told = device.told >= 0 ? device.told : device.picture;
        const double least = clock.steps_per_picture();
        const bool can = between && clock.is_faster() && least < 0.99;
        const int before = clock.every(), every = can ? extra.every(time, clock.least_time(), least, device.step, told) : between && clock.is_uneven() ? 1 : 0;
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
        if (at > kStart + kFirst) seen.uneven = std::max(seen.uneven, std::fabs(at - last_new - (game - last_game) / 60)), pictures++, came.push_back(at);
        last_new = at;
        last_game = game;
        if (at < kStart + kFirst) seen.rate = at;
    }
    seen.rate = pictures / (last_new - seen.rate);
    size_t end_of_second = 0;
    for (size_t i = 0; i < came.size() && came[i] + 1 < came.back(); i++) {
        while (came[end_of_second] < came[i] + 1 - 1e-6) end_of_second++;
        seen.least = std::min(seen.least, static_cast<int>(end_of_second - i));
        seen.most = std::max(seen.most, static_cast<int>(end_of_second - i));
    }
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

// So many as the player wants, in every second. Each is on the display when that shows what it shows, whether the limit meets the display's rate or not, and
// no step is seen later than the next picture allows.
void have_limit(Device device, double limit) {
    device.limit = limit;
    const Seen seen = play(device, true), without = play(device, false);
    const std::string of = std::to_string(std::lround(limit)) + " pictures on " + std::to_string(std::lround(device.rate)) + " Hz, " + std::to_string(device.queue) + " may wait: ";
    const double latest = *std::max_element(seen.delays.begin(), seen.delays.end());
    printf("%-34s %3.0f Hz, %d may wait: %5.1f pictures a second, %d to %d in one, uneven by %4.1f ms (%4.1f without any that glide), a step is seen after %4.1f ms\n",
           ("at most " + std::to_string(std::lround(limit))).c_str(), device.rate, device.queue, seen.rate, seen.least, seen.most, seen.uneven * 1000, without.uneven * 1000, latest * 1000);
    check(std::fabs(seen.rate - limit) < 0.002 * limit, of + "there are as many as that");
    check(seen.least >= limit - 1 && seen.most <= limit + 1, of + "in every second");
    check(seen.uneven < 0.001, of + "motion is even");
    check(static_cast<double>(seen.delays.size()) > 59.7 * device.seconds, of + "the game is as fast as always");
    check(latest < (1.5 + device.queue) / device.rate + device.step + device.picture, of + "a picture is drawn when its step is due, and not before the last one goes");
    check(seen.more.size() <= 1 && seen.fewer.empty(), of + "nothing comes and goes");
}

// A limit that comes and goes while somebody plays loses no time, and one that is not below the display's rate changes nothing.
void change_limit() {
    Clock clock;
    clock.set_display(165);
    double now = 0;
    int steps = 0, pictures = 0;
    const auto play_for = [&](double limit, int every, double seconds) {
        clock.set_limit(limit);
        clock.set_every(every);
        pictures = 0;
        for (const double end = now + seconds; now < end; now += 1.0 / 165) {
            const int due = clock.steps(now);
            steps += due;
            pictures += due > 0 || clock.wants_picture();
        }
        return pictures / seconds;
    };
    check(std::fabs(play_for(0, 1, 10) - 165) < 0.5, "at first there is a picture for each refresh");
    check(std::fabs(play_for(30, 1, 10) - 30) < 0.5, "then thirty a second");
    check(std::fabs(play_for(90, 1, 10) - 90) < 0.5, "then ninety");
    check(std::fabs(play_for(60, 0, 10) - 60) < 0.5, "sixty that belong to their steps");
    check(std::fabs(play_for(90, 0, 10) - 60) < 0.5, "and of those there are never more");
    check(std::fabs(play_for(165, 1, 10) - 165) < 0.5 && std::fabs(play_for(240, 1, 10) - 165) < 0.5, "what the display does not reach is no limit");
    const int whole = steps;
    for (int i = 0; i < 100; i++) play_for(i % 2 == 0 ? 30 : 0, 1, 0.1);
    check(std::fabs(whole - 7 * 600) < 8 && std::fabs(steps - whole - 600) < 60, "and no change takes more than a part of a step from the game");
}

// A driver that returns at once, or a browser that calls us at each refresh.
// Count only pictures which have moved on. A swap of the last one is worth nothing here.
void without_waiting(bool browser, int rate, int limit) {
    constexpr int kSeconds = 12;
    Clock clock;
    if (browser) clock.set_called_by_display();
    else clock.set_display(rate);
    clock.set_limit(limit);
    int steps = 0, pictures = 0;
    double previous = 0;
    bool advances = true;
    for (double now = 0; now < kSeconds + 1 - 1e-6;) {
        clock.set_every(clock.is_faster() && clock.steps_per_picture() < 0.99 ? 1 : 0);
        const int taken = clock.steps(now);
        const bool draws = taken > 0 || (clock.rest() == 0 && clock.wants_picture());
        if (now >= 1 - 1e-6) {
            steps += taken;
            if (draws) {
                const double moment = steps - 1 + (clock.every() ? clock.part() : 1);
                if (pictures++ > 0) advances = advances && moment > previous + 1e-6;
                previous = moment;
            }
        }
        if (browser) now += 1.0 / rate;
        else now += clock.rest() > 0 ? clock.rest() + 0.0001 : draws ? 0.001 : 0.0002;
    }
    const int wanted = limit ? limit : rate;
    const std::string name = std::to_string(rate) + (browser ? " Hz browser, " : " Hz no swap wait, ") + std::to_string(wanted) + " pictures a second";
    printf("%s: %.1f pictures and %.1f steps a second\n", name.c_str(), static_cast<double>(pictures) / kSeconds, static_cast<double>(steps) / kSeconds);
    check(std::abs(pictures - wanted * kSeconds) <= 2, name + ": the chosen rate");
    check(std::abs(steps - 60 * kSeconds) <= 2, name + ": the game keeps its speed");
    check(advances, name + ": no repeated moment counts as a new picture");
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

// A late picture in every eighty is as rare on a fast display as on a slow one.
void occasional_delays() {
    for (const int rate : {90, 120, 144, 165, 240, 360}) {
        ExtraPictures extra;
        const auto ask = [&](int picture) { return extra.every(picture / static_cast<double>(rate), 1.0 / rate, 60.0 / rate, 0.0004, 0.001); };
        bool stayed = true;
        for (int i = 0; i < rate * 30; i++) {
            if (i % 80 == 79) extra.miss(i / static_cast<double>(rate));
            if (ask(i) != 1) stayed = false;
        }
        const std::string name = std::to_string(rate) + " Hz: ";
        check(stayed, name + "one late picture in eighty costs no others");
        for (int i = rate * 30; i < rate * 30 + 24; i++) {
            if (i % 2 == 0) extra.miss(i / static_cast<double>(rate));
            ask(i);
        }
        check(ask(rate * 30 + 24) != 1, name + "one in two soon costs the others");
    }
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

        for (const double rate : {60.0, 75.0, 90.0, 120.0, 144.0, 165.0, 240.0}) {
            for (const double limit : {120.0, 90.0, 60.0, 30.0}) {
                if (limit < rate) have_limit(of(rate, rate > 200 ? 0.002 : 0.0035), limit);
            }
        }
    }
    change_limit();
    for (const bool browser : {false, true}) {
        for (const int limit : {30, 60, 90, 120, 0}) without_waiting(browser, 240, limit);
        for (const int rate : {90, 120, 144, 165, 360, 500}) without_waiting(browser, rate, 0);
    }
    begin_anew();
    check(after_three_misses(0.004) == 1, "where a picture is known to be quick enough the beginning is no try");
    check(after_three_misses(0) == 0, "and where nobody knows it is one");
    count_another_display();
    busy_for_once();
    occasional_delays();
    return result();
}
