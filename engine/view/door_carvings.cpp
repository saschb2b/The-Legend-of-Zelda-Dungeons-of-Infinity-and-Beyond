#include "view/door_carvings.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "view/models_parts.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Knots = std::vector<Modeller::Knot>;

// One of the two. All its places count from the end that is further from the door.
class Half {
public:
    Half(Modeller& to, double wide, bool right) : to_(to), wide_(wide), right_(right) {}

    double x(double from_outside) const { return right_ ? wide_ - from_outside : from_outside; }
    void block(const Vector& from, const Vector& until, double round, const Paint& paint) const {
        to_.block({std::min(x(from.x), x(until.x)), from.y, from.z}, {std::max(x(from.x), x(until.x)), until.y, until.z}, round, paint);
    }
    void rod(Knots knots, const Paint& paint) const {
        for (Modeller::Knot& knot : knots) knot.at.x = x(knot.at.x);
        to_.rod(knots, paint);
    }
    void plate(const Outline& outline, const Dot& middle, double from, double until, double round, const Paint& paint, double bulge = 0) const {
        to_.plate(right_ ? flipped(outline, wide_ / 2) : outline, {x(middle.x), middle.y}, from, until, round, paint, bulge);
    }
    void ball(const Vector& middle, const Vector& size, const Paint& paint) const { to_.ball({x(middle.x), middle.y, middle.z}, size, paint); }
    // Any surface. `place(along, below)` gives how far it stands out, both of them in pixels.
    template <typename Form>
    void relief(double from, double until, double top, double foot, int columns, int rows, const Paint& paint, Form&& form) const {
        to_.surface(columns, rows, paint, [&](double across, double below) {
            const double along = from + (until - from) * (right_ ? 1 - across : across), down = top + (foot - top) * below;
            return Vector{x(along), down, form(along, down)};
        });
    }
    bool is_fine() const { return to_.is_fine(); }
    const Modeller& space() const { return to_; }

private:
    Modeller& to_;
    const double wide_;
    const bool right_;
};

// A hill of so much at a place, as wide as that to all sides
double hill(double x, double y, double wide, double tall, double much) { return much * std::exp(-(x * x) / (wide * wide) - (y * y) / (tall * tall)); }

constexpr int kFortress = 11;

