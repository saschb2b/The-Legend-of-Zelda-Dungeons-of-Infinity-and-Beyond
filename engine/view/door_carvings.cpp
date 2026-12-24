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
    const Paint black = wall_paint(kFortress, 0), dark = wall_paint(kFortress, 1), stone = wall_paint(kFortress, 2), light = wall_paint(kFortress, 3, 0.95), pale = wall_paint(kFortress, 4, 0.8);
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
    // Its level top, as light as those of the walls
    const auto top = [&](double from, double until, const Paint& paint, double high) {
        to.surface(2, 1, paint, [&](double across, double below) {
            const double part = kRight ? 1 - across : across, out = -1 + (until + 1) * below, end = out > front(kEnds) ? kTurns + (kOut - out) / (kOut - front(kEnds)) * (kEnds - kTurns) : kEnds;
            return Vector{half.x(from + (end - from) * part), high, out};
        });
    };
    top(0.2, kOut, light, -0.5);
    half.rod({{{1.4, 1.2, kOut - 0.7}, 0.5}, {{kTurns - 0.4, 1.2, kOut - 0.7}, 0.5}}, black);
    // The mane falls to the door in thick folds, one beside the other, and only thin dark lines are left between them.
    half.rod({{{1.4, 19.6, 4.2}, 1.1}, {{5, 21, 5}, 1.3}, {{9, 22, 5.2}, 0.9}}, stone);
    half.rod({{{0.9, 15.6, 4.2}, 1.1}, {{4.6, 17.8, 5.3}, 1.5}, {{9.4, 20.2, 5.8}, 1.2}, {{13, 21.6, 5.4}, 0.8}}, light);
    half.rod({{{0.9, 11.6, 4.2}, 1.1}, {{4.2, 14, 5.4}, 1.5}, {{8.6, 17.4, 6}, 1.2}, {{12, 19.4, 5.8}, 0.9}}, stone);
    half.rod({{{0.9, 7.8, 4.2}, 1.1}, {{3.6, 10.2, 5.4}, 1.5}, {{7, 14, 5.9}, 1.2}, {{9.4, 16, 5.6}, 0.8}}, light);
    half.rod({{{1.6, 8, 5.6}, 0.3}, {{3.8, 10, 6.9}, 0.6}, {{6, 12.4, 7}, 0.3}}, pale);
    half.rod({{{0.9, 4.2, 4.2}, 1}, {{3.2, 6.2, 5.4}, 1.4}, {{6.4, 10.8, 5.8}, 1}}, stone);
    half.rod({{{1.6, 1.8, 4.6}, 0.8}, {{4.6, 3, 5.5}, 1.3}, {{7.2, 7.4, 5.8}, 0.9}}, light);
    half.rod({{{2.2, 1.9, 5.9}, 0.3}, {{4.8, 2.9, 6.9}, 0.6}, {{6.6, 5.6, 6.8}, 0.3}}, pale);
    // The wrinkles of its cheek and of its snout, the lowest ones first
    half.rod({{{8.4, 14.8, 5.4}, 0.8}, {{11.4, 17, 6.6}, 1.4}, {{14.8, 18.2, 6.6}, 1.4}, {{16.6, 21.6, 5.4}, 0.9}}, stone);
    half.rod({{{8.6, 11.6, 5.4}, 0.8}, {{11.8, 14, 6.7}, 1.4}, {{15.4, 14.6, 6.8}, 1.5}, {{17.8, 18, 5.6}, 1.3}, {{18.8, 21.6, 4.6}, 0.8}}, light);
    half.rod({{{16.8, 11.4, 5.8}, 1}, {{18.8, 13.4, 5.2}, 1.4}, {{20.4, 17, 4.2}, 1.2}, {{20.8, 21, 3.6}, 0.8}}, stone);
    half.rod({{{16.4, 7, 5.8}, 0.8}, {{19, 8.2, 5.2}, 1.3}, {{21.8, 8.6, 3.4}, 0.9}}, stone);
    half.rod({{{16.4, 3.6, 6}, 0.9}, {{19.2, 3.6, 5.4}, 1.3}, {{22.6, 0.4, 2.2}, 0.9}}, pale);
    // Its eye lies deep, slants down to the door, and is as wide open as red. Nothing hangs over it: that is how far one sees it.
    half.plate(softened({{8.8, 1.7}, {14.2, 1.5}, {17.6, 7.8}, {16, 10.4}, {11.8, 10.2}, {8.8, 6.4}}, 1), {12.8, 5.8}, 2.4, 4.8, 0.4, black);
    half.plate(softened({{9.6, 2.2}, {13.6, 2.1}, {16.8, 7.6}, {15.6, 9.7}, {12.2, 9.4}, {9.7, 6}}, 1), {12.8, 5.8}, 4, 5.2, 0.8, deep, 0.4);
    half.plate(softened({{10.4, 2.8}, {13.1, 2.7}, {16, 7.5}, {15, 8.9}, {12.6, 8.6}, {10.4, 5.8}}, 1), {12.9, 5.8}, 4.8, 6, 0.6, eye, 0.7);
    half.ball({12.4, 5, 6.6}, {1, 1.1, 0.4}, glint);
    half.rod({{{7.9, 1.4, 5.2}, 0.6}, {{7.8, 5.2, 5.6}, 0.8}, {{9.6, 9.4, 5.8}, 0.6}}, light);
    half.rod({{{9.4, 9.4, 5.6}, 0.5}, {{11.8, 11.4, 6.3}, 0.9}, {{15.4, 11.6, 6.4}, 0.9}, {{18, 9.6, 5.7}, 0.5}}, pale);
    half.rod({{{8.6, 1.2, 5.6}, 0.5}, {{12, 0.9, 6.4}, 0.7}, {{15.2, 1.6, 6.6}, 0.8}, {{17, 4, 6.2}, 0.7}, {{18, 6.6, 5.6}, 0.4}}, stone);
    // The pale edge of its top
    half.rod({{{0.6, -0.3, -0.6}, 0.75}, {{0.6, -0.3, kOut}, 0.75}}, pale);
    half.rod({{{0.4, -0.2, kOut + 0.2}, 0.9}, {{kTurns, -0.2, kOut + 0.2}, 0.9}, {{kEnds - 0.4, -0.3, 1.2}, 0.8}}, pale);
}

