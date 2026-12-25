// Tries the questions of --controllers: when the next one comes, and that the page can write all of them.
#include <set>
#include <string>

#include "app/controller_tour.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

void check_answers() {
    ControllerTour tour("controllers.txt");
    const auto next = [&tour](double now, bool pressed = false, bool leaves_out = false) { return tour.update(now, pressed, leaves_out); };
    const std::string first = tour.question();
    check(!next(100) && !next(500), "the first question waits as long as it takes");
    check(!next(501, true) && !next(501.1, true) && !next(501.2, true), "one press may be heard in several ways");
    check(!next(502, true) && !next(503, true) && !next(504), "it wants four");
    check(!next(504.1, true) && !next(504.5) && next(504.8), "and goes on soon after the last");
    check(first != tour.question(), "another question");
    check(!next(505, true) && !next(508.9) && next(509.1), "it does not wait for ever for those that are missing");
    check(!next(519) && next(519.2), "without any it goes on after ten seconds");
    check(next(519.3, false, true) && !next(519.4), "at once if the player leaves it out");
    check(next(519.5, true, true) && !next(520.5) && !next(529), "the key for that is no answer to the next one");
}

void check_all() {
    ControllerTour tour("controllers.txt");
    std::set<std::string> questions;
    double now = 0, progress = -1;
    int shakes = 0;
    for (; !tour.is_over() && questions.size() < 100; now += 1) {
        const FirstStart::Page page = tour.page();
        for (const char letter : page.line + page.detail) check(letter >= ' ' && letter <= '~', "a letter that the page does not have in: " + page.line);
        check(page.progress > progress, "the bar grows");
        progress = page.progress;
        shakes += tour.shakes();
        check(questions.insert(page.line).second, "nothing is asked twice: " + page.line);
        check(tour.update(now, false, true), "the next one");
    }
    check_same(shakes, 1, "it shakes at one of them");
    check(tour.page().progress == 1 && tour.page().detail.find("controllers.txt") != std::string::npos, "the end says where it all is");
    check(!tour.update(now, true, true) && !tour.update(now + 100, false, false), "nothing comes after it");
    check(questions.size() <= 12, "a player answers all of them in two minutes");
}

}  // namespace

int main() {
    check_answers();
    check_all();
    return result();
}
