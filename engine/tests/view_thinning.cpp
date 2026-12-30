// How what stands between the eye and the player goes and comes back (view/thinning.h): as a whole, in a quarter of a second, and never like a flicker.
//
//   test_view_thinning

#include <cmath>
#include <cstdio>

#include "view/room_builder.h"
#include "view/thinning.h"

using namespace beyond;

namespace {

int wrong = 0, checked = 0;

void check(bool is_right, const char* what) {
    checked++;
    if (is_right) return;
    wrong++;
    std::printf("wrong: %s\n", what);
}

constexpr Thinning::Box kHedge{100, 40, 148, 56, 0, 14}, kPot{180, 90, 192, 102, 0, 13};

Thinning::Piece whole(const RoomModel& room, size_t number, const Thinning::Box& box) {
    Thinning::Piece piece;
    piece.room = &room;
    piece.whole = number;
    piece.box = box;
    return piece;
}

// So much of it is gone after so many steps in which it has to go or not
float after(Thinning& thinning, const Thinning::Piece& piece, float wanted, int steps, bool jumped = false) {
    for (int step = 0; step < steps; step++) {
        thinning.begin();
        thinning.go(piece, wanted, 1, jumped);
        thinning.end();
    }
    return thinning.all().empty() ? 0 : thinning.all().front().much;
}

void test_going() {
    const RoomModel room;
    Thinning::Piece hedge = whole(room, 3, kHedge);
    hedge.far = 40;
    Thinning thinning;
    check(after(thinning, hedge, 0, 1) == 0 && thinning.all().empty(), "what is not in the way is nothing to think of");
    // Things in the way clear quickly so close-shoulder camera turns never hang behind a prop (3.5 steps at far >= 24, 1.5 steps closer than 24).
    float before = 0;
    for (int step = 1; step <= 4; step++) {
        const float much = after(thinning, hedge, 1, 1);
        check(much > before, "it clears promptly in every step");
        before = much;
    }
    check(before > 0.999f, "and is gone within a few steps");
    Thinning near_thinning;
    Thinning::Piece near_hedge = whole(room, 3, kHedge);
    near_hedge.far = 16;
    const float near_one = after(near_thinning, near_hedge, 1, 1);
    check(near_one > 0.5f && after(near_thinning, near_hedge, 1, 1) > 0.999f, "something right before the eye clears within two steps");
    check(after(thinning, hedge, 0, 9) > 0.999f, "nothing comes back at once");
    check(after(thinning, hedge, 1, 1) > 0.999f && after(thinning, hedge, 0, 9) > 0.999f, "and once more in the way it waits as long again");
    const float some = after(thinning, hedge, 0, 8);
    check(some > 0.1f && some < 0.9f, "it comes back softly");
    check(after(thinning, hedge, 0, 8) == 0 && thinning.all().empty(), "until it is there and forgotten");
    check(after(thinning, hedge, 1, 1, true) == 1 && after(thinning, hedge, 0, 1, true) == 0, "after a jump all is as it has to be");
}

// The player has chosen another quality, or the computer has.
void test_new_room() {
    const RoomModel room, again;
    Thinning thinning;
    after(thinning, whole(room, 3, kHedge), 1, 15);
    const Thinning::Box coarse{kHedge.left - 1.5, kHedge.top + 1, kHedge.right + 2, kHedge.bottom + 1.5, kHedge.low, kHedge.high - 3};
    check(after(thinning, whole(again, 7, coarse), 1, 1) > 0.999f, "a hedge that is gone stays so when its room is built anew");
    check(thinning.all().size() == 1 && thinning.is_gone(again, 7) && !thinning.is_gone(room, 3), "and is now that of the new room");
    const float some = after(thinning, whole(again, 7, coarse), 0, 14);
    check(some > 0.5f && some < 1, "and it comes back as softly there");
    // The new room may lie at the same place of the memory, but its third thing is another one.
    thinning.clear();
    after(thinning, whole(room, 3, kHedge), 1, 15);
    Thinning::Piece pot = whole(room, 3, kPot);
    pot.far = 40;
    check(after(thinning, pot, 1, 1) < 0.25f, "another thing with the same number begins from the start");
}

void test_two() {
    const RoomModel room;
    Thinning thinning;
    Thinning::Piece hedge = whole(room, 3, kHedge), pot = whole(room, 4, kPot), somebody;
    hedge.far = 20, pot.far = 50;
    somebody.instance = 77;
    somebody.box = kPot;
    somebody.far = 30;
    for (int step = 0; step < 15; step++) {
        thinning.begin();
        thinning.go(hedge, 1, 1, false);
        thinning.go(pot, 0, 1, false);
        thinning.go(somebody, 0.5f, 1, false);
        thinning.end();
    }
    check(thinning.all().size() == 2 && thinning.all()[0].instance == 77 && thinning.all()[1].room == &room, "the furthest one comes first, and what stays is not among them");
    check(thinning.is_gone(room, 3) && !thinning.is_gone(room, 4) && thinning.all()[0].much > 0.49f && thinning.all()[0].much < 0.51f, "each goes as far as it has to");
    thinning.begin();
    thinning.go(hedge, 1, 1, false);
    thinning.end();
    check(thinning.all().size() == 1, "who has left is forgotten");
}

// He goes under the lintel of a way to another floor, and the frame is still there. That of a way to the next room goes, as the eye comes after him.
void test_ways_to_floors() {
    Door down;
    down.x = 112, down.y = 40, down.down = -1, down.status = Door::kExit;
    Door aside = down;
    aside.x = 200, aside.y = 96, aside.down = 0, aside.across = 1;
    const std::vector<Door> doors{down, aside};
    const Thinning::Box frame{108, 54, 148, 68, 0, 40}, other{204, 92, 216, 132, 0, 40};
    check(Thinning::is_over_him(doors, frame, 128, 90) && Thinning::is_over_him(doors, frame, 128, 58), "the frame of a stairway stays before him and over him");
    check(Thinning::is_over_him(doors, other, 190, 112), "and so it does in a wall at a side");
    check(!Thinning::is_over_him(doors, frame, 100, 66) && !Thinning::is_over_him(doors, frame, 143, 66), "beside its opening it is a body as others are");
    check(!Thinning::is_over_him(doors, kPot, 128, 90) && !Thinning::is_over_him(doors, {90, 30, 170, 70, 0, 40}, 128, 90), "nothing else stays for that");
    down.status = Door::kOpen;
    check(!Thinning::is_over_him({down}, frame, 128, 58), "nor does the frame of a way to the next room");
}

// What hangs on a wall beside him covers nothing of him, whichever way he goes. Right before the eye it goes.
void test_on_walls() {
    const auto line = [](double eye_x, double eye_y, double x, double y) {
        const double far = std::hypot(x - eye_x, y - eye_y), ahead_x = (x - eye_x) / far, ahead_y = (y - eye_y) / far;
        return Thinning::Line{{eye_x, eye_y, 24}, {x, y, 0}, {-ahead_y, ahead_x}, {ahead_x, ahead_y}};
    };
    const Thinning::Box mask{193, 80, 200, 96, 10, 30};  // on a wall in the east
    check(!Thinning::hides_from_wall(line(180, 150, 184, 84), mask) && !Thinning::hides_from_wall(line(180, 20, 184, 92), mask), "a mask beside him stays, before him and behind him");
    check(!Thinning::hides_from_wall(line(120, 88, 180, 88), mask), "and so does one that he looks at");
    check(Thinning::hides_from_wall(line(186, 100, 180, 30), mask), "one right before the eye goes");
}

}  // namespace

int main() {
    test_going();
    test_new_room();
    test_two();
    test_ways_to_floors();
    test_on_walls();
    std::printf("%d checks, %d wrong\n", checked, wrong);
    return wrong != 0;
}