// Something that has lain down in the pillar, coil upon coil: below the slab one large eye, and under that two folds of its body. Each comes from behind the
// one above it on the outer side, sags across the whole pillar, and goes back into it beside the door.
template <int kKind, bool kRight>
void add_pillar(Modeller& to) {
    constexpr double kWide = 16, kOut = 6.4;
    const Paint black = wall_paint(kKind, 0), dark = wall_paint(kKind, 1), stone = wall_paint(kKind, 2), light = wall_paint(kKind, 3), pale = wall_paint(kKind, 4), worn = wall_paint(kKind, 4, 0.9);
    const Half half(to, kWide, kRight);
    const bool fine = to.is_fine();
    half.block({0.8, 1.6, -1}, {15.2, 24.4, 2.2}, 1.2, black);
    half.block({0.3, 23, -1}, {15.7, 24.6, kOut - 0.8}, 0.7, dark);
    // The folds, the lower one first
    for (const double y : {17.4, 10.8}) {
        half.rod({{{5.6, y - 1.8, 2}, 1.4}, {{3.4, y - 0.8, 3.4}, 1.9}, {{2.9, y + 1.4, 3.8}, 1.9}, {{4.8, y + 3.6, 3.9}, 2.1}, {{8.6, y + 4.5, 4}, 2.3}, {{12, y + 3.4, 3.5}, 2.1}, {{14, y + 0.8, 2.2}, 1.6}}, light);
        // They are worn where they stand out furthest.
        half.rod({{{4.4, y + 2.6, 4.3}, 0.8}, {{6.2, y + 3.5, 4.7}, 1.5}, {{8.4, y + 3.9, 4.9}, 1.7}, {{10.6, y + 3.4, 4.6}, 1.5}, {{12.4, y + 2.2, 3.8}, 0.8}}, worn);
        if (fine) half.ball({3.3, y - 0.8, 4.6}, {1.3, 1, 0.9}, worn);
    }
    // The eye looks up to whoever comes, and its light is as large as in something wet.
    constexpr Vector kEye{8.6, 7.4, 2.8};
    half.ball({kEye.x, kEye.y, 1.6}, {7, 5.2, 2}, black);
    Modeller up = looking_up(to, {half.x(kEye.x), kEye.y, kEye.z});
    const double aside = kRight ? -0.5 : 0.5;  // to the door
    Paint wet = black;
    wet.matter = Matter::kGlaze;
    up.ball({0, 0, 0}, {5.8, 4.1, 2.6}, light);
    up.plate(oval({aside, 0}, 3, 2.7, fine ? 20 : 12), {aside, 0}, 1.4, 2.8, 0.6, wet, 0.4);
    up.ball({aside, -0.9, 3}, {1, 1.4, 0.4}, pale);
    // Its lids
    half.rod({{{2.4, 7.6, 2.8}, 0.6}, {{4.4, 10.4, 3.8}, 1}, {{8.6, 11.9, 4.2}, 1.2}, {{12.8, 10.4, 3.8}, 1}, {{14.8, 7.6, 2.8}, 0.6}}, stone);
    half.rod({{{1.8, 8, 2.8}, 0.6}, {{3.4, 4.9, 3.6}, 1}, {{8.6, 2.9, 4.2}, 1.2}, {{13.8, 4.9, 3.6}, 1}, {{15.4, 8, 2.8}, 0.6}}, stone);
    // The slab
    half.block({0, -0.4, -2}, {16, 2.2, kOut + 0.2}, 0.9, pale);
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
