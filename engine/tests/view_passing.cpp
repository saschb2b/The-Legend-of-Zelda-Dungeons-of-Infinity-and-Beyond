// The way from one hall to another leads through the dark (RoomModels::Passing): what rises over the walls of a room has no light any more when something of the
// other one is seen, and nothing jumps, whichever way one goes and whenever one turns round.
#include <algorithm>
#include <cmath>
#include <string>

#include "system_checks.h"
#include "view/rooms.h"

using namespace beyond;

namespace {

constexpr double kWide = 256, kHigh = 240, kInRoom = 8;  // from one room to the next, and so far below the upper edge of one the game's picture begins
constexpr int kSteps = 48;                               // for that way

Level::Room room_at(double x, double y) {
    Level::Room room;
    room.x = x;
    room.y = y;
    room.columns = static_cast<int>(kWide) / kTile;
    room.rows = static_cast<int>(kHigh) / kTile;
    return room;
}

// So much of the way from one room to another is done after some steps.
double way_after(const Level::Room& from, const Level::Room& to, int step) {
    const double gone = static_cast<double>(step) / kSteps;
    return RoomModels::way(from, to, from.x + (to.x - from.x) * gone, from.y + (to.y - from.y) * gone + kInRoom);
}

void check_a_way(const std::string& name, const Level::Room& from, const Level::Room& to) {
    double before = 0, most = 0;
    bool goes_on = true;
    for (int step = 0; step <= kSteps; step++) {
        const double now = way_after(from, to, step);
        goes_on = goes_on && now >= before;
        most = std::max(most, now - before);
        before = now;
        // The wall between them is in the middle of the picture then.
        if (step == 0) check(now == 0, name + ": it begins with all of the picture in the old room");
        if (step == kSteps / 2) check(std::fabs(now - 0.5) < 0.05, name + ": half way each has its half");
    }
    check(before == 1, name + ": and ends with nothing of it there");
    check(goes_on && most < 1.5 / kSteps, name + ": nothing jumps, " + std::to_string(most));
}

void check_the_light() {
    using Passing = RoomModels::Passing;
    constexpr double kMost = 0.2;  // of all light comes or goes in a step
    double most = 0, least = 1, both = 0;
    bool is_hidden = false, is_cut = false, stands_alone = true;
    Passing old_before = Passing::after(0), new_before = Passing::after(1);
    check(old_before.room == 1 && old_before.above == 1 && old_before.around == 1 && old_before.rises == 1, "whoever stands in a hall sees all of it");
    check(new_before.room == 0 && new_before.above == 0 && new_before.around == 0 && new_before.rises == 0, "and nothing of the one beside it");
    for (int step = 1; step <= kSteps; step++) {
        const double way = static_cast<double>(step) / kSteps;
        const Passing old = Passing::after(way), next = Passing::after(1 - way);
        // What rises over the walls of one lies before the other one.
        is_hidden = is_hidden || (old.above > 0 && next.room > 0) || (next.above > 0 && old.room > 0);
        // The next room would cut off the stone around this one along a line.
        stands_alone = stands_alone && (old.around <= 0 || next.room <= 0) && (next.around <= 0 || old.room <= 0);
        is_cut = is_cut || (old.above > 0 && old.rises < 1) || (next.above > 0 && next.rises < 1) || (old.rises > 0 && next.rises > 0);
        for (const float change : {old.room - old_before.room, old.above - old_before.above, old.rises - old_before.rises, next.room - new_before.room, next.above - new_before.above, next.rises - new_before.rises}) {
            most = std::max(most, std::fabs(static_cast<double>(change)));
        }
        least = std::min(least, static_cast<double>(std::max(old.room, next.room)));
        both = std::max(both, static_cast<double>(std::min(old.room, next.room)));
        old_before = old;
        new_before = next;
    }
    check(!is_hidden, "nothing that has light rises before a room that has some");
    check(stands_alone, "and no stone around a room does so when the other one is there");
    check(!is_cut, "only what is black dissolves, and of both rooms never at the same time");
    check(most < kMost, "no light jumps, " + std::to_string(most));
    check(least == 1, "one of the two rooms always has all of its light, " + std::to_string(least));
    check(both == 1, "and on the way between them both have it");
}

}  // namespace

int main() {
    const Level::Room here = room_at(512, 480), below = room_at(512, 480 + kHigh), beside = room_at(512 + kWide, 480);
    check_a_way("to the south", here, below);
    check_a_way("to the north", below, here);
    check_a_way("to the east", here, beside);
    check_a_way("to the west", beside, here);
    // One that is wider than the picture, and beside only a part of it
    Level::Room wide = below;
    wide.columns *= 2;
    check(RoomModels::way(here, wide, 640, 480 + kInRoom) == 0 && RoomModels::way(wide, room_at(1024, 480 + kHigh), 768, 480 + kHigh) == 0, "a wide room lies below one, and beside another");
    check_the_light();
    return result();
}
