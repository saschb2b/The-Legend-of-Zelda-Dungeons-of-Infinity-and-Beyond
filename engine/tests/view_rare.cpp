// What comes by itself, and rarely (view/rare.h).
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "system_checks.h"
#include "view/rare.h"

using namespace beyond;

namespace {

constexpr int kSecond = 60, kFloor = 3;
constexpr Rare::Kind kKind{2 * kSecond, 40 * kSecond, 25 * kSecond};

// The steps in which one begins while he stays in a room for so long
std::vector<int> begins(Rare& rare, int room, Rare::Place place, int steps, int floor = kFloor) {
    std::vector<int> all;
    for (int step = 0; step < steps; step++) {
        const int before = rare.times();
        rare.update(kKind, floor, room, place);
        if (rare.times() != before && rare.age() == 0) all.push_back(step);
    }
    return all;
}

void test_first() {
    Rare rare;
    const std::vector<int> first = begins(rare, 1, Rare::kBest, 10 * kSecond);
    check(first.size() == 1 && first[0] >= 2 * kSecond && first[0] <= 4 * kSecond, "the first one comes about three seconds after he has come in");
    check(rare.where() == 1 && rare.age() == -1, "in that room, and it ends");

    Rare passing;
    int met = 0;
    for (int room = 0; room < 40; room++) met += static_cast<int>(begins(passing, room, Rare::kBest, 2 * kSecond).size());
    check(met == 0, "nobody meets it who only walks through");
    check(begins(passing, 50, Rare::kBest, 5 * kSecond).size() == 1, "but as soon as he stays somewhere");

    Rare never;
    check(begins(never, 1, Rare::kNowhere, 300 * kSecond).empty(), "where it must not come it does not");
    check(begins(never, 2, Rare::kAnywhere, 5 * kSecond).size() == 1, "and in the next room it does");
}

void test_later() {
    Rare rare;
    const std::vector<int> all = begins(rare, 1, Rare::kBest, 3600 * kSecond);
    int nearest = 3600 * kSecond, furthest = 0;
    for (size_t i = 1; i < all.size(); i++) {
        nearest = std::min(nearest, all[i] - all[i - 1]);
        furthest = std::max(furthest, all[i] - all[i - 1]);
    }
    check(all.size() > 40 && nearest >= kKind.apart && furthest <= kKind.apart + kKind.more, "after that it takes its time");
    check(furthest - nearest > kKind.more / 2, "and one cannot count along with it");
}

void test_elsewhere() {
    Rare rare;
    check(begins(rare, 1, Rare::kAnywhere, 5 * kSecond).size() == 1, "it may come before he finds the room that it is made for");
    const std::vector<int> best = begins(rare, 2, Rare::kBest, 20 * kSecond);
    check(best.size() == 1 && best[0] >= 5 * kSecond && best[0] <= 7 * kSecond, "there it comes once more for him, but not close to the last one");
    check(begins(rare, 3, Rare::kBest, 20 * kSecond).empty(), "and not in every one of them");
    check(begins(rare, 4, Rare::kBest, 5 * kSecond, kFloor + 1).size() == 1 && rare.times() == 1, "on the next floor all of it begins anew");
}

// Somebody wakes while it is on its way, or the player goes where it must not be.
void test_fades() {
    Rare rare;
    begins(rare, 1, Rare::kBest, 4 * kSecond);
    check(rare.age() > 0 && rare.shown() == 1, "all of it is there while nobody minds");
    float last = rare.shown(), step = 0;
    int steps = 0;
    for (; rare.age() >= 0 && steps < kSecond; steps++) {
        rare.update(kKind, kFloor, 1, Rare::kNowhere);
        step = std::max(step, std::abs(last - rare.shown()));
        last = rare.shown();
    }
    check(rare.shown() == 0 && steps <= kSecond && step < 0.05f, "where it must not be any more it fades and is over");
    check(begins(rare, 1, Rare::kBest, 20 * kSecond).empty(), "and does not come again at once");
}

// Who draws only every third step meets it as soon, and it is over as soon.
void test_slow_pictures() {
    Rare every, third;
    int apart = 0;
    for (int step = 0; step < 200 * kSecond; step += 3) {
        for (int i = 0; i < 3; i++) every.update(kKind, kFloor, 1, Rare::kBest);
        third.update(kKind, kFloor, 1, Rare::kBest, 3);
        if (every.times() == third.times() && every.age() >= 0 && third.age() >= 0) apart = std::max(apart, std::abs(every.age() - third.age()));
    }
    check(every.times() == third.times() && apart <= 3 * every.times(), "with fewer pictures it comes as often");
}

}  // namespace

int main() {
    test_first();
    test_later();
    test_elsewhere();
    test_fades();
    test_slow_pictures();
    return result();
}
