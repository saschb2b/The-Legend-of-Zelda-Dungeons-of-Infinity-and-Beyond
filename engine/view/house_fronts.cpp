// The front of a house (houses.h), as low as the game draws it: cream stone with corners that are cut off, of rubble, of cut blocks or of reed, a
// door between two rough posts, and windows below small woven roofs.
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "view/chance.h"
#include "view/gleams.h"
#include "view/houses.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846, kHigh = House::kWall;
constexpr double kIn = 2.4;                      // so far below the eaves the wall stands back
constexpr double kDoorWide = 16, kDoorHigh = 20.6, kInside = 13;
constexpr double kCorner = 5.4;                  // so much of each corner is cut off

double mix(double a, double b, double part) { return a + (b - a) * part; }

Paint wood(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light, 0.7); }
// The same with its grain from below to above
Paint grown_up(Paint paint) {
    if (paint.matter == Matter::kWood) paint.flags |= kGrownUp;
    return paint;
}

class FrontMaker {
public:
    FrontMaker(Modeller& to, const House& house, std::vector<Corner>& shades)
        : to_(to), house_(house), shades_(shades), wide_(house.wide()), line_(house.deep() - kIn), wall_(to.upright({0, line_, 0})) {}
    void make();

private:
    double roll(int across, int which) const { return chance(house_.seed + across * 7, across, which); }
    bool in_door(double x) const { return house_.door >= 0 && x > house_.door - 1 && x < house_.door + kDoorWide + 1; }
    bool in_window(double x, double high, double around) const;
    // A block that lies in the wall and stands out of it. All of these count from its foot upwards.
    void put(double left, double low, double right, double high, double out, const Paint& paint, double round = 0.4) {
        wall_.block({left, -high, -0.6}, {right, -low, out}, round, high - low > right - left ? grown_up(paint) : paint);
    }
    void add_stone(double left, double low, double right, double high, double out, const Paint& paint);
    void add_shell(const Paint& paint);
    void add_plaster_wall();
    void add_corner(bool right);
    void add_posts();
    void add_courses(double low, double high, double long_by, double tall, bool rubble);
    void add_reed();
    void add_door();
    void add_window(double x);
    void add_awning(double x);
    void add_barred(double x);
    void add_round(double x);
    void add_jar(double x);
    void add_eaves_shade();

    Modeller& to_;
    const House& house_;
    std::vector<Corner>& shades_;
    const double wide_, line_;
    Modeller wall_;
};

bool FrontMaker::in_window(double x, double high, double around) const {
    if (high < 8 || high > 22) return false;
    return std::any_of(house_.windows.begin(), house_.windows.end(), [&](int at) { return std::fabs(x - at) < around; });
}

// Worn round, with nothing behind its face.
void FrontMaker::add_stone(double left, double low, double right, double high, double out, const Paint& paint) {
    const double edge_x = std::min(0.9 / (right - left), 0.4), edge_z = std::min(0.8 / (high - low), 0.4);
    const auto part = [](int at, double edge) { return at == 0 ? 0 : at == 1 ? edge : at == 2 ? 1 - edge : 1; };
    const int pieces = to_.is_fine() ? 3 : 1;
    wall_.surface(pieces, pieces, paint, [&](double across, double below) {
        const int column = static_cast<int>(across * 3 + 0.5), row = static_cast<int>(below * 3 + 0.5);
        const bool inner = (column == 1 || column == 2) && (row == 1 || row == 2);
        const double x = left + (right - left) * part(column, edge_x), z = high - (high - low) * part(row, edge_z);
        return Vector{x, -z, pieces == 1 || inner ? out : 0};
    });
}

