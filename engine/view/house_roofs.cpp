// What lies on the walls of a house (houses.h), as the game draws it: a thick rim of wood, smooth outside and with small square teeth on its inner
// side, calm slopes of one colour, and on top of them an arched field in a thin moulding. Where two slopes meet, their edge is worn light.
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <vector>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/houses.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
using Roof = Props::Roof;
constexpr double kPi = 3.14159265358979323846, kEaves = House::kWall;
constexpr double kOver = 0.9;                              // so far the rim reaches over the line of the front
constexpr double kRimWide = 2.8, kRimRound = 6.2;          // half of the rim, and the round corners of its outline
constexpr double kRimAt = kEaves + 1.6;                    // the height of its middle
constexpr double kNorthern = 0.62;                         // that in the north is thinner, for it hides what lies behind it
constexpr double kFieldUp = 0.9;                           // so far the field lies above the upper edges of the slopes
constexpr double kBoardOver = 1.0;                         // so far a board of a roof of boards lies over the next one

double mix(double a, double b, double part) { return a + (b - a) * part; }

struct Covering {
    PaintBox::Colour slope, field, rim, rim_front, moulding;
};
Covering covering_of(House::Cover cover) {
    switch (cover) {
        case House::Cover::kRed: return {Box::kDarkWineRed, Box::kWineRed, Box::kRope, Box::kDarkRope, Box::kDarkRope};
        case House::Cover::kGreen: return {Box::kDarkLeafGreen, Box::kLeafGreen, Box::kRope, Box::kDarkRope, Box::kDarkRope};
        case House::Cover::kGolden: return {Box::kDarkSteelBlue, Box::kDarkSteelBlue, Box::kGold, Box::kDullGold, Box::kDullGold};
        default: return {Box::kDarkSteelBlue, Box::kSteelBlue, Box::kRope, Box::kDarkRope, Box::kDarkRope};
    }
}

// The outline of a roof with round corners, a part of the way inside of it. One walks from its upper left corner down its left side and on around it.
class Around {
public:
    enum Side { kWest, kSouth, kEast, kNorth };
    struct Spot { double x, y, out_x, out_y, size; };
    struct Stretch { double from, to; bool upright, corner; };  // of the way, and whether it goes from north to south

    Around(double left, double back, double right, double front, double round)
        : left_(left), back_(back), right_(right), front_(front), round_(round), sides_{front - back - 2 * round, right - left - 2 * round} {}

    Stretch side(int which) const { return {start(which), start(which) + sides_[which % 2], which % 2 == 0, false}; }
    Stretch corner_after(int which) const { return {side(which).to, side(which).to + corner(), false, true}; }
    Spot at(double way) const {
        if (way < 0) way += 2 * (sides_[0] + sides_[1]) + 4 * corner();
        for (int side = 0;; side = (side + 1) % 4) {
            const double far = sides_[side % 2], out = kPi - side * kPi / 2;  // down its left side the way out is to the west
            const double middle_x = side == kWest || side == kNorth ? left_ + round_ : right_ - round_, middle_y = side == kWest || side == kSouth ? front_ - round_ : back_ + round_;
            const double angle = way < far ? out : out - (way - far) / round_;
            if (way > far + corner()) {
                way -= far + corner();
                continue;
            }
            const double x = std::cos(angle), y = std::sin(angle), back = std::max(far - way, 0.0);
            // Before the corner it goes straight on: south, east, north, west.
            const double ahead_x = side == kSouth ? 1 : side == kNorth ? -1 : 0, ahead_y = side == kWest ? 1 : side == kEast ? -1 : 0;
            return {middle_x + x * round_ - ahead_x * back, middle_y + y * round_ - ahead_y * back, x, y, AllAround::is_on() ? 1 : mix(1, kNorthern, std::max(-y, 0.0))};
        }
    }

private:
    double corner() const { return round_ * kPi / 2; }
    double start(int side) const { return side ? start(side - 1) + sides_[(side - 1) % 2] + corner() : 0; }
    const double left_, back_, right_, front_, round_, sides_[2];
};

