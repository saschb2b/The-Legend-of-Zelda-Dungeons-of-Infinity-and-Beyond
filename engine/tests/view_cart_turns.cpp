// The dwarf who walks around his cart at a switch (view/cart_turns.h).
#include <cmath>
#include <string>

#include "system_checks.h"
#include "view/cart_turns.h"

using namespace beyond;

namespace {

constexpr int kWide = 16, kTall = 20;  // the cart

struct Box {
    int left, top, right, bottom;
};
Box box_of(const CartStep& step) {
    const DwarfPose& pose = kDwarfPoses[step.pose];
    return {step.x, step.y, step.x + pose.wide, step.y + pose.tall};
}

// He stands at the side to which the cart does not roll, and there he pushes it.
bool is_at(const Box& at, const std::string& side) {
    if (side == "Left") return at.left >= kWide;
    if (side == "Right") return at.right <= 0;
    return side == "Up" ? at.bottom > kTall + 4 : at.top <= -8;
}

void test_turn(int turn) {
    const std::string name = kCartTurnSprites[turn], ways = name.substr(name.find('_') + 1);
    const size_t to = ways.find("To");
    check(is_at(box_of(cart_step(turn, 0)), ways.substr(0, to)), name + ": he begins behind the cart");
    check(is_at(box_of(cart_step(turn, kStepsOfTurn - 1)), ways.substr(to + 2)), name + ": and ends behind it");
    for (int step = 0; step < kStepsOfTurn; step++) {
        const CartStep now = cart_step(turn, step), other = cart_step(turn ^ 1, step);
        const Box at = box_of(now), mirrored = box_of(other);
        check(now.pose >= 0 && now.pose < kPosesOfDwarf, name + ": he looks like something");
        check(at.left == kWide - mirrored.right && at.top == mirrored.top && now.pose == (other.pose ^ 1), name + ": he goes around the other way in a mirror");
        if (step == 0) continue;
        const Box before = box_of(cart_step(turn, step - 1));
        check(std::hypot(at.left - before.left, at.bottom - before.bottom) < 9, name + ": he does not jump");
    }
}

}  // namespace

int main() {
    for (int turn = 0; turn < kCartTurns; turn++) test_turn(turn);
    for (int pose = 0; pose < kPosesOfDwarf; pose++) {
        const DwarfPose& one = kDwarfPoses[pose];
        check(one.wide >= 12 && one.wide <= 13 && one.tall >= 14 && one.tall <= 18 && one.left >= 0 && one.top >= 0, "he is as large as he is");
        // Beside the cart in the same picture there is no pixel of it.
        const bool is_beside = std::string(one.sprite).find("DirSwitch") != std::string::npos;
        check(!is_beside || one.left >= kWide || one.left + one.wide <= 13, "nothing of the cart is cut out with him");
    }
    return result();
}
