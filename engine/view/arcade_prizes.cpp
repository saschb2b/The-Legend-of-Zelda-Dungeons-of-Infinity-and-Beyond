#include "view/arcade_prizes.h"

#include <cmath>
#include <initializer_list>

#include "view/arcade_joinery.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

// All of them have the colours of the flat picture of these shelves. What is painted keeps them in the light of the lamps above the counter.
constexpr Matter::Kind kCloth = Matter::kCloth, kWood = Matter::kVarnish, kPainted = Matter::kClay;
Modeller::Paint of(PaintBox::Colour colour, Matter::Kind matter = kCloth, double light = 1) { return painted(colour, matter, light); }

// What is flat leans on the wall behind it. Where its lower end is round it begins so much further down, and stands on the board.
Modeller upright(const Modeller& to, const Vector& at, double sinks = 0) { return to.leaning(at + Vector{0, 0.8, -sinks}, 0.36); }

// Wool on two short legs
void add_cucco(Modeller& to, const Vector& at) {
    const auto white = of(PaintBox::kLinen), beak = of(PaintBox::kFlame, kPainted), comb = of(PaintBox::kGarnet, kPainted);
    for (const double x : {-0.9, 0.9}) {
        to.turned(at.x + x, at.y + 0.7, {{0.34, at.z + 0.1}, {0.34, at.z + 2.6}}, beak);
        Joinery::dome(to, at.x + x, at.y + 1.1, at.z, 0.8, 0.5, beak, 5);
    }
    const Vector body = at + Vector{0, 0, 0.4};
    Joinery::puff(to, body + Vector{2.6, 0, 4}, {1.4, 1.2, 1.8}, white, 6);
    Joinery::puff(to, body + Vector{0, 0, 3}, {3, 2.4, 2.4}, white);
    Joinery::puff(to, body + Vector{-1.6, 0.2, 5.6}, {1.7, 1.6, 1.8}, white);
    for (const double x : {-2.5, -1.6, -0.7}) Joinery::dome(to, body.x + x, body.y - 0.3, body.z + 6.8 - 0.4 * std::fabs(x + 1.6), 0.6, 1.3, comb, 4);
    Joinery::dome(to, body.x - 3.2, body.y + 0.9, body.z + 5.2, 0.7, 0.7, beak, 5);
    Joinery::dome(to, body.x - 1.7, body.y + 1.6, body.z + 5.6, 0.4, 0.6, of(PaintBox::kSoot, kPainted), 5);
}

void add_bear(Modeller& to, const Vector& at) {
    const auto brown = of(PaintBox::kOchre), eye = of(PaintBox::kSoot, kPainted);
    for (const double side : {-1.0, 1.0}) Joinery::puff(to, at + Vector{side * 1.8, 0.8, 1}, {1.2, 1.4, 1}, brown, 6);
    Joinery::puff(to, at + Vector{0, 0, 2.8}, {2.6, 2, 2.6}, brown);
    for (const double side : {-1.0, 1.0}) Joinery::puff(to, at + Vector{side * 1.8, 0, 8}, {0.9, 0.6, 0.9}, brown, 6);
    Joinery::puff(to, at + Vector{0, 0.2, 6.4}, {2.3, 1.9, 2}, brown);
    Joinery::puff(to, at + Vector{0, 1.8, 5.9}, {1, 0.8, 0.7}, of(PaintBox::kPine), 6);
    for (const double side : {-1.0, 1.0}) Joinery::dome(to, at.x + side * 0.95, at.y + 1.8, at.z + 6.9, 0.4, 0.6, eye, 5);
}

void add_bomb(Modeller& to, const Vector& at) {
    Joinery::puff(to, at + Vector{0, 0, 2.9}, {2.9, 2.7, 2.9}, of(PaintBox::kBlueGlass, kPainted), 10);
    Joinery::dome(to, at.x, at.y, at.z + 5.3, 1.1, 1.3, of(PaintBox::kGreyLinen, Matter::kSteel));
    Modeller there = upright(to, at);
    Joinery::tube(there, {{0, -6}, {0.4, -7.6}, {1.6, -8.4}}, 1.3, 0.35, of(PaintBox::kCream));  // out of its cap
    Joinery::dome(there, 1.9, -8.6, 1.2, 0.6, 0.6, of(PaintBox::kTopaz, kPainted), 5);
}

void add_heart(Modeller& to, const Vector& at) {
    const Outline outline = {{0, -0.4}, {-2.4, -2.6}, {-3.6, -4.8}, {-3.2, -6.8}, {-1.7, -7.4}, {0, -6.2}, {1.7, -7.4}, {3.2, -6.8}, {3.6, -4.8}, {2.4, -2.6}};
    upright(to, at, 0.48).plate(outline, {0, -4.4}, 0, 1, 0.7, of(PaintBox::kGarnet, kPainted), 1.2);
}

