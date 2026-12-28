#include "view/house_trades.h"

#include <algorithm>
#include <utility>

namespace beyond {

namespace {

using Paint = HandMade::Paint;
using Box = PaintBox;
constexpr double kPi = HandMade::kPi;

// A band around the neck on a peg, a bib, and from the hips on it is as wide as who wears it.
void hang_apron(const HandMade& by, const Paint& skin, const Paint& band, double low) {
    constexpr double kPeg = 4.4, kBib = 9.0;
    const auto half = [](double below) { return 2.9 + 2.9 * std::clamp((below - 0.24) / 0.16, 0.0, 1.0); };
    by.to.rod({{{-2.6, kBib + 0.2, 1.6}, 0.3}, {{-0.5, kPeg - 0.3, 2.4}, 0.3}, {{0.5, kPeg - 0.3, 2.4}, 0.3}, {{2.6, kBib + 0.2, 1.6}, 0.3}}, band);
    by.hanging(kBib, low, 2, 1.7, skin, [&](double below) { return Dot{-half(below), half(below)}; });
    by.to.rod({{{-5.6, 14.8, 1.4}, 0.26}, {{-6.8, 18, 1.3}, 0.24}, {{-6.5, 21.5, 1.2}, 0.2}}, band);
    by.to.rod({{{5.6, 14.8, 1.4}, 0.26}, {{6.7, 17.4, 1.3}, 0.24}, {{6.9, 20.2, 1.2}, 0.2}}, band);
    by.peg(0, kPeg);
}

// So many rings of a rope that hang over a peg, none quite over the other
void hang_rings(const HandMade& by, double x, double y, double wide, double tall, double thick, int rings, const Paint& paint) {
    for (int i = 0; i < rings; i++) {
        const double off = i - (rings - 1) / 2.0, out = 1.5 + 0.9 * thick * i;
        by.cord(16, thick, paint, [&](double part) {
            const double angle = 2 * kPi * part;
            return Vector{x + off * 0.5 * thick + (wide + 0.35 * off) * std::sin(angle), y + tall * (1 - std::cos(angle)) * (1 + 0.05 * off), out + 0.4 * std::sin(angle * 2 + i)};
        });
    }
}

}  // namespace

void add_apron(const HandMade& by) {
    by.pegs(-3.4, 3.4, 4.4, {});
    hang_apron(by, HandMade::cloth(Box::kLinen, 0.74), HandMade::cloth(Box::kTan, 0.8), 26.5);
    // Hands wiped on it, and what has run down
    const Paint wet = HandMade::clay(Box::kRust, 0.86), dry = HandMade::clay(Box::kSandStone, 0.80);
    by.to.ball({-2.6, 16.4, 2.0}, {1.5, 1.0, 0.75}, wet);
    by.to.ball({2.9, 18.2, 2.0}, {1.2, 1.5, 0.75}, wet);
    by.to.ball({3.6, 21.6, 2.3}, {0.8, 1.0, 0.6}, dry);
    by.to.ball({-0.6, 21.0, 2.3}, {1.0, 0.7, 0.6}, dry);
    by.to.ball({-3.4, 22.8, 2.4}, {0.6, 0.8, 0.55}, wet);
}

void add_leather_apron(const HandMade& by) {
    by.pegs(-4.5, 4.5, 4.4, {});
    hang_apron(by, HandMade::cloth(Box::kSpice, 0.52), HandMade::cloth(Box::kUmber, 0.9), 28);
    // A pocket for the tongs, sewn on with a pale thread, and small holes with a dark rim
    by.piece(-3.0, 16.2, 3.0, 21.0, 3.0, HandMade::cloth(Box::kSpice, 0.66));
    by.piece(-3.0, 16.2, 3.0, 16.8, 3.1, HandMade::cloth(Box::kHoney, 0.7));
    for (const auto& [x, y] : {std::pair{-3.9, 23.4}, {1.2, 24.6}, {4.1, 19.6}, {-1.4, 13.0}, {2.6, 26.0}}) by.to.ball({x, y, 2.5}, {0.55, 0.5, 0.35}, HandMade::cloth(Box::kSoot, 0.7));
}

void add_bowls(const HandMade& by) {
    constexpr double kBoard = 18, kDeep = 5, kMiddle = kDeep / 2 + 0.2;
    by.shelf(10.5, kBoard, kDeep);
    // Upside down, so that they dry. Each is of another clay.
    const auto bowl = [&](double x, double size, const Paint& paint) { by.turned(x, kBoard, kMiddle, {{0, 2.5 * size}, {0.95 * size, 2.5 * size}, {1.05 * size, 2.1 * size}, {1.9 * size, 1.3 * size}, {2.3 * size, 0}}, paint); };
    bowl(-7.0, 1.15, HandMade::clay(Box::kRust, 0.92));
    bowl(-2.4, 0.95, HandMade::clay(Box::kSandStone, 0.86));
    bowl(1.9, 1.05, HandMade::clay(Box::kRust, 0.80));
    // One lies on the first, and a jug whose handle has not been set on yet
    by.turned(-7.0, kBoard - 2.9, kMiddle, {{0, 1.6}, {0.7, 1.6}, {0.8, 1.3}, {1.6, 0}}, HandMade::clay(Box::kCreamStone, 0.62));
    by.turned(7.0, kBoard, kMiddle, {{1.0, 6.2}, {1.35, 6.0}, {0.95, 4.9}, {1.2, 4.2}, {2.1, 2.5}, {1.9, 1.1}, {1.3, 0}}, HandMade::clay(Box::kSandStone, 0.95));
    by.turned(7.0, kBoard, kMiddle, {{0, 6.15}, {1.05, 6.18}}, HandMade::clay(Box::kSoot, 0.6));
}

void add_rope(const HandMade& by) {
    constexpr double kPegs = 4.8, kRope = -4.8, kHat = 5.4;
    by.pegs(-10.5, 10.5, kPegs, {});
    const Paint rope = HandMade::cloth(Box::kStraw, 0.86);
    hang_rings(by, kRope, kPegs + 0.2, 4.0, 5.9, 0.52, by.fine ? 4 : 2, rope);
    // It is tied together at the top, and its end hangs down.
    by.to.rod({{{kRope - 0.2, kPegs + 0.7, 3.4}, 1.05}, {{kRope + 0.1, kPegs + 3.4, 3.4}, 0.95}}, HandMade::cloth(Box::kTan, 0.86));
    by.cord(6, 0.5, rope, [&](double part) { return Vector{kRope + 3.4 + 0.9 * std::sin(part * 3), kPegs + 9.5 + 11 * part, 2.0}; });
    by.to.ball({kRope + 3.6, kPegs + 20.8, 2.0}, {0.75, 0.9, 0.7}, rope);
    by.peg(kRope, kPegs);
    // The hat hangs by its crown: one looks at it from above. Its brim is rolled up at both sides.
    by.peg(kHat, kPegs);
    const Paint felt = HandMade::cloth(Box::kBrown, 0.92);
    const auto rolled = [](double angle) { return 1.9 * std::sin(angle) * std::sin(angle); };
    by.ring(kHat, kPegs + 5.2, 5.0, 1.6, 2.7, 1.8, felt, 1.12, rolled);
    by.ring(kHat, kPegs + 5.2, 2.75, 1.8, 2.6, 2.6, HandMade::cloth(Box::kWine, 0.8), 1.15, [](double) { return 0.0; });
    by.ring(kHat, kPegs + 5.2, 2.6, 2.6, 2.2, 4.3, felt, 1.15, [](double) { return 0.0; });
    by.ring(kHat, kPegs + 5.2, 2.2, 4.3, 0, 4.0, HandMade::cloth(Box::kBrown, 0.78), 1.15, [](double) { return 0.0; });
    by.to.rod({{{kHat, kPegs + 3.1, 4.4}, 0.3}, {{kHat, kPegs + 7.2, 4.4}, 0.3}}, HandMade::cloth(Box::kUmber, 0.8));
}

void add_tackle(const HandMade& by) {
    constexpr double kPeg = 4.6;
    by.pegs(-4, 4, kPeg, {});
    const Paint hemp = HandMade::cloth(Box::kTan, 0.80);
    hang_rings(by, 0, kPeg + 0.2, 4.9, 6.4, 0.72, by.fine ? 3 : 2, hemp);
    by.to.rod({{{0.2, kPeg + 0.6, 4.0}, 1.3}, {{-0.1, kPeg + 3.4, 4.0}, 1.2}}, HandMade::cloth(Box::kStraw, 0.8));
    by.cord(6, 0.66, hemp, [&](double part) { return Vector{4.6 + 1.2 * std::sin(part * 2.4), kPeg + 8 + 6.5 * part, 2.4}; });
    // The block at its end: two cheeks of wood with a wheel between them, and a hook of iron
    const double x = 5.4, y = kPeg + 17;
    by.to.ball({x, y, 2.5}, {1.9, 2.6, 1.7}, HandMade::wood(Box::kHoney, 0.66));
    by.to.ball({x, y, 3.8}, {0.8, 0.8, 0.6}, HandMade::iron());
    by.to.rod({{{x, y + 2.2, 2.4}, 0.42}, {{x + 0.1, y + 3.6, 2.4}, 0.42}, {{x + 1.3, y + 5.0, 2.4}, 0.42}, {{x + 0.3, y + 6.2, 2.4}, 0.38}, {{x - 0.9, y + 5.4, 2.4}, 0.24}}, HandMade::iron());
    by.peg(0, kPeg);
}

void add_net(const HandMade& by) {
    constexpr double kHalf = 11, kHigh = 5;
    const auto upper = [](double part) { return Vector{-kHalf + 2 * kHalf * part, kHigh + 3.2 * std::sin(kPi * part) + 1.2 * part, 1.6}; };
    // How deep it hangs at each place: in two bags
    const auto place = [&](double part, double below) {
        const Vector from = upper(part);
        const double deep = 9.5 + 6.5 * std::sin(kPi * part) + 2.6 * std::sin(part * 9.4);
        return Vector{from.x * (1 - 0.18 * below), from.y + deep * below, 1.3 + 1.1 * std::sin(below * kPi) + 0.5 * std::sin(part * 13 + below * 4)};
    };
    const Paint yarn = HandMade::cloth(Box::kDarkReed, 0.92);
    // Threads that cross each other, as narrow bands. One of them goes to the right on its way down and the other one to the left.
    const int threads = by.fine ? 13 : 6, steps = by.fine ? 5 : 2;
    for (const int way : {-1, 1}) {
        for (int i = -2; i < threads; i++) {
            by.to.surface(1, steps, yarn, [&](double across, double below) {
                const double begin = (i + 0.5) / threads, part = std::clamp(begin + (way > 0 ? 0.22 * below : 0.22 * (1 - below)) - 0.04, 0.0, 1.0);
                Vector at = place(part, below);
                at.x += (across - 0.5) * (by.fine ? 0.44 : 0.7);
                return at;
            });
        }
    }
    by.cord(12, 0.36, HandMade::cloth(Box::kStraw, 0.85), upper);
    by.cord(12, 0.3, HandMade::cloth(Box::kStraw, 0.75), [&](double part) { return place(part, 1); });
    // Corks on the upper line, and two balls of green glass that hold it up in the water
    for (const double part : {0.14, 0.32, 0.68, 0.86}) {
        const Vector at = upper(part);
        by.to.ball({at.x, at.y, 2.0}, {1.25, 0.95, 0.95}, HandMade::wood(Box::kOchre, 0.86));
    }
    for (const double part : {0.30, 0.74}) {
        const Vector at = place(part, 0.98);
        by.to.ball({at.x, at.y - 0.6, 2.9}, {1.75, 1.75, 1.6}, painted(Box::kTeal, Matter::kGlass, 0.8, 1));
        by.to.rod({{{at.x - 1.75, at.y - 0.6, 2.9}, 0.2}, {{at.x, at.y - 0.4, 4.5}, 0.2}, {{at.x + 1.75, at.y - 0.6, 2.9}, 0.2}}, yarn);
    }
    by.nail(-kHalf, kHigh);
    by.nail(kHalf, kHigh + 1.2);
}

void add_crutch(const HandMade& by) {
    const Paint ash = HandMade::wood(Box::kHoney, 0.72);
    by.to.rod({{{1.6, 28.8, 4.2}, 0.66}, {{0.5, 17.5, 2.7}, 0.72}, {{0.2, 13.6, 2.3}, 0.8}}, ash);
    by.to.rod({{{0.2, 14, 2.3}, 0.6}, {{-1.6, 9.5, 2.0}, 0.52}, {{-1.9, 4.9, 1.7}, 0.5}}, ash);
    by.to.rod({{{0.2, 14, 2.3}, 0.6}, {{1.3, 9.5, 2.0}, 0.52}, {{0.9, 4.7, 1.7}, 0.5}}, ash);
    by.to.rod({{{-1.6, 10.2, 2.0}, 0.5}, {{1.4, 10.0, 2.0}, 0.5}}, HandMade::wood(Box::kBrown, 1));
    // Somebody has wound cloth around it, where it was hard.
    by.to.rod({{{-3.2, 5.0, 1.8}, 0.9}, {{-0.5, 4.1, 1.7}, 1.2}, {{2.3, 4.5, 1.8}, 0.9}}, HandMade::cloth(Box::kRed, 0.72));
    by.to.rod({{{1.55, 27.9, 4.1}, 0.9}, {{1.6, 28.9, 4.2}, 0.9}}, HandMade::iron(0.9));
}

void add_slate(const HandMade& by) {
    constexpr double kLeft = -7.2, kRight = 7.2, kTop = 7.4, kBottom = 18.4;
    by.to.rod({{{-4.5, kTop - 1, 0.8}, 0.2}, {{0, kTop - 3.6, 1.2}, 0.2}, {{4.5, kTop - 1, 0.8}, 0.2}}, HandMade::cloth(Box::kStraw, 0.8));
    by.nail(0, kTop - 3.5);
    by.piece(kLeft - 0.3, kTop - 0.3, kRight + 0.3, kBottom + 0.3, 0.7, painted(Box::kDarkSlate, Matter::kStone, 0.50, 1));
    // What a wet hand has left of the chalk: two pale arcs, and no letter
    const Paint dust = painted(Box::kSlate, Matter::kStone, 0.62, 1);
    for (const auto& [y, wide] : {std::pair{10.4, 5.0}, {14.4, 4.2}}) {
        by.to.surface(by.fine ? 8 : 4, 1, dust, [&, high = y, half = wide](double across, double below) {
            const double part = 2 * across - 1;
            return Vector{part * half + 0.6, high - 1.4 * (1 - part * part) + (0.5 + 1.1 * (1 - part * part)) * below, 0.8};
        });
    }
    by.frame(kLeft, kTop, kRight, kBottom, 1.3, HandMade::wood(Box::kSpice, 0.74));
    // Its chalk lies on the lower edge, and a small sponge hangs on a string.
    by.to.rod({{{2.4, kBottom - 0.2, 2.0}, 0.36}, {{4.6, kBottom - 0.2, 2.0}, 0.36}}, painted(Box::kPaper, Matter::kBone, 1, 1));
    by.to.rod({{{-6.4, kBottom + 0.8, 1.6}, 0.16}, {{-6.2, kBottom + 5, 1.6}, 0.16}}, HandMade::cloth(Box::kStraw, 0.8));
    by.to.ball({-6.2, kBottom + 6, 1.8}, {1.3, 1.1, 1.0}, HandMade::cloth(Box::kOchre, 0.82));
}

void add_pointed_hat(const HandMade& by) {
    constexpr double kPeg = 11.4;
    by.pegs(-6, 6, kPeg, {});
    // The robe: a narrow piece of it in deep folds
    by.hanging(kPeg + 0.4, 28.6, 2.5, 2.1, HandMade::cloth(Box::kMauve, 0.62), [](double below) { return Dot{-1.6 - 3.4 * std::sqrt(below), 1.6 + 3.2 * std::sqrt(below)}; });
    by.hanging(kPeg + 0.4, 19.5, 1.5, 1.4, HandMade::cloth(Box::kPaleMauve, 0.66), [](double below) { return Dot{-1.8 - 1.6 * below, 1.7 + 1.8 * below}; }, 2.6);
    by.peg(0, kPeg);
    // The hat over it. Its point has given up standing.
    const Paint felt = HandMade::cloth(Box::kAmethyst, 0.52);
    by.turned(0, kPeg + 1.2, 3.3, {{3.0, 0.7}, {5.9, 0}, {6.0, -0.25}}, felt, 0.5);
    by.turned(0, kPeg + 1.0, 3.3, {{2.75, 2.0}, {3.0, 0.4}}, HandMade::cloth(Box::kDullGold, 0.8), 0.6);
    by.turned(0, kPeg + 1.0, 3.3, {{1.75, 5.2}, {2.75, 2.0}}, felt, 0.6);
    by.to.rod({{{0, kPeg - 3.6, 3.3}, 1.75}, {{0.6, kPeg - 6.0, 3.3}, 1.2}, {{2.4, kPeg - 7.8, 3.4}, 0.8}, {{4.8, kPeg - 7.4, 3.5}, 0.34}}, felt);
}

void add_maps(const HandMade& by) {
    constexpr double kFoot = 19;
    for (const double x : {-6.4, 6.4}) {
        by.to.block({x - 0.7, 9.5, 0}, {x + 0.7, kFoot + 1.6, 1.3}, 0.35, HandMade::wood(Box::kSpice, 0.62));
        by.to.rod({{{x, kFoot, 0.8}, 0.7}, {{x, kFoot + 0.4, 4.6}, 0.62}, {{x, kFoot - 1.4, 5.6}, 0.5}}, HandMade::wood(Box::kUmber, 1.1));
    }
    // Three of them lie on that, and a fourth on these. Each has its ribbon.
    struct Roll {
        double left, right, y, z, thick;
        Box::Colour paper, ribbon;
        double light;
    };
    constexpr Roll kRolls[] = {{-9.6, 9.0, kFoot - 2.1, 2.0, 1.45, Box::kPaper, Box::kWine, 0.76}, {-8.2, 10.2, kFoot - 1.9, 4.5, 1.25, Box::kCream, Box::kSea, 0.80}, {-10.2, 7.4, kFoot - 4.4, 3.2, 1.35, Box::kPaper, Box::kOlive, 0.86}};
    for (const Roll& roll : kRolls) {
        by.to.rod({{{roll.left, roll.y, roll.z}, roll.thick}, {{roll.right, roll.y + 0.2, roll.z}, roll.thick}}, HandMade::cloth(roll.paper, roll.light));
        const double at = roll.left + 0.62 * (roll.right - roll.left);
        by.to.rod({{{at, roll.y + 0.1, roll.z}, roll.thick + 0.16}, {{at + 1.1, roll.y + 0.1, roll.z}, roll.thick + 0.16}}, HandMade::cloth(roll.ribbon, 0.8));
        // What one sees at their ends: the hollow in the middle
        for (const double end : {roll.left - 0.1, roll.right + 0.1}) by.to.ball({end, roll.y + 0.1, roll.z}, {0.35, roll.thick * 0.5, roll.thick * 0.5}, HandMade::cloth(Box::kUmber, 0.7));
    }
}

void add_horseshoes(const HandMade& by) {
    by.to.block({-10, 5.4, 0}, {10, 8.4, 1.2}, 0.45, HandMade::wood(Box::kUmber, 0.92));
    // They hang on two nails each, the oldest one on one of them only.
    const auto shoe = [&](double x, double y, double size, double turned, const Paint& paint) {
        by.cord(12, 0.86 * size, paint, [&](double part) {
            const double angle = turned + kPi * (0.82 - 1.64 * part), narrow = 1 - 0.16 * std::pow(std::fabs(2 * part - 1), 3);
            return Vector{x + 3.0 * size * narrow * std::sin(angle), y - 3.5 * size * std::cos(angle), 1.9};
        });
        if (!by.fine) return;
        for (const double part : {0.16, 0.30, 0.70, 0.84}) {
            const double angle = turned + kPi * (0.82 - 1.64 * part);
            by.to.ball({x + 3.0 * size * std::sin(angle), y - 3.5 * size * std::cos(angle), 2.7}, {0.3, 0.3, 0.25}, HandMade::iron(0.5));
        }
    };
    shoe(-6.6, 11.8, 1.0, 0, HandMade::iron(1.1));
    shoe(0.1, 12.4, 1.15, 0, painted(Box::kSteel, Matter::kIron, 0.66, 0.9));
    shoe(7.0, 12.6, 0.95, 0.5, painted(Box::kRustyOre, Matter::kIron, 0.72, 0.9));
    for (const double x : {-8.0, -5.2, -1.4, 1.6, 6.1}) by.nail(x, 7.4);
}

// Each hangs from its hook by the handle. So it lies on its side below that, the heavy foot a little lower than the mouth, which it turns out into the room.
void add_mugs(const HandMade& by) {
    by.to.block({-12, 4.2, 0}, {12, 7.0, 1.3}, by.edge(0.45), HandMade::wood(Box::kSpice, 0.62));
    struct Mug {
        double x, high, wide, rises, turns;  // and these two are angles
        Box::Colour colour;
        Matter::Kind matter;
        double light;
    };
    constexpr Mug kMugs[] = {{-9.0, 5.0, 1.75, 0.10, 0.40, Box::kDullSteel, Matter::kIron, 0.74}, {-3.0, 4.5, 1.90, 0.17, 0.50, Box::kRust, Matter::kClay, 0.90}, {3.1, 5.2, 1.70, 0.07, 0.36, Box::kDullSteel, Matter::kIron, 0.70}, {9.0, 4.4, 1.85, 0.14, 0.46, Box::kSandStone, Matter::kClay, 0.86}};
    constexpr double kGrip = 8.2, kOut = 2.75, kHandle = 1.7, kThick = 0.36;  // where the handle lies in the hook, how far it stands off the mug, and half as thick as it is
    for (const Mug& mug : kMugs) {
        const Vector end{mug.x, kGrip - 0.8, 3.7};
        if (by.fine) by.to.rod({{{mug.x, 5.6, 1}, 0.34}, {{mug.x, 6.5, 2.0}, 0.34}, {{mug.x, kGrip + 0.2, 2.2}, 0.32}, {{mug.x, kGrip + 0.65, kOut}, 0.32}}, HandMade::iron());
        else by.to.rod({{{mug.x, 5.6, 1}, 0.36}, {{mug.x, kGrip + 0.4, 2.4}, 0.36}, {end, 0.3}}, HandMade::iron());
        const Vector mouth = Vector{std::cos(mug.rises) * std::cos(mug.turns), -std::sin(mug.rises), std::cos(mug.rises) * std::sin(mug.turns)}, foot = mouth * -1;
        const Vector below = unit(Vector{0, 1, 0} - mouth * mouth.y);  // from its handle through its middle
        Modeller lying = by.to.set(Vector{mug.x, kGrip, kOut} + below * (mug.wide + kHandle - kThick) + foot * (0.5 * mug.high), below, foot, cross(below, foot));
        const HandMade its{lying, by.fine};
        const Paint paint = painted(mug.colour, mug.matter, mug.light, 0.9), inside = painted(mug.colour, mug.matter, mug.light * 0.42, 0.9);
        if (!by.fine) {
            // The same mug from as few faces as it takes: two lights of its side, a dark mouth and its handle
            its.turned(0, 0, 0, {{mug.wide * 0.92, mug.high}, {mug.wide, 0.1}, {0, 0}}, paint, 1);
            its.turned(0, 0, 0, {{0, mug.high - 1.0}, {mug.wide * 0.92, mug.high}}, inside, 1);
            its.cord(4, kThick, paint, [&](double part) { return Vector{-mug.wide * 0.96 - (kHandle - kThick) * std::sin(kPi * part), -mug.high * (0.80 - 0.60 * part), 0}; });
            continue;
        }
        its.turned(0, 0, 0, {{mug.wide * 0.92, mug.high}, {mug.wide * 0.9, mug.high * 0.5}, {mug.wide, 0.2}, {0, 0}}, paint, 1);
        its.turned(0, 0, 0, {{mug.wide * 0.96, mug.high * 0.28 + 0.4}, {mug.wide * 1.04, mug.high * 0.28}}, painted(mug.colour, mug.matter, mug.light * 0.7, 0.9), 1);
        its.turned(0, 0, 0, {{0, mug.high - 1.3}, {mug.wide * 0.76, mug.high - 1.3}, {mug.wide * 0.92, mug.high}}, inside, 1);
        its.cord(6, kThick, paint, [&](double part) { return Vector{-mug.wide * 0.96 - (kHandle - kThick) * std::sin(kPi * part), -mug.high * (0.80 - 0.60 * part), 0}; });
        by.to.rod({{{mug.x, kGrip + 0.65, kOut}, 0.32}, {{mug.x, kGrip + 0.1, 3.5}, 0.30}, {end, 0.24}}, HandMade::iron());
    }
}

void add_rake(const HandMade& by) {
    const Paint ash = HandMade::wood(Box::kHoney, 0.62), grey = HandMade::wood(Box::kGreyWood, 0.9);
    // The scythe hangs with its blade above. That is as old as he is, and as sharp.
    by.to.rod({{{9.4, 28.2, 1.6}, 0.82}, {{4.8, 19, 1.7}, 0.84}, {{-0.4, 9.6, 1.6}, 0.82}, {{-3.0, 4.4, 1.6}, 0.76}}, grey);
    by.to.rod({{{4.4, 18.4, 1.8}, 0.52}, {{2.0, 19.5, 3.4}, 0.58}, {{1.2, 19.5, 3.6}, 0.58}}, grey);
    by.to.surface(by.fine ? 10 : 5, 1, painted(Box::kPaleSteel, Matter::kIron, 0.62, 0.9), [](double across, double below) {
        const double bow = std::sin(kPi * 0.5 * across), wide = 3.0 * (1 - 0.94 * across * across);
        return Vector{-3.4 + 14.6 * across, 2.8 + 5.6 * bow * bow * across + wide * below, 2.4 + 0.6 * below};
    });
    by.to.rod({{{-3.6, 3.2, 2.0}, 0.95}, {{-2.2, 5.4, 2.0}, 0.9}}, HandMade::iron());
    // The rake over it, with one tooth less than it once had
    by.to.rod({{{-9.4, 28.4, 3.4}, 0.78}, {{-4.2, 17, 3.3}, 0.8}, {{-0.2, 8.8, 3.2}, 0.76}}, ash);
    constexpr double kAcross = 0.9, kDown = 0.42;  // the way of its head
    const Vector head{-0.2, 8.6, 3.2};
    const auto along = [&](double far) { return Vector{head.x + far * kAcross, head.y + far * kDown, head.z}; };
    by.to.rod({{along(-7.2), 0.85}, {along(7.2), 0.85}}, ash);
    for (int i = 0; i < 7; i++) {
        if (i == 4) continue;
        const Vector at = along(-6.3 + 2.1 * i);
        by.to.rod({{at, 0.48}, {{at.x + kDown * 3.0, at.y - kAcross * 3.0, at.z + 0.5}, 0.26}}, ash);
    }
    by.nail(-3.0, 14.2);
    by.nail(1.2, 14.6);
}

}  // namespace beyond
