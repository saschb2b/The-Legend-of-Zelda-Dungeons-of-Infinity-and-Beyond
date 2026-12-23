// How the HD-2D view chooses its quality from the time that pictures took (view/quality_choice.h).
#include "system_checks.h"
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
    show(choice, 0.003, 0.050);
    check(choice.best() == Quality::kFull, "pictures that are late for other reasons do not count");
}

void test_later() {
    QualityChoice choice;
    choice.switch_on({2, Quality::kFull});
    while (choice.wants_time()) show(choice, 0.003);
    for (int picture = 0; picture < 5000; picture++) choice.pass(1.0 / 60);
    check(!choice.wants_time(), "as long as all is well nothing is measured");
    for (int picture = 0; picture < 1500; picture++) choice.pass(1.0 / 30);
    check(choice.wants_time(), "a place where the pictures come late is looked at");
    show(choice, 0.018, 1.0 / 30);
    check(choice.best() == Quality::kLight, "and gets less");
    show(choice, 0.008, 1.0 / 30);
    check(choice.best() == Quality::kLight && !choice.wants_time(), "but not again if that does not help");
}

void test_other_window() {
    QualityChoice choice;
    choice.switch_on({2, Quality::kFull});
    choice.begin(4);
    check(choice.unknown() && choice.best() == Quality::kLight, "a larger window begins anew");
    choice.add(Quality::kLight, 0.009);
    choice.decide();
    Found found;
    check(choice.take_news(found) && found.scale == 4 && found.quality == Quality::kLight, "and is what is kept then");
}

}  // namespace

int main() {
    test_first_time();
    test_next_time();
    test_later();
    test_other_window();
    return result();
}