// The body of the wall, with the dark behind the door
void FrontMaker::add_shell(const Paint& paint) {
    const double back = line_ - 12;
    if (house_.door < 0) {
        to_.block({kIn, back, 0}, {wide_ - kIn, line_, kHigh}, 0.2, paint);
        return;
    }
    const double left = house_.door, right = left + kDoorWide;
    // The light ends after a few boards of its floor.
    to_.surface(1, 1, painted(Box::kHollow, Matter::kWood, 0.6, 1), [&](double across, double below) { return Vector{left + kDoorWide * across, line_ - kInside, kDoorHigh * (1 - below)}; });
    constexpr int kBoards = 6;
    for (int i = 0; i < kBoards; i++) {
        const double from = line_ - kInside + (kInside + 1.6) * i / kBoards, deep = (kInside + 1.6) / kBoards, light = 0.05 + 0.5 * i * i / ((kBoards - 1.0) * (kBoards - 1.0));
        to_.surface(1, 1, painted(Box::kBrown, Matter::kWood, light, 1), [&](double across, double below) { return Vector{left + kDoorWide * across, from + deep * below, 0.3}; });
    }
    const double in = house_.front == House::Front::kPlaster ? kCorner + 1 : 0;
    to_.block({kIn + in, back, 0}, {left, line_, kHigh}, 0.2, paint);
    to_.block({right, back, 0}, {wide_ - kIn - in, line_, kHigh}, 0.2, paint);
    to_.block({left - 1, back, kDoorHigh}, {right + 1, line_, kHigh}, 0.2, paint);
}

// One of its corners, which is cut off. Its stones lie around it in courses, on one that is wider.
void FrontMaker::add_corner(bool right) {
    const double back = line_ - 12, at = right ? wide_ - kIn : kIn, way = right ? -1 : 1;
    struct Course { double low, high, out, along; PaintBox::Colour colour; double light; };
    constexpr Course kCourses[] = {{0, 1.7, 1.3, 3.4, Box::kRope, 0.96}, {1.6, 3.0, 0.8, 3.4, Box::kDark, 0.9}, {3.0, 9.6, 1.1, 4.4, Box::kRope, 0.95},
                                   {9.6, 15.8, 1.0, 3.0, Box::kRope, 0.95}, {15.8, kHigh, 1.1, 4.0, Box::kRope, 0.95}};
    const bool fine = to_.is_fine();
    for (const Course& course : kCourses) {
        const bool is_foot = course.high < 4;
        const double round = is_foot ? 0.2 : 0.35;
        to_.mantle(4, fine ? 3 : 1, painted(course.colour, Matter::kSand, course.light, 0.95), [&](double across, double above) {
            const bool is_edge = fine && (above < 0.1 || above > 0.9);
            const double part = right ? across : 1 - across, z = above < 0.1 ? course.low : above > 0.9 ? course.high : above < 0.5 ? course.low + round : course.high - round;
            const double out = course.out - (is_edge ? round : 0);
            switch (static_cast<int>(part * 4 + 0.5)) {  // from the front to the side
                case 0: return Vector{at + way * (kCorner + course.along), line_ + (is_foot ? out : 0.4), z};
                case 1: return Vector{at + way * (kCorner + course.along - 0.25), line_ + out, z};
                case 2: return Vector{at + way * (kCorner - 0.41 * out), line_ + out, z};
                case 3: return Vector{at - way * out, line_ - kCorner + 0.41 * out, z};
                default: return Vector{at - way * out, back, z};
            }
        });
    }
}

// Plaster above large blocks. Between them there is hardly a joint, and all have the same colour.
void FrontMaker::add_plaster_wall() {
    const double left = kIn + kCorner + 2.7, right = wide_ - kIn - kCorner - 2.7;
    const auto over = [&](double low, double high, double out, double step, const Paint& paint) {
        const auto one = [&](double from, double to) { if (to > from) put(from, low, to, high, out, paint, step); };
        if (house_.door < 0) return one(left, right);
        one(left, house_.door - 1.0);
        one(house_.door + kDoorWide + 1.0, right);
    };
    double x = left;
    for (int i = 0; x < right - 0.5; i++) {
        double to = x + 8.5 + 5.5 * roll(i, 201);
        if (right - to < 5) to = right;
        if (!in_door(x + 0.5) && in_door(to)) to = house_.door - 1;
        const double high = 11.6 + 2.6 * (roll(i, 202) < 0.45) + 0.8 * roll(i, 203);
        if (!in_door((x + to) / 2) && to - x > 1.5) add_stone(x + 0.10, 2.9, to - 0.10, high, 0.75 + 0.25 * roll(i, 204), painted(Box::kRope, Matter::kSand, 0.92 + 0.08 * roll(i, 205), 0.9));
        x = in_door(to + 0.5) ? house_.door + kDoorWide + 1 : to;
    }
    // Small stones in the plaster where nothing else is
    for (int i = 0; i * 16 + 8 < wide_ - 10; i++) {
        const double at = i * 16 + 9;
        if (at < left + 2 || in_door(at - 8) || in_door(at) || in_door(at + 8) || in_window(at, 16, 12)) continue;
        add_stone(at - 1.4, 17.2, at + 1.4, 20.6, 0.6, painted(Box::kDarkRope, Matter::kSand, 0.95));
    }
    over(1.6, 3.0, 0.8, 0.1, painted(Box::kDark, Matter::kSand, 0.9));
    over(0, 1.7, 1.3, 0.4, painted(Box::kRope, Matter::kSand, 0.96));
    add_corner(false);
    add_corner(true);
}