// An eye under a heavy brow, a mane that falls back from it, and cheeks full of wrinkles. Beside the door it goes back to the wall.
template <bool kRight>
void add_head(Modeller& to) {
    constexpr double kWide = 24, kOut = 6.6, kTurns = 16.6, kEnds = 23.4;
    const Paint black = wall_paint(kFortress, 0), dark = wall_paint(kFortress, 1), stone = wall_paint(kFortress, 2, 0.9), light = wall_paint(kFortress, 3, 0.85), pale = wall_paint(kFortress, 4, 0.75);
    const Paint eye = painted(PaintBox::kScarlet, Matter::kCrystal, 1.1), deep = painted(PaintBox::kGarnet, Matter::kGlaze), glint = painted(PaintBox::kRose, Matter::kCrystal, 1.2);
    const Half half(to, kWide, kRight);
    const auto front = [&](double along) { return along < kTurns ? kOut : kOut - (kOut - 1.2) * (along - kTurns) / (kEnds - kTurns); };
    const bool fine = to.is_fine();
    // Its mass, with a hollow for the eye, a snout and a cheek. Its ends go back to the wall.
    half.relief(0.2, kEnds, 0, 24.4, fine ? 14 : 8, fine ? 14 : 8, dark, [&](double along, double down) {
        if (along < 0.3 || along > kEnds - 0.1) return -0.8;
        return front(along) - 1.4 + hill(along - 12.6, down - 5.4, 4.2, 3.6, -1.8) + hill(along - 8.5, down - 15, 6, 5, 1.2) + hill(along - 18.6, down - 13, 3, 7, 1);
    });
    half.block({0.6, 22, -1}, {20.6, 24.6, kOut + 1}, 0.8, light);
    // Its level top, as light as those of the walls, and the pale edge around that
    const auto top = [&](double from, double until, const Paint& paint, double high) {
        to.surface(2, 1, paint, [&](double across, double below) {
            const double part = kRight ? 1 - across : across, out = -1 + (until + 1) * below, end = out > front(kEnds) ? kTurns + (kOut - out) / (kOut - front(kEnds)) * (kEnds - kTurns) : kEnds;
            return Vector{half.x(from + (end - from) * part), high, out};
        });
    };
    top(0.2, kOut, light, -0.5);
    half.rod({{{0.6, -0.3, -0.6}, 0.75}, {{0.6, -0.3, kOut}, 0.75}}, pale);
    half.rod({{{0.4, -0.2, kOut + 0.2}, 0.9}, {{kTurns, -0.2, kOut + 0.2}, 0.9}, {{kEnds - 0.4, -0.3, 1.2}, 0.8}}, pale);
    half.rod({{{1.4, 1.2, kOut - 0.7}, 0.5}, {{kTurns - 0.4, 1.2, kOut - 0.7}, 0.5}}, black);
    // The mane
    half.rod({{{1.2, 17, 4.4}, 1}, {{5, 18.8, 5.6}, 1.2}, {{9.4, 20.6, 5.8}, 0.7}}, stone);
    half.rod({{{0.9, 12.6, 4.4}, 1}, {{4, 14.6, 5.6}, 1.3}, {{8.2, 17.6, 6}, 0.6}}, light);
    half.rod({{{0.9, 8.2, 4.4}, 1}, {{3.2, 10.4, 5.4}, 1.3}, {{6, 14, 5.8}, 0.6}}, stone);
    half.rod({{{1.6, 8.6, 5.4}, 0.3}, {{3.6, 10.6, 6.6}, 0.5}, {{5, 12.4, 6.6}, 0.25}}, pale);
    half.rod({{{0.9, 4.4, 4.4}, 0.9}, {{3, 6.4, 5.4}, 1.2}, {{5.8, 10.8, 5.8}, 0.6}}, light);
    half.rod({{{1.6, 2.4, 4.8}, 0.8}, {{4.4, 4, 5.6}, 1.1}, {{7, 7.4, 5.8}, 0.6}}, stone);
    half.rod({{{2.2, 2.4, 6}, 0.3}, {{4.8, 3.9, 6.7}, 0.5}, {{6.4, 6, 6.6}, 0.25}}, pale);
    // The wrinkles of its cheek and of its snout, the lowest ones first
    half.rod({{{8.6, 18.4, 5.6}, 0.6}, {{12, 19.2, 6.4}, 1.1}, {{15.4, 21, 6}, 0.6}}, stone);
    half.rod({{{8.2, 14.6, 5.6}, 0.7}, {{11, 16.6, 6.8}, 1.2}, {{14.6, 16.8, 6.8}, 1.2}, {{17.4, 20.4, 5.8}, 0.7}}, light);
    half.rod({{{9, 11.6, 5.4}, 0.7}, {{12.2, 13.6, 6.6}, 1.2}, {{15.6, 13.4, 6.8}, 1.2}, {{18.6, 16.4, 5.6}, 1}, {{19.4, 20.8, 4.6}, 0.6}}, stone);
    half.rod({{{16.6, 10.2, 5.8}, 0.8}, {{18.6, 12, 5.4}, 1.1}, {{20.6, 16, 4.2}, 0.9}, {{21, 20.6, 3.6}, 0.6}}, light);
    half.rod({{{15.8, 7.4, 5.8}, 0.7}, {{19, 7.8, 5.2}, 1.1}, {{21.6, 5, 3.4}, 0.8}}, stone);
    half.rod({{{16.4, 4.2, 6}, 0.8}, {{19.2, 4, 5.4}, 1.2}, {{22.6, 0.4, 2.2}, 0.9}}, pale);
    // Its eye lies deep and slants down to the door. A pale lid is below it, and the brow over it.
    half.plate(softened({{8.6, 1.6}, {14.6, 1.4}, {17, 9.2}, {11.6, 10}}, 1), {12.8, 5.4}, 2.4, 4.6, 0.4, black);
    half.plate(softened({{9.6, 2.4}, {13.6, 2.2}, {16, 8.2}, {12, 8.8}}, 1), {12.8, 5.4}, 4, 5.4, 0.8, deep, 0.5);
    half.plate(softened({{10.2, 3}, {13.2, 2.8}, {15.2, 7.8}, {12.4, 8.2}}, 1), {12.8, 5.4}, 5, 6.2, 0.8, eye, 0.9);
    half.ball({11.9, 4.6, 6.9}, {0.9, 1, 0.4}, glint);
    half.rod({{{8, 1.6, 5.4}, 0.6}, {{8, 5, 5.8}, 0.8}, {{9.6, 8.2, 6}, 0.6}}, light);
    half.rod({{{9.4, 8.4, 5.8}, 0.5}, {{11.6, 10, 6.6}, 0.8}, {{14.6, 10.2, 6.8}, 0.8}, {{17.6, 10.8, 6}, 0.5}}, pale);
    half.rod({{{8.6, 1.8, 6}, 0.7}, {{12, 1.4, 7.2}, 1.2}, {{15.4, 3, 7.4}, 1.1}, {{17.4, 6.4, 6.4}, 0.7}}, stone);
}