class RoofMaker {
public:
    RoofMaker(Modeller& to, const House& house, std::vector<Corner>& shades) : to_(to), house_(house), shades_(shades), covering_(covering_of(house.cover)), whole_(roofs_of(house).front()) {}
    void make();

private:
    double roll(int which) const { return chance(house_.seed, which, 61); }
    static Paint smooth(PaintBox::Colour colour, double light = 1, double foot = 1) { return painted(colour, Matter::kRoof, light, foot, kShingled); }
    static Paint roof(PaintBox::Colour colour, double light = 1, double foot = 1) { return painted(colour, Matter::kRoof, light, foot); }
    // The gold of the frame is old, or it would be the lightest thing of the village.
    Paint wood(PaintBox::Colour colour, double light = 1, double foot = 0.8) const {
        const bool golden = house_.cover == House::Cover::kGolden;
        return painted(colour, golden ? Matter::kGold : Matter::kWood, golden ? light * 0.80 : light, foot);
    }
    Vector on(double x, double y, double over) const;
    // One of the corners after a part of the way up the slopes
    Vector corner(bool right, bool front, double part) const {
        const Roof::Place place = whole_.corner(right, front, part);
        return {place.x, place.y, kEaves + place.z};
    }
    // From one of the upper corners of a side to the other, as somebody sees them who stands before it. Which are hidden behind others come first.
    struct Side { bool from_right, from_front, to_right, to_front; };
    static constexpr Side kSides[] = {{true, false, false, false}, {false, false, false, true}, {true, true, true, false}, {false, true, true, true}};
    static constexpr int kNotInFront = 3;
    // All four of them, from a part of their way up down to another one
    void add_sides(int rows, const Paint& paint, double upper, double lower);
    // A shade from one line to another one, where it ends. It belongs to all that was built before it.
    void add_shade(const Vector& a, const Vector& b, const Vector& ends_a, const Vector& ends_b, double much_a, double much_b);
    void add_gutter();
    void add_slopes();
    void add_field();
    void add_shade_of_moulding(const Modeller::Level& field, double round, bool inside);
    void add_fallen();
    void add_rim();
    void add_wood(const Around& way, std::initializer_list<Around::Stretch> stretches);
    void add_teeth(const Around& way, const Around::Stretch& stretch);
    void add_beams(const Around& way);
    void add_underside(double z);
    void add_boards();
    void add_gables();
    // One of the boards lies on top of the next one to the south: where each begins, and how high.
    int boards() const { return std::max(static_cast<int>(std::lround((whole_.front - whole_.back) / kTile)), 2); }
    double board_at(int number) const { return mix(whole_.back, whole_.front, static_cast<double>(number) / boards()); }
    double board_high(int number) const { return kEaves + whole_.rise(whole_.left + 1, (board_at(number) + board_at(number + 1) + kBoardOver) / 2) + 1.3; }
    void add_grain(int board, double left, double back, double right, double front, double high);
    void add_shade_below_rim();

    Modeller& to_;
    const House& house_;
    std::vector<Corner>& shades_;
    const Covering covering_;
    const Roof whole_;
};

void RoofMaker::add_sides(int rows, const Paint& paint, double upper, double lower) {
    for (const Side& side : kSides) {
        const double wide = side.from_front == side.to_front ? whole_.right - whole_.left : whole_.front - whole_.back;
        to_.surface(to_.is_fine() ? std::max(static_cast<int>(wide / 24), 1) : 1, rows, paint, [&](double across, double below) {
            const double part = mix(upper, lower, below);
            return corner(side.from_right, side.from_front, part) * (1 - across) + corner(side.to_right, side.to_front, part) * across;
        });
    }
}

// Behind the rim, where the rain collects. In the front the rim hides it.
void RoofMaker::add_gutter() {
    constexpr double kWide = 2.6;
    for (int i = 0; i < kNotInFront; i++) {
        const Side& side = kSides[i];
        to_.surface(1, 1, painted(Box::kHollow, Matter::kCloth, 1, 1), [&](double across, double below) {
            const bool right = across < 0.5 ? side.from_right : side.to_right, front = across < 0.5 ? side.from_front : side.to_front;
            return corner(right, front, 0) + Vector{right ? kWide : -kWide, front ? kWide : -kWide, -0.4} * below;
        });
    }
}

