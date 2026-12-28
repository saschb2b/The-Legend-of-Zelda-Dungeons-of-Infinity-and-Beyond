#include "view/house_keepsakes.h"

#include <cmath>

#include "view/chance.h"

namespace beyond {

namespace {

using Paint = HandMade::Paint;
using Box = PaintBox;
constexpr double kPi = HandMade::kPi;

// The threads along the lower end of a cloth: `edge(part)` from its left end to its right one
template <typename Edge>
void add_fringes(const HandMade& by, int count, double length, const Paint& yarn, Edge&& edge) {
    const int threads = by.fine ? count : count / 2;
    for (int i = 0; i < threads; i++) {
        const Vector at = edge((i + 0.5) / threads);
        by.to.rod({{at, 0.26}, {{at.x + 0.5 * (chance(i, 11, 4) - 0.5), at.y + length * (0.8 + 0.4 * chance(i, 11, 5)), at.z * 0.8}, 0.14}}, yarn);
    }
}

}  // namespace

void add_fern(const HandMade& by) {
    constexpr double kHalf = 5.6, kTop = 7, kBottom = 21;
    by.to.rod({{{-3, kTop - 1, 0.8}, 0.18}, {{0, kTop - 3.2, 1.2}, 0.18}, {{3, kTop - 1, 0.8}, 0.18}}, HandMade::cloth(Box::kStraw, 0.8));
    by.nail(0, kTop - 3.1);
    by.piece(-kHalf - 0.3, kTop - 0.3, kHalf + 0.3, kBottom + 0.3, 0.6, HandMade::cloth(Box::kPaper, 0.70));
    by.frame(-kHalf, kTop, kHalf, kBottom, 1.2, HandMade::wood(Box::kUmber, 1.05));
    // It bows a little, and its leaves get shorter to the top.
    const Paint leaf = painted(Box::kMossyStone, Matter::kLeaves, 0.72, 1);
    const auto stalk = [&](double part) { return Dot{-1.2 + 2.6 * part * part, kBottom - 1.6 - 11.0 * part}; };
    by.cord(6, 0.16, leaf, [&](double part) { return Vector{stalk(part).x, stalk(part).y, 0.8}; });
    const int leaves = by.fine ? 9 : 5;
    for (int i = 0; i < leaves; i++) {
        const double part = 0.16 + 0.80 * i / leaves, longest = 3.4 * std::sin(kPi * (0.24 + 0.72 * part));
        const Dot from = stalk(part);
        for (const int side : {-1, 1}) {
            by.to.surface(1, 1, leaf, [&](double across, double below) {
                const double far = side > 0 ? across : 1 - across, wide = 0.95 * (1 - 0.8 * far);
                return Vector{from.x + side * longest * far, from.y - longest * 0.42 * far + wide * (below - 0.5), 0.85};
            });
        }
    }
}

void add_scarves(const HandMade& by) {
    constexpr double kPole = 5.4;
    // One in the colours of the sand, the other one in those of the evening, each with its stripes
    struct Scarf {
        double left, right, low;
        Box::Colour colour, stripe;
        double light;
    };
    constexpr Scarf kScarves[] = {{-8.8, -2.6, 25.5, Box::kOchre, Box::kRust, 0.72}, {-0.6, 4.6, 27.5, Box::kDarkRosy, Box::kTeal, 0.80}};
    for (const Scarf& scarf : kScarves) {
        const auto sides = [&](double below) { return Dot{scarf.left + 0.7 * below, scarf.right - 0.5 * below}; };
        by.hanging(kPole - 0.9, scarf.low, 1.5, 1.9, HandMade::cloth(scarf.colour, scarf.light), sides, 1.3);
        for (const double at : {0.70, 0.80, 0.90}) {
            by.to.surface(by.fine ? 9 : 4, 1, HandMade::cloth(scarf.stripe, scarf.light * 0.95), [&](double across, double below) {
                const double down = at + 0.045 * below, fold = std::fabs(std::sin(kPi * (0.5 + across * 1.5 + 0.06 * std::sin(down * 5 + 1))));
                return Vector{sides(down).x + (sides(down).y - sides(down).x) * across, kPole - 0.9 + (scarf.low - kPole + 0.9) * down, 1.42 + 1.9 * (0.25 + 0.75 * down) * fold};
            });
        }
        add_fringes(by, 9, 1.8, HandMade::cloth(scarf.colour, scarf.light * 0.9), [&](double part) { return Vector{sides(1).x + (sides(1).y - sides(1).x) * part, scarf.low - 0.2, 1.9}; });
    }
    by.to.rod({{{-10.4, kPole + 0.2, 1.8}, 0.72}, {{0, kPole - 0.3, 1.9}, 0.78}, {{7.6, kPole, 1.8}, 0.66}}, HandMade::wood(Box::kUmber, 1.1));
    by.nail(-9.6, kPole + 1);
    by.nail(6.8, kPole + 0.8);
}

void add_staff(const HandMade& by) {
    const Paint olive = HandMade::wood(Box::kBrown, 0.92);
    by.to.rod({{{-2.4, 29.3, 4.4}, 0.72}, {{-1.0, 21, 3.4}, 0.78}, {{-1.3, 14.4, 2.8}, 0.8}, {{0.6, 7.6, 2.2}, 0.86}, {{0.9, 4.2, 2.0}, 1.0}}, olive);
    by.to.rod({{{0.9, 4.4, 2.0}, 0.95}, {{2.2, 2.8, 2.0}, 0.86}, {{3.7, 3.6, 2.1}, 0.72}, {{3.6, 5.0, 2.1}, 0.5}}, olive);
    by.to.ball({-1.2, 14.6, 3.2}, {1.1, 0.9, 0.9}, olive);  // where a branch once was
    by.to.rod({{{-0.6, 9.0, 3.3}, 1.05}, {{0.0, 10.8, 3.3}, 1.05}}, HandMade::cloth(Box::kDarkRed, 0.8));
    // The gourd: two round bellies with a neck, and a cork
    by.cord(5, 0.2, HandMade::cloth(Box::kStraw, 0.85), [](double part) { return Vector{0.9 + 2.9 * part, 8.6 + 4.6 * part * part, 3.2}; });
    const Paint shell = painted(Box::kHoney, Matter::kClay, 0.80, 1);
    by.turned(4.0, 22.2, 3.4, {{0.5, 9.0}, {0.65, 7.8}, {1.7, 6.2}, {1.5, 4.9}, {1.25, 4.4}, {2.5, 2.6}, {2.3, 1.0}, {0, 0}}, shell, 0.85);
    by.to.rod({{{4.0, 13.2, 3.4}, 0.46}, {{4.0, 12.2, 3.4}, 0.4}}, HandMade::wood(Box::kUmber, 1));
}

void add_shawl(const HandMade& by) {
    constexpr double kPeg = 4.8, kLow = 25;
    by.pegs(-4, 4, kPeg, {});
    // It hangs by its middle, so its two ends fall to both sides of that.
    const Paint wool = HandMade::cloth(Box::kDarkRosy, 0.62), border = HandMade::cloth(Box::kWarmCream, 0.62);
    const auto side = [&](int way, double low, double wide) {
        const auto edges = [=](double below) {
            const double inner = way * -0.4 - way * 0.6 * below, outer = way * (1.2 + wide * std::sin(below * kPi * 0.5));
            return way > 0 ? Dot{inner, outer} : Dot{outer, inner};
        };
        by.hanging(kPeg - 0.4, low, 1.5, 2.0, wool, edges, 1.1);
        by.to.surface(by.fine ? 8 : 4, 1, border, [&](double across, double below) {
            const double down = 0.86 + 0.07 * below, fold = std::fabs(std::sin(kPi * (0.5 + across * 1.5 + 0.06 * std::sin(down * 5 + 1))));
            return Vector{edges(down).x + (edges(down).y - edges(down).x) * across, kPeg - 0.4 + (low - kPeg + 0.4) * down, 1.25 + 2.0 * (0.25 + 0.75 * down) * fold};
        });
        add_fringes(by, 10, 2.1, wool, [&](double part) { return Vector{edges(1).x + (edges(1).y - edges(1).x) * part, low - 0.2, 1.8}; });
    };
    side(-1, kLow, 4.4);
    side(1, kLow - 3.5, 3.6);
    by.to.ball({0, kPeg + 0.2, 2.2}, {1.5, 1.1, 1.3}, wool);
    by.peg(0, kPeg);
}

void add_hoop(const HandMade& by) {
    constexpr double kY = 13.5, kWide = 5.2;
    by.to.rod({{{0, kY - kWide, 1.1}, 0.18}, {{0, kY - kWide - 3.4, 1.4}, 0.18}}, HandMade::cloth(Box::kStraw, 0.8));
    by.nail(0, kY - kWide - 3.4);
    by.ring(0, kY, kWide, 0.9, 0, 1.2, HandMade::cloth(Box::kLinen, 0.70));
    const Paint beech = HandMade::wood(Box::kHoney, 0.78);
    by.cord(18, 0.52, beech, [](double part) { return Vector{kWide * std::sin(2 * kPi * part), kY - kWide * std::cos(2 * kPi * part), 1.3}; });
    by.to.ball({0, kY - kWide - 0.5, 1.6}, {0.9, 0.6, 0.6}, HandMade::iron());
    // A flower, two leaves, and the thread where the next one begins
    const Paint rose = HandMade::cloth(Box::kRosy, 0.80), green = HandMade::cloth(Box::kOlive, 0.86);
    for (int i = 0; i < 5; i++) by.to.ball({-0.9 + 1.25 * std::sin(i * 2 * kPi / 5), kY - 1.2 - 1.25 * std::cos(i * 2 * kPi / 5), 1.35}, {0.85, 0.85, 0.3}, rose);
    by.to.ball({-0.9, kY - 1.2, 1.55}, {0.55, 0.55, 0.3}, HandMade::cloth(Box::kOchre, 0.9));
    by.to.rod({{{-0.8, kY + 0.4, 1.3}, 0.2}, {{-0.2, kY + 3.4, 1.25}, 0.2}}, green);
    by.to.ball({0.9, kY + 1.4, 1.35}, {1.1, 0.45, 0.25}, green);
    by.to.ball({-1.6, kY + 2.4, 1.35}, {1.1, 0.45, 0.25}, green);
    by.to.rod({{{2.0, kY + 0.8, 1.3}, 0.14}, {{3.0, kY + 5.4, 2.0}, 0.14}, {{2.6, kY + 8.8, 1.6}, 0.12}}, rose);
}

void add_garden_hat(const HandMade& by) {
    constexpr double kPegs = 4.8, kHat = -4.6, kBasket = 6.2;
    by.pegs(-10.5, 10.5, kPegs, {kHat});
    const Paint straw = HandMade::cloth(Box::kStrawInside, 0.86), ribbon = HandMade::cloth(Box::kRosy, 0.76);
    const double y = kPegs + 5.6;
    by.ring(kHat, y, 6.2, 1.8, 2.7, 2.7, straw, 0.96, [](double angle) { return 0.6 * std::sin(3 * angle + 0.4); });
    by.ring(kHat, y, 2.8, 2.7, 2.6, 3.6, ribbon, 0.96, [](double) { return 0.0; });
    by.ring(kHat, y, 2.6, 3.6, 2.0, 4.7, straw, 0.96, [](double) { return 0.0; });
    by.ring(kHat, y, 2.0, 4.7, 0, 5.1, straw, 0.96, [](double) { return 0.0; });
    // The ends of the ribbon, and two dried flowers in it
    by.to.surface(1, by.fine ? 4 : 2, ribbon, [&](double across, double below) { return Vector{kHat + 2.0 + 1.0 * across + 0.7 * std::sin(below * 5), y + 1.6 + 8.6 * below, 3.4 - 1.6 * below}; });
    by.to.surface(1, by.fine ? 4 : 2, ribbon, [&](double across, double below) { return Vector{kHat + 2.7 + 1.0 * across + 0.5 * std::sin(below * 4 + 1), y + 1.2 + 6.6 * below, 3.2 - 1.2 * below}; });
    by.to.ball({kHat - 2.3, y - 1.2, 3.8}, {0.9, 0.9, 0.7}, HandMade::cloth(Box::kPaleMauve, 0.9));
    by.to.ball({kHat - 2.7, y + 0.4, 3.7}, {0.75, 0.75, 0.6}, HandMade::cloth(Box::kOchre, 0.95));
    // The basket hangs by its handle.
    const Paint reed = HandMade::wood(Box::kReed, 0.92), dark = HandMade::wood(Box::kDarkReed, 0.95);
    const double foot = kPegs + 17.5;
    by.cord(8, 0.42, dark, [&](double part) { return Vector{kBasket - 3.6 * std::cos(kPi * part), foot - 5.2 - 7.0 * std::sin(kPi * part), 2.6}; });
    by.turned(kBasket, foot, 2.9, {{3.9, 5.6}, {4.0, 4.9}, {3.7, 4.6}}, dark, 0.6);
    by.turned(kBasket, foot, 2.9, {{3.7, 4.6}, {3.5, 3.1}}, reed, 0.6);
    by.turned(kBasket, foot, 2.9, {{3.55, 3.1}, {3.2, 1.6}}, dark, 0.6);
    by.turned(kBasket, foot, 2.9, {{3.2, 1.6}, {2.7, 0}, {0, -0.1}}, reed, 0.6);
    by.turned(kBasket, foot, 2.9, {{0, 5.0}, {3.8, 5.6}}, HandMade::wood(Box::kUmber, 0.7), 0.6);
    by.peg(kBasket, kPegs);
}

void add_wreath(const HandMade& by) {
    constexpr double kY = 13.2, kWide = 4.9;
    by.to.rod({{{0, kY - kWide, 1.2}, 0.2}, {{0, kY - kWide - 3.0, 1.4}, 0.2}}, HandMade::cloth(Box::kStraw, 0.8));
    by.nail(0, kY - kWide - 3.0);
    by.cord(16, 0.7, HandMade::wood(Box::kUmber, 1), [](double part) { return Vector{kWide * std::sin(2 * kPi * part), kY - kWide * std::cos(2 * kPi * part), 1.4}; });
    const int leaves = by.fine ? 26 : 12;
    for (int i = 0; i < leaves; i++) {
        const double angle = 2 * kPi * (i + 0.5 * chance(i, 5, 1)) / leaves, far = kWide + 1.5 * (chance(i, 5, 2) - 0.5);
        const bool is_rose = i % 4 == 1;
        const double size = is_rose ? 1.05 : 1.25;
        by.to.ball({far * std::sin(angle), kY - far * std::cos(angle), 2.1 + 0.5 * chance(i, 5, 3)}, {size, is_rose ? size : 0.75, is_rose ? 0.9 : 0.6},
                   is_rose ? HandMade::cloth(i % 8 == 1 ? Box::kRosy : Box::kDarkRosy, 0.84) : painted(i % 3 ? Box::kOlive : Box::kMossyStone, Matter::kLeaves, 0.84, 1));
    }
    // A bow at its foot
    const Paint band = HandMade::cloth(Box::kPaleMauve, 0.74);
    for (const int side : {-1, 1}) {
        by.to.ball({side * 1.5, kY + kWide + 0.5, 2.7}, {1.4, 0.8, 0.6}, band);
        by.to.rod({{{side * 0.4, kY + kWide + 0.7, 2.6}, 0.45}, {{side * 1.5, kY + kWide + 4.6, 1.8}, 0.4}}, band);
    }
    by.to.ball({0, kY + kWide + 0.5, 3.0}, {0.6, 0.65, 0.6}, band);
}

void add_towel(const HandMade& by) {
    constexpr double kRail = 6.2;
    for (const double x : {-6.6, 6.6}) by.to.rod({{{x, kRail, 0}, 0.6}, {{x, kRail, 2.4}, 0.5}}, HandMade::wood(Box::kUmber, 1.1));
    by.to.rod({{{-7.6, kRail, 2.3}, 0.5}, {{7.6, kRail, 2.3}, 0.5}}, HandMade::wood(Box::kSpice, 0.8));
    const auto sides = [](double below) { return Dot{-4.6 + 0.4 * below, 3.4 - 0.2 * below}; };
    // It goes over the rail, so in front of that there is cloth and no wood.
    constexpr double kBefore = 3.1;
    by.to.rod({{{sides(0).x + 0.05, kRail - 0.05, 2.3}, 0.82}, {{sides(0).y - 0.05, kRail - 0.05, 2.3}, 0.82}}, HandMade::cloth(Box::kWarmCream, 0.7));
    by.hanging(kRail - 0.3, 22.5, 1.5, 1.5, HandMade::cloth(Box::kWarmCream, 0.66), sides, kBefore);
    for (const double at : {0.70, 0.82}) {
        by.to.surface(by.fine ? 9 : 4, 1, HandMade::cloth(Box::kRust, 0.78), [&](double across, double below) {
            const double down = at + 0.06 * below, fold = std::fabs(std::sin(kPi * (0.5 + across * 1.5 + 0.06 * std::sin(down * 5 + 1))));
            return Vector{sides(down).x + (sides(down).y - sides(down).x) * across, kRail - 0.3 + (22.5 - kRail + 0.3) * down, kBefore + 0.14 + 1.5 * (0.25 + 0.75 * down) * fold};
        });
    }
}

}  // namespace beyond
