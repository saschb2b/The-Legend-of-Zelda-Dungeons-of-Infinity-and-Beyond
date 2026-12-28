#include "view/root_fires.h"

#include <algorithm>
#include <cmath>

#include "view/modeller.h"

namespace beyond {

namespace {

constexpr double kWide = 32, kThick = 1.2;  // the drawing of a curtain, and half of a root
// A flame in its bowl is 16 wide and 17 high, a little more when it flickers. With it goes as much of the wall as one shall see beside it: that is an oval with this middle
// over its foot, and half as wide and half as high as this.
constexpr double kOver = 8.5, kBeside = 11.8, kAbove = 13;
constexpr int kBits = 7, kLeast = -48;  // of each of the numbers in one, and the smallest of them

Dot seen(const WallFrame::Place& place) { return {place.x, place.y * Modeller::kViewer.z - place.z * Modeller::kViewer.y}; }
Dot seen(const WallFrame& frame, const WallFrame::Place& place) {
    const Dot corner = seen({frame.left(), frame.top(), 0}), there = seen(place);
    return {there.x - corner.x, there.y - corner.y};
}

}  // namespace

RootFires RootFires::before(const WallFrame& frame, const std::vector<WallFrame::Place>& flames) {
    RootFires near;
    for (const WallFrame::Place& flame : flames) {
        const Dot foot = seen(frame, flame);
        const Fire fire{static_cast<int>(std::lround(foot.x)), static_cast<int>(std::lround(foot.y))};
        const auto fits = [](int number) { return number >= kLeast && number < kLeast + (1 << kBits); };
        if (near.count_ == kMost || !fits(fire.x) || !fits(fire.y)) continue;
        RootFires alone;
        alone.add(fire);
        if (!RootWay(frame, alone, false).is_straight()) near.add(fire);
    }
    return near;
}

int RootFires::number() const {
    int number = 0;
    // The first one is never at the corner that would make this 0: it would be too far away.
    for (int i = count_ - 1; i >= 0; i--) number = (number << 2 * kBits) + ((fires_[i].x - kLeast) << kBits) + fires_[i].y - kLeast;
    return number;
}

RootFires RootFires::of(int number) {
    constexpr int kAll = (1 << kBits) - 1;
    RootFires fires;
    for (; number > 0 && fires.count_ < kMost; number >>= 2 * kBits) fires.add({(number >> kBits & kAll) + kLeast, (number & kAll) + kLeast});
    return fires;
}

RootWay::RootWay(const WallFrame& frame, const RootFires& fires, bool turned) {
    // The wall is flat, so along it and down it one sees even steps.
    const Dot corner = seen(frame, frame.at(0, 0, 0)), end = seen(frame, frame.at(kWide, 0, 0)), foot = seen(frame, frame.at(0, kWide, 0));
    const Dot across{(end.x - corner.x) / kWide / kBeside, (end.y - corner.y) / kWide / kAbove}, below{(foot.x - corner.x) / kWide / kBeside, (foot.y - corner.y) / kWide / kAbove};
    for (int i = 0; i < fires.count(); i++) {
        Air air;
        double widest = 0;
        for (int row = 0; row < kRows; row++) {
            // Where this row goes through the oval, which is a circle in these numbers
            const Dot from{(corner.x - fires[i].x) / kBeside + below.x * row, (corner.y - fires[i].y + kOver) / kAbove + below.y * row};
            const double long_ = across.x * across.x + across.y * across.y, half = from.x * across.x + from.y * across.y, inside = half * half - long_ * (from.x * from.x + from.y * from.y - 1);
            const double most = inside > 0 ? std::sqrt(inside) / long_ : 0, middle = -half / long_;
            air.from[row] = middle - most, air.to[row] = middle + most;
            if (turned) air.from[row] = kWide - middle - most, air.to[row] = kWide - middle + most;
            const bool is_there = most > 0 && air.to[row] > -kThick && air.from[row] < kWide + kThick;
            if (!is_there) air.to[row] = air.from[row];
            if (is_there && most > widest) widest = most, air.middle = (air.from[row] + air.to[row]) / 2;
        }
        if (widest > 0) airs_[count_++] = air;
    }
}

double RootWay::along(double along, double down, double first, double last) const {
    constexpr double kSteep = 1.6, kGives = 0.8, kNarrowest = 7;  // so far aside it goes in a row, so much of that its other side stays behind, and it never gets narrower than this
    for (int i = 0; i < count_; i++) {
        const Air& air = airs_[i];
        const double middle = (first + last) / 2;
        // Away from it, and where it is right behind it to the middle of the curtain
        const bool right = std::fabs(middle - air.middle) < 0.5 ? middle < kWide / 2 : middle > air.middle;
        double push = 0;
        for (int row = std::clamp(static_cast<int>(std::ceil(down)) - 1, 0, kRows - 1); row < kRows; row++) {
            if (air.to[row] <= air.from[row]) continue;
            const double needed = kThick + (right ? air.to[row] - first : last - air.from[row]);
            push = std::max(push, needed - kSteep * std::fabs(row - down));
        }
        if (push <= 0) continue;
        const double wide = last - first, narrow = std::max(wide - kGives * push, std::min(wide, kNarrowest)), near = right ? first + push : last - push;
        along = right ? near + (along - first) * narrow / wide : near - (last - along) * narrow / wide;
        first = right ? near : near - narrow, last = right ? near + narrow : near;
    }
    return along;
}

bool RootWay::is_across(double first, double last) const {
    constexpr double kFar = 5;
    return std::any_of(airs_, airs_ + count_, [&](const Air& air) { return first < air.middle - kFar && last > air.middle + kFar; });
}

}  // namespace beyond