// Rows of stones, each half a stone further than the one below it
void FrontMaker::add_courses(double low, double high, double long_by, double tall, bool rubble) {
    const int rows = static_cast<int>(std::lround((high - low) / tall));
    for (int row = 0; row < rows; row++) {
        const double from = low + (high - low) * row / rows, to = low + (high - low) * (row + 1) / rows;
        double x = kIn - 0.3;
        for (int i = 0; x < wide_ - kIn - 0.5; i++) {
            const int own = row * 40 + i;
            double right = x + long_by * (0.75 + 0.5 * roll(own, 206)) * (i == 0 && row % 2 ? 0.5 : 1);
            if (wide_ - kIn - right < long_by * 0.4) right = wide_ - kIn + 0.3;
            if (!in_door(x + 0.5) && in_door(right)) right = house_.door - 0.6;
            const double middle = (x + right) / 2;
            const PaintBox::Colour colour = rubble ? (roll(own, 207) < 0.35 ? Box::kRed : Box::kDarkRed) : roll(own, 207) < 0.3 ? Box::kLightStone : Box::kStone;
            const double light = rubble ? 0.78 + 0.3 * roll(own, 208) : 0.66 + 0.2 * roll(own, 208);
            if (!in_door(middle) && right - x > 0.8) add_stone(x + 0.12, from + 0.12, right - 0.12, to - 0.12, 0.5 + 0.6 * roll(own, 209), painted(colour, Matter::kStone, light, 0.85));
            x = in_door(right + 0.7) && !in_door(x) ? house_.door + kDoorWide + 0.6 : right;
        }
    }
}

// Woven reed between golden posts
void FrontMaker::add_reed() {
    const int columns = to_.is_fine() ? static_cast<int>(wide_ / 4) : 4;
    for (int row = 0; row < 5; row++) {
        const double low = 4 + row * 3.8;
        for (int i = 0; i < columns; i++) {
            const double left = kIn + i * (wide_ - 2 * kIn) / columns, right = kIn + (i + 1) * (wide_ - 2 * kIn) / columns;
            if (in_door((left + right) / 2)) continue;
            const bool before = (row + i) % 2;
            add_stone(left - 0.2, low, right + 0.2, low + 3.6, before ? 1.1 : 0.3, painted(before ? Box::kGold : Box::kDullGold, Matter::kWood, before ? 0.86 : 0.72, 0.85));
        }
    }
    // At both corners a bent post of gold in a shoe of iron
    const Paint gold = painted(Box::kGold, Matter::kGold), iron = painted(Box::kIron, Matter::kIron);
    for (const double way : {1.0, -1.0}) {
        const double at = way > 0 ? kIn : wide_ - kIn;
        to_.rod({{{at + way * 0.4, line_ + 1.0, 28}, 1.9}, {{at + way * 2.2, line_ + 1.4, 22}, 2.0}, {{at + way * 4.2, line_ + 1.8, 16}, 2.0}, {{at + way * 4.6, line_ + 2.0, 11}, 1.9}, {{at + way * 2.4, line_ + 2.2, 6}, 1.8}, {{at - way * 0.2, line_ + 2.4, 3}, 1.7}}, gold);
        to_.rod({{{at + way * 0.8, line_ + 2.4, 4.2}, 2.0}, {{at - way * 1.2, line_ + 2.8, 1.8}, 1.9}, {{at + way * 1.6, line_ + 3.2, 0.9}, 1.2}}, iron);
    }
    if (house_.door < 0) return;
    put(kIn, 0, house_.door - 2, 3.6, 1.4, iron);
    put(house_.door + kDoorWide + 2, 0, wide_ - kIn, 3.6, 1.4, iron);
}

