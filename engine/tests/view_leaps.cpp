// Who leaps, and his shadows (view/leaps.h): they leave him bit by bit however fast he goes up, and come back no faster once he is down.
#include "view/leaps.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "tests/system_checks.h"

using namespace beyond;

namespace {

struct Room {
    ThingType type;
    std::vector<Stand> stands;
    Leaps leaps;

    // One step of the game, in which these are so high
    void step(const std::vector<double>& high, int passed = 1) {
        stands.clear();
        for (size_t i = 0; i < high.size(); i++) {
            Stand& stand = stands.emplace_back();
            stand.type = &type;
            stand.instance = static_cast<int>(100 + i);
            stand.touch.air = high[i];
        }
        leaps.follow(stands, passed);
    }
    double parted(size_t which = 0) const { return stands[which].touch.parted; }
};

void test_leap() {
    Room room;
    room.step({0});
    check(room.parted() == 0, "who stands there has all of his shadows");
    double most = 0, before = 0;
    int up = 0, down = 0;
    for (int step = 0; step < 60; step++) {
        room.step({step < 30 ? 40.0 : 0.0});
        const double now = room.parted();
        most = std::max(most, std::fabs(now - before));
        up += step < 30 && now < Leaps::kMost;
        down += step >= 30 && now > 0;
        before = now;
    }
    check(most <= Leaps::kInAStep + 1e-9, "they leave him bit by bit: " + std::to_string(most) + " in a step");
    check(up > 10 && up < 25 && std::abs(up - down) < 2, "that takes " + std::to_string(up) + " steps, and as many until he has them again: " + std::to_string(down));
}

void test_others() {
    Room room;
    room.step({3, 20});
    check(room.parted(0) == 3 && room.parted(1) == Leaps::kMost, "who comes into the picture in the air has none");
    room.step({3, 20, 0}, 0);
    room.step({3, 0, 0}, 0);
    check(room.parted(1) == Leaps::kMost, "while the game waits nothing changes");
    room.step({3, 0, 0}, 4);
    check(std::fabs(room.parted(1) - (Leaps::kMost - 4 * Leaps::kInAStep)) < 1e-9 && room.parted(0) == 3 && room.parted(2) == 0, "four steps at once are four, and each has his own");
    // Somebody who hops all the time, eight steps in the air and four on the floor: he keeps more than half of them.
    constexpr double kHop[] = {0, 0, 0, 0, 0.8, 2.1, 3.0, 3.5, 3.6, 3.3, 2.6, 1.5};
    double most = 0;
    for (int step = 0; step < 120; step++) {
        room.step({kHop[step % 12]});
        most = std::max(most, room.parted());
    }
    check(most > 2 && most < 0.4 * Leaps::kMost, "who hops all the time keeps more than half of them: " + std::to_string(most));
}

}  // namespace

int main() {
    test_leap();
    test_others();
    return result();
}
