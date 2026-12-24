// The steps between the two floors of a room (prop_builder.h).
#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/cells.h"
#include "view/prop_builder.h"

namespace beyond {

namespace {

constexpr int kLong = kStairRows[kStairSteps], kWide = 4 * kTile, kSideWide = 7;
constexpr double kStepHigh = -kLowerFloor / static_cast<double>(kStairSteps);
constexpr double kSideHigh = 3.5;  // of the two sides over the edges of the steps
constexpr double kOver = 0.1;      // pixels that they reach over the floors beside them, so that no gap opens

// The rows of the picture that show a step, from its back to its bright edge. The first step also shows a front.
constexpr uint8_t kPicture[2][kStairSteps][2] = {{{1, 8}, {11, 15}, {17, 20}, {22, 25}, {27, 30}},
                                                 {{1, 8}, {10, 15}, {18, 21}, {24, 27}, {29, 31}}};
constexpr double kFront[2] = {8, 9.6};
constexpr double kStone[2] = {5.2, 6.8};  // rows that show the front of the block at the upper end
constexpr int kRocks[] = {0, 10, 19, 26, 32};  // rows between the rocks beside the steps of a cave

// How high the sides are. They stay below the upper floor, which is drawn after them.
double side_high(double row) {
    const double slope = kStepHigh * (kStairSteps - 1) / (kLong - kStairRows[1]);
    return std::clamp(kSideHigh - (row - kStairRows[1]) * slope, static_cast<double>(kLowerFloor), 0.0);
}

// Rows count from the upper end, whether that is in the north or in the south.
class Flight {
public:
    Flight(PropBuilder& builder, double left, double top, bool north, int matter)
        : builder_(builder), left_(left), from_(north ? top : top + kLong), way_(north ? 1 : -1), north_(north), matter_(matter),
            row_(builder.row_of(top)) {}

    void add_step(int step, bool rocky);
    void add_side(bool right);
    void add_block(bool right);
    void add_rocks(bool right);
    void add_foot() { if (north_) builder_.add_foot(row_, left_ + kWide / 2.0, from_ + kLong, kLowerFloor, kWide / 2.0, 5, 190, false); }

private:
    using Look = PropBuilder::Look;
    using Order = PropBuilder::Order;
    static constexpr double kInset = PropBuilder::kInset;

    // The columns of a face in the room and in the picture, and the level lines above and below it.
    struct Columns {
        double left, right, u0, u1;
    };
    struct Line {
        double y, z, v, light = 1;
    };

    double at(double row) const { return from_ + way_ * row; }
    Look look(double across, double down) const { return {across, down, 1, matter_}; }
    Order order(PropBuilder::Turn turn, double y, double x) const { return {Props::kOnLower, row_, turn, y, x}; }
    // The upper end is drawn with the upper floor, after what stands behind it.
    Order order_of_end(PropBuilder::Turn turn, double y, double x) const { return {Props::kOnUpper, row_ + (north_ ? 1 : 4), turn, y, x}; }

    void add(const Order& order, const Look& look, const Columns& at, const Line& far, const Line& near) {
        builder_.add(order, {PropBuilder::corner(at.left, far.y, far.z, look, far.light, at.u0, far.v),
                             PropBuilder::corner(at.right, far.y, far.z, look, far.light, at.u1, far.v),
                             PropBuilder::corner(at.left, near.y, near.z, look, near.light, at.u0, near.v),
                             PropBuilder::corner(at.right, near.y, near.z, look, near.light, at.u1, near.v)});
    }