void FrontMaker::add_door() {
    if (house_.door < 0) return;
    const double left = house_.door, right = left + kDoorWide, middle = left + kDoorWide / 2;
    const bool golden = house_.front == House::Front::kWoven, cut = house_.front == House::Front::kBlocks;
    const Paint post = golden ? painted(Box::kIron, Matter::kIron) : cut ? painted(Box::kStone, Matter::kStone, 0.9) : wood(Box::kBrown, 0.92);
    const Paint head = golden ? painted(Box::kGold, Matter::kGold) : cut ? painted(Box::kLightStone, Matter::kStone, 0.86) : wood(Box::kBrown);
    for (const double x : {left - 1.4, right + 1.4}) {
        put(x - 1.9, 0, x + 1.9, 2.8, 2.4, painted(cut ? Box::kStone : golden ? Box::kDarkIron : Box::kCream, Matter::kStone, 0.66), 0.6);
        put(x - 1.45, 2.4, x + 1.45, kDoorHigh + 0.4, 1.7, post, 0.6);
    }
    // Its head is bent a little, and has a stone or a carved flower in its middle.
    Outline arch;
    const int steps = to_.is_fine() ? 8 : 4;
    const auto rise = [&](double part) { return 1.9 * std::sin(kPi * part); };
    for (int i = 0; i <= steps; i++) arch.push_back({left - 3.4 + (kDoorWide + 6.8) * i / steps, -(kDoorHigh + 2.6 + rise(static_cast<double>(i) / steps))});
    for (int i = steps; i >= 0; i--) arch.push_back({left - 3.4 + (kDoorWide + 6.8) * i / steps, -(kDoorHigh - 0.6 + rise(static_cast<double>(i) / steps) * 0.6)});
    wall_.plate(arch, {middle, -(kDoorHigh + 1.9)}, -0.4, 2.3, 0.5, head);
    wall_.ball({middle, -(kDoorHigh + 2.6), 2.2}, {1.5, 1.5, 0.8}, golden ? painted(Box::kRed, Matter::kGlass) : head);
    to_.block({left - 0.4, line_ - 1.5, 0}, {right + 0.4, line_ + 1.8, 0.9}, 0.4, cut || golden ? post : wood(Box::kBark));
}

// Somebody has lit a lamp behind an ornament of wood. It has a short shutter on both sides, a light sill, and a small woven roof.
void FrontMaker::add_window(double x) {
    const double low = 7.2, high = 19, half = 4.4;
    const Paint dark = wood(Box::kBark, 0.62), frame = wood(Box::kDark), bar = wood(Box::kDarkRope), ornament = wood(Box::kBark, 0.9);
    put(x - 7.9, 3.0, x + 7.9, high + 1.2, 1.1, dark, 0.4);
    put(x - half, low, x + half, high, 1.25, painted(Box::kDimGlow, Matter::kFire), 0.05);
    add_gleam(shades_, Vector{house_.x + x, house_.y + line_ + 1.3, house_.z + 10.8}, {4.6, 0, 0}, {0, 0, 4.8}, Box::kHoney, 0.32);
    for (const double side : {-1.0, 1.0}) {
        const double middle = x + side * 5.9;
        put(middle - 1.4, low, middle + 1.4, high, 1.6, frame, 0.4);
        put(middle - 0.85, low + 1, middle + 0.85, high - 1, 2.0, bar, 0.3);
    }
    // A ring in a cross, in the middle of what the woven roof leaves free
    const double z = -11.3;
    for (const double side : {-1.0, 1.0}) wall_.rod({{{x - half, z - side * 3.4, 1.6}, 0.34}, {{x + half, z + side * 3.4, 1.6}, 0.34}}, ornament);
    wall_.cord(oval({x, z}, 1.9, 2.5, to_.is_fine() ? 12 : 8), 1.8, 0.4, ornament);
    put(x - 7.0, 6.2, x + 7.0, 7.4, 1.9, painted(Box::kWarmCream, Matter::kSand), 0.3);
    put(x - 7.0, 4.2, x + 7.0, 6.0, 1.4, wood(Box::kDarkRope), 0.3);
    add_awning(x);
}

