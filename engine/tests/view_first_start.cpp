// The first start of a computer, with chips and drivers that nobody has made: which quality the test of the chip promises (view/chip_test.h), what the title does
// where it fills an upright phone (view/title_time.h), and with what the player begins and goes on (view/quality_choice.h).
#include <algorithm>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/camera.h"
#include "view/chip_test.h"
#include "view/driver_trial.h"
#include "view/fitting.h"
#include "view/quality_choice.h"
#include "view/steady_time.h"
#include "view/title_time.h"
#include "view/vista.h"

using namespace beyond;

namespace {

constexpr Quality kLow = Quality::kSmallest, kMedium = Quality::kLight, kHigh = Quality::kFull, kBest = Quality::kBest;
constexpr Size kScreens[] = {{640, 480}, {720, 720}, {1280, 720}, {1920, 1080}, {1080, 2400}, {2400, 1080}, {1216, 2688}, {2688, 1216}, {1440, 3168}, {3168, 1440}, {1600, 2560}};
constexpr double kLongest = 8;  // seconds that somebody waits for something better
constexpr double kUnit = TiltedCamera::kWidth * TiltedCamera::kHeight;

// Or another computer
struct Phone {
    std::string name;
    double light;   // seconds that its chip needs for a title with as many pixels in the light quality as the rooms ever have
    double shader;  // and its driver for a shader
    double wait;    // until somebody hears that a picture is finished
    Size window;
    double each() const { return light / ChipTest::takes(1, kMedium, 16 * kUnit); }
};

std::string text_of(const Size& size) { return std::to_string(size.width) + "x" + std::to_string(size.height); }
double pixels_of(const Size& size) { return static_cast<double>(size.width) * size.height; }

// So many pixels for one of the game where the rooms are shown
int steps_for(const Size& window) {
    const int width = std::min(window.width, window.height * 4 / 3);
    return steps_in({width, width * 3 / 4});
}

struct Start {
    Quality first = kLow, last = kLow, next = kLow;  // what the title begins with, what the player goes on with, and what the next start begins with
    int scale = 0;                                   // so many pixels the player has for one of the game
    bool around = false;                             // whether the rooms go on around the game's picture
    double title = 0;                                // seconds that the title takes then
};

// What there is before the title: nothing, as in a start whose test has failed, what the test of the chip says, or all shaders for that as well.
enum class Known { kNothing, kChip, kShaders };

// As view/vista.cpp does it. A pixel of the title costs what one of the rooms does.
Start start(const Phone& phone, Known known, const Size& window) {
    constexpr int kShaders = 84;  // that the full quality needs: 56, which are longer than the others (ShaderSet::time_left)
    QualityChoice choice;
    TitleTime time;
    choice.switch_on({});
    choice.be_careful(phone.shader > 0.030);
    if (known != Known::kNothing) choice.expect(ChipTest::best_for(phone.each(), phone.window));
    const int steps = steps_for(window);
    time.begin(window);
    choice.begin(steps);
    Start start;
    start.first = choice.best();
    for (int i = 0; choice.wants_time() && i < 20; i++) {
        const Quality quality = choice.best();
        const int scale = choice.scale();
        const Size canvas = time.fit(quality, Vista::canvas_for(window, quality, scale, steps), scale);
        const double work = ChipTest::takes(phone.each(), quality, pixels_of(canvas));
        const double seconds = time_without_waits(work + phone.wait, QualityChoice::kMost, [&](int count) { return count * work + phone.wait; });
        choice.judge(quality, scale, time.judge(quality, canvas, scale, seconds), time.larger());
        if (choice.best() > quality && known != Known::kShaders && phone.shader * kShaders > kLongest) choice.put_off();
    }
    start.last = choice.best();
    start.scale = choice.scale();
    start.around = choice.has_time_around(time.larger());
    const Size canvas = time.fit(start.last, Vista::canvas_for(window, start.last, start.scale, steps), start.scale);
    start.title = ChipTest::takes(phone.each(), start.last, pixels_of(canvas));
    QualityChoice::Found found;
    start.next = choice.take_news(found, true) ? found.quality : start.last;
    return start;
}

void check_start(const Phone& phone, Quality wanted, const Size& window, Known known) {
    const Start now = start(phone, known, window);
    const std::string name = phone.name + " in " + text_of(window) + (known == Known::kShaders ? "" : " without early shaders");
    check(now.first == wanted, name + " begins with quality " + std::to_string(static_cast<int>(now.first)) + " and not " + std::to_string(static_cast<int>(wanted)));
    check(now.last >= wanted, name + " goes on with less: " + std::to_string(static_cast<int>(now.last)));
    check(now.next >= now.last, name + " loses it with the next start");
    check(now.title <= QualityChoice::kMost, name + " has a title that takes " + std::to_string(now.title * 1000) + " ms");
}

void test_phones() {
    const Phone fast{"a fast chip with a slow driver", 0.0008, 0.300, 0.012, {1216, 2688}}, middle{"a chip in the middle", 0.0045, 0.060, 0.010, {1080, 2400}},
        weak{"a weak chip with a fast driver", 0.020, 0.004, 0.003, {720, 1600}}, weakest{"the weakest chip", 0.160, 0.050, 0.003, {720, 1600}};
    const auto check_both = [](const Phone& phone, Quality wanted) {
        for (const Known known : {Known::kChip, Known::kShaders}) {
            check_start(phone, wanted, phone.window, known);
            check_start(phone, wanted, {phone.window.height, phone.window.width}, known);  // It was turned while the original came.
        }
    };
    check_both(fast, kHigh);
    check_both(middle, kMedium);
    check_both(weak, kLow);
    check(start(fast, Known::kNothing, fast.window).first == kLow, "without all that a slow driver makes it begin with the least");
    Phone faster = fast;
    faster.light /= 4;
    check(start(faster, Known::kShaders, fast.window).next == kBest, "what there is still time for comes with the next start");
    check(start(fast, Known::kShaders, fast.window).next == kHigh, "but not if there is none left for what lies around the rooms then");
    for (const Known known : {Known::kNothing, Known::kChip, Known::kShaders}) {
        const Start now = start(weak, known, weak.window);
        check(now.last == kLow && now.scale == 2, "a weak one stays with that, as a handheld with this chip does: " + std::to_string(now.scale));
    }
    check(start(weakest, Known::kShaders, weakest.window).scale == 1, "and the weakest one has a single pixel for one of the game");

    const auto goes_on = [](const Phone& phone) { return start(phone, Known::kShaders, phone.window).around; };
    check(goes_on(fast) && !goes_on(middle) && !goes_on(weak) && !goes_on(weakest), "only a fast one has time for what lies around the rooms, and the others begin without it");

    // Its chip needs 2.8 ms for a title of 1434 x 896 pixels in the light quality (docs/VIEW.md).
    const Phone laptop{"a laptop with a monitor of 8:9", 0.0021, 0.004, 0.001, {2560, 2880}};
    const Start now = start(laptop, Known::kNothing, laptop.window);
    check(now.last == kHigh && now.around, laptop.name + " has time for all of it");
}

// Nobody makes shaders for a quality that is not meant for the chip, however long the driver takes for each. The first one is a PC with Windows, whose
// processor was busy: its title took 1.3 ms in the smallest quality, and it stayed with that for the whole first evening.
void test_computers() {
    const Phone fast{"a PC with one of the fastest chips and a slow driver", 0.0012, 0.100, 0.0004, {1920, 1044}}, middle{"an ordinary laptop", 0.0030, 0.060, 0.001, {1920, 1080}},
        office{"an office laptop with a small chip", 0.016, 0.080, 0.002, {1920, 1080}}, quick{"a PC with a quick driver", 0.0012, 0.010, 0.0004, {2560, 1440}};
    const Start before = start(fast, Known::kNothing, fast.window);
    check(before.last == kLow && before.next == kHigh, fast.name + " has the least in its first start if nobody measures the chip, and more in the second");
    check_start(fast, kHigh, fast.window, Known::kChip);
    check_start(quick, kHigh, quick.window, Known::kChip);
    check_start(middle, kMedium, middle.window, Known::kChip);
    const Start now = start(office, Known::kChip, office.window), without = start(office, Known::kNothing, office.window);
    check(now.first == kLow && now.last == without.last && now.scale == without.scale, office.name + " has what it had before: " + std::to_string(static_cast<int>(now.last)));
}

void test_driver() {
    const std::string on = "1", off = "0", mark = "2.000000";
    const auto start = [](const std::string* view, const std::string* slow, double third) {
        DriverTrial trial;
        trial.read(view, slow);
        for (double seconds : {0.125, 0.125, third, 0.25, 60.0}) {
            if (trial.needs_picture()) trial.took(seconds, seconds);
        }
        return trial;
    };
    for (double third : {0.01, 1.999}) {
        const auto quick = start(nullptr, nullptr, third);
        check(quick.count() == 4 && !quick.slow() && !quick.flat(), "even at 2.499 seconds the usual title follows");
    }
    DriverTrial busy;
    for (int i = 0; i < DriverTrial::kCount; ++i) busy.took(0.125, 3.0);
    check(!busy.slow() && busy.work() == 0.5 && busy.elapsed() == 12, "waiting for other programs does not make the driver slow");
    DriverTrial failed;
    failed.took(0.25, 0.5, false);
    check(failed.slow() && failed.flat() && !failed.needs_picture() && failed.work() == 0.25, "a failed drawing ends the test with its real time");
    const auto exact = start(nullptr, nullptr, 2.0);
    check(exact.count() == 4 && exact.slow() && exact.flat(), "2.5 seconds are enough");
    const auto above = start(nullptr, nullptr, 2.001);
    check(above.count() == 4 && above.slow() && above.flat(), "2.501 seconds give the flat view");
    for (const std::string* view : {&on, &off}) {
        const auto quick = start(view, nullptr, 0.1), slow = start(view, nullptr, 3.0);
        check(quick.count() == 4 && !quick.slow() && quick.flat() == (view == &off), "a quick driver keeps the earlier choice");
        check(slow.count() == 3 && slow.slow() && slow.flat(), "a slow driver switches to flat, even with an earlier choice");
        const auto first = start(view, &on, 3.0);
        check(!first.count() && first.slow() && first.flat() == (view == &off), "a slow driver is tried only once");
        const auto known = start(view, &off, 3.0), chosen = start(view, &mark, 3.0);
        check(!known.count() && !known.slow() && known.flat() == (view == &off), "a quick driver is tried only once");
        check(!chosen.count() && chosen.slow() && chosen.flat() == (view == &off), "who turns it back on keeps that choice");
    }
}

void test_promise() {
    const Size desktop{2560, 1440};
    check(ChipTest::best_for(0.000030, desktop) == kBest, "a fast Radeon begins with Best");
    check(ChipTest::best_for(0.000120, desktop) == kHigh, "the laptop still measures High first in this window");
    const double limit = 0.002 / ChipTest::takes(1, kBest, std::max(TitleTime::count(desktop, kBest), TitleTime::count({1440, 2560}, kBest)));
    check(ChipTest::best_for(limit * 0.999, desktop) == kBest && ChipTest::best_for(limit * 1.001, desktop) == kHigh,
          "only two milliseconds of the ten are promised to Best");
    const Phone radeon{"a fast chip after an update", 0.000030 * ChipTest::takes(1, kMedium, 16 * kUnit), 0.1, 0.0004, desktop};
    const Start first = start(radeon, Known::kChip, desktop);
    check(first.first == kBest && first.last == kBest && first.next == kBest, "the next start does not make another set of shaders");
    QualityChoice choice;
    choice.switch_on({});
    choice.expect(kBest);
    choice.begin(7);
    choice.judge(kBest, choice.scale(), 0.0611);
    check(choice.best() < kBest && choice.wants_time(), "the title can still correct an optimistic chip test");

    for (const Size& screen : kScreens) {
        const Size turned{screen.height, screen.width};
        Quality before = kBest;
        for (double each = 0.00001; each < 0.1; each *= 1.3) {
            const Quality promised = ChipTest::best_for(each, screen);
            check(promised <= before, text_of(screen) + ": a slower chip is promised more");
            check(promised == ChipTest::best_for(each, turned), text_of(screen) + ": it matters how the phone lies");
            before = promised;
        }
        check(before == kLow, text_of(screen) + ": the slowest one is promised the least");
        // While a chip sleeps it takes four times as long, and it may still be promised more.
        for (double each = 0.00001; each < 0.1; each *= 1.1) {
            if (ChipTest::best_for(each, screen) > kLow) check(!ChipTest::is_hopeless(4 * each, screen), text_of(screen) + ": it is given up though it only sleeps");
        }
        check(ChipTest::is_hopeless(0.150, screen), text_of(screen) + ": a processor that draws is known at once");
    }
}

// What the test of the chip finds out where a driver lets it wait
void test_waits() {
    constexpr double kPixels = 0.04;  // millions of a layer
    for (const double each : {0.0003, 0.001, 0.005, 0.070}) {
        for (const double wait : {0.0, 0.002, 0.010}) {
            const auto draw = [&](int layers) { return wait + layers * kPixels * each; };
            int layers = 1;
            while (ChipTest::is_too_little(draw(layers), draw(3 * layers)) && layers < 100000) layers *= 2;
            const double found = without_waits(draw(layers), draw(3 * layers), 3) / (layers * kPixels);
            const std::string name = std::to_string(each * 1000) + " ms for a million pixels and " + std::to_string(wait * 1000) + " of waiting: ";
            check(found > 0.99 * each && found < 1.01 * each, name + "it finds " + std::to_string(found * 1000));
            check(layers == 1 || draw(layers) + draw(3 * layers) < 0.075, name + "a picture of the page takes " + std::to_string((draw(layers) + draw(3 * layers)) * 1000));
        }
    }
    check(!ChipTest::is_too_little(0.050, 0.030), "where something disturbs it there is an end, too");
}

// The test of the chip has said that it is fast, and then the first pictures of the title take a hundred times as long as the others. The numbers are from the
// log of a PC with Windows.
void test_held_up() {
    constexpr double kUsual[] = {0.0023, 0.0021, 0.0020, 0.0023, 0.0021};
    for (const std::vector<double>& first : std::vector<std::vector<double>>{{}, {0.1757}, {0.1757, 0.1757}, {1.5}}) {
        SteadyTime time;
        for (size_t i = 0; !time.is_known(); i++) time.add(i < first.size() ? first[i] : kUsual[(i - first.size()) % std::size(kUsual)]);
        QualityChoice choice;
        QualityChoice::Found found;
        choice.switch_on({});
        choice.expect(kHigh);
        choice.begin(kPlainSteps);
        choice.judge(kHigh, kPlainSteps, time.seconds());
        const std::string name = std::to_string(first.size()) + " slow pictures: ";
        check(choice.best() == kHigh && !choice.wants_time(), name + "the quality is " + std::to_string(static_cast<int>(choice.best())));
        check(choice.take_news(found) && found.quality == kBest && found.rests < 0, name + "the next start has " + std::to_string(static_cast<int>(found.quality)));
    }
}

void test_title() {
    for (const Size& screen : kScreens) {
        const bool is_usual = 9 * screen.width <= 16 * screen.height && screen.width >= screen.height;
        const int steps = std::min(steps_for(screen), kPlainSteps);
        for (const double seconds : {0.001, 0.004, 0.009, 0.015, 0.100}) {
            TitleTime time;
            time.begin(screen);
            check(time.is_usual() == is_usual, text_of(screen) + ": whether it has the usual shape");
            check(time.fit(kHigh, screen, steps) == screen, text_of(screen) + ": before anything is measured the title has all pixels");
            const double of_rooms = time.judge(kHigh, screen, steps, seconds);
            const Size canvas = time.fit(kHigh, screen, steps);
            const std::string name = text_of(screen) + " with " + std::to_string(seconds * 1000) + " ms: ";
            check(is_usual ? of_rooms == seconds : of_rooms < seconds, name + "the rooms take " + std::to_string(of_rooms * 1000));
            check(is_usual || seconds < QualityChoice::kMost ? canvas == screen : canvas != screen, name + "the title has " + text_of(canvas));
            check(pixels_of(canvas) > 0.98 * std::min<double>(pixels_of(screen), steps * steps * kUnit), name + "that is less than the rooms have: " + text_of(canvas));
            const double shape = static_cast<double>(canvas.width) / canvas.height * screen.height / screen.width;
            check(shape > 0.99 && shape < 1.01, name + "it has another shape: " + text_of(canvas));
            // The same picture with those pixels says the same about the rooms, so nothing goes up and down.
            const double less = seconds * ChipTest::takes(1, kHigh, pixels_of(canvas)) / ChipTest::takes(1, kHigh, pixels_of(screen)), again = time.judge(kHigh, canvas, steps, less);
            check(again > 0.99 * of_rooms && again < 1.01 * of_rooms && time.fit(kHigh, screen, steps) == canvas, name + "the smaller one says something else about the rooms");
        }
    }
}

// What a phone with 1440 pixels in a row gets for the place behind the words
void test_fine_display() {
    for (const Size& screen : kScreens) {
        const bool is_finer = screen.width < screen.height && pixels_of(screen) > 1080 * 2400;
        for (const Quality quality : {kLow, kMedium, kHigh, kBest}) {
            TitleTime time;
            time.begin(screen);
            const Size canvas = time.fit(quality, screen, kPlainSteps);
            const std::string name = text_of(screen) + " in quality " + std::to_string(static_cast<int>(quality)) + ": ";
            check((canvas != screen) == (is_finer && quality < kHigh), name + "the title has " + text_of(canvas));
            check(pixels_of(canvas) > 0.99 * std::min<double>(pixels_of(screen), 1080 * 2400), name + "that is seen: " + text_of(canvas));
            time.judge(quality, canvas, kPlainSteps, 0.001);
            check(time.fit(quality, screen, kPlainSteps) == canvas, name + "a fast chip changes it");
        }
    }
}

// A window that is wider than 4:3, or a square one, where the chip has time for a single pixel for one of the game only
void test_single_pixel() {
    constexpr double kMost = 400 * 300;
    for (const Size& window : {Size{640, 480}, Size{720, 480}, Size{854, 480}, Size{1067, 480}, Size{480, 480}, Size{720, 720}, Size{1280, 720}, Size{2400, 1080}, Size{1080, 2400}}) {
        const auto all = [&](int steps) { return Vista::canvas_for(window, kLow, steps, steps_for(window)); };
        TitleTime time;
        time.begin(window);
        const Size whole = all(kCoarseSteps), canvas = time.fit(kLow, whole, kCoarseSteps);
        const std::string name = text_of(window) + " with a single pixel: the title has " + text_of(canvas) + " of " + text_of(whole);
        const bool is_upright = window.width < window.height;
        check(is_upright ? canvas == whole : pixels_of(canvas) < 1.01 * kMost, name + ", that is too much");
        check(pixels_of(canvas) > 0.99 * std::min(pixels_of(whole), kMost), name + ", that is too little");
        check(time.fit(kLow, all(kLeastSteps), kLeastSteps) == all(kLeastSteps), text_of(window) + ": with two nothing is taken away");
    }
}

}  // namespace

int main() {
    test_phones();
    test_computers();
    test_driver();
    test_promise();
    test_waits();
    test_held_up();
    test_title();
    test_fine_display();
    test_single_pixel();
    return result();
}
