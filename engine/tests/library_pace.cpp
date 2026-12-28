// How fast the game was and where: library/pace.h with pictures at made up times.
#include "library/pace.h"

#include <cmath>

#include "tests/system_checks.h"

using namespace beyond;

namespace {

bool near(double is, double should_be) { return std::fabs(is - should_be) < should_be * 0.02 + 1e-9; }

// Somebody who looks at the display.
struct Player {
    Pace pace;
    double now = 100;  // the clock begins anywhere

    // So many seconds in a place, or on a page without a name. Every picture stays for `each` seconds.
    void see(const char* name, double seconds, double each, bool played = true) {
        for (const double end = now + seconds - each / 2; now < end;) {
            if (name) pace.show(name, played);
            pace.shown(now += each);
        }
    }
};

const Pace::Place* find(const Pace& pace, const std::string& name) {
    for (const Pace::Place& place : pace.places()) {
        if (place.name == name) return &place;
    }
    return nullptr;
}

void check_speed() {
    Player player;
    check(!player.pace.latest() && player.pace.places().empty() && player.pace.played() == 0, "nothing yet");
    player.see("Title", 5, 1.0 / 60, false);
    check(player.pace.latest() && player.pace.latest()->name == "Title", "the title, as long as nobody has played");
    check(player.pace.played() == 0, "nobody plays in the title");
    player.see("The forest", 20, 1.0 / 60);
    check(player.pace.latest()->name == "The forest" && near(player.pace.latest()->speed(), 60), "a smooth forest");
    check(near(player.pace.latest()->slowest_now(), 1.0 / 60) && near(player.pace.latest()->lowest(), 60), "nothing slow in it");
    check(near(player.pace.played(), 20), "played for 20 seconds");

    player.see("Floor 1", 15, 1.0 / 60);
    player.see("Floor 1", 15, 1.0 / 30);
    player.see("Floor 1", 0.05, 0.05);
    player.see("Floor 1", 30, 1.0 / 60);
    const Pace::Place* const floor = player.pace.latest();
    check(floor->name == "Floor 1" && near(floor->speed(), 60), "it has become fast again");
    check(near(floor->lowest(), 30), "but ten seconds of it were slow: " + std::to_string(floor->lowest()));
    check(near(floor->slowest, 0.05) && near(floor->slowest_now(), 1.0 / 60), "one picture took long, some time ago");
    check(near(floor->seconds, 60.05), "seen for a minute");
}

// What the player sees at last is a page, but the speed is that of the game before it.
void check_pages() {
    Player player;
    player.see("Floor 1", 12, 1.0 / 60);
    player.see(nullptr, 30, 1.0 / 10);
    const Pace::Place* const floor = find(player.pace, "Floor 1");
    check(player.pace.latest() == floor && near(floor->speed(), 60) && near(floor->slowest, 1.0 / 60), "a slow page does not count");
    check(near(floor->seconds, 12), "nor its time");
    player.see("Title", 12, 1.0 / 20, false);
    check(player.pace.latest() == floor && near(player.pace.played(), 12), "nor the title after the game");
    player.see("Floor 1", 12, 1.0 / 30);
    check(near(floor->speed(), 30) && player.pace.places().size() == 2, "the same floor again");
}

void check_ways() {
    Player player;
    player.see("Title", 3, 1.0 / 60, false);
    player.now += 0.8;  // the forest is made
    player.see("The forest", 4, 1.0 / 60);
    check(near(find(player.pace, "The forest")->begin, 0.8 + 1.0 / 60), "how long the first picture took");
    check(near(find(player.pace, "The forest")->slowest, 1.0 / 60), "which is no slow picture of the forest");
    const Pace::Place* left = player.pace.take_left();
    check(left && left->name == "Title" && !player.pace.take_left(), "the title was left, once");
    const Pace::Place* const come = player.pace.take_come();
    check(come && come->name == "The forest" && !player.pace.take_come(), "and the forest reached");
    player.see(nullptr, 1, 1.0 / 60);
    check(!player.pace.take_left() && !player.pace.take_come(), "a page is no other place");
    player.see("The forest", 1, 1.0 / 60);
    check(!player.pace.take_left(), "nor is the way back from it");
    player.see("Floor 1", 1, 1.0 / 60);
    left = player.pace.take_left();
    check(left && left->name == "The forest" && near(left->seconds, 5), "the forest was left");

    // The app was in the background for an hour.
    player.pace.interrupt();
    player.now += 3600;
    player.see("Floor 1", 1, 1.0 / 60);
    const Pace::Place* const floor = find(player.pace, "Floor 1");
    check(near(floor->slowest, 1.0 / 60) && near(floor->seconds, 2), "nobody saw it in between");
    check(near(floor->begin, 1.0 / 60), "and it did not begin again");
}

// What the program did in the two long times that a place is known for.
void check_reasons() {
    Player player;
    player.see("Title", 1, 1.0 / 60, false);
    TimeSpent spent;
    spent.add(TimeSpent::kSteps, 0.3);
    player.pace.show("The forest", true);
    player.pace.shown(player.now += 0.3, spent);
    spent.clear();
    spent.add(TimeSpent::kDrawing, 0.1);
    player.pace.show("The forest", true);
    player.pace.shown(player.now += 0.1, spent);
    player.see("The forest", 1, 1.0 / 60);
    const Pace::Place* const forest = find(player.pace, "The forest");
    check_same(forest->why_begin + ", " + forest->why_slowest, "steps 300, drawing 100", "why it began late, and why a picture was slow");
}

// A place that is seen for less than ten seconds has a speed as well.
void check_short() {
    Player player;
    player.see("Floor 1", 0.5, 1.0 / 20);
    const Pace::Place* const floor = player.pace.latest();
    check(near(floor->speed(), 20) && near(floor->lowest(), 20), "half a second");
    player.pace.show("Floor 2", true);
    player.pace.shown(player.now += 0.1);
    check(player.pace.latest()->name == "Floor 2" && player.pace.latest()->speed() == 0, "a single picture has none");
}

// Where the player wanted fewer pictures than the game has steps nobody can tell how fast the device is.
void check_limit() {
    Player player;
    player.see("Floor 1", 2, 1.0 / 60);
    check(!player.pace.stay().is_limited, "at first there is no limit");
    player.pace.limit(true);
    player.see("Floor 1", 2, 1.0 / 30);
    player.pace.limit(false);
    player.see("Floor 1", 2, 1.0 / 60);
    check(player.pace.stay().is_limited && find(player.pace, "Floor 1")->is_limited, "a while with one counts for the whole place");
    player.pace.take_stay();
    player.see("Floor 2", 2, 1.0 / 60);
    check(!player.pace.stay().is_limited && !find(player.pace, "Floor 2")->is_limited, "but not for the next one");
}

}  // namespace

int main() {
    check_speed();
    check_pages();
    check_ways();
    check_reasons();
    check_short();
    check_limit();
    return result();
}
