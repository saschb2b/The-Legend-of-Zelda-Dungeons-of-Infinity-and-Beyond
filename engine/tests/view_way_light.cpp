// The light in the passage between two rooms (view/way_light.h): it never ends at a line, whichever way it leads and whichever of them is dark, nothing else of a room gets darker
// with it, and it comes and goes softly.
#include <algorithm>
#include <cmath>
#include <string>

#include "system_checks.h"
#include "view/cells.h"
#include "view/way_light.h"

using namespace beyond;

namespace {

constexpr double kWide = 256, kHigh = 240, kInside = 40, kBeside = 96;  // a room, how far in its doors are, and where they are along the wall

Level::Room room_at(double x, double y) {
    Level::Room room;
    room.x = x;
    room.y = y;
    room.columns = static_cast<int>(kWide) / kTile;
    room.rows = static_cast<int>(kHigh) / kTile;
    return room;
}

Door door_to(const Level::Room& room, int across, int down, double beside = kBeside) {
    Door door;
    door.across = across;
    door.down = down;
    door.x = across > 0 ? room.right() - kInside - Door::kDeep : across < 0 ? room.x + kInside : room.x + beside;
    door.y = down > 0 ? room.bottom() - kInside - Door::kDeep : down < 0 ? room.y + kInside : room.y + beside;
    return door;
}

void settle(WayLight& passage, float own, float other) {
    for (int step = 0; step < 60; step++) passage.light_up(own, other, 1);
}

// Two rooms beside each other, one of them maybe dark, or both.
void test_side(int across, int down, const std::string& name) {
    const Level::Room here = room_at(1000, 2000), there = room_at(1000 + across * kWide, 2000 + down * kHigh);
    for (const bool is_dark : {false, true}) {
        for (const bool other_is_dark : {false, true}) {
            const float own = WayLight::seen(1, is_dark), other = WayLight::seen(1, other_is_dark);
            WayLight out, in;
            out.add(door_to(here, across, down), here);
            in.add(door_to(there, -across, -down), there);
            settle(out, own, other);
            settle(in, other, own);
            const std::string where = "the passage " + name + (is_dark ? " from a dark room" : " from a lit room") + (other_is_dark ? " to a dark one" : " to a lit one");
            // From the middle of one room to that of the other, through both doors
            const double x = here.x + (across ? kWide / 2 : kBeside + Door::kWide / 2.0), y = here.y + (across ? kBeside + Door::kWide / 2.0 : kHigh / 2), far = across ? kWide : kHigh;
            float before = own, most = 0;
            bool is_even = true;
            for (int step = 0; step <= static_cast<int>(far); step++) {
                const double at_x = x + across * step, at_y = y + down * step;
                const float seen = step < far / 2 ? own * out.at(at_x, at_y) : other * in.at(at_x, at_y);
                most = std::max(most, std::fabs(seen - before));
                is_even = is_even && (own >= other ? seen <= before + 0.001f : seen >= before - 0.001f);
                before = seen;
            }
            check(most < 0.05f, where + " has a step of " + std::to_string(most));
            check(is_even, where + " gets lighter and darker again");
            check(out.at(x, y) == 1 && in.at(x + across * far, y + down * far) == 1, where + " takes light from the rooms");
            check(is_dark == other_is_dark ? out.light == 1 && in.light == 1 : is_dark || out.light < 0.1f, where + " has " + std::to_string(out.light) + " at its end");
            // A part of the room that lies further out than the door
            const double aside = Door::kWide * 1.5;
            check(out.at(x + across * (far / 2 - 1) + (across ? 0 : aside), y + down * (far / 2 - 1) + (across ? aside : 0)) == 1, where + " makes something beside it dark");
        }
    }
}

// The next room gets its light in ten steps, and the one that somebody has left loses it in fifteen.
void test_time() {
    const Level::Room here = room_at(0, 0);
    WayLight passage;
    passage.add(door_to(here, 1, 0), here);
    float before = 1, most = 0;
    const auto go = [&](float own, float other) {
        passage.light_up(own, other, 1);
        most = std::max(most, std::fabs(passage.light - before));
        before = passage.light;
    };
    for (int step = 1; step <= 20; step++) go(1, std::min(static_cast<float>(step) / 10, 1.0f));
    check(passage.light == 1, "beside a room that is as bright all light is there");
    for (int step = 1; step <= 20; step++) go(1, std::max(1 - 0.07f * static_cast<float>(step), 0.0f));
    check(passage.light == 0, "beside a room without any light the passage ends in the dark");
    for (int step = 1; step <= 20; step++) go(1, 1);
    check(passage.light == 1, "when nobody is there any more the way has its light again");
    check(most < 0.16f, "the light in a passage jumps by " + std::to_string(most));
}

// Two doors beside each other lead to the same room.
void test_two_doors() {
    const Level::Room here = room_at(0, 0);
    WayLight passage;
    passage.add(door_to(here, 0, 1, 40), here);
    passage.add(door_to(here, 0, 1, 160), here);
    settle(passage, 1, 0);
    for (const double beside : {40.0, 160.0}) {
        check(passage.at(beside + 1, here.bottom() - 1) < 0.1f && passage.at(beside + Door::kWide - 1, here.bottom() - 1) < 0.1f, "the passage behind the door at " + std::to_string(beside) + " stays lit");
    }
    check(passage.at(8, here.bottom() - 1) == 1 && passage.at(kWide - 8, here.bottom() - 1) == 1, "what lies beside both passages gets dark");
}

}  // namespace

int main() {
    test_side(0, -1, "to the north");
    test_side(-1, 0, "to the west");
    test_side(1, 0, "to the east");
    test_side(0, 1, "to the south");
    test_time();
    test_two_doors();
    return result();
}
