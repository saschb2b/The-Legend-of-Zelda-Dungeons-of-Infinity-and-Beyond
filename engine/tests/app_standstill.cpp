// The longest time without a new picture at the beginning of the game: app/standstill.h with pictures at made up times.
#include "app/standstill.h"

#include <cmath>

#include "tests/system_checks.h"

using namespace beyond;

namespace {

struct Player {
    Standstill still;
    TimeSpent spent;
    double now = 100;  // the clock begins anywhere

    void see(double seconds, double each) {
        for (const double end = now + seconds - each / 2; now < end;) still.shown(now += each, spent);
    }
    bool has(int number, double length, double at) const {
        const Standstill::Still& one = still.longest()[number];
        return std::fabs(one.length - length) < 1e-6 && std::fabs(one.at - at) < 0.02;
    }
};

}  // namespace

int main() {
    constexpr double kEach = 1.0 / 60;
    Player player;
    check(player.has(0, 0, 0) && !player.still.is_over(), "nothing yet");
    player.see(1, kEach);
    player.spent.add(TimeSpent::kSteps, 0.15);
    player.see(0.2, 0.2);
    player.spent.clear();
    player.see(2, kEach);
    player.see(0.3, 0.3);
    check(player.has(0, 0.3, 3.2) && player.has(1, 0.2, 1), "the longest ones are kept, the first is the longest, and when each began");
    check_same(player.still.longest()[0].why + ", " + player.still.longest()[1].why, "elsewhere 300, steps 150; elsewhere 50", "and why");
    check(player.has(2, kEach, 0) || player.still.longest()[2].length < 0.02, "all others are pictures as they should be");
    player.still.interrupt();
    player.now += 5;
    player.see(1, kEach);
    check(player.has(0, 0.3, 3.2), "time in which nobody could see the game does not count");
    player.see(20, kEach);
    check(player.still.is_over(), "the first seconds are over");
    player.see(1, 1);
    check(player.has(0, 0.3, 3.2), "what comes after them does not count");
    return result();
}
