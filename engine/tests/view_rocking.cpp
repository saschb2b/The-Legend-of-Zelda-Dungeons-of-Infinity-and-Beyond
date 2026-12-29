// How clay pots rock on their foot (view/rocking.h): when he brushes past one, strikes beside it, something falls near it or the next one is lifted, three times and never far,
// and not in a room that he has only just come into.
//
//   test_view_rocking
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/pot_form.h"
#include "view/rocking.h"

using namespace beyond;

namespace {

// He is as large as a tile, from 14 above his place to 2 below it. So he stands there when he has walked against a pot from below.
constexpr double kTouches = 200 + 16 + 14;

// A row of four pots on the tiles 100, 116, 132 and 148, all with their upper edge at 200, and somebody who walks
struct Hall {
    Hall() {
        for (int i = 0; i < 4; i++) {
            Stand& stand = stands.emplace_back();
            stand.pot = &form;
            stand.instance = 7 + i;
            stand.left = 100 + 16 * i, stand.top = 200;
        }
        feet.push_back({3, false, 60, 300});
    }
    void step(int passed = 1) {
        for (Stand& stand : stands) {
            if (!stand.borne) stand.turn = {}, stand.rocks = false;
        }
        rocking.step(stands, feet, happenings, falls, passed);
        happenings.clear(), falls.clear();
    }
    void wait(int steps) {
        for (int i = 0; i < steps; i++) step();
    }
    void put(double x, double y) { feet[0].x = x, feet[0].y = y; }
    void walk(double across, double down) { feet[0].x += across, feet[0].y += down; }
    // How far this one is tipped, in degrees
    double tips(size_t number) const {
        const Vector up = turned(Vector{0, 0, 1}, stands[number].turn);
        return std::atan2(std::hypot(up.x, up.y), up.z) * 57.29577951308232;
    }
    bool is_still() const { return std::all_of(stands.begin(), stands.end(), [](const Stand& stand) { return stand.turn.is_none() && !stand.rocks; }); }

