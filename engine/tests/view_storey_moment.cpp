// When something goes by over the walls of a floor (view/storey_moment.h): soon after he has entered the first room that suits it, then rarely, and never while
// somebody fights.
#include <cmath>
#include <vector>

#include "system_checks.h"
#include "view/storey_moment.h"
#include "view/upper_storey.h"

using namespace beyond;

namespace {

constexpr int kLasts = 400, kApart = 3600;

bool walk_by(const UpperStorey&, int times, int age, Lamp& lamp) {
    lamp.x = static_cast<float>(10 + times * 1000 + age / 6.0);
    lamp.reach = 60;
    lamp.colour = {2, 1, 0.5f};
    return age < kLasts;
}

struct Walk {
    StoreyMoment moment;
    StoreyMoment::Habit habit;
    UpperStorey storey;
    const UpperStorey* seen = &storey;
    StoreyMoment::Here room{3, 5, false, true};
    int step = 0;

    Walk() {
        habit.goes = walk_by;
        habit.apart = kApart;
        habit.more = 0;
    }
    // So many steps go by. The number of the one in which it came, or -1
    int go(int steps, int at_once = 1) {
        for (int until = step + steps; step < until;) {
            const bool was_there = moment.where() >= 0;
            step += at_once;
            moment.update(room, seen, habit, at_once);
            if (!was_there && moment.where() >= 0) return step;
        }
        return -1;
    }
};

void check_the_first() {
    Walk walk;
    const int came = walk.go(1000);
    check(came >= 150 && came <= 240, "it comes about three seconds after he has come in");
    check(walk.moment.where() == 5 && walk.moment.lamp().colour.red == 2 && !walk.moment.enters(), "in the room in which he is, with its light");
    walk.go(60);
    check(std::fabs(walk.moment.lamp().x - 20) < 0.5f, "it moves with the steps of the game");
    walk.moment.look_back(0.5f);
    check(std::fabs(walk.moment.lamp().x - (20 - 0.5f / 6)) < 0.05f, "and between them");
    walk.go(kLasts);
    check(walk.moment.where() < 0, "then it has gone by");
    const int again = walk.go(20000);
    check(std::abs(again - came - kApart) < 5, "the next one comes a minute later");
    check(walk.moment.lamp().x > 1000 && walk.moment.lamp().x < 1100, "and knows that it is the second");
}

void check_other_rooms() {
    Walk walk;
    walk.go(100);
    walk.room.room = 6;
    const int entered = walk.step;
    check(walk.go(1000) - entered >= 150, "in every room he has a moment to look around first");
    walk.room.room = 7;
    walk.go(60);
    check(walk.moment.where() < 0, "it stays behind and fades when he leaves");
    walk.room.floor = 4;
    const int down = walk.step;
    check(walk.go(1000) - down <= 240, "every floor has a first one of its own");
}

void check_who_does_not_want_it() {
    Walk fight, dark, none, bare;
    fight.room.is_calm = false;
    check(fight.go(20000) < 0, "none comes while somebody fights");
    fight.room.is_calm = true;
    check(fight.go(1000) > 0, "but after that");
    fight.room.is_calm = false;
    fight.go(15);
    const float left = fight.moment.lamp().colour.red;
    check(left > 0.5f && left < 1.5f, "it fades when somebody wakes up");
    fight.go(40);
    check(fight.moment.where() < 0, "and is gone soon");
    dark.room.is_dark = true;
    check(dark.go(20000) < 0, "none comes in the dark");
    dark.habit.in_dark = true;
    check(dark.go(1000) > 0, "unless its floor wants that");
    none.habit.goes = nullptr;
    check(none.go(20000) < 0, "most floors have none");
    bare.seen = nullptr;
    check(bare.go(20000) < 0, "and a room without an upper storey neither");
}

// A slow computer draws every fourth step. There it comes at the same time and goes as fast.
void check_a_slow_computer() {
    Walk fast, slow;
    const int first = fast.go(1000), second = slow.go(1000, 4);
    check(std::abs(first - second) <= 4, "it comes as soon");
    fast.go(100);
    slow.go(100, 4);
    check(std::fabs(fast.moment.lamp().x - slow.moment.lamp().x) < 1, "and is as far");
}

}  // namespace

int main() {
    check_the_first();
    check_other_rooms();
    check_who_does_not_want_it();
    check_a_slow_computer();
    return result();
}
