// How the HD-2D view chooses its quality from the time that pictures took (view/quality_choice.h), and how large it draws for a screen
// (view/fitting.h).
#include "system_checks.h"
#include "view/fitting.h"
#include "view/quality_choice.h"

using namespace beyond;

namespace {

using Found = QualityChoice::Found;
constexpr Quality kLow = Quality::kSmallest, kMedium = Quality::kLight, kHigh = Quality::kFull, kBest = Quality::kBest;

// A computer that needs so many seconds for a picture of the light quality with four pixels in a row for one of the game.
struct Computer {
    double light = 0.001;
    double heavier = 1;  // the full quality costs it so many times more than most others
    double takes(Quality quality, int scale) const {
        constexpr double kSame = 1.4;  // does not grow with the pixels
        return light * QualityChoice::kCosts[static_cast<int>(quality)] * (kSame + scale * scale) / (kSame + 16) * (quality >= Quality::kFull ? heavier : 1);
    }
};

// Behind the first page: whatever the program wants to know. Gives how often that was.
int begin(QualityChoice& choice, const Computer& computer) {
    int measured = 0;
    for (; choice.wants_time() && measured < 20; measured++) choice.judge(choice.best(), choice.scale(), computer.takes(choice.best(), choice.scale()));
    return measured;
}

// The next start of the program, with what the last one has kept
int begin(QualityChoice& choice, const Computer& computer, int window, Found found, int own = 0) {
    choice.switch_on(found);
    choice.begin(window, own);
    return begin(choice, computer);
}

// Beside the game, which has nothing else than what was there at first: enough pictures for a verdict, with as many between two measured ones as the view has.
void show(QualityChoice& choice, double seconds, double between = 1.0 / 60) {
    const Quality quality = choice.best();
    const int scale = choice.scale();
    for (int i = 0; i < QualityChoice::kSamples; i++) {
        for (int picture = 0; picture < 15; picture++) choice.pass(between);
        choice.add(quality, scale, seconds);
    }
}

bool is(const QualityChoice& choice, Quality quality, int scale) { return choice.best() == quality && choice.scale() == scale; }

void test_first_start() {
    QualityChoice choice;
    check(choice.best() == kHigh && !choice.wants_time(), "tests draw everything, on every computer");
    choice.begin(2);
    check(choice.best() == kHigh, "whatever the size of the window");

    Found found;
    choice.switch_on({});
    choice.begin(4);
    check(choice.wants_time() && choice.best() == kMedium && !choice.take_news(found), "nobody knows this computer, so it begins with little");
    check(begin(choice, {0.007}) == 1 && choice.best() == kMedium, "which is enough for many");
    check(choice.take_news(found) && found == Found{4, kMedium, 0, 0}, "that is kept");
    check(!choice.take_news(found), "once");
    check(choice.take_change() && !choice.take_change(), "and told once");

    check(begin(choice, {0.003}, 4, {}) == 2 && choice.best() == kHigh, "a fast one gets everything, and that is measured as well");
    check(choice.take_news(found) && found == Found{4, kHigh, 4, 0}, "before it is kept");
    check(begin(choice, {0.011}, 4, {}) == 2 && choice.best() == kLow, "a slow one gets the least");
}

// The best quality is one more step, and only one is made in each start.
void test_steps() {
    QualityChoice choice;
    Found found;
    begin(choice, {0.001}, 4, {});
    check(choice.best() == kHigh && choice.take_news(found) && found == Found{4, kBest, 0, -1}, "one with a lot of time gets the finest the next time");
    choice.switch_on(found);
    choice.begin(4);
    check(choice.best() == kBest && choice.take_news(found) && found == Found{4, kHigh, 0, QualityChoice::kRests}, "if the program does not come back from there it begins without it again");
    check(begin(choice, {0.001}) == 1 && choice.best() == kBest && choice.take_news(found) && found == Found{4, kBest, 4, 0}, "and stays there when it works");
    choice.switch_on(found);
    choice.begin(4);
    check(!choice.take_news(found) && begin(choice, {0.001}) == 1 && choice.best() == kBest, "from then on it begins like that");
}

// What looks as if there was time for it, and then there is not
void test_failed_step() {
    const Computer computer{0.003, 2};
    QualityChoice choice;
    Found found;
    choice.switch_on({});
    choice.begin(4);
    choice.judge(kMedium, 4, computer.takes(kMedium, 4));
    check(choice.best() == kHigh && choice.take_news(found) && found == Found{4, kMedium, 0, QualityChoice::kRests}, "as long as it is only tried the other is kept");
    begin(choice, computer);
    check(choice.best() == kMedium && !choice.wants_time(), "what is too slow goes");
    check(!choice.take_news(found) || found == Found{4, kMedium, 0, QualityChoice::kRests}, "that is still so");
    for (int starts = 1; starts < QualityChoice::kRests; starts++) {
        check(begin(choice, computer, 4, found) == 1 && choice.best() == kMedium, "in the next starts nobody waits for it again");
        choice.take_news(found);
    }
    check(begin(choice, computer, 4, found) > 1, "but some time it is tried once more");
}

// Something else runs on the computer.
void test_disturbed_start() {
    const Computer computer{0.004}, disturbed{0.011};
    QualityChoice choice;
    Found found{4, kHigh, 4, 0};
    check(begin(choice, computer, 4, found) == 1 && choice.best() == kHigh, "a computer has just enough time for this");
    begin(choice, disturbed, 4, found);
    check(choice.best() == kLow && choice.take_news(found) && found == Found{4, kHigh, 4, -1}, "in one start everything takes three times as long");
    begin(choice, computer, 4, found);
    check(choice.best() == kHigh && choice.take_news(found) && found == Found{4, kHigh, 4, 0}, "in the next one all is well again");
    begin(choice, disturbed, 4, found);
    choice.take_news(found);
    begin(choice, disturbed, 4, found);
    check(choice.best() == kLow && choice.take_news(found) && found == Found{4, kLow, 4, QualityChoice::kRests}, "what does not fit twice is left alone for a while");

    found = {2, kLow, 2, 0};
    begin(choice, {0.030}, 2, found);
    check(is(choice, kLow, 2), "a weak one has two pixels for one of the game");
    begin(choice, {0.090}, 2, found);
    check(is(choice, kLow, 1) && choice.take_news(found) && found == Found{2, kLow, 2, -1}, "and also does not lose them for ever");
    choice.switch_on(found);
    choice.begin(2);
    check(is(choice, kLow, 2) && choice.take_news(found) && found == Found{2, kLow, 1, QualityChoice::kRests}, "but if the program does not come back from there it begins without them");
    begin(choice, {0.030});
    check(is(choice, kLow, 2) && choice.take_news(found) && found == Found{2, kLow, 2, 0}, "if it does all is well");
}

// The better one needs shaders that take too long.
void test_put_off() {
    QualityChoice choice;
    Found found;
    choice.switch_on({});
    choice.begin(4);
    choice.judge(kMedium, 4, 0.003);
    choice.put_off();
    check(is(choice, kMedium, 4) && !choice.wants_time(), "nobody waits for them now");
    check(choice.take_news(found) && found == Found{4, kHigh, 0, -1}, "the next start does");
}

// Beside the game, where a village asks for more than the title
void test_later() {
    QualityChoice choice;
    Found found;
    begin(choice, {0.003}, 4, {4, kHigh, 4, 0});
    for (int picture = 0; picture < 5000; picture++) choice.pass(1.0 / 60);
    check(!choice.wants_time(), "as long as all is well nothing is measured");
    for (int picture = 0; picture < 1500; picture++) choice.pass(1.0 / 30);
    check(choice.wants_time(), "a place where the pictures come late is looked at");
    choice.take_news(found);
    show(choice, 0.018, 1.0 / 30);
    check(choice.best() == kMedium && !choice.wants_time(), "and then there is less, as soon as nobody sees the change");
    check(choice.take_news(found) && found == Found{4, kMedium, 0, QualityChoice::kRests}, "also in the next starts");
    for (int picture = 0; picture < 1500; picture++) choice.pass(1.0 / 30);
    show(choice, 0.001, 1.0 / 30);
    check(choice.best() == kMedium, "something better never comes while somebody plays");

    begin(choice, {0.003}, 4, {4, kHigh, 4, 0});
    for (int picture = 0; picture < 1500; picture++) choice.pass(1.0 / 30);
    show(choice, 0.005, 1.0 / 30);
    check(choice.best() == kHigh, "pictures that are late for other reasons do not count");
    show(choice, 0.012);
    check(choice.best() == kHigh, "and a slow one does not either, as long as they come in time");
}

void test_other_window() {
    QualityChoice choice;
    Found found{2, kHigh, 2, 0};
    choice.switch_on(found);
    choice.begin(4);
    check(is(choice, kHigh, 4) && choice.wants_time(), "in a larger window it begins like the last time and looks whether that still fits");
    begin(choice, {0.003});
    check(choice.take_news(found) && found == Found{4, kHigh, 4, 0}, "and keeps that");
}

// A phone is turned while somebody plays.
void test_turning() {
    QualityChoice choice;
    Found found;
    begin(choice, {0.008}, 4, {});
    check(is(choice, kMedium, 4) && choice.take_news(found), "a phone that lies on its side has the light quality");
    choice.begin(2);
    check(is(choice, kMedium, 2) && !choice.wants_time(), "upright it has that as well, because another one would have to be made ready");
    check(choice.take_news(found) && found.scale == 2, "that is kept");
    choice.begin(4);
    check(is(choice, kMedium, 4) && !choice.wants_time(), "turned back it is as it was");

    begin(choice, {0.0018}, 8, {8, kHigh, 0, 0});
    check(is(choice, kHigh, 5), "a large screen has as many pixels as there is time for");
    choice.begin(4);
    check(is(choice, kHigh, 4) && !choice.wants_time(), "in another window they are worked out");
    choice.begin(8);
    check(is(choice, kHigh, 5), "and remembered");

    begin(choice, {0.001}, 2, {}, 3);
    choice.begin(4, 3);
    check(choice.best() == kHigh, "what the player wants stays, however the phone lies");
}

void test_large_window() {
    QualityChoice choice;
    choice.begin(8);
    check(choice.scale() == 8, "tests draw as fine as the window shows");
    choice.begin(8, 1);
    check(is(choice, kLow, QualityChoice::kPlainScale), "but not in the lighter qualities");

    Found found;
    choice.switch_on({8, kHigh, 0, 0});
    choice.begin(8);
    check(choice.scale() == QualityChoice::kPlainScale, "nothing is drawn finer before it has been measured");
    check(begin(choice, {0.0023}) == 2 && choice.scale() == 5 && choice.take_news(found) && found == Found{8, kHigh, 5, 0}, "a little time makes it a little finer");
    check(begin(choice, {0.0028}, 8, found) == 1 && choice.scale() == 5, "it stays while it fits");
    for (int picture = 0; picture < 1500; picture++) choice.pass(1.0 / 30);
    show(choice, 0.014, 0.030);
    check(is(choice, kHigh, 4), "and is given up before the quality");
    check(begin(choice, {0.0032}, 8, found) == 2 && is(choice, kHigh, 4), "also at the start");
}

void test_weak_computer() {
    QualityChoice choice;
    Found found;
    choice.switch_on({});
    choice.begin(3);
    choice.judge(kMedium, 3, 0.025);
    check(is(choice, kLow, 2), "a weak one with a large screen goes on with few pixels");
    choice.judge(kLow, 2, 0.003);
    check(is(choice, kLow, 3), "it gets more where there is time");
    choice.judge(kLow, 3, 0.007);
    check(is(choice, kLow, 3) && !choice.wants_time() && choice.take_news(found) && found == Found{3, kLow, 3, 0}, "and keeps them");
    choice.switch_on(found);
    choice.begin(3);
    choice.judge(kLow, 3, 0.012);
    check(is(choice, kLow, 2) && choice.wants_time(), "or gives some back, and looks whether that is enough");
}

// Where two pixels for one of the game are still too many
void test_weakest_computer() {
    QualityChoice choice;
    Found found;
    choice.switch_on({});
    choice.begin(2);
    choice.judge(kMedium, 2, 0.090);
    check(is(choice, kLow, 2), "nobody takes a single pixel for one of the game because of a guess");
    choice.judge(kLow, 2, 0.060);
    check(is(choice, kLow, 1) && choice.wants_time(), "but where two have really been too slow");
    choice.judge(kLow, 1, 0.018);
    check(is(choice, kLow, 1) && !choice.wants_time() && choice.take_news(found) && found == Found{2, kLow, 1, 0}, "there is nothing below that");
    choice.switch_on(found);
    choice.begin(2);
    check(is(choice, kLow, 1), "the next time begins with it");
    choice.judge(kLow, 1, 0.004);
    check(is(choice, kLow, 1), "a little time is not enough for four times the pixels");
    choice.switch_on(found);
    choice.begin(2);
    choice.judge(kLow, 1, 0.003);
    check(is(choice, kLow, 2), "more is");

    begin(choice, {0.1}, 4, {});
    check(is(choice, kLow, 1), "in a large window as well");
    choice.begin(3);
    check(is(choice, kLow, 1) && !choice.wants_time(), "which stays when a phone is turned");
    choice.begin(4);
    check(is(choice, kLow, 1), "and turned back");
    for (int picture = 0; picture < 1500; picture++) choice.pass(1.0 / 20);
    show(choice, 0.030, 0.050);
    check(is(choice, kLow, 1) && !choice.wants_time(), "more than that cannot be done");

    begin(choice, {0.080}, 2, {}, 1);
    check(is(choice, kLow, 1), "it counts for whoever wants the smallest quality as well");
    choice.begin(2, 2);
    check(is(choice, kMedium, 2), "and for nobody else");

    QualityChoice kept;
    kept.keep_scale(1);
    kept.begin(2, 1);
    check(kept.scale() == 1, "a test can ask for it");
    kept.begin(2, 2);
    check(kept.scale() == 2, "which is only for the smallest quality");
}

void test_own_choice() {
    QualityChoice choice;
    Found found{4, kMedium, 0, 0};
    choice.switch_on(found);
    choice.begin(4, 1);
    check(choice.best() == kLow, "what the player wants counts at once");
    begin(choice, {0.001});
    check(choice.best() == kLow && !choice.take_news(found), "and stays, however fast the computer is, and nobody writes it down as found");
    choice.begin(4, 3);
    for (int picture = 0; picture < 1500; picture++) choice.pass(1.0 / 20);
    show(choice, 0.050, 0.060);
    check(choice.best() == kHigh, "or slow");
    choice.begin(4);
    check(choice.best() == kMedium && !choice.wants_time(), "without a wish it is as before");
    check(choice.take_news(found) && found == Found{4, kMedium, 0, 0}, "and that is kept again");

    begin(choice, {0.005}, 4, {}, 3);
    check(choice.best() == kHigh, "a player may want something before anybody knows the computer");
    choice.begin(4);
    check(choice.best() == kMedium, "then the program knows how much of that there is time for");
}

// Where every shader means a long wait
void test_careful() {
    QualityChoice choice;
    choice.switch_on({});
    choice.be_careful(true);
    choice.begin(4);
    check(choice.wants_time() && choice.best() == kLow, "a computer that nobody knows begins with the smallest");
    begin(choice, {0.003});
    check(choice.best() == kHigh, "how long it translates says nothing about how fast it draws");
    choice.switch_on({4, kHigh, 4, 0});
    choice.begin(4);
    check(choice.best() == kHigh, "and one that is known has them already");
}

// Where the processor draws
void test_no_chip() {
    for (const char* name : {"Apple Software Renderer", "llvmpipe (LLVM 21.1.2, 256 bits)", "softpipe", "GDI Generic", "Google SwiftShader",
                             "ANGLE (Google, Vulkan 1.3.0 (SwiftShader Device (Subzero) (0x0000C0DE)), SwiftShader driver)",
                             "ANGLE (Microsoft, Microsoft Basic Render Driver Direct3D11 vs_5_0 ps_5_0, D3D11)"}) {
        check(!has_graphics_chip(name), std::string(name) + " is no chip");
    }
    for (const char* name : {"", "Mali-G31", "Adreno (TM) 618", "Apple GPU", "AMD Radeon Pro 5300M OpenGL Engine", "Mesa Intel(R) Arc(tm) B390 (PTL)",
                             "ANGLE (NVIDIA, NVIDIA GeForce GTX 1050 Direct3D11 vs_5_0 ps_5_0, D3D11)"}) {
        check(has_graphics_chip(name), std::string(name) + " is a chip, or may be one");
    }
    QualityChoice choice;
    choice.do_without_chip();
    choice.switch_on({});
    choice.begin(4);
    check(choice.best() == kLow, "without a chip it begins with the smallest");
    begin(choice, {0.0001});
    check(choice.best() == kMedium, "and takes nothing better than the light one by itself, however fast it is");
    choice.begin(2);
    check(choice.best() <= kMedium, "also in another window");
    choice.begin(2, 3);
    check(choice.best() == kHigh, "but what the player wants counts");
    choice.switch_on({4, kHigh, 4, 0});
    choice.begin(4);
    check(choice.best() == kMedium, "and what was found when there was a chip does not");
}

// While the benchmark runs
void test_hold() {
    QualityChoice choice;
    choice.switch_on({4, kHigh, 4, 0});
    choice.begin(4);
    choice.hold(true);
    check(!choice.wants_time(), "nothing is measured");
    for (int i = 0; i < 5; i++) show(choice, 0.050, 0.060);
    Found found;
    check(is(choice, kHigh, 4) && !choice.take_change() && !choice.take_news(found), "and nothing changes, however slow it is");
    choice.hold(false);
    check(choice.wants_time(), "afterwards all goes on");
    show(choice, 0.050, 0.060);
    check(choice.best() < kHigh && choice.take_news(found), "and what is too slow goes");

    check(QualityChoice::guess(0.0022, kHigh, 4, kBest, 4) > 0.0047 && QualityChoice::guess(0.0022, kHigh, 4, kBest, 4) < 0.0049, "what the best one would take");
    check(QualityChoice::guess(0.0070, kLow, 2, kLow, 4) > 0.0220, "more pixels take longer");
    check(QualityChoice::has_time(0.0099, false) && !QualityChoice::has_time(0.0099, true) && QualityChoice::has_time(0.0079, true), "a guess has to fit easily");
}

void test_sizes() {
    const auto fits = [](Size shown, Quality quality, Size scene, Size finished) {
        const Fitting fitting = fit_to(shown, quality, steps_in(shown));
        return fitting.scene == scene && fitting.finished == finished;
    };
    check(fits({1280, 960}, Quality::kFull, {1280, 960}, {1280, 960}), "in full quality the scene has the pixels of the screen");
    check(fits({1440, 1080}, Quality::kBest, {2160, 1620}, {1440, 1080}), "in the best one more");
    check(fits({2560, 1920}, Quality::kBest, {2560, 1920}, {2560, 1920}), "but not where they are tiny");
    check(fits({320, 240}, Quality::kFull, {640, 480}, {320, 240}), "a small screen gets a larger scene, or the game's pixels would melt into each other");
    check(fits({640, 480}, Quality::kLight, {512, 448}, {640, 480}), "with less power it has whole steps");
    check(fits({640, 480}, Quality::kSmallest, {512, 448}, {640, 480}), "whatever the light");
    check(fits({2880, 2160}, Quality::kLight, {1024, 896}, {1024, 896}), "and stays small on a large screen");
    const Fitting least = fit_to({640, 480}, Quality::kSmallest, kCoarseSteps);
    check(least.scene == Size{256, 224} && least.finished == Size{640, 480}, "at the least it has the pixels of the game, and is finished for the screen all the same");
    check(steps_in({640, 480}) == 2 && steps_in({1280, 960}) == 4 && steps_in({300, 200}) == 2, "which are counted from the window");
    const Fitting coarse = fit_to({2560, 1920}, Quality::kFull, 6);
    check(steps_in({2560, 1920}) == 9 && coarse.scene == Size{1707, 1280} && coarse.finished == Size{2560, 1920}, "where time is short the scene is coarser");
}

}  // namespace

int main() {
    test_first_start();
    test_steps();
    test_failed_step();
    test_disturbed_start();
    test_put_off();
    test_later();
    test_other_window();
    test_turning();
    test_large_window();
    test_weak_computer();
    test_weakest_computer();
    test_own_choice();
    test_careful();
    test_no_chip();
    test_hold();
    test_sizes();
    return result();
}
