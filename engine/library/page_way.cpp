#include "library/page_way.h"

#include <cmath>
#include <utility>

namespace beyond {

// How many steps a press waits, and how far a stick has to point to a side of the cross before that side is down and until it is let go, as
// the sine of an angle. In a list a stick is clearly sideways within 30 degrees. In a grid the nearer side counts, and only close to the
// middle between two of them both are down.
struct PageWay::Rule {
    int wait;
    double press, release;
};
const PageWay::Rule PageWay::kList{4, 0.5, 0.3}, PageWay::kGrid{3, 0.66, 0.5};

namespace {

constexpr double kFarEnough = 0.3;  // of the way behind the dead zone, before a stick counts
constexpr double kTurn = 0.05;      // the sine of the angle that a stick turns in a step, if it is not at rest

}  // namespace

void PageWay::read(const Thumb& thumb, const Rule& rule) {
    const double length = std::hypot(thumb.x, thumb.y);
    turning_ = false;
    if (length > 0 && length < kFarEnough) return;  // on its way out or back
    const double x = length > 0 ? thumb.x / length : 0, y = length > 0 ? thumb.y / length : 0;
    const auto side = [&rule](double part, To before, To less, To more) {
        const To to = part < 0 ? less : more;
        return std::abs(part) >= (to == before ? rule.release : rule.press) ? to : To::kNowhere;
    };
    across_ = side(x, across_, To::kLeft, To::kRight);
    along_ = side(y, along_, To::kUp, To::kDown);
    turning_ = std::abs(x * y_ - y * x_) > kTurn;
    x_ = x, y_ = y;
}

PageWay::To PageWay::ask(int64_t step, const Thumb& thumb, bool grid) {
    if (step == step_) return answer_;
    const bool begins = step != step_ + 1;
    if (begins) *this = {};
    step_ = step;
    const Rule& rule = grid ? kGrid : kList;
    To across = across_, along = along_;
    read(thumb, rule);
    if (begins && !thumb.new_x) across = across_;
    if (begins && !thumb.new_y) along = along_;
    const To side = across_ == across ? To::kNowhere : across_, row = along_ == along ? To::kNowhere : along_;  // what is new
    answer_ = grid ? in_grid(side, row, std::abs(thumb.x) > std::abs(thumb.y)) : in_list(side, row);
    if (answer_ == To::kNowhere) answer_ = wait(rule, thumb.button);
    return answer_;
}

PageWay::To PageWay::in_list(To side, To row) {
    if (along_ != To::kNowhere) {
        rows_ = true;
        waiting_ = To::kNowhere;
    } else if (side != To::kNowhere && !rows_) {
        waiting_ = side;
        waited_ = 0;
    }
    if (let_go()) rows_ = false;
    return row;
}

PageWay::To PageWay::in_grid(To side, To row, bool side_is_nearer) {
    const To press = row == To::kNowhere || (side != To::kNowhere && side_is_nearer) ? side : row;
    if (press == To::kNowhere) {
        // Both came together, and the one that waits was let go before the other one.
        if (waiting_ != To::kNowhere && !let_go() && waiting_ != across_ && waiting_ != along_) waiting_ = across_ != To::kNowhere ? across_ : along_;
        return To::kNowhere;
    }
    const bool together = side != To::kNowhere && row != To::kNowhere;
    const bool second = waiting_ != To::kNowhere || (across_ != To::kNowhere && along_ != To::kNowhere && !together);
    waiting_ = second ? To::kNowhere : press;
    waited_ = 0;
    return second ? press : To::kNowhere;
}

PageWay::To PageWay::wait(const Rule& rule, bool button) {
    if (turning_) waited_ = 0;
    const bool over = waited_++ >= rule.wait || button || let_go();
    return over ? std::exchange(waiting_, To::kNowhere) : To::kNowhere;
}

}  // namespace beyond