void RoofMaker::add_slopes() {
    const bool fine = to_.is_fine();
    add_sides(fine ? 6 : 2, roof(covering_.slope, 1, 0.80), 1, 0);
    // What is worn along their upper edge goes on below the field.
    add_sides(fine ? 4 : 2, smooth(covering_.field, 0.94), 1.5, 0.90);
    // Where two of them meet lies a low batten. Nothing is left of the dark paint on it. Those in the north are hardly to be seen.
    for (const bool front : {false, true}) {
        for (const bool right : {false, true}) {
            std::vector<Modeller::Knot> edge;
            constexpr int kKnots = 5;
            for (int i = 0; i <= kKnots; i++) {
                const double part = static_cast<double>(i) / kKnots, thick = front ? mix(1.2, 1.7, part) : 0.6;
                edge.push_back({corner(right, front, part * 1.04) - Vector{0, 0, thick * 0.72}, thick});
            }
            to_.rod(edge, smooth(covering_.field, 0.96));
        }
    }
}

// A place on the roof, so far above it
Vector RoofMaker::on(double x, double y, double over) const { return {x, y, kEaves + std::max(whole_.rise(x, y), 0.0) + over}; }

void RoofMaker::add_shade(const Vector& a, const Vector& b, const Vector& ends_a, const Vector& ends_b, double much_a, double much_b) {
    const auto put = [&](const Vector& at, double part, double much) {
        shades_.push_back({static_cast<float>(at.x + house_.x), static_cast<float>(at.y + house_.y), static_cast<float>(at.z * House::tall() + house_.z), body_colour(0, part, 255 * much, Matter::kShade), 0, 0});
    };
    put(a, 0, much_a);
    put(b, 0, much_b);
    put(ends_a, 1, much_a);
    put(ends_b, 1, much_b);
}

// The moulding lies on it and throws a small shadow, longer where the sun is behind it. `inside` it falls onto the field, and else onto the slopes.
void RoofMaker::add_shade_of_moulding(const Modeller::Level& field, double round, bool inside) {
    constexpr double kFrom = 0.7, kAcross = 0.866, kDown = 0.500;  // beside its middle, and the way of the shadows in the evening (Lighting::kEvening)
    const double way = inside ? -1 : 1, over = inside ? kFieldUp + 0.1 : 0.1;
    const auto away = [&](double x, double y) { return std::max((x * kAcross + y * kDown) * way, 0.0); };
    const auto far = [&](double x, double y) { return kFrom + (inside ? 1.8 : 2.4) + 1.8 * away(x, y); };
    const auto line = [&](double west, double north, double east, double south, double corner) {
        return rounded(field.left - way * west, field.top - way * north, field.right + way * east, field.bottom + way * south, std::max(corner, 0.4));
    };
    const Outline first = line(kFrom, kFrom, kFrom, kFrom, round + way * kFrom), last = line(far(-1, 0), far(0, -1), far(1, 0), far(0, 1), round + way * 3);
    const auto much = [&](size_t i) {
        const double turn = static_cast<double>(i / 4) * kPi / 2 + static_cast<double>(i % 4) * kPi / 6;  // as `rounded` goes around: from the east over the south
        return 0.22 + 0.28 * away(std::cos(turn), std::sin(turn));
    };
    for (size_t i = 0; i < first.size(); i++) {
        const size_t next = (i + 1) % first.size();
        add_shade(on(first[i].x, first[i].y, over), on(first[next].x, first[next].y, over), on(last[i].x, last[i].y, over), on(last[next].x, last[next].y, over), much(i), much(next));
    }
}