// Woven of light reed, one strip over the other and below the next one. It ends in a cord.
void FrontMaker::add_awning(double x) {
    constexpr double kWide = 8.8, kAbove = 24.2, kBelow = 18.7, kOut = 2.2;
    const int columns = to_.is_fine() ? 8 : 4;
    constexpr int kRows = 3;
    const auto on = [&](double across, double below, double over) {
        return Vector{x - kWide + 2 * kWide * across, line_ + 0.4 + (kOut - 0.4) * below + over * 0.75, mix(kAbove, kBelow, below) + over * 0.66};
    };
    to_.surface(1, 1, wood(Box::kDark, 0.7), [&](double across, double below) { return on(across, below, -0.5); });
    for (int row = 0; row < kRows; row++) {
        for (int i = 0; i < columns; i++) {
            const bool before = (row + i) % 2;
            to_.surface(to_.is_fine() ? 3 : 1, 2, painted(before ? Box::kWarmCream : Box::kRope, Matter::kSand), [&](double across, double below) {
                const double a = across * 2 - 1, b = below * 2 - 1;
                return on((i + across) / columns, (row + below) / kRows, (before ? 0.55 : 0.2) * (1 - a * a) * (1 - 0.5 * b * b));
            });
        }
    }
    to_.rod({{{x - kWide - 0.2, line_ + kOut, kBelow}, 0.75}, {{x + kWide + 0.2, line_ + kOut, kBelow}, 0.75}}, painted(Box::kWarmCream, Matter::kSand));
}

// Two trunks that somebody has only cut roughly, with a handle of iron on each
void FrontMaker::add_posts() {
    if (house_.door < 0) return;
    for (const bool east : {false, true}) {
        const double x = east ? house_.door + kDoorWide + 4 : house_.door - 4, own = roll(0, 230 + east);
        to_.mantle(to_.is_fine() ? 10 : 5, to_.is_fine() ? 9 : 2, grown_up(wood(Box::kDarkRope, 0.86)), [&](double across, double above) {
            const double angle = kPi * across, thick = 3.0 + 0.5 * (1 - above) * (1 - above) + 0.16 * std::sin(angle * 5 + above * 7 + own * 9) + 0.22 * std::sin(above * 13 + own * 20 + angle);
            const double aside = std::cos(angle), out = std::sin(angle);
            return Vector{x - std::copysign(std::pow(std::fabs(aside), 0.7), aside) * thick, line_ + 0.2 + std::pow(out, 0.7) * (thick + 0.3), above * 31};
        });
        if (!to_.is_fine()) continue;
        const double at = x + (east ? 1.7 : -1.7), out = line_ + 4.0;
        to_.rod({{{at, out - 1, 10.2}, 0.45}, {{at, out + 0.8, 9.8}, 0.5}, {{at, out + 0.9, 6.4}, 0.5}, {{at, out + 0.8, 3.2}, 0.5}, {{at, out - 0.6, 2.8}, 0.45}}, painted(Box::kSoot, Matter::kIron, 1.3));
    }
}

// An opening between blocks, with bars and a light behind them
void FrontMaker::add_barred(double x) {
    const double low = 9.4, high = 20.6, half = 5;
    const Paint pale = painted(Box::kLightStone, Matter::kStone, 0.84), iron = painted(Box::kSoot, Matter::kIron);
    put(x - half, low, x + half, high, 0.15, painted(Box::kDullGold, Matter::kFire, 1), 0.05);
    for (const double at : {-2.4, 0.0, 2.4}) put(x + at - 0.45, low, x + at + 0.45, high, 0.8, iron, 0.3);
    put(x - half - 1.8, high - 0.3, x + half + 1.8, high + 2.2, 1.7, pale, 0.7);
    for (const double at : {-half - 0.8, half + 0.8}) put(x + at - 0.9, low, x + at + 0.9, high, 1.3, pale, 0.5);
    put(x - half - 2, low - 1.9, x + half + 2, low + 0.1, 2.2, pale, 0.7);
}