    PotForm form;
    std::vector<Stand> stands;
    std::vector<Feet> feet;
    std::vector<Happening> happenings;
    std::vector<Rocking::Fall> falls;
    Rocking rocking;
};

std::string say(double number) { return std::to_string(number).substr(0, 5); }

void test_swing() {
    double last = 0;
    int turns = 0;
    double most[3] = {};
    for (double step = 0.125; step <= Rocking::kLasts + 1; step += 0.25) {
        const double now = Rocking::swing(step, Rocking::kSwings);
        check(std::fabs(now) <= 1, "it goes no further than its furthest");
        if (now * last < 0 || (last != 0 && now == 0)) turns++;
        if (turns < 3) most[turns] = std::max(most[turns], std::fabs(now));
        if (now != 0 || step >= Rocking::kLasts) last = now;
    }
    check(turns == 3 && Rocking::swing(Rocking::kLasts, Rocking::kSwings) == 0, "three swings, and then it stands still, not " + std::to_string(turns));
    check(most[0] > 0.98 && most[1] < 0.7 * most[0] && most[2] < 0.7 * most[1], "each of them is smaller: " + say(most[0]) + ", " + say(most[1]) + ", " + say(most[2]));
    check(Rocking::swing(14, 1) == 0 && Rocking::swing(6, 1) > 0.9, "a nod is only the first one");
}

// He walks past the row from the west to the east, so near that he touches it.
void test_past() {
    Hall hall;
    hall.wait(60);
    hall.put(80, kTouches);
    hall.step();
    int began[4] = {-1, -1, -1, -1}, ended[4] = {}, again = 0, heard = 0;
    double most = 0;
    for (int step = 0; step < 90; step++) {
        hall.walk(1.5, 0);
        hall.step();
        heard += hall.rocking.heard().hard > 0;
        for (size_t i = 0; i < 4; i++) {
            const double tips = hall.tips(i);
            most = std::max(most, tips);
            if (tips <= 0) continue;
            if (began[i] < 0) began[i] = step;
            again += step - began[i] > Rocking::kLasts;
            ended[i] = step;
        }
    }
    check(began[0] >= 0 && std::is_sorted(began, began + 4), "each of them rocks when he comes past it, one after the other");
    check(most > 3 && most <= 5.01, "up to five degrees, " + say(most));
    check(again == 0 && ended[0] - began[0] >= 20, "and only once, for half a second");
    check(heard >= 4 && heard <= 12, "one hears that softly, " + std::to_string(heard) + " times");
}

void test_nothing() {
    Hall hall;
    hall.put(80, kTouches + 6);
    hall.wait(60);
    for (int step = 0; step < 90; step++) {
        hall.walk(1.5, 0);
        hall.step();
        check(hall.is_still(), "whoever walks past further away touches none");
    }
    // He runs against one and goes on pushing: it rocks once.
    Hall other;
    other.put(108, 260);
    other.wait(60);
    int rocks = 0;
    for (int step = 0; step < 300; step++) {
        if (other.feet[0].y > kTouches) other.walk(0, -1.5);
        other.step();
        rocks += !other.is_still();
    }
    check(rocks > 20 && rocks <= Rocking::kLasts, "who pushes against one rocks it once, for " + std::to_string(rocks) + " steps");
}

// A door brings him right beside them, or he falls into another room there.
void test_just_come() {
    Hall hall;
    hall.wait(60);
    hall.feet[0].room = 4;
    hall.put(90, kTouches);
    for (int step = 0; step < 30; step++) {
        hall.walk(1.5, 0);
        hall.falls.push_back({120, 210, 60, false});
        hall.step();
        check(hall.is_still(), "nothing moves in a room into which he has just come");
    }
}

void test_blows() {
    for (const double far : {12.0, 40.0}) {
        Hall hall;
        hall.wait(60);
        Happening stroke;
        stroke.kind = Happening::kStroke;
        stroke.x = static_cast<float>(108 - far), stroke.y = 208, stroke.across = 3;
        hall.happenings.push_back(stroke);
        hall.wait(6);
        check((hall.tips(0) > 1) == (far < 20), "a blade that goes past it rocks it, one further away does not");
        check(hall.stands[3].turn.is_none(), "nor any other");
        if (far < 20) check(turned(Vector{0, 0, 1}, hall.stands[0].turn).x > 0, "it tips away from that");
    }
}

// What falls hard shakes the floor: the nearest one first and most.
void test_falls() {
    Hall hall;
    hall.wait(60);
    hall.falls.push_back({84, 208, 60, false});
    hall.step();
    int began[4] = {-1, -1, -1, -1};
    double most[4] = {};
    for (int step = 0; step < 40; step++) {
        hall.step();
        for (size_t i = 0; i < 4; i++) {
            if (hall.tips(i) > 0 && began[i] < 0) began[i] = step;
            most[i] = std::max(most[i], hall.tips(i));
        }
    }
    check(began[0] >= 0 && began[1] > began[0] && began[2] > began[1] && began[3] < 0, "it goes through the floor to those that are near");
    check(most[0] > most[1] && most[1] > most[2], "and gets weaker");
    Hall lower;
    lower.wait(60);
    lower.falls.push_back({84, 208, 60, true});
    lower.wait(5);
    check(lower.is_still(), "not on another floor");
}

void test_lifted() {
    Hall hall;
    hall.wait(60);
    hall.stands[1].borne = true;
    double most[4] = {};
    int steps = 0;
    for (int step = 0; step < 60; step++) {
        hall.step();
        for (size_t i = 0; i < 4; i++) most[i] = std::max(most[i], hall.tips(i));
        steps += !hall.stands[0].turn.is_none();
    }
    check(most[0] > 1 && most[0] < 2.6 && most[2] > 1 && most[3] == 0, "both beside it nod, the next one does not: " + say(most[0]) + ", " + say(most[2]) + ", " + say(most[3]));
    check(steps < 14, "once");
    check(most[1] == 0, "and the one in his hands goes with them");
}

// The picture of a slow device comes every other step.
void test_slow() {
    Hall one, two;
    one.wait(60), two.wait(60);
    for (Hall* const hall : {&one, &two}) hall->falls.push_back({84, 208, 60, false});
    one.step(), one.step(), two.step(2);
    for (int step = 0; step < 15; step++) {
        one.step(), one.step(), two.step(2);
        check(std::fabs(one.tips(0) - two.tips(0)) < 1.8, "two steps at once are no more than one step off: " + say(one.tips(0)) + " and " + say(two.tips(0)));
        const double before = two.tips(0);
        two.step(0);
        check(two.tips(0) == before, "while the game waits it stays as it is");
    }
}

}  // namespace

int main() {
    test_swing();
    test_past();
    test_nothing();
    test_just_come();
    test_blows();
    test_falls();
    test_lifted();
    test_slow();
    return result();
}