// An arched slab with an edge of its own, in a moulding that is as round at its corners
void RoofMaker::add_field() {
    constexpr double kIn = 1.0, kRound = 3.4, kThick = 1.1;
    const bool fine = to_.is_fine();
    const Vector first = corner(false, false, 1), last = corner(true, true, 1);
    const double left = first.x + kIn, right = last.x - kIn, back = first.y + kIn, front = last.y - kIn;
    if (right - left < 2 * kRound || front - back < 2 * kRound) return;
    add_shade_of_moulding({left, back, right, front, 0}, kRound, false);
    to_.surface(fine ? 10 : 4, fine ? 10 : 5, roof(covering_.field, 1.06, 0.98), [&](double across, double below) {
        // Close to the ends of the grid its rows lie closer together, because there the corners are round.
        const double part = fine ? (below < 0.25 ? below * 0.6 : below > 0.75 ? 1 - (1 - below) * 0.6 : mix(0.15, 0.85, (below - 0.25) * 2)) : below;
        const double y = mix(back, front, part), edge = std::max(kRound - std::min(y - back, front - y), 0.0), in = kRound - std::sqrt(std::max(kRound * kRound - edge * edge, 0.0));
        return on(mix(left + in, right - in, across), y, kFieldUp);
    });
    add_shade_of_moulding({left, back, right, front, 0}, kRound, true);
    to_.cord(rounded(left, back, right, front, kRound), first.z + kFieldUp - 0.1, kThick, wood(covering_.moulding, 1.05, 0.9));
}

// What the wind has blown from the trees beside the house stays behind the rim.
void RoofMaker::add_fallen() {
    constexpr struct { PaintBox::Colour colour; double light; } kFrom[House::kFallenKinds] = {{Box::kLeaf, 0.9}, {Box::kPink, 1}, {Box::kRuby, 0.9}, {Box::kGold, 1}, {Box::kLinen, 0.95},
                                                                                              {Box::kPalePumpkin, 0.88}, {Box::kPumpkin, 0.80}, {Box::kDeepPumpkin, 0.72}, {Box::kEmber, 0.80}};
    for (size_t i = 0; i < house_.fallen.size(); i++) {
        const House::Fallen& one = house_.fallen[i];
        const bool petal = one.kind >= House::kPinkPetal && one.kind <= House::kWhitePetal;
        const double turn = roll(80 + static_cast<int>(i)) * 2 * kPi, half = petal ? 0.75 : 1.15, wide = petal ? 0.6 : 0.5, bent = 0.3 + 0.3 * roll(90 + static_cast<int>(i));
        const auto& [colour, light] = kFrom[one.kind];
        to_.surface(2, 1, painted(colour, Matter::kCloth, light, 1), [&](double across, double below) {
            const double along = (across * 2 - 1) * half, aside = (below * 2 - 1) * wide * (1 - 0.45 * std::fabs(across * 2 - 1));
            return on(one.x + std::cos(turn) * along - std::sin(turn) * aside, one.y + std::sin(turn) * along + std::cos(turn) * aside, 0.35 + bent * std::fabs(across * 2 - 1));
        });
    }
}

// What others hide comes first. In the north the teeth lie before the rim, and everywhere else behind it.
void RoofMaker::add_rim() {
    const bool around = AllAround::is_on();
    const Around way(whole_.left + kRimWide, whole_.back + kRimWide * (around ? 1 : kNorthern), whole_.right - kRimWide, whole_.front - kRimWide, kRimRound - kRimWide);
    if (around) {
        for (const Around::Side side : {Around::kNorth, Around::kWest, Around::kEast, Around::kSouth}) add_teeth(way, way.side(side));
        return add_beams(way);
    }
    add_wood(way, {way.corner_after(Around::kEast), way.side(Around::kNorth), way.corner_after(Around::kNorth)});
    for (const Around::Side side : {Around::kNorth, Around::kWest, Around::kEast}) add_teeth(way, way.side(side));
    add_wood(way, {way.side(Around::kWest), way.side(Around::kEast)});
    add_teeth(way, way.side(Around::kSouth));
    add_wood(way, {way.corner_after(Around::kWest), way.side(Around::kSouth), way.corner_after(Around::kSouth)});
}

