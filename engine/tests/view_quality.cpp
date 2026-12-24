// How the HD-2D view chooses its quality from the time that pictures took (view/quality_choice.h), and how large it draws for a screen
// (view/fitting.h).
#include "system_checks.h"
#include "view/fitting.h"
#include "view/quality_choice.h"

using namespace beyond;

namespace {

using Found = QualityChoice::Found;

// Enough pictures for a verdict, with as many between two measured ones as the view has.
void show(QualityChoice& choice, double seconds, double between = 1.0 / 60) {
    const Quality quality = choice.best();
    for (int i = 0; i < QualityChoice::kSamples; i++) {
        for (int picture = 0; picture < 15; picture++) choice.pass(between);
        choice.add(quality, seconds);
    }
}

void test_first_time() {
    QualityChoice choice;
    check(choice.best() == Quality::kFull && !choice.wants_time() && !choice.unknown(), "tests draw everything, on every computer");
    choice.begin(2);
    check(choice.best() == Quality::kFull, "whatever the size of the window");

    choice.switch_on({});
    choice.begin(2);
    check(choice.unknown() && choice.best() == Quality::kLight, "nobody knows this computer, so it begins with little");
    choice.add(Quality::kLight, 0.003);
    choice.decide();
    Found found;
    check(!choice.unknown() && choice.best() == Quality::kFull, "a fast one gets everything");
    check(choice.take_news(found) && found.scale == 2 && found.quality == Quality::kFull, "which is kept");
    check(!choice.take_news(found), "once");

    choice.switch_on({});
    choice.begin(2);
    for (int picture = 0; picture < QualityChoice::kSamples; picture++) choice.add(Quality::kLight, 0.001);
    check(choice.best() == Quality::kBest, "one with a lot of time left gets the finest");

    choice.switch_on({});
    choice.begin(2);
    for (const double seconds : {0.030, 0.012, 0.011, 0.012, 0.013, 0.012, 0.012, 0.011, 0.012}) choice.add(Quality::kLight, seconds);
    check(choice.best() == Quality::kSmallest, "a slow one the least");
    choice.switch_on({});
    choice.begin(2);
    for (const double seconds : {0.030, 0.007, 0.007, 0.007, 0.013, 0.007, 0.020, 0.007, 0.007}) choice.add(Quality::kLight, seconds);
    check(choice.best() == Quality::kLight, "and one in between keeps the first guess, although some pictures were disturbed");
}

void test_next_time() {
    QualityChoice choice;
    Found found;
    choice.switch_on({2, Quality::kFull});
    choice.begin(2);
    check(!choice.unknown() && choice.best() == Quality::kFull, "what suited the last time comes back");
    show(choice, 0.012);
    check(choice.best() == Quality::kFull && !choice.take_news(found), "it stays as long as the pictures come in time");
    show(choice, 0.012, 0.025);
    check(choice.best() == Quality::kLight && choice.take_news(found), "and goes when they are late");
    show(choice, 0.002);
    check(choice.best() == Quality::kLight, "what was too slow once never comes back");
    show(choice, 0.030, 0.035);
    check(choice.best() == Quality::kSmallest, "a room can turn out to be slower than the first one");
    int looks = 0;
    for (; choice.wants_time() && looks < 10; looks++) show(choice, 0.002);
    check(looks < 10, "it ends looking at some time");

    choice.switch_on({2, Quality::kFull});
    show(choice, 0.005, 0.050);
    check(choice.best() == Quality::kFull, "pictures that are late for other reasons do not count");
}

void test_later() {
    QualityChoice choice;
    choice.switch_on({2, Quality::kFull});
    while (choice.wants_time()) show(choice, 0.005);
    for (int picture = 0; picture < 5000; picture++) choice.pass(1.0 / 60);
    check(!choice.wants_time(), "as long as all is well nothing is measured");
    for (int picture = 0; picture < 1500; picture++) choice.pass(1.0 / 30);
    check(choice.wants_time(), "a place where the pictures come late is looked at");
    show(choice, 0.018, 1.0 / 30);
    check(choice.best() == Quality::kLight, "and gets less");
    show(choice, 0.008, 1.0 / 30);
    check(choice.best() == Quality::kLight && !choice.wants_time(), "but not again if that does not help");
}

void test_best() {
    QualityChoice choice;
    choice.switch_on({2, Quality::kFull});
    show(choice, 0.005);
    check(choice.best() == Quality::kFull, "what costs twice as much and more needs more than a little time");
    show(choice, 0.003);
    check(choice.best() == Quality::kBest, "less than four milliseconds are enough");
    show(choice, 0.007);
    check(choice.best() == Quality::kBest, "it stays while it fits");
    show(choice, 0.016, 0.030);
    check(choice.best() == Quality::kFull, "and makes room when pictures come late");
    show(choice, 0.003);
    check(choice.best() == Quality::kFull, "for good");
}

void test_other_window() {
    QualityChoice choice;
    choice.switch_on({2, Quality::kFull});
    choice.begin(4);
    check(choice.unknown() && choice.best() == Quality::kLight, "if the last time was in a smaller window it begins anew");
    choice.add(Quality::kLight, 0.009);
    choice.decide();
    Found found;
    check(choice.take_news(found) && found.scale == 4 && found.quality == Quality::kLight, "and is what is kept then");
}

// A phone is turned while somebody plays.
void test_turning() {
    QualityChoice choice;
    Found found;
    choice.switch_on({});
    choice.begin(4);
    choice.add(Quality::kLight, 0.008);
    choice.decide();
    while (choice.wants_time()) show(choice, 0.008);
    check(choice.best() == Quality::kLight && choice.take_news(found), "a phone that lies on its side has the light quality");
    choice.begin(2);
    check(!choice.unknown() && choice.best() == Quality::kFull && choice.take_news(found) && found.scale == 2, "upright the picture is small, and there is time for more, as far as one knows");
    check(choice.wants_time(), "which is measured beside the game");
    while (choice.wants_time()) choice.best() == Quality::kFull ? show(choice, 0.013, 0.030) : show(choice, 0.004);
    check(choice.best() == Quality::kLight, "and corrected");
    choice.begin(4);
    check(!choice.unknown() && !choice.wants_time() && choice.best() == Quality::kLight, "turned back it is as it was, and nothing is asked again");
    choice.begin(2);
    check(!choice.unknown() && !choice.wants_time() && choice.best() == Quality::kLight, "and so on, as often as one likes");
    choice.begin(8);
    check(!choice.unknown() && choice.best() <= Quality::kLight, "a third size is as new as the second one was");
    choice.begin(2);
    check(!choice.wants_time(), "and the one before it is not forgotten");

    choice.switch_on({});
    choice.begin(2, 3);
    show(choice, 0.004);
    choice.begin(4, 3);
    check(choice.best() == Quality::kFull, "what the player wants stays, however the phone lies");
}

void test_large_window() {
    QualityChoice choice;
    choice.begin(8);
    check(choice.scale() == 8, "tests draw as fine as the window shows");
    choice.begin(8, 1);
    check(choice.best() == Quality::kSmallest && choice.scale() == QualityChoice::kPlainScale, "but not in the lighter qualities");

    Found found;
    choice.switch_on({8, Quality::kFull});
    choice.begin(8);
    check(choice.scale() == QualityChoice::kPlainScale, "nothing is drawn finer before it has been measured");
    show(choice, 0.005);
    check(choice.scale() == 5 && choice.take_news(found) && found.fine == 5, "a little time makes it a little finer");
    show(choice, 0.0085);
    check(choice.scale() == 5 && !choice.take_news(found), "it stays while it fits");
    show(choice, 0.014, 0.030);
    check(choice.scale() == 4 && choice.best() == Quality::kFull, "and is given up before the quality");
    show(choice, 0.005);
    check(choice.scale() == 4, "for good");
    choice.switch_on({8, Quality::kFull, 5});
    choice.begin(8);
    check(choice.scale() == 5, "it comes back the next time");
}

void test_weak_computer() {
    QualityChoice choice;
    Found found;
    choice.switch_on({});
    choice.begin(3);
    choice.add(Quality::kLight, 0.025);
    choice.decide();
    check(choice.best() == Quality::kSmallest && choice.scale() == 2 && choice.take_news(found) && found.fine == 2, "a weak one with a large screen begins with few pixels");
    show(choice, 0.003);
    check(choice.best() == Quality::kSmallest && choice.scale() == 3, "it gets more where there is time");
    show(choice, 0.012, 0.030);
    check(choice.best() == Quality::kSmallest && choice.scale() == 2, "and fewer again when pictures come late");
    show(choice, 0.001);
    check(choice.best() == Quality::kSmallest && choice.scale() == 2, "for good");
    choice.switch_on({3, Quality::kSmallest, 2});
    choice.begin(3);
    check(choice.scale() == 2, "that comes back the next time");

    choice.switch_on({});
    choice.begin(3);
    choice.add(Quality::kLight, 0.0125);
    choice.decide();
    check(choice.best() == Quality::kSmallest && choice.scale() == 3, "one that is only a little slow has all of them");
}

void test_own_choice() {
    QualityChoice choice;
    choice.switch_on({});
    choice.begin(2, 1);
    check(choice.best() == Quality::kSmallest && !choice.unknown(), "what the player wants counts at once");
    show(choice, 0.001);
    check(choice.best() == Quality::kSmallest, "and stays, however fast the computer is");
    choice.begin(2, 3);
    show(choice, 0.050, 0.060);
    check(choice.best() == Quality::kFull, "or slow");
    choice.begin(2);
    check(choice.wants_time(), "then the program looks for itself again");
    show(choice, 0.050, 0.060);
    check(choice.best() < Quality::kFull, "and chooses");
}

// Where every shader means a long wait.
void test_careful() {
    QualityChoice choice;
    Found found;
    choice.be_careful(true);
    choice.switch_on({});
    choice.begin(2);
    check(choice.unknown() && choice.best() == Quality::kSmallest, "a computer that nobody knows begins with the smallest");
    choice.add(Quality::kSmallest, 0.002);
    choice.decide();
    check(!choice.unknown() && choice.best() == Quality::kFull, "how long it translates says nothing about how fast it draws");
    check(choice.take_news(found) && found.scale == 2 && found.quality == Quality::kFull, "and what suits it is kept for the next start");
    choice.begin(4);
    check(!choice.unknown() && choice.best() == Quality::kSmallest, "in a window with four times the pixels it goes on with what is sure to be fast enough");
    choice.begin(2, 4);
    check(choice.best() == Quality::kBest, "what the player wants counts all the same");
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
    choice.begin(2);
    check(choice.best() == Quality::kSmallest, "without a chip it begins with the smallest");
    show(choice, 0.0001);
    check(choice.best() == Quality::kLight, "and takes nothing better than the light one by itself, however fast it is");
    choice.begin(4);
    check(choice.best() <= Quality::kLight, "also in another window");
    choice.begin(4, 3);
    show(choice, 0.0001);
    check(choice.best() == Quality::kFull, "but what the player wants counts");
    QualityChoice next;
    next.do_without_chip();
    next.switch_on({2, Quality::kFull, 2});
    next.begin(2);
    check(next.best() == Quality::kLight, "and what was found when there was a chip does not");
}

// Until the shaders of the better quality are there the pictures are drawn with the present one, and go on to be measured.
void test_upgrade() {
    const auto draw = [](QualityChoice& choice, Quality quality, double seconds) {
        int measured = 0;
        for (int picture = 1; picture <= 2000; picture++) {
            choice.pass(std::max(seconds, 1.0 / 60));
            if (picture % 15 != 0 || !choice.wants_time()) continue;
            choice.add(quality, seconds);
            measured++;
        }
        return measured;
    };
    QualityChoice choice;
    choice.be_careful(true);
    choice.switch_on({});
    choice.begin(2);
    choice.add(Quality::kSmallest, 0.002);
    choice.decide();
    check(choice.best() == Quality::kFull, "the title takes little time");
    check(draw(choice, Quality::kSmallest, 0.005) > 0 && choice.best() == Quality::kLight, "the rooms of the game take more, which is seen before the change");
    check(draw(choice, Quality::kSmallest, 0.005) == 0, "that is not asked for ever");
    choice.look_again();
    check(draw(choice, Quality::kLight, 0.024) > 0 && choice.best() == Quality::kSmallest, "and the better one is measured when it is there");
    draw(choice, Quality::kSmallest, 0.005);
    check(choice.best() == Quality::kSmallest, "what was too slow does not come back");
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
    check(steps_in({640, 480}) == 2 && steps_in({1280, 960}) == 4 && steps_in({300, 200}) == 2, "which are counted from the window");
    const Fitting coarse = fit_to({2560, 1920}, Quality::kFull, 6);
    check(steps_in({2560, 1920}) == 9 && coarse.scene == Size{1707, 1280} && coarse.finished == Size{2560, 1920}, "where time is short the scene is coarser");
}

}  // namespace

int main() {
    test_first_time();
    test_next_time();
    test_later();
    test_best();
    test_other_window();
    test_turning();
    test_large_window();
    test_weak_computer();
    test_own_choice();
    test_careful();
    test_no_chip();
    test_upgrade();
    test_sizes();
    return result();
}
