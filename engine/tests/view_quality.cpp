// How the HD-2D view chooses its quality from the time that pictures took (view/quality_choice.h), and how large it draws for a screen
// (view/fitting.h).
#include <algorithm>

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
void show(QualityChoice& choice, double seconds, double between = 1.0 / 60, double beside = 0) {
    const Quality quality = choice.best();
    const int scale = choice.scale();
    for (int i = 0; i < QualityChoice::kSamples; i++) {
        for (int picture = 0; picture < 15; picture++) choice.pass(between);
        choice.add(quality, scale, seconds, beside);
    }
}

// Pictures come too late for long enough to look for the reason.
void come_late(QualityChoice& choice, double between = 1.0 / 20) {
    for (int picture = 0; picture < 1500; picture++) choice.pass(between);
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

    // So it goes on a PC with a fast chip, whose driver takes a tenth of a second for each shader.
    const Computer fast{0.001};
    choice.switch_on({});
    choice.be_careful(true);
    choice.begin(4);
    check(is(choice, kLow, 4), "where a shader takes long the first start begins with the fewest");
    choice.judge(kLow, 4, fast.takes(kLow, 4));
    check(choice.best() == kHigh, "finds out that there is time for more");
    choice.put_off();
    check(is(choice, kLow, 4) && choice.take_news(found) && found == Found{4, kHigh, 0, -1}, "and leaves that to the second one");
    check(begin(choice, fast, 4, found) == 1 && choice.best() == kHigh && choice.take_news(found) && found == Found{4, kBest, 0, -1}, "which has it");
    check(begin(choice, fast, 4, found) == 1 && choice.best() == kBest && choice.take_news(found) && found == Found{4, kBest, 4, 0}, "and the third one the finest");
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

constexpr double kThird = 1.0 / 3, kQuarter = 0.25;  // of the window, around the game's picture on a screen that is higher than wide, and on a square one
constexpr double kTall = 1.5;                          // times the game's picture is that screen

// A window of another shape than the game's picture
void test_around() {
    QualityChoice choice;
    Found found{4, kHigh, 4, 0};
    begin(choice, {0.002}, 4, found);
    check(is(choice, kHigh, 4) && choice.has_time_around(kTall), "at first it shows what lies around the game's picture");
    show(choice, 0.009, 1.0 / 60, kThird);
    check(choice.has_time_around(kTall), "as long as there is time for all of it");
    come_late(choice);
    check(choice.wants_time(), "where pictures come too late it looks for the reason");
    show(choice, 0.014, 0.050, kThird);
    check(is(choice, kHigh, 4) && !choice.has_time_around(kTall) && choice.take_change(), "then that goes first, and the game's picture keeps all it has");
    check(choice.take_news(found) && found == Found{4, kHigh, 4, QualityChoice::kRests, true}, "which is kept for the next start");
    come_late(choice);
    show(choice, 0.014, 0.050, kThird);
    check(is(choice, kHigh, 4), "nothing else goes while that is still to be seen");
    come_late(choice);
    show(choice, 0.014, 0.050);
    check(choice.best() < kHigh && !choice.has_time_around(kTall), "but if it is too slow without it, too");

    choice.switch_on(found);
    choice.begin(4);
    check(!choice.has_time_around(kTall), "the next start begins without it");
    for (int start = 0; start < QualityChoice::kRests; start++) choice.switch_on(found), found.rests = std::max(found.rests - 1, 0);
    check(choice.has_time_around(kTall), "after some of them it is tried again");
    choice.switch_on({4, kHigh, 4, 3, true});
    choice.begin(4);
    begin(choice, {0.001});
    choice.begin(6);
    check(choice.has_time_around(kTall), "and in another window");

    choice.switch_on({});
    choice.begin(4, 3);
    begin(choice, {0.002});
    come_late(choice);
    show(choice, 0.014, 0.050, kThird);
    check(is(choice, kHigh, 4) && !choice.has_time_around(kTall) && !choice.take_news(found), "it also goes first where the player has chosen the quality");
}

// The same where every second picture of the screen is the best that there is time for
void test_around_on_weak_chips() {
    constexpr double kEverySecond = 1.0 / 30, kEveryThird = 1.0 / 20;  // of the pictures that the screen could show
    const auto after = [&](const Found& found, double seconds, double between, double beside) {
        QualityChoice choice;
        choice.switch_on(found);
        choice.begin(found.scale);
        come_late(choice, between);
        show(choice, seconds, between, beside);
        return choice;
    };
    QualityChoice choice = after({3, kLow, 1, 3}, 0.024, kEverySecond, kQuarter);
    check(is(choice, kLow, 1) && choice.has_time_around(kTall), "what lies around the game's picture stays where that would come no sooner alone");
    choice = after({3, kLow, 1, 3}, 0.013, kEverySecond, kQuarter);
    check(!choice.has_time_around(kTall), "it goes where the game's picture alone would be in time for every one");
    choice = after({3, kLow, 1, 3}, 0.036, kEveryThird, kQuarter);
    check(!choice.has_time_around(kTall), "and where not even every second one is in time with it");

    choice = after({3, kLow, 3, 3}, 0.030, kEverySecond, kQuarter);
    check(is(choice, kLow, 2) && choice.has_time_around(kTall), "the game's picture gets as coarse as it would alone");
    come_late(choice, kEverySecond);
    show(choice, 0.016, kEverySecond, kQuarter);
    check(is(choice, kLow, 1) && choice.has_time_around(kTall), "down to a single pixel for one of the game");
    choice = after({3, kLow, 2, 3}, 0.013, kEverySecond, kQuarter);
    check(is(choice, kLow, 2) && !choice.has_time_around(kTall), "but never coarser than that");

    choice = after({4, kHigh, 4, 3}, 0.018, kEverySecond, kThird);
    check(is(choice, kMedium, 4) && choice.has_time_around(kTall), "another quality, too, is the one that there would be time for alone");
    choice = after({4, kHigh, 4, 3}, 0.030, kEverySecond, kThird);
    check(is(choice, kHigh, 4) && !choice.has_time_around(kTall), "and what lies around goes before that has to be a lower one");
}

// Where a large screen has time for more pixels
void test_around_in_fine_pictures() {
    QualityChoice choice;
    choice.switch_on({9, kHigh, 7, 3});
    choice.begin(9);
    come_late(choice);
    show(choice, 0.014, 0.050, kThird);
    check(is(choice, kHigh, 5) && choice.has_time_around(kTall), "what is finer than the plain scale goes before what lies around the game's picture");
    come_late(choice);
    show(choice, 0.030, 0.050, kThird);
    check(is(choice, kHigh, 4) && choice.has_time_around(kTall), "all of it, and the quality stays");
    come_late(choice);
    show(choice, 0.014, 0.050, kThird);
    check(is(choice, kHigh, 4) && !choice.has_time_around(kTall), "after that the rest goes as in every other window");
}

// The game's picture has a third of a phone that is held upright. What it takes alone the first page knows (title_time.h).
void test_around_at_the_start() {
    constexpr double kUpright = 2.96, kAcross = 1.67;
    const auto after = [](const Computer& computer, const Found& found, double larger, int own = 0) {
        QualityChoice choice;
        choice.switch_on(found);
        choice.begin(6, own);
        while (choice.wants_time()) choice.judge(choice.best(), choice.scale(), computer.takes(choice.best(), choice.scale()), larger);
        return choice;
    };
    const Found known{6, kHigh, 4, 3}, open{6, kHigh, 4, 0};  // The second one tries something better.
    QualityChoice choice = after({0.0015}, known, kUpright);
    check(is(choice, kHigh, 4) && choice.has_time_around(kUpright), "a fast phone shows all that there is around the game's picture");
    choice = after({0.0030}, known, kUpright);
    check(is(choice, kHigh, 4) && !choice.has_time_around(kUpright), "where there is only time for the game's picture nobody ever sees it");
    check(choice.has_time_around(kTall), "but in another window, where it is less");
    Found found;
    check(choice.take_news(found) && !found.alone, "every start asks that anew");
    choice = after({0.0045}, known, kAcross);
    check(is(choice, kHigh, 4) && !choice.has_time_around(kAcross), "it costs the game's picture nothing: that keeps its quality");
    choice = after({0.0030}, known, 0);
    check(choice.has_time_around(kUpright), "where the title is as large as the window that says nothing about it");
    choice = after({0.0060}, {6, kMedium, 0, 3}, kTall, 3);
    check(is(choice, kHigh, 4) && !choice.has_time_around(kTall), "if the player wants more than there is time for, that comes alone");

    // In a window of 8:9 half as much again is to be seen. Who has time for the game's picture has time for that as well.
    for (double light = 0.0005; light < 0.02; light *= 1.07) {
        choice = after({light}, known, kTall);
        const double alone = Computer{light}.takes(choice.best(), choice.scale());
        check(alone > QualityChoice::kMost || choice.has_time_around(kTall), "there are bars beside a picture that takes " + std::to_string(alone * 1000) + " ms");
    }

    const auto better = [&](double light, double larger) { return after({light}, open, larger); };
    check(better(0.0015, 0).best() == kBest && better(0.0009, 0).scale() > 4, "a fast computer gets the best quality, or more pixels");
    choice = better(0.0015, kTall);
    check(is(choice, kHigh, 5) && choice.has_time_around(kTall), "but not where it would lose what lies around the game's picture for that");
    choice = better(0.0009, kTall);
    check(choice.best() == kBest && choice.has_time_around(kTall), "a faster one has time for both");
    choice = better(0.0015, 9);
    check(choice.best() == kBest && !choice.has_time_around(9), "and where there is no time for it anyway it holds up nothing");
    for (double light = 0.0002; light < 0.02; light *= 1.07) {
        for (const double larger : {kTall, kAcross, kUpright}) {
            // What the last start has found the next one has as well.
            choice = after({light}, known, larger);
            const bool goes_on = choice.has_time_around(larger);
            choice = after({light}, open, larger);
            check(choice.has_time_around(larger) == goes_on, "what lies around comes or goes from one start to the next");
            choice.take_news(found);
            choice = after({light}, found, larger);
            check(choice.has_time_around(larger) == goes_on, "or two starts later");
        }
    }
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

// Its chip was measured while the original game came (view/chip_test.h).
void test_expected() {
    QualityChoice choice;
    Found found;
    choice.switch_on({});
    choice.be_careful(true);
    choice.expect(kHigh);
    choice.begin(4);
    check(choice.wants_time() && choice.best() == kHigh, "a computer that nobody knows begins with what its chip should have time for");
    check(choice.take_news(found, true) && found == Found{4, kHigh, 0, -1}, "if the player leaves before that is measured the next start begins with it, too");
    check(begin(choice, {0.001}) == 1 && choice.best() == kHigh && choice.take_news(found) && found == Found{4, kBest, 0, -1}, "the best one comes with the next start");
    choice.switch_on({});
    choice.expect(kHigh);
    choice.begin(4);
    check(begin(choice, {0.007}) == 2 && choice.best() == kMedium, "if there is no time for it after all it goes");
    choice.switch_on({});
    choice.expect(kMedium);
    choice.begin(4);
    check(begin(choice, {0.003}) == 2 && choice.best() == kHigh, "and what was expected too low gets more in the same start");
    choice.switch_on({4, kLow, 4, 0});
    choice.expect(kHigh);
    choice.begin(4);
    check(choice.best() == kLow, "who is known already begins as the last start has ended");
    choice.switch_on({});
    choice.expect(kHigh);
    choice.switch_on({});
    choice.begin(4);
    check(choice.best() == kLow, "and nobody expects anything of another start");
}

// Somebody else covers the program, and a phone may end it there.
void test_leaving() {
    QualityChoice choice;
    Found found;
    begin(choice, {0.001}, 4, {});
    choice.take_news(found);
    check(!choice.take_news(found, true) && found == Found{4, kBest, 0, -1}, "what was put off has been written already");
    choice.switch_on(found);
    choice.begin(4);
    check(choice.take_news(found) && found == Found{4, kHigh, 0, QualityChoice::kRests}, "something better is only tried");
    check(choice.take_news(found, true) && found == Found{4, kBest, 0, -1}, "that somebody leaves in the middle of it says nothing about it, so the next start tries it again");
    check(choice.take_news(found) && found == Found{4, kHigh, 0, QualityChoice::kRests} && !choice.take_news(found), "but if the player comes back all is as before");
    begin(choice, {0.001});
    check(choice.take_news(found, true) && found == Found{4, kBest, 4, 0} && !choice.take_news(found, true), "and once it is known it is known");
    choice.begin(4, 1);
    check(!choice.take_news(found, true), "what the player wants is not written as found");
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
    choice.expect(kHigh);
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

// Two who play side by side, each with half of the screen
void test_share() {
    QualityChoice one;
    one.switch_on({4, kHigh, 4, 0});
    one.begin(4);
    begin(one, {0.003});
    check(is(one, kHigh, 4), "there is time for one picture");

    QualityChoice both = one;
    both.begin(3);
    both.share(2);
    show(both, 0.007);
    check(both.best() == kHigh, "two that each take a little longer are no harm as long as they come in time");
    come_late(both);
    show(both, 0.004, 1.0 / 20);
    check(both.best() == kHigh, "or if it is not they who are late");
    come_late(both);
    show(both, 0.007, 1.0 / 20);
    check(both.best() < kHigh, "but one after the other they may be too slow where one alone would not be");
    const Quality less = both.best();
    both.share(1);
    both.begin(4);
    check(both.best() == less, "and that stays when there is one picture for both again");
    check(is(one, kHigh, 4), "whoever plays alone afterwards has what was found for him");
}

// So many pictures side by side, each of another room
void test_pictures() {
    QualityChoice choice;
    check(choice.pictures(4) == 4, "as long as nothing is measured there is a picture for everybody");
    const auto fit = [](double seconds, Quality quality, int scale) {
        QualityChoice one;
        one.switch_on({4, quality, 4, 0});
        one.begin(4);
        one.judge(quality, scale, seconds);
        return one.pictures(4);
    };
    check(fit(0.004, kHigh, 4) == 4 && fit(0.006, kLow, 2) == 4, "a quick computer has one for each of four");
    check(fit(0.008, kLow, 2) == 3, "a slower one for three, or fewer than thirty would come in a second");
    check(fit(0.012, kLow, 2) == 2 && fit(0.033, kLow, 1) == 0, "and the slowest one not even two");
    check(fit(0.012, kLow, 1) == 2, "a guess never makes it less work");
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
    const auto behind = [](Size shown, bool fine = true) { return fit_to(shown, Quality::kBest, steps_in(shown), true, fine).scene; };
    check(behind({1920, 1080}) == Size{2880, 1620} && behind({3840, 2160}) == Size{4800, 2700}, "for the eye behind the player the largest screens have some more of it, too");
    check(behind({1920, 1080}, false) == Size{2880, 1620} && behind({3840, 2160}, false) == Size{3840, 2160}, "as long as there is time for that");
    const auto plain = [](Size shown) { return fit_to(shown, Quality::kLight, steps_in(shown), true).scene; };
    const auto has_an_end = [](Size window) {
        const Size shown = not_too_long(window);
        for (const Quality quality : {Quality::kSmallest, Quality::kLight, Quality::kFull, Quality::kBest}) {
            const Size scene = fit_to(shown, quality, steps_in(shown), true).scene;
            if (std::max(scene.width, scene.height) > 6000) return false;
        }
        return true;
    };
    check(has_an_end({1600, 1}) && has_an_end({3, 1200}) && has_an_end({1, 1}), "a window that is a pixel high needs no canvas without an end");
    check(not_too_long({3840, 1080}) == Size{3840, 1080} && not_too_long({720, 1680}) == Size{720, 1680}, "and those that people have stay as they are");
    check(plain({640, 480}) == Size{597, 448} && plain({1280, 720}) == Size{1195, 672} && plain({720, 720}) == Size{672, 672}, "with less power it has the shape of the screen there, and whole steps");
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
    test_around();
    test_around_on_weak_chips();
    test_around_in_fine_pictures();
    test_around_at_the_start();
    test_careful();
    test_expected();
    test_leaving();
    test_no_chip();
    test_hold();
    test_share();
    test_pictures();
    test_sizes();
    return result();
}