// So the rim is cut through: outwards from its middle, and up. All pieces of a row have to be there before the next one lies over them.
void RoofMaker::add_wood(const Around& way, std::initializer_list<Around::Stretch> stretches) {
    static constexpr Dot kInner[] = {{-2.5, -1.8}, {-2.4, 1.4}}, kUpper[] = {{-2.4, 1.4}, {-1.9, 2.25}, {-0.3, 2.75}, {1.3, 2.45}, {2.05, 1.8}};
    static constexpr Dot kOuter[] = {{2.05, 1.8}, {2.65, 1.0}, {2.85, -0.4}, {2.75, -1.9}}, kLower[] = {{2.75, -1.9}, {1.5, -2.7}};
    // Its round corners are pieces of their own. Where they have been let in there is a joint, twice as wide as this.
    constexpr double kJoint = 0.17;
    const bool has_joints = to_.is_fine() && house_.cover != House::Cover::kGolden;
    const auto strip = [&](const auto& dots, PaintBox::Colour colour, double light, double foot) {
        const int last = static_cast<int>(std::size(dots)) - 1;
        const auto add = [&](double from, double to, int columns, const Paint& paint) {
            to_.surface(columns, to_.is_fine() ? last : (last + 1) / 2, paint, [&](double across, double below) {
                const Around::Spot spot = way.at(mix(from, to, across));
                const Dot& dot = dots[static_cast<size_t>(below * last + 0.5)];
                return Vector{spot.x + spot.out_x * dot.x * spot.size, spot.y + spot.out_y * dot.x * spot.size, kRimAt + dot.y * spot.size};
            });
        };
        for (const Around::Stretch& stretch : stretches) {
            Paint paint = wood(colour, light, foot);
            if (stretch.upright) paint.flags |= kGrownUp;
            paint.fibres = Modeller::kAlongFirst;
            const double in = has_joints ? kJoint : 0;
            add(stretch.from + in, stretch.to - in, stretch.corner ? (to_.is_fine() ? 6 : 3) : std::max(static_cast<int>((stretch.to - stretch.from) / 24), 1), paint);
            if (!has_joints || !stretch.corner) continue;
            for (const double joint : {stretch.from, stretch.to}) add(joint - kJoint, joint + kJoint, 1, wood(covering_.rim_front, 0.5 * light, foot));
        }
    };
    strip(kLower, Box::kDark, 0.7, 0.8);
    strip(kInner, covering_.rim_front, 0.8, 0.8);
    strip(kOuter, covering_.rim_front, 0.92, 0.8);
    strip(kUpper, covering_.rim, 1.0, 0.95);
}

