// To which side the eye behind the player goes around what stands between them (view/dodging.h).
#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "system_checks.h"
#include "view/dodging.h"

using namespace beyond;

namespace {

constexpr double kFar = 78, kRises = 0.12;  // as it usually is under the open sky
constexpr Dodging::Box kPillar{-8, 30, 8, 46, 0, 40};

Dodging::Box moved(Dodging::Box box, double across, double down) { return {box.left + across, box.top + down, box.right + across, box.bottom + down, box.low, box.high}; }

double degrees_for(std::initializer_list<Dodging::Box> boxes, Dodging::Walk walk = {}) {
    Dodging dodging;
    walk.away = kFar, walk.rises = kRises;
    for (const Dodging::Box& box : boxes) dodging.add(box);
    dodging.update(walk);
    return dodging.degrees();
}

// He stands at 0, 0 and looks to the north, so the eye is to the south of him.
void test_sides() {
    check_same(degrees_for({}), 0.0, "nothing stands anywhere");
    const double right = degrees_for({moved(kPillar, 9, 0)}), left = degrees_for({moved(kPillar, -9, 0)});
    check(right > 5 && right < 25, "a pillar to the right of the way: the eye turns to the right and is to the left of it then");
    check_same(left, -right, "and the other way around");
    check(degrees_for({moved(kPillar, 30, 0)}) == 0 && degrees_for({moved(kPillar, 0, 60)}) == 0, "one beside the way or behind the eye does not matter");
    check(degrees_for({moved(kPillar, 0, -80)}) == 0, "and one before him does not either");
    check(degrees_for({{-8, 30, 8, 46, 0, 9}}) == 0, "over a pot it looks");
    check(degrees_for({{-8, 30, 8, 46, 24, 40}}) == 0, "and below an arch");
    check_same(degrees_for({moved(kPillar, 9, 0)}, {0, 0, 40}), 0.0, "from a higher floor he is seen over it");

    // The same with everything turned by a quarter
    check_same(std::round(degrees_for({{-46, 1, -30, 17, 0, 40}}, {0, 0, 0, 0, 0, 90})), std::round(right), "it does not matter where he looks");
}

void test_several() {
    const double one = degrees_for({moved(kPillar, 9, 0)}), two = degrees_for({moved(kPillar, 9, 0), moved(kPillar, -20, 0)});
    check(one > 0 && two < 0 - one, "where a second one stands on the short way it goes around on the other side, as far as it has to");
    check_same(degrees_for({{-200, 30, 200, 46, 0, 40}}), 0.0, "a wall cannot be avoided");
}

// How long the middle of him is hidden while he walks to the north, past a pillar so far beside his way. The eye begins with that turn and hangs on its rope, and
// goes around as the scripts let it (NovaThird.gml).
int hidden_past(double beside, double turn, bool dodges) {
    constexpr double kDegree = 3.14159265358979323846 / 180, kPace = 1.94, kQuick = 0.08, kMost = 2.5, kSoft = 0.12;
    Dodging dodging, now;
    dodging.add({-8, -8, 8, 8, 0, 40});
    now.add({-1, -1, 1, 1, 0, 40});  // It counts seven pixels to each side of him.
    int hidden = 0;
    double goes = 0;
    for (double y = 90; y > -110; y -= kPace) {
        const double off = std::remainder(-turn, 360.0), rope = kPace * std::sin(off * kDegree) / kFar / kDegree * std::clamp((150 - std::fabs(off)) / 40, 0.0, 1.0);
        dodging.update({beside, y, 0, 0, -kPace, turn, kFar, kRises});
        now.update({beside, y, 0, 0, 0, turn, kFar, kRises});
        hidden += now.degrees() != 0;
        goes += (rope + (dodges ? std::clamp(dodging.degrees() * kQuick, -kMost, kMost) : 0) - goes) * kSoft;
        turn += goes;
    }
    return hidden;
}

// What is on its way counts before it is there.
void test_ahead() {
    int hidden = 0, without = 0;
    for (const double turn : {-90.0, -45.0, 0.0, 45.0, 90.0, 180.0}) {
        for (const double beside : {-40.0, -32.0, -24.0, -16.0, 16.0, 24.0, 32.0, 40.0}) hidden += hidden_past(beside, turn, true), without += hidden_past(beside, turn, false);
    }
    check(without > 50, "on its rope alone the eye often has a pillar before it");
    check_same(hidden, 0, "and with this never");
    check(degrees_for({moved(kPillar, 9, 0)}, {-76, 0, 0, 2}) == 0 && degrees_for({moved(kPillar, 9, 0)}, {-40, 0, 0, 2}) > 1, "it begins half a second before that");
}

// It does not change its mind as long as both ways are about as long.
void test_keeps() {
    Dodging dodging;
    dodging.add(kPillar);
    int changes = 0;
    double last = 0;
    for (int i = 0; i < 40; i++) {
        dodging.update({i % 2 ? 1.0 : -1.0, 0, 0, 0, 0, 0, kFar, kRises});
        changes += last * dodging.degrees() < 0;
        last = dodging.degrees();
    }
    check(changes == 0 && last != 0, "he goes to and fro before a pillar, and the eye stays on its side");
    dodging.begin();
    dodging.update({0, 0, 0, 0, 0, 0, kFar, kRises});
    check_same(dodging.degrees(), 0.0, "in another place nothing of it is left");
}

}  // namespace

int main() {
    test_sides();
    test_several();
    test_ahead();
    test_keeps();
    return result();
}