    PropBuilder& builder_;
    const double left_, from_;
    const int way_;
    const bool north_;
    const int matter_, row_;
};

void Flight::add_step(int step, bool rocky) {
    const uint8_t* const rows = kPicture[rocky][step];
    const double z = -kStepHigh * step, light = 1 - 0.06 * step, broken = north_ ? 0.9 : 0;  // the edge is
    const int first = kStairRows[step], last = kStairRows[step + 1], north = north_ ? first : last, south = north_ ? last : first;
    const Columns columns{left_ + kSideWide, left_ + kWide - kSideWide, left_ + 9.2, left_ + kWide - 9.2};
    const double back = at(north), front = at(south), far = at(rows[!north_]) + kInset, near = at(rows[north_] - broken) - kInset;
    add(order(PropBuilder::kFrontTurn, front, left_), look(0, 0), columns, {back, z, far, light * (north_ && step ? 0.8 : 1)},
        {front - broken, z, near, light});
    if (north_) {
        add(order(PropBuilder::kFrontTurn, front + 0.1, left_), look(0, 0.7), columns, {front - broken, z, near + kInset, light},
            {front, z - broken, at(rows[1]) - kInset, light});
        add(order(PropBuilder::kFrontTurn, front + 0.2, left_), look(0, 1), columns,
            {front, z - broken, at(kFront[0]) + kInset, light * 0.95}, {front, z - kStepHigh, at(kFront[1]), light * 0.60});
    }
    if (rocky) return;
    for (int right = 0; right < 2; right++) {
        const double inner = right ? columns.right : columns.left, outer = right ? left_ + kWide + kOver : left_ - kOver,
            u = right ? left_ + kWide - 5.5 : left_ + 5.5, v = at(20);
        const Look in = look(right ? -1 : 1, 0), out = look(right ? 1 : -1, 0);
        const auto put = [&](PropBuilder::Turn turn, double x, const Look& side, double low, double bright, double dark) {
            builder_.add(order(turn, front, x),
                         {PropBuilder::corner(x, back, side_high(north), side, bright, u, v),
                          PropBuilder::corner(x, front, side_high(south), side, bright, u, v + 4),
                          PropBuilder::corner(x, back, low, side, dark, u, v),
                          PropBuilder::corner(x, front, low, side, dark, u, v + 4)});
        };
        put(PropBuilder::kTopTurn, inner, in, z, light, light * 0.7);
        put(PropBuilder::kSideTurn, outer, out, kLowerFloor, light, 0.4);
    }
}

// Level first, then down along the steps. Its picture has fewer columns further down.
void Flight::add_side(bool right) {
    const double left = right ? left_ + kWide - kSideWide : left_ - kOver, wide = kSideWide + kOver;
    const double level = kStairRows[1] + kSideHigh * (kLong - kStairRows[1]) / (kStepHigh * (kStairSteps - 1)),
        stops[3] = {0, level, kLong};
    const Columns top{left, left + wide, right ? left_ + kWide - 5.9 : left_ + 4.1, right ? left_ + kWide - 4.1 : left_ + 5.9};
    for (int part = 0; part < 2; part++) {
        const double first = stops[north_ ? part : part + 1], last = stops[north_ ? part + 1 : part];
        const auto line = [&](double row) { return Line{at(row), side_high(row), at(std::clamp(row, 6.0, north_ ? 30.0 : kLong))}; };
        add(order(PropBuilder::kBodyTurn, at(last), left), look(0, part ? way_ * 0.62 : 0), top, line(first), line(last));
    }
    if (!north_) return;
    const double u = right ? left_ + kWide - 6.8 : left_ + 1.2;
    add(order(PropBuilder::kBodyTurn, at(kLong) + 0.1, left), look(0, 1), {left, left + wide, u, u + 5.6},
        {at(kLong), side_high(kLong), at(kStone[0]), 0.9}, {at(kLong), kLowerFloor, at(kStone[1]), 0.45});
}

// At the upper end of each side.
void Flight::add_block(bool right) {
    constexpr double kHigh = 4, kDeep = 5;
    const double side = right ? left_ + kWide - kSideWide : left_ - kOver, left = right ? side - 0.7 : side, wide = kSideWide + kOver + 0.7;
    const double back = north_ ? at(0.7) : at(kDeep + 0.7), front = north_ ? at(kDeep + 0.7) : at(0),
        u = right ? left_ + kWide - 6.8 : left_ + 1.2;
    for (int turned = 0; turned < 2; turned++) {
        const Look beside = look(turned ? 1 : -1, 0);
        const double x = turned ? left + wide : left;
        builder_.add(order_of_end(PropBuilder::kSideTurn, front, x),
                     {PropBuilder::corner(x, back, kHigh, beside, 1, u + 1, at(kStone[0])),
                      PropBuilder::corner(x, front, kHigh, beside, 1, u + 1, at(kStone[1])),
                      PropBuilder::corner(x, back, -1, beside, 0.7, u + 2, at(kStone[0])),
                      PropBuilder::corner(x, front, -1, beside, 0.7, u + 2,
                                                                                              at(kStone[1]))});
    }
    const Columns columns{left, left + wide, u, u + 5.6};
    add(order_of_end(PropBuilder::kFrontTurn, front, left), look(0, 1), columns, {front, kHigh, at(kStone[0])},
        {front, north_ ? -1.0 : 0.0, at(kStone[1]), 0.7});
    add(order_of_end(PropBuilder::kTopTurn, front, left), look(0, 0), columns, {back, kHigh, at(north_ ? 1 : 4.9)},
        {front, kHigh, at(north_ ? 4.9 : 1)});
}

// In a cave a row of rocks lies on each side, each before the next one.
void Flight::add_rocks(bool right) {
    const double left = right ? left_ + kWide - kSideWide : left_ - kOver, u = right ? left_ + kWide - 8 : left_;
    constexpr int kCount = std::size(kRocks) - 1;
    for (int i = 0; i < kCount; i++) {
        const int first = kRocks[i], last = kRocks[i + 1];
        const double y = at(north_ ? last : first), z = i == 0 ? -2.0 : north_ &&
            i == kCount - 1 ? static_cast<double>(kLowerFloor) : side_high((first + last) / 2.0) - 5;
        const double high = (last - first) * 1.30 + (z > kLowerFloor ? 1 : 4.5);
        Corner corners[4];
        for (int k = 0; k < 4; k++) {
            const Look round{k % 2 ? 0.72 : -0.72, k < 2 ? -0.62 : 0.45, 1, matter_ | kIsCard};
            corners[k] = PropBuilder::corner(u + (k % 2 ? 8.7 : -0.7), y, z, round, (k < 2 ? high : 0) / 255,
                                             u + (k % 2 ? 8 - kInset : kInset),
                                             (k < 2) == north_ ? at(first) + way_ * kInset : at(last) - way_ * kInset);
        }
        Order rock = order(PropBuilder::kBodyTurn, y, left);
        if (i == 0) rock.group = Props::kOnUpper, rock.row += north_ ? 2 : 4;
        builder_.add(rock, corners);
    }
}

}  // namespace

void PropBuilder::add_stairs(const Tile& tile) {
    constexpr int kStepsNorth = 4, kRocky = 2;  // the column of its left steps, and the kind of stairs that caves have
    const Prop& here = prop(tile.plane, tile.column, tile.row);
    const bool rocky = here.rows == kRocky;
    Flight flight(*this, props_.x + (tile.column - 1) * kTile, props_.y + tile.row * kTile, here.across == kStepsNorth,
                  props_.cell(tile.plane, tile.column, tile.row).matter);
    for (int step = 0; step < kStairSteps; step++) flight.add_step(step, rocky);
    for (const bool right : {false, true}) {
        if (rocky) {
            flight.add_rocks(right);
        } else {
            flight.add_side(right);
            flight.add_block(right);
        }
    }
    flight.add_foot();
}

}  // namespace beyond