// Below its slab a wide open eye, and two folds under that
template <int kKind, bool kRight>
void add_pillar(Modeller& to) {
    constexpr double kWide = 16, kOut = 6.4;
    const Paint black = wall_paint(kKind, 0), dark = wall_paint(kKind, 1), stone = wall_paint(kKind, 2), light = wall_paint(kKind, 3), pale = wall_paint(kKind, 4, 0.92);
    const Half half(to, kWide, kRight);
    half.block({0.8, 1.6, -1}, {15.2, 24.4, 3.6}, 1.2, dark);
    half.block({0.4, 22.6, -1}, {15.6, 24.6, kOut - 0.6}, 0.7, stone);
    // Scrolls at its outer side
    for (const double y : {10.4, 17.2}) half.rod({{{3, y - 1.6, 3.6}, 0.6}, {{1.9, y, 4}, 0.9}, {{3.4, y + 1.2, 4.2}, 0.8}, {{4.4, y, 4}, 0.4}}, light);
    // The folds, the lower one first
    half.rod({{{1.8, 15.6, 3.2}, 0.7}, {{3.4, 19, 4.4}, 1.5}, {{8, 21, 5.2}, 1.9}, {{12.6, 19, 4.4}, 1.5}, {{14.2, 15.6, 3.2}, 0.7}}, stone);
    half.rod({{{5, 20.2, 6.2}, 0.3}, {{8, 21, 6.9}, 0.55}, {{11, 20.2, 6.2}, 0.3}}, pale);
    half.rod({{{2, 10, 3.2}, 0.7}, {{3.8, 13.8, 4.6}, 1.5}, {{8, 15.6, 5.4}, 2}, {{12.2, 13.8, 4.6}, 1.5}, {{14, 10, 3.2}, 0.7}}, light);
    half.rod({{{4.6, 14.6, 6.3}, 0.3}, {{8, 15.6, 7.2}, 0.6}, {{11.4, 14.6, 6.3}, 0.3}}, pale);
    // Its eye looks up to whoever comes.
    half.ball({8, 7, 2.6}, {6.6, 5.4, 3.4}, stone);
    Modeller up = looking_up(to, {8, 7, 3.4});
    up.ball({0, 0, 0}, {5.4, 4.6, 3.4}, light);
    up.cord(oval({0, 0}, 3.7, 3, up.is_fine() ? 20 : 12), 2.6, 0.5, stone);
    up.plate(oval({0, 0}, 3.2, 2.6, up.is_fine() ? 20 : 12), {0, 0}, 2, 3.5, 0.6, black);
    up.ball({-0.9, -0.9, 3.6}, {0.75, 1.2, 0.4}, pale);
    // The slab
    half.block({0, -0.4, -2}, {16, 2.6, kOut + 0.4}, 0.9, pale);
    half.block({1.9, -0.7, -2}, {14.1, 0.6, kOut - 1.4}, 0.4, light);
}

}  // namespace

Model find_guard_model(GuardLook look, bool right) {
    constexpr int kPrison = 2, kLanmola = 6, kMoldorm = 10;
    constexpr Model kModels[][2] = {{add_pillar<kPrison, false>, add_pillar<kPrison, true>},
                                    {add_pillar<kLanmola, false>, add_pillar<kLanmola, true>},
                                    {add_pillar<kMoldorm, false>, add_pillar<kMoldorm, true>},
                                    {add_head<false>, add_head<true>}};
    return kModels[static_cast<int>(look)][right];
}

}  // namespace beyond
