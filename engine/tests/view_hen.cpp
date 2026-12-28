// The hen in the farmer's bed (view/hen.h): when she sleeps and when she looks, and that her nest lies on his bed and nowhere else.
#include "view/hen.h"

#include <string>
#include <vector>

#include "system_checks.h"
#include "view/prop_builder.h"
#include "view_scenery.h"

using namespace beyond;

namespace {

constexpr double kFar = 200, kNear = 30;

void go(Doze& hen, double far, int steps) {
    for (int i = 0; i < steps; i++) hen.step(far, 1);
}

void test_doze() {
    Doze hen;
    check(!hen.is_awake() && !hen.has_eye_open(), "she sleeps when he comes in");
    int high = 0, changes = 0;
    for (int i = 0; i < 2 * Doze::kBreath; i++) {
        const bool before = hen.is_high();
        hen.step(kFar, 1);
        high += hen.is_high();
        changes += hen.is_high() != before;
    }
    check_same(high, 2 * Doze::kIn, "steps of two breaths in which she is full of air");
    check(changes >= 3 && changes <= 4, "and she breathes in and out once in each");

    go(hen, kNear, Doze::kToWake - 1);
    check(!hen.is_awake(), "whoever only walks past does not wake her");
    go(hen, kFar, 1);
    go(hen, kNear, Doze::kToWake - 1);
    check(!hen.is_awake(), "not even twice");
    go(hen, kNear, 1);
    check(hen.is_awake() && hen.has_eye_open(), "but she looks at whoever stays");
    int shut = 0;
    bool still = true;
    for (int i = 0; i < 3 * Doze::kWink; i++) {
        hen.step(kNear, 1);
        shut += !hen.has_eye_open();
        still = still && hen.is_high();
    }
    check(still, "she holds still as long as he is there");
    check_same(shut, 3 * Doze::kShut, "steps in which she winks at him");

    go(hen, (Doze::kClose + Doze::kGone) / 2, 1000);
    check(hen.is_awake(), "at the edge of what she watches she does not go to and fro");
    go(hen, kFar, Doze::kToSleep - 1);
    check(hen.is_awake(), "she looks after him for a while");
    go(hen, kFar, 1);
    check(!hen.is_awake() && !hen.has_eye_open(), "and sleeps again");

    Doze other;
    other.step(kFar, 0);
    go(other, kNear, 0);
    other.step(kNear, 0);
    check(!other.is_awake(), "nothing happens while the game waits");
    other.step(kNear, Doze::kToWake);
    check(other.is_awake(), "and all of it if a picture comes late");
}

void test_nest() {
    constexpr int kColumn = 5, kRow = 4, kWide = 4, kLong = 5;  // of his bed, in tiles
    Room room(true);
    room.put_all(Props::kUpper, kColumn, kRow, kWide, kLong, 58, 80);
    for (const bool fine : {true, false}) {
        Props props = room.look();
        props.home.floor = 6;
        props.home.room = 21;
        PropBuilder builder(props, fine);
        lay_nest(builder, props, fine);
        builder.finish();
        const double left = kLeft + kColumn * kTile, right = left + kWide * kTile, north = kTop + kRow * kTile, foot = north + kLong * kTile;
        check(props.nest.there, "she has a nest in his bed");
        check(is_near(props.nest.x, (left + right) / 2) && props.nest.y > north + 12 && props.nest.y < foot - 12, "in its middle");
        const std::vector<Corner> all = bodies(props, Props::kOnUpper);
        const Extent size = extent_of(all);
        check(!all.empty() && size.left > left && size.right < right && size.back > north && size.front < foot, "the straw stays on the bed" + told(size));
        check(size.low > 7 && size.low < 11 && size.high < 19, "and lies on its wool" + told(size));
        check(props.nest.z > size.low && props.nest.z < size.high, "she sits in it, not over it");
        check(all.size() / 2 <= (fine ? 500 : 160), "it is made of few triangles: " + std::to_string(all.size() / 2));
        // What is behind her is drawn before her, and the bed as well. What is before her hides her feet.
        const double until = props.nest.order - kTop + 5;
        const size_t behind = bodies(props, Props::kOnUpper, -1e6, until).size(), before = bodies(props, Props::kOnUpper, until, 1e6).size();
        check(behind > 0 && before > 0 && behind + before == all.size() && foot - kTop < until, "she sits between two halves of it");

        props = room.look();
        props.home.floor = 6;
        props.home.room = 20;
        PropBuilder next(props, fine);
        lay_nest(next, props, fine);
        next.finish();
        check(!props.nest.there && props.corners.empty(), "nobody else has a hen in the bed");
    }
    Props empty = Room(true).look();
    empty.home.floor = 6;
    empty.home.room = 21;
    PropBuilder builder(empty, true);
    lay_nest(builder, empty, true);
    builder.finish();
    check(!empty.nest.there && empty.corners.empty(), "without the bed there is none");
}

}  // namespace

int main() {
    test_doze();
    test_nest();
    return result();
}