// The rim for an eye that stands below it (AllAround): beams that are round all around, with a bent one at each corner and a dark joint wherever two of them meet. A golden one
// is of one piece.
void RoofMaker::add_beams(const Around& way) {
    constexpr double kWide = 2.8, kHigh = 2.7, kSquare = 0.52, kLongest = 46, kJoint = 0.17, kDegree = kPi / 180;
    const bool fine = to_.is_fine(), golden = house_.cover == House::Cover::kGolden;
    // One goes around it from its inner side over its top to its outer one and back below it.
    const auto section = [&](double degrees, double over) {
        const double across = std::cos(degrees * kDegree), up = std::sin(degrees * kDegree);
        return Dot{std::copysign(std::pow(std::fabs(across), kSquare), across) * kWide + across * over, std::copysign(std::pow(std::fabs(up), kSquare), up) * kHigh + up * over};
    };
    const auto put = [&](double from, double to, int columns, double first, double last, int rows, double over, const Paint& paint) {
        to_.surface(columns, rows, paint, [&](double across, double below) {
            const Around::Spot spot = way.at(mix(from, to, across));
            const Dot dot = section(mix(first, last, below), over);
            return Vector{spot.x + spot.out_x * dot.x, spot.y + spot.out_y * dot.x, kRimAt + dot.y};
        });
    };
    struct Strip { double first, last; int rows; PaintBox::Colour colour; double light; };
    const Strip strips[] = {{236, 148, 4, covering_.rim_front, 0.80}, {148, 40, 6, covering_.rim, 1.0}, {40, -40, 5, covering_.rim_front, 0.92}, {-40, -124, 4, Box::kDark, 0.86}};
    int number = 0;
    const auto beam = [&](double from, double to, bool bent, bool upright) {
        const double tone = golden ? 1 : 0.95 + 0.08 * roll(700 + number++);
        for (const Strip& strip : strips) {
            Paint paint = wood(strip.colour, strip.light * tone, 0.95);
            if (upright) paint.flags |= kGrownUp;
            paint.fibres = Modeller::kAlongFirst;
            put(from, to, bent ? (fine ? 10 : 4) : std::max(static_cast<int>((to - from) / 24), 1), strip.first, strip.last, fine ? strip.rows : (strip.rows + 1) / 2, 0, paint);
        }
        if (fine && !golden) put(to - kJoint, to + kJoint, 1, 236, -124, 16, 0.05, wood(covering_.rim_front, 0.46, 0.9));
    };
    for (int side = 0; side < 4; side++) {
        const Around::Stretch straight = way.side(side), bent = way.corner_after(side);
        const int count = std::max(static_cast<int>(std::ceil((straight.to - straight.from) / kLongest)), 1);
        for (int i = 0; i < count; i++) {
            const double own = count > 1 ? 0.16 * (roll(720 + side * 8 + i) - 0.5) : 0, next = count > 1 ? 0.16 * (roll(721 + side * 8 + i) - 0.5) : 0;
            beam(mix(straight.from, straight.to, i ? (i + own) / count : 0), mix(straight.from, straight.to, i + 1 < count ? (i + 1 + next) / count : 1), false, straight.upright);
        }
        beam(bent.from, bent.to, true, false);
    }
}

// Whoever stands below a roof without a rim sees its boards from below.
void RoofMaker::add_underside(double z) {
    constexpr double kBoard = 6;
    const double left = whole_.left + 0.3, right = whole_.right - 0.3, back = whole_.back + 0.3, front = whole_.front;
    const int boards = to_.is_fine() ? std::max(static_cast<int>(std::lround((front - back) / kBoard)), 1) : 1;
    for (int i = 0; i < boards; i++) {
        const double from = mix(back, front, static_cast<double>(i) / boards) + (i ? 0.15 : 0), till = mix(back, front, (i + 1.0) / boards);
        to_.surface(1, 1, wood(Box::kDark, 0.50 + 0.10 * roll(740 + i), 1), [&](double across, double below) { return Vector{mix(left, right, across), mix(till, from, below), z}; });
    }
}

// Small and square, on the inner side of the rim. They lie on the roof.
void RoofMaker::add_teeth(const Around& way, const Around::Stretch& stretch) {
    constexpr double kEach = 8, kHalf = 2.6, kEdge = 0.5, kReach = 2.1, kThick = 1.3, kBefore = 0.6;
    const int count = std::max(static_cast<int>(std::lround((stretch.to - stretch.from) / kEach)), 1);
    Paint paint = wood(covering_.rim, 0.97, 0.9);
    if (stretch.upright) paint.flags |= kGrownUp;
    for (int i = 0; i < count; i++) {
        const Around::Spot spot = way.at(mix(stretch.from, stretch.to, (i + 0.5) / count));
        const double root = -2.2 * spot.size, end = -2.4 * spot.size - kReach, half = (stretch.to - stretch.from) / count / 2;
        // It is dark between them and right before them, so that one can count them from afar.
        to_.surface(1, 1, painted(Box::kHollow, Matter::kCloth, 1, 1), [&](double across, double below) {
            const double along = (across * 2 - 1) * half, out = below < 0.5 ? end - kBefore : root;
            return on(spot.x + spot.out_x * out + spot.out_y * along, spot.y + spot.out_y * out - spot.out_x * along, -0.05);
        });
        to_.surface(3, 2, paint, [&](double across, double below) {
            constexpr double kAlong[] = {-kHalf, -kHalf + kEdge, kHalf - kEdge, kHalf};
            const int column = static_cast<int>(across * 3 + 0.5), row = static_cast<int>(below * 2 + 0.5);
            const double along = kAlong[column], out = row == 0 ? end : row == 1 ? end + kEdge : root;
            const double x = spot.x + spot.out_x * out + spot.out_y * along, y = spot.y + spot.out_y * out - spot.out_x * along;
            return on(x, y, row > 0 && (column == 1 || column == 2) ? kThick : -0.1);
        });
    }
}

