// What goes through the air of a room (view/draughts.h).
#include <cmath>

#include "system_checks.h"
#include "view/draughts.h"

using namespace beyond;

namespace {

constexpr Rectangle kRoom{0, 0, 256, 176}, kLong{0, 0, 512, 176};

Happening happening(Happening::Kind kind, float x, float y, float across = 0, float down = 0) {
    Happening one;
    one.kind = kind;
    one.x = x, one.y = y;
    one.across = across, one.down = down;
    return one;
}

// Steps until a blast gets to a place, and how hard it pushes there at most.
struct Arrival {
    int at = -1;
    float most = 0, across = 0;
};
Arrival arrival(float x, float y, const Rectangle& room) {
    Draughts air;
    air.add(happening(Happening::kBlast, 40, 90), room);
    Arrival found;
    for (int i = 1; i < 300 && !air.is_still(); i++) {
        air.step(1);
        const Draughts::Air here = air.at(x, y);
        if (found.at < 0 && here.strong() > 0.2f) found.at = i;
        if (here.strong() > found.most) found.most = here.strong(), found.across = here.across;
    }
    return found;
}

}  // namespace

int main() {
    Draughts air;
    check(air.is_still() && air.at(10, 10).strong() == 0, "nothing goes by");
    air.add(happening(Happening::kFire, 50, 50), kRoom);
    air.add(happening(Happening::kPiece, 50, 50), kRoom);
    air.add(happening(Happening::kPassing, 50, 50), kRoom);
    check(air.is_still(), "a fire, a piece and somebody who stands stir nothing");

    air.add(happening(Happening::kPassing, 50, 50, 1.5f, 0), kRoom);
    air.step(1);
    const Draughts::Air close = air.at(50, 42), aside = air.at(50, 32);
    check(close.across > 0.7f && close.across < 1.2f && close.strong() > aside.strong() && aside.strong() > 0.1f, "who walks past takes the air along");
    check(air.at(50, 90).strong() == 0 && air.at(120, 50).strong() == 0, "but only close to him");
    for (int i = 0; i < 40; i++) {
        air.add(happening(Happening::kPassing, 50 + 2.0f * static_cast<float>(i), 50, 2, 0), kRoom);
        air.step(1);
    }
    check(air.at(130, 44).strong() < 2 && air.at(50, 44).strong() == 0, "it is one body, wherever he goes");
    for (int i = 0; i < 12; i++) air.step(1);
    check(air.is_still(), "and the air rests again when he stands");

    air.add(happening(Happening::kStroke, 100, 60, 0, 3), kRoom);
    air.step(1);
    check(air.at(100, 66).down > 1.2f && std::fabs(air.at(100, 66).across) < 0.2f, "a blade pushes where it goes");

    const Arrival first = arrival(60, 90, kLong), next = arrival(140, 90, kLong), last = arrival(400, 90, kLong);
    check(first.at > 0 && first.at < next.at && next.at < last.at, "a blast gets to what is near first");
    check(first.most > next.most && next.most > last.most && first.most > 2 && last.most > 0.3f, "and pushes that most");
    check(first.across > 0 && arrival(20, 90, kLong).across < 0, "away from where it was");
    check(arrival(400, 90, kRoom).most == 0, "walls keep it in");

    Draughts door;
    door.add(happening(Happening::kSlam, 128, 20, 0, 1), kRoom);
    float down = 0;
    int steps = 0;
    for (; !door.is_still() && steps < 200; steps++) {
        door.step(1);
        down = std::max(down, door.at(128, 50).down);
    }
    check(down > 0.4f && steps < 80, "a door that falls shut blows into the room, and that is soon over");
    return result();
}
