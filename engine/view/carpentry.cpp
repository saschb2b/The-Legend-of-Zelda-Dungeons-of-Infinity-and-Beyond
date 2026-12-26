#include "view/carpentry.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"

namespace beyond {

void add_boarding(Modeller& side, const Boarding& how) {
    constexpr double kThick = 1.6, kRound = 0.4, kGap = 0.16;
    const double left = how.post, right = how.wide - how.post;
    if (right - left > 0.4) {
        const int boards = std::max(static_cast<int>(std::lround((right - left) / how.board)), 1);
        const double broad = (right - left) / boards;
        // Nothing shines through between them.
        Modeller::Paint dark = how.plain;
        dark.light *= 0.35;
        add_sheet(side, {left - 0.3, -how.high, -how.deep - 0.8}, {right + 0.3, -how.high, -how.deep - 0.8}, {left - 0.3, 0, -how.deep - 0.8}, {right + 0.3, 0, -how.deep - 0.8}, dark);
        for (int i = 0; i < boards; i++) {
            Modeller::Paint paint = how.plain;
            if (i % 2) paint.light *= 0.93;
            const double from = left + broad * i;
            side.block({from + (i ? kGap : -0.3), -how.high + 0.3, -how.deep - kThick}, {from + broad + (i + 1 < boards ? -kGap : 0.3), -0.2, -how.deep + (i % 2 ? 0 : 0.08)}, 0.25, paint);
        }
    }
    const auto rail = [&](double low, double top) {
        if (how.rail > 0 && right > left) side.block({left - 0.3, -top, -how.deep - 0.4}, {right + 0.3, -low, -0.12}, kRound, how.frame);
    };
    rail(0, how.rail * 1.2);
    if (how.middle > 0) rail(how.middle - how.rail / 2, how.middle + how.rail / 2);
    rail(how.high - how.rail, how.high);
    if (how.post <= 0) return;
    for (const double x : {0.0, how.wide - how.post}) side.block({x, -how.high, -kThick - how.deep}, {x + how.post, 0, 0}, kRound, how.frame);
}

// Each way is the one to the right, as seen from there. Down is down.
Modeller seen_from(const Modeller& to, Side side, double left, double back, double wide, double deep, double foot) {
    constexpr Vector kDown{0, 0, -1};
    switch (side) {
        case Side::kEast: return to.set({left + wide, back + deep, foot}, {0, -1, 0}, kDown, {1, 0, 0});
        case Side::kBack: return to.set({left + wide, back, foot}, {-1, 0, 0}, kDown, {0, -1, 0});
        case Side::kWest: return to.set({left, back, foot}, {0, 1, 0}, kDown, {-1, 0, 0});
        default: return to.set({left, back + deep, foot}, {1, 0, 0}, kDown, {0, 1, 0});
    }
}

void add_sheet(Modeller& to, const Vector& a, const Vector& b, const Vector& c, const Vector& d, const Modeller::Paint& paint) {
    to.surface(1, 1, paint, [&](double across, double below) { return (a + (b - a) * across) * (1 - below) + (c + (d - c) * across) * below; });
}

void close_with_stones(Modeller& to, const Masonry& where, const StoneTones& tones, int seed) {
    constexpr double kThick = 1.4, kGap = 0.14;
    const double high = where.top - where.foot;
    const int courses = std::max(static_cast<int>(std::lround(high / tones.course)), 1);
    const double tall = high / courses;
    to.block({where.left + kThick * 0.7, where.back + kThick * 0.7, where.foot}, {where.left + where.wide - kThick * 0.7, where.back + where.deep, where.top}, 0.2, tones.joint);
    int number = 0;
    for (const Side side : {Side::kBack, Side::kEast, Side::kWest}) {
        const double broad = side == Side::kBack ? where.wide : where.deep;
        const int stones = std::max(static_cast<int>(std::lround(broad / tones.stone)), 1);
        const double each = broad / stones;
        Modeller there = seen_from(to, side, where.left, where.back, where.wide, where.deep, where.foot);
        for (int course = 0; course < courses; course++) {
            const bool shifted = (course + (side == Side::kBack ? 0 : 1)) % 2 != 0;
            double from = 0;
            for (int i = 0; i <= stones && from < broad - 0.1; i++) {
                const double own = chance(seed, number++, 231), till = std::min(shifted && i == 0 ? each * 0.5 : from + each, broad);
                Modeller::Paint paint = number % 3 ? tones.one : tones.other;
                paint.light *= 0.94 + 0.12 * own;
                there.block({from + (from > 0 ? kGap : 0), -tall * (course + 1) + kGap, -kThick}, {till - (till < broad - 0.1 ? kGap : 0), -tall * course - kGap * 0.5, 0.12 * own}, 0.7, paint);
                from = till;
            }
        }
    }
}

}  // namespace beyond