// The rim keeps the light from the foot of the slopes: all of it close below its teeth, and less and less further up.
void RoofMaker::add_shade_below_rim() {
    struct Layer { double much, till; };
    for (const Layer& layer : {Layer{0.62, 0.24}, {0.46, 0.46}}) {
        for (const Side& side : kSides) {
            const auto at = [&](bool to, double part) { return corner(to ? side.to_right : side.from_right, to ? side.to_front : side.from_front, part); };
            add_shade(at(false, 0), at(true, 0), at(false, layer.till), at(true, layer.till), layer.much, layer.much);
        }
    }
}

// Few long ones, each from one end to the other, and a thicker one at the lower end. The edge of each is worn light and lies over the next one, on
// which there is a dark line right below it.
void RoofMaker::add_boards() {
    constexpr double kLight = 0.79;
    const int count = boards();
    for (int i = 0; i < count; i++) {
        const bool last = i + 1 == count;
        const double back = board_at(i), front = board_at(i + 1) + kBoardOver, top = board_high(i), left = whole_.left + 0.9 * roll(20 + i), right = whole_.right - 0.9 * roll(40 + i);
        const double light = kLight * (0.94 + 0.06 * roll(60 + i));
        to_.tapered({left, back, right, front, top - (last ? 4.4 : 2.0)}, {left, back, right, front - 0.2, top}, 0.6, wood(Box::kDark, 0.80, 0.9));
        to_.surface(1, 1, wood(Box::kDarkRope, light, 1), [&](double across, double below) { return Vector{mix(left + 0.2, right - 0.2, across), mix(back, front - 0.9, below), top + 0.05}; });
        add_grain(i, left + 0.6, back + 1.2, right - 0.6, front - 1.6, top + 0.1);
        if (i > 0) {
            to_.surface(1, 1, wood(Box::kHollow, 0.9, 1), [&](double across, double below) { return Vector{mix(left + 0.1, right - 0.1, across), back + 0.3 + 1.15 * below, top + 0.12}; });
        }
        to_.rod({{{left + 0.3, front - 0.55, top - 0.1}, 0.62}, {{right - 0.3, front - 0.55, top - 0.1}, 0.62}}, wood(Box::kRope, last ? 0.96 : kLight, 0.9));
    }
    // A dark pole down each side holds them, so two roofs beside each other are two.
    constexpr double kPole = 1.5, kOnBoards = 2.0;
    for (const double x : {whole_.left + kPole, whole_.right - kPole}) {
        const auto end = [&](double y) { return Vector{x, y, kEaves + whole_.rise(x, y) + kOnBoards}; };
        to_.rod({{end(whole_.back), kPole}, {end(whole_.front), kPole}}, wood(Box::kDark, 0.72, 0.9));
    }
}

// It rises to the back. Boards that stand on the walls close what is open below it on the three sides that only an eye behind him sees.
void RoofMaker::add_gables() {
    constexpr double kIn = 2.25, kFoot = kEaves - 0.7, kInto = 0.9, kWide = 5.4;  // just before the wall, whose top has an edge that catches light
    const double left = whole_.left + kIn, right = whole_.right - kIn, north = whole_.back + kIn, south = whole_.front - kIn;
    const auto stand = [&](int which, const Vector& from, const Vector& to, double top) {
        const int pieces = to_.is_fine() ? std::max(static_cast<int>(std::lround(length(to - from) / kWide)), 1) : 1;
        for (int i = 0; i < pieces; i++) {
            Paint paint = wood(Box::kDarkRope, 0.52 + 0.12 * roll(800 + 16 * which + i), 0.9);
            paint.fibres = Modeller::kAlongSecond;
            to_.surface(1, 1, paint, [&](double across, double below) {
                Vector at = from + (to - from) * ((i + across) / pieces);
                at.z = mix(top, kFoot, below);
                return at;
            });
        }
    };
    stand(0, {right, north, 0}, {left, north, 0}, board_high(0) - kInto);
    for (int i = 0; i + 1 < boards(); i++) {
        const double from = std::max(board_at(i), north), to = std::min(board_at(i + 1), south), top = board_high(i) - kInto;
        stand(2 * i + 1, {left, from, 0}, {left, to, 0}, top);
        stand(2 * i + 2, {right, to, 0}, {right, from, 0}, top);
    }
}