// The round ones of the jeweller: a thick ring of iron, and a golden bowl behind the glass
void FrontMaker::add_round(double x) {
    const double z = -13.6;
    wall_.plate(oval({x, z}, 7.0, 9.4, 20), {x, z}, -0.4, 1.0, 0.5, painted(Box::kDarkIron, Matter::kIron));
    wall_.cord(oval({x, z}, 5.8, 7.8, 20), 1.3, 1.5, painted(Box::kPaleIron, Matter::kIron));
    wall_.plate(oval({x, z}, 4.4, 6.0, 18), {x, z}, 0.6, 1.25, 0.1, painted(Box::kNight, Matter::kGlass, 0.9));
    wall_.rod({{{x - 2.6, z + 1.2, 1.7}, 0.7}, {{x - 1.6, z + 3.4, 1.8}, 0.9}, {{x, z + 4.1, 1.9}, 1.0}, {{x + 1.6, z + 3.4, 1.8}, 0.9}, {{x + 2.6, z + 1.2, 1.7}, 0.7}}, painted(Box::kGold, Matter::kGold));
}

// Bottles of clay hang there to dry.
void FrontMaker::add_jar(double x) {
    const double y = line_ + 2.2, low = 6.5 + 1.2 * roll(static_cast<int>(x), 210);
    to_.rod({{{x, y, low + 9}, 0.22}, {{x, line_, low + 13}, 0.22}}, wood(Box::kStraw));
    to_.turned(x, y, {{0.9, low}, {1.9, low + 1.6}, {2.1, low + 4}, {1.5, low + 6.4}, {0.8, low + 7.4}, {0.8, low + 8.6}, {1.2, low + 9.2}, {0.6, low + 9.3}},
               painted(roll(static_cast<int>(x), 211) < 0.5 ? Box::kCopper : Box::kTan, Matter::kClay, 0.85));
}

// The rim of the roof keeps the light from the upper end of the wall: a dark line as the game draws it, and hardly any shade below that. It hangs
// before the wall, and begins behind the rim: from the south of a room one sees further below it.
void FrontMaker::add_eaves_shade() {
    constexpr double kBefore = 2.0, kHigher = kBefore * kTowardsZ / kTowardsY, kBelowRim = 21.8, kBehind = 2.4, kAside = 1.2;
    const float left = static_cast<float>(house_.x + kIn - kAside), right = static_cast<float>(house_.x + wide_ - kIn + kAside), y = static_cast<float>(house_.y + line_ + kBefore);
    for (const auto& [much, far] : {std::pair{0.80, 5.0}, {0.20, 12.0}}) {
        const float high = static_cast<float>(house_.z + kBelowRim + kBehind + kHigher), low = static_cast<float>(high - far);
        const uint32_t dark = body_colour(0, 0, 255 * much, Matter::kShade), none = body_colour(0, 1, 255 * much, Matter::kShade);
        shades_.push_back({left, y, high, dark, 0, 0});
        shades_.push_back({right, y, high, dark, 0, 0});
        shades_.push_back({left, y, low, none, 0, 0});
        shades_.push_back({right, y, low, none, 0, 0});
    }
}

void FrontMaker::make() {
    const bool fine = to_.is_fine();
    switch (house_.front) {
        case House::Front::kPlaster:
            add_shell(painted(Box::kWarmCream, Matter::kSand, 1, 1));
            add_plaster_wall();
            break;
        case House::Front::kRubble:
            add_shell(painted(Box::kDarkRed, Matter::kStone, 0.6, 1));
            add_courses(0, kHigh - 1.6, fine ? 6.4 : 12, fine ? 3.1 : 5, true);
            break;
        case House::Front::kBlocks:
            add_shell(painted(Box::kDarkStone, Matter::kStone, 0.6, 1));
            add_courses(0, kHigh - 1, 11, 5.1, false);
            break;
        case House::Front::kWoven:
            add_shell(painted(Box::kDarkGold, Matter::kWood, 0.8, 1));
            add_reed();
            break;
    }
    for (const int x : house_.windows) {
        if (house_.front == House::Front::kBlocks) add_barred(x);
        else if (house_.front == House::Front::kWoven) add_round(x);
        else add_window(x);
    }
    for (const int x : house_.jars) add_jar(x);
    if (house_.front == House::Front::kRubble) put(kIn - 0.5, 22.6, wide_ - kIn + 0.5, 25, 1.2, wood(Box::kDark));
    if (house_.front == House::Front::kPlaster) add_posts();
    else if (house_.front == House::Front::kWoven) add_horns(to_, house_);
    else add_door();
    add_eaves_shade();
}

}  // namespace

void add_front(Modeller& to, const House& house, std::vector<Corner>& shades) { FrontMaker(to, house, shades).make(); }

}  // namespace beyond
