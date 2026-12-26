// How what closes a door moves (view/door_motion.h): a shutter falls faster and faster, is down in the step in which the game has locked him in, and never
// jumps. A lock is on the floor before its door is open. No game, no window.
#include "view/door_motion.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "tests/system_checks.h"

using namespace beyond;

namespace {

constexpr int kHalf = 8;  // steps for which the game has its doors half shut or half open

bool is_same(float a, float b) { return std::fabs(a - b) < 1e-5f; }

// As the game shuts a door
void fall() {
    DoorMotion door(Door::kOpen);
    door.go(Door::kOpen, 1);
    check(door.is_open() && !door.is_moving(), "an open one does not move");
    float last = 1, went = 0;
    for (int step = 1; step <= kHalf; step++) {
        door.go(Door::kHalfClosed, 1);
        const float up = door.raised(), by = last - up;
        check(door.is_moving() && up > 0 && up < last, "it comes down with every step");
        check(step == 1 || by > went, "and faster each time");
        check(!door.has_landed(), "but is not down yet");
        last = up, went = step == 1 ? 0 : by;
    }
    door.go(Door::kClosed, 1);
    check(door.raised() == 0 && door.has_landed(), "it is down in the step in which the game shuts it");
    float most = 0;
    int steps = 0;
    for (; door.is_moving() && steps < 60; steps++) {
        door.go(Door::kClosed, 1);
        check(!door.has_landed(), "it lands once");
        most = std::max(most, door.raised());
    }
    check(most > 0.02f && most < 0.08f && steps < 8, "it jumps up by a pixel, for " + std::to_string(steps) + " steps");
    check(door.raised() == 0 && !door.is_open(), "and lies still");
}

// Some are shut without a warning, and a slow device shows every other step.
void fall_otherwise() {
    DoorMotion door(Door::kOpen);
    int steps = 0;
    while (!door.has_landed() && steps < 60) door.go(Door::kClosed, 1), steps++;
    check(steps == DoorMotion::kFalls, "without a half one it takes " + std::to_string(steps) + " steps");
    DoorMotion one(Door::kOpen), two(Door::kOpen);
    for (int i = 0; i < 6; i++) one.go(Door::kHalfClosed, 1);
    for (int i = 0; i < 3; i++) two.go(Door::kHalfClosed, 2);
    check(is_same(one.raised(), two.raised()), "two steps at once are the same way");
    const float up = one.raised();
    one.go(Door::kHalfClosed, 0);
    check(is_same(one.raised(), up), "while the game waits it hangs in the air");
    two.go(Door::kHalfClosed, 2);
    two.go(Door::kClosed, 2);
    check(two.has_landed() && two.raised() < 0.08f, "and lands with the game there as well");
}

void open() {
    DoorMotion door(Door::kClosed);
    check(!door.is_open() && !door.is_moving() && door.raised() == 0, "a shut one does not move");
    float last = 0;
    int steps = 0;
    for (; !door.is_open() && steps < 60; steps++) {
        door.go(steps < kHalf ? Door::kHalfClosed : Door::kOpen, 1);
        check(door.raised() > last && door.raised() - last < 0.12f, "it goes up without a jump");
        last = door.raised();
    }
    check(steps <= 15, "for " + std::to_string(steps) + " steps");
    // The game thinks better of it.
    for (int i = 0; i < 5; i++) door.go(Door::kHalfClosed, 1);
    const float up = door.raised();
    door.go(Door::kOpen, 1);
    check(door.raised() >= up && door.raised() - up < 0.12f, "one that falls goes up from where it is");
}

void swing() {
    DoorMotion door(Door::kLocked);
    check(door.is_locked() && door.swung() == 0, "a locked one has two halves");
    door.go(Door::kHalfLocked, 1);
    check(door.is_locked() && door.is_moving() && door.swung() > 0, "which move in the step in which the key turns");
    for (int i = 0; i < 20; i++) door.go(Door::kOpen, 1);
    check(door.is_open(), "until it is open");
    DoorMotion shutter(Door::kClosed);
    check(!shutter.is_locked(), "and a shutter is one piece");
}

// Its lock
void drop() {
    DoorMotion door(Door::kLocked);
    check(!door.drops_lock(), "a lock hangs on its door");
    DoorMotion::Lock last;
    double most = 0;
    int steps = 0;
    for (; steps < 60; steps++) {
        door.go(steps < kHalf ? Door::kHalfLocked : Door::kOpen, 1);
        if (!door.drops_lock()) break;
        const DoorMotion::Lock now = door.lock();
        check(now.turn > last.turn && now.down >= last.down && !door.has_dropped(), "once the key has turned it springs open and falls");
        most = std::max(most, now.down - last.down);
        last = now;
    }
    check(door.has_dropped() && steps < kHalf && !door.is_open(), "it is on the floor before the door is open: " + std::to_string(steps));
    check(last.down > 1.5 && most < 2, "and gets there without a jump: " + std::to_string(last.down) + ", " + std::to_string(most) + " at once");
    door.go(Door::kOpen, 1);
    check(!door.has_dropped() && !door.drops_lock(), "once");
    DoorMotion shutter(Door::kClosed);
    shutter.go(Door::kHalfClosed, 1);
    check(!shutter.drops_lock(), "and a shutter has none");
    // Opened without a half one, and on a device that shows every third step
    DoorMotion quick(Door::kLocked);
    int drops = 0;
    for (int i = 0; i < 9; i++) quick.go(Door::kOpen, 3), drops += quick.has_dropped();
    check(drops == 1 && quick.is_open(), "whatever opens it, its lock falls once");
}

// Pictures between two steps
void glide() {
    DoorMotion falls(Door::kOpen), opens(Door::kClosed);
    for (int i = 0; i < 6; i++) {
        const float up = falls.raised(), far = opens.raised();
        const bool was_open = falls.is_open();
        falls.go(Door::kHalfClosed, 1);
        opens.go(Door::kHalfClosed, 1);
        check(was_open || is_same(falls.raised(1), up), "a whole step back it is where it was, on its way down");
        check(is_same(opens.raised(1), far), "and on its way up");
        check(falls.raised(0.5f) > falls.raised() && falls.raised(0.5f) < falls.raised(1) && opens.raised(0.5f) < opens.raised(), "and between them half way");
    }
}

}  // namespace

int main() {
    fall();
    fall_otherwise();
    open();
    swing();
    drop();
    glide();
    return result();
}