// As large as the game draws it: long lines that go around the eyes of the wood like water around stones
void RoofMaker::add_grain(int board, double left, double back, double right, double front, double high) {
    struct Eye { double x, y, half; };
    std::vector<Eye> eyes;
    for (double x = left + 6 + 14 * roll(100 + board); x < right - 5; x += 23 + 10 * roll(120 + board * 16 + static_cast<int>(eyes.size()))) {
        eyes.push_back({x, mix(back, front, 0.34 + 0.32 * roll(300 + board * 16 + static_cast<int>(eyes.size()))), 5.0 + 2.6 * roll(500 + board * 16 + static_cast<int>(eyes.size()))});
    }
    const bool fine = to_.is_fine();
    const Paint dark = wood(Box::kDark, 0.66, 1);
    const int columns = std::max(static_cast<int>((right - left) / (fine ? 4.5 : 10)), 4);
    // So far across the board, from its middle to its edges, before it meets an eye
    for (const double part : {-0.74, -0.30, 0.30, 0.74}) {
        to_.surface(columns, 1, dark, [&](double across, double below) {
            const double x = mix(left, right, across), own = part * 6 + board;
            double y = mix(back, front, 0.5 + 0.5 * part) + 0.28 * std::sin(x * 0.21 + own * 1.7), thick = 0.27 + 0.12 * std::sin(x * 0.13 + own);
            for (const Eye& eye : eyes) {
                const double near = std::exp(-std::pow((x - eye.x) / (eye.half * 0.9), 2.0)), away = y - eye.y, side = part < 0 ? -1 : 1;
                y += near * (side * (0.9 + 0.7 * std::fabs(part)) - 0.25 * away);
                thick += 0.10 * near;
            }
            const double end = std::min({1.0, across * 12, (1 - across) * 12});
            return Vector{x, std::clamp(y, back, front) + (below * 2 - 1) * thick * end, high};
        });
    }
    for (const Eye& eye : eyes) {
        to_.surface(fine ? 6 : 3, 1, dark, [&](double across, double below) {
            const double t = across * 2 - 1;
            return Vector{eye.x + t * eye.half * 0.62, eye.y + (below * 2 - 1) * 0.72 * (1 - t * t), high};
        });
    }
}

void RoofMaker::make() {
    if (AllAround::is_on() && house_.overgrown()) add_underside(kEaves - 0.4);
    if (AllAround::is_on() && whole_.boards) add_gables();
    if (house_.overgrown()) return;  // the leaves of a vine lie over it (hedges.h)
    if (whole_.boards) return add_boards();
    add_gutter();
    add_slopes();
    add_shade_below_rim();
    if (house_.cover == House::Cover::kGolden) {
        add_rim();
        return add_stage(to_, house_, whole_);
    }
    add_field();
    add_fallen();
    add_rim();
}

}  // namespace

std::vector<Props::Roof> roofs_of(const House& house) {
    Roof roof{0, 0, house.wide(), house.deep() + kOver, house.cover == House::Cover::kPlanks};
    if (house.cover == House::Cover::kGolden) roof.slope_aside = 17, roof.slope_front = 21.2;
    return {roof};
}

void add_roof(Modeller& to, const House& house, std::vector<Corner>& shades) { RoofMaker(to, house, shades).make(); }

}  // namespace beyond