void add_kite(Modeller& to, const Vector& at) {
    Modeller there = upright(to, at);
    Joinery::tube(there, {{0, -2.4}, {0.9, -1.4}, {-0.4, -0.8}, {0.4, -0.2}}, 0.2, 0.3, of(PaintBox::kLinen));
    const Dot left{-3.6, -5.6}, top{0, -9}, right{3.6, -5.6}, bottom{0, -2}, middle{0, -5.6};
    const struct {
        Dot from, to;
        PaintBox::Colour colour;
        double light;
    } kParts[] = {{top, left, PaintBox::kNeonPink, 0.85}, {right, top, PaintBox::kNeonTeal, 0.75}, {bottom, right, PaintBox::kJade, 0.9}, {left, bottom, PaintBox::kFlame, 1}};
    for (const auto& part : kParts) {
        there.surface(1, 1, of(part.colour, kCloth, part.light), [&](double across, double below) {
            const Dot& at_edge = across > 0.5 ? part.to : part.from;
            return below > 0.5 ? Vector{at_edge.x, at_edge.y, 0.2} : Vector{middle.x, middle.y, 1};
        });
    }
}

void add_mask(Modeller& to, const Vector& at) {
    Modeller there = upright(to, at, 0.67);
    for (const double side : {-1.0, 1.0}) {
        there.surface(3, 1, of(PaintBox::kCreamStone, Matter::kBone), [&](double across, double below) {
            const double out = across * 2 - 1;
            return below < 0.5 ? Vector{side * 3.6, -8.8, 0.8} : Vector{side * 2.6 + out * 0.9, -6, 0.4 + 0.8 * (1 - out * out)};
        });
    }
    const Outline outline = {{0, -0.6}, {-2, -1.4}, {-3.2, -3.6}, {-3.4, -6}, {-2, -7.2}, {0, -6.8}, {2, -7.2}, {3.4, -6}, {3.2, -3.6}, {2, -1.4}};
    there.plate(outline, {0, -4}, 0, 0.8, 0.5, of(PaintBox::kTopaz, kPainted, 0.82), 1);
    for (const double side : {-1.0, 1.0}) Joinery::dome(there, side * 1.5, -4.8, 1.2, 0.75, 0.5, of(PaintBox::kPine, kPainted), 5);
    Joinery::bar(there, {-1.6, -2.8, 1.6, -2}, 1, 1.6, of(PaintBox::kDarkRed, kPainted));
}

void add_sword(Modeller& to, const Vector& at) {
    Modeller there = upright(to, at, 0.16);
    Joinery::bar(there, {-0.6, -2.4, 0.6, 0}, 0, 0.9, of(PaintBox::kScarlet, kPainted));
    there.surface(2, 1, of(PaintBox::kCopper, kPainted), [&](double across, double below) {
        const bool middle = across == 0.5;
        return Vector{across * 2 - 1, below > 0.5 ? -2.6 : middle ? -10 : -8.8, middle ? 1 : 0.2};
    });
    Joinery::bar(there, {-2.4, -3, 2.4, -2.2}, 0, 1.2, of(PaintBox::kRust, kWood));
}

}  // namespace

Prize prize_at(int shelf, int number) {
    constexpr Prize kCucco = Prize::kCucco, kMask = Prize::kMask, kKite = Prize::kKite, kHeart = Prize::kHeart, kBomb = Prize::kBomb, kBear = Prize::kBear, kSword = Prize::kSword;
    constexpr Prize kPrizes[3][10] = {
        {kBomb, kCucco, kHeart, kBear, kMask, kCucco, kBomb, kHeart, kCucco, kMask},
        {kSword, kBear, kCucco, kSword, kKite, kHeart, kSword, kCucco, kBear, kSword},
        {kCucco, kMask, kKite, kHeart, kCucco, kBomb, kMask, kBear, kKite, kCucco},
    };
    return kPrizes[shelf][number];
}

void add_prize(Prize prize, Modeller& to, const Vector& at) {
    switch (prize) {
        case Prize::kCucco: return add_cucco(to, at);
        case Prize::kMask: return add_mask(to, at);
        case Prize::kKite: return add_kite(to, at);
        case Prize::kHeart: return add_heart(to, at);
        case Prize::kBomb: return add_bomb(to, at);
        case Prize::kBear: return add_bear(to, at);
        case Prize::kSword: return add_sword(to, at);
    }
}

}  // namespace beyond
