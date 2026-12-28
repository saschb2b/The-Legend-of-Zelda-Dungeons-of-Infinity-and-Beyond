#include "view/storey_fortress.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "view/hall.h"
#include "view/hall_dressing.h"
#include "view/paint_box.h"
#include "view/storey_castle.h"
#include "view/storey_mason.h"
#include "view/wall_mass.h"

namespace beyond {

namespace {

using Run = UpperStorey::Run;
using Mark = UpperStorey::Mark;

constexpr double kPi = 3.14159265358979;
constexpr double kHalf = 8, kPane = 6, kShaft = 5;        // half as wide as a niche, a window and a shaft
constexpr double kFoot = 8, kSprings = 48, kBeam = 68, kCornice = 85;  // as in the castle, but for the points of its niches
constexpr double kDeep = 5;
constexpr double kLean = 0.9, kPaneLeans = 1;             // of the arcs of a point: so many halves beyond the middle each has its own
constexpr double kWindowSprings = 53.6;

// From 0 to 1, always the same for one place
double chance(double place, int which) {
    const double number = std::sin(place * 12.9898 + which * 78.233) * 43758.5453;
    return number - std::floor(number);
}

class FortressWall : public StoreyMason {
public:
    FortressWall(const StoreySite& site, const Run& run, std::vector<Corner>& to) : StoreyMason(site, run, to, {}) {}
    void build(const std::vector<CastleBay>& bays) const;

private:
    static constexpr Blocks kBlocks{34, 15, 0.3, 0.5, 0.4};  // long and smooth
    bool is_plain(const CastleBay& bay) const { return bay.great || (!bay.has_window() && !is_north()); }
    void niche(const CastleBay& bay) const;
    void arch(const CastleBay& bay) const;
    void sill(const CastleBay& bay) const;
    void shaft(double place) const;
    void chain(double place, double out, double low, bool has_ring) const;
    void beam(const std::vector<CastleBay>& bays) const;
    void upper(const std::vector<CastleBay>& bays) const;
};

void FortressWall::niche(const CastleBay& bay) const {
    if (is_plain(bay)) return courses(bay.from, bay.to, kFoot, kBeam, 0, stone(2, 0.92), kBlocks);
    if (bay.has_window()) return;
    const double middle = right_of(bay.middle), left = middle - kHalf, right = middle + kHalf, end = kDeep + 0.5, top = kSprings + 2 * kHalf;
    courses(bay.middle - kHalf, bay.middle + kHalf, kFoot, top, -kDeep, stone(2, 0.60), kBlocks);
    Modeller model = at(0.82);
    for (const bool at_left : {true, false}) {
        const double side = at_left ? left : right;
        model.surface(1, 2, stone(2, 0.72), [&](double across, double below) { return Vector{side, at_left ? -end * (1 - across) : -end * across, top + (kFoot - top) * below}; });
    }
    model.surface(1, 1, stone(2, 1), [&](double across, double below) { return Vector{left + (right - left) * across, -end * (1 - below), kFoot + 1.4 * (1 - below)}; });
}

// Two arcs that meet in a point. A window has its own frame.
void FortressWall::arch(const CastleBay& bay) const {
    if (is_plain(bay)) return;
    const bool window = bay.has_window();
    const double half = window ? kPane : kHalf, springs = window ? kWindowSprings : kSprings, middle = right_of(bay.middle);
    const double west = std::min(right_of(bay.from), right_of(bay.to)), east = std::max(right_of(bay.from), right_of(bay.to));
    const Paint wall = stone(2, 0.90), ring = stone(3, 0.86);
    Modeller model = at(0.82);
    for (const bool at_left : {true, false}) {
        const double left = at_left ? west : middle + half, right = at_left ? middle - half : east;
        model.surface(1, 2, wall, [&](double across, double below) { return Vector{left + (right - left) * across, 0, kBeam + (kFoot - kBeam) * below}; });
    }
    const double beyond = (window ? kPaneLeans : kLean) * half, wide = half + beyond, last = std::acos(beyond / wide);
    // `more` than the arc is wide: a place on it, or on one around it
    const auto place = [&](double across, double more) {
        const double side = across < 0.5 ? -1 : 1, angle = last * (across < 0.5 ? across * 2 : 2 - across * 2);
        return Dot{middle + side * ((wide + more) * std::cos(angle) - beyond), springs + (wide + more) * std::sin(angle)};
    };
    const int pieces = site_.fine ? 14 : 8;
    model.surface(pieces, 1, wall, [&](double across, double below) {
        const Dot at = place(across, 0);
        return Vector{at.x, 0, below < 0.5 ? kBeam : at.y};
    });
    if (window) return;
    constexpr Point kRing[] = {{2.8, 0}, {2.4, 1.1}, {0.8, 1.1}, {0, 0.2}, {0, -1.2}};
    constexpr int kSteps = static_cast<int>(std::size(kRing)) - 1;
    model.mantle(pieces, kSteps, ring, [&](double across, double above) {
        const Point& point = kRing[kSteps - static_cast<int>(std::lround(above * kSteps))];
        const Dot at = place(across, point.high);
        return Vector{at.x, point.out, at.y};
    });
    for (const int side : {-1, 1}) {
        const double inner = middle + side * (half - 0.4), outer = middle + side * (half + 3.0);
        model.block({std::min(inner, outer), -1.2, springs - 3}, {std::max(inner, outer), 1.4, springs}, 0.3, ring);
    }
}

void FortressWall::sill(const CastleBay& bay) const {
    constexpr double kWide = kPane + 2.6, kLow = -0.4, kTall = 2.1, kOut = 3.4;
    const double middle = right_of(bay.middle);
    at(0.9).block({middle - kWide, -1, kLow}, {middle + kWide, kOut, kTall}, 0.3, stone(3, 0.95));
}

// With the light line down its front that the pilasters below have. One over such a pilaster stands on its head, which is as heavy as this foot.
void FortressWall::shaft(double place) const {
    static const Outline kEight{{-1, 0}, {-1, 0.42}, {-0.42, 1}, {0.42, 1}, {1, 0.42}, {1, 0}};
    const bool stands = std::any_of(site_.marks.begin(), site_.marks.end(), [&](const Mark& mark) { return mark.what == Mark::kPillar && mark.side == run_.side && std::fabs(mark.at - place) < 1; });
    const double middle = right_of(place), foot = stands ? 2.4 : 0, wide = stands ? kShaft : kShaft - 0.8, out = wide * 0.9, neck = kBeam - 10;
    const Paint pale = stone(4, 0.78), rock = stone(2, 0.98), light = stone(4, 0.95);
    Modeller model = at(0.9);
    model.pillar(middle, 0, kEight, {{foot, wide + 2.8, out + 1.9}, {foot + 3.4, wide + 2.8, out + 1.9}, {foot + 5.2, wide + 0.5, out + 0.5}, {foot + 5.2, wide, out}}, pale);
    model.pillar(middle, 0, kEight, {{foot + 5, wide, out}, {neck, wide - 0.3, out - 0.3}}, rock);
    model.surface(1, 1, light, [&](double across, double below) { return Vector{middle + (across - 0.5) * 1.3, out + 0.25 - 0.3 * (1 - below), neck + (foot + 5.2 - neck) * below}; });
    model.pillar(middle, 0, kEight, {{neck, wide, out}, {neck + 5.5, wide + 2.4, out + 1.7}, {kBeam, wide + 2.4, out + 1.7}}, pale);
}

// Links of black iron, one across and one along by turns, and a larger ring at the end of some. Nothing hangs from them any more, and each is of another length.
void FortressWall::chain(double place, double out, double low, bool has_ring) const {
    constexpr double kPitch = 4.5, kTall = 3.3, kWide = 1.9, kWire = 0.72, kRing = 3.9;
    const double middle = right_of(place), top = kBeam - 1;
    const Paint iron = painted(PaintBox::kDarkIron, Matter::kIron, 0.72, 1), edge = painted(PaintBox::kDarkIron, Matter::kIron, 0.55, 1);
    Modeller model = at(0.9);
    // Nobody looks at it from behind. From its outer edge over its front to its inner one
    const auto ring = [&](double z, double wide, double tall, double wire, int pieces) {
        model.surface(pieces, site_.fine ? 2 : 1, iron, [&](double across, double below) {
            const double angle = 2 * kPi * across, in = wire * 2 * below;
            return Vector{middle - std::sin(angle) * (wide - in), out + (site_.fine && below > 0.25 && below < 0.75 ? wire * 0.8 : 0), z + std::cos(angle) * (tall - in)};
        });
    };
    int link = 0;
    double z = top - kTall;
    for (; z > low + (has_ring ? 2 * kRing : 0); z -= kPitch, link++) {
        if (link % 2) model.surface(1, 2, edge, [&](double across, double below) { return Vector{middle + (across - 0.5) * 2.2 * kWire, out + 1.2 * std::sin(kPi * below), z + kTall - 2 * kTall * below}; });
        else ring(z, kWide, kTall, kWire, site_.fine ? 8 : 6);
    }
    if (has_ring) ring(z + kTall - kRing, kRing, kRing, 0.95, site_.fine ? 14 : 8);
}

// The lip of the wall below once more: pale and thick, in lobes, and thorns hang from it, a long one and a short one by turns. None hangs before the glass of a window.
void FortressWall::beam(const std::vector<CastleBay>& bays) const {
    constexpr double kLobe = 11, kOverGlass = 11;
    const double from = run_.from, to = run_.to;
    const int lobes = std::max(static_cast<int>(std::lround((to - from) / kLobe)), 1), pieces = site_.fine ? 4 : 1, count = lobes * pieces;
    const bool west = run_.side == WallFrame::kWest;
    const auto lay = [&](const std::vector<Point>& points, double swells, const Paint& paint) {
        const int steps = static_cast<int>(points.size()) - 1;
        at(0.82).mantle(count, steps, paint, [&](double across, double above) {
            const int column = static_cast<int>(std::lround(across * count)), index = west ? count - column : column;
            const Point& point = points[static_cast<size_t>(std::lround(above * steps))];
            const double full = site_.fine ? std::sqrt(std::fabs(std::sin(kPi * std::fmod(static_cast<double>(index) / pieces, 1.0)))) : 0.7;
            const double out = point.out + (point.out > 0 ? swells * full : 0);  // but not where it lies on the wall
            double place = from + (to - from) * index / count;
            if (index == 0) place += run_.begins * out;
            if (index == count) place -= run_.ends * out;
            return Vector{right_of(place), out, point.high};
        });
    };
    lay({{kBeam, 1.4}, {kBeam + 8.4, 1.4}}, 0, stone(2, 0.8));
    const Paint thorn = stone(3, 0.9);
    Modeller model = at(0.82);
    // `leans`: its tip is so far beside its root
    const auto grow = [&](double place, double tall, double half, double leans) {
        constexpr double kRoot = 3.4, kTop = kBeam + 9.5;
        const double middle = right_of(place);
        for (const int side : {-1, 1}) {
            model.surface(1, site_.fine ? 2 : 1, thorn, [&](double across, double below) {
                const double x = side < 0 ? -half * (1 - across) : half * across, sharp = 1 - below, thick = below < 0.75 ? sharp * (1 - 0.35 * below) : 0;
                return Vector{middle + x * thick + leans * below * below, 1.4 + (kRoot - (x != 0 ? 2.2 : 0)) * sharp * (0.4 + 0.6 * sharp) + 0.8 * below, kTop - tall * below};
            });
        }
    };
    // Most are short, a few are long, some have broken off, and beside some a small one grows.
    for (int i = 0; i < lobes; i++) {
        const double place = from + (to - from) * (i + 0.5) / lobes, long_one = chance(place, 1), more = chance(place, 2), beside = chance(place, 5);
        if (is_north() && (place < from + 10 || place > to - 10)) continue;
        const double at_place = place + (beside - 0.5) * 0.45 * kLobe;
        const bool over_glass = std::any_of(bays.begin(), bays.end(), [&](const CastleBay& bay) { return bay.has_window() && std::fabs(bay.middle - at_place) < kPane + 3; });
        const double tall = more < 0.12 ? 3 : std::min(6 + 11 * long_one * long_one, over_glass ? kOverGlass : 17), half = more < 0.12 ? 1.9 : 1.7 + 0.085 * tall;
        grow(at_place, tall, half, (more - 0.5) * 0.28 * tall);
        if (beside > 0.5) grow(at_place - (0.34 + 0.1 * more) * kLobe, 4 + 3 * more, 1.6, -0.6);
    }
    lay({{kBeam + 8, 1.6}, {kBeam + 8.6, 2.4}, {kBeam + 10.6, 3.6}, {kBeam + 14, 3.6}, {kCornice, 2.4}}, 1.9, stone(4, 0.72));
    lay({{kCornice, 2.4}, {kCornice + 0.8, -2}}, 1.9, stone(2, 0.42));
}

// The shafts go on, and between them it is dark. Of a wall that comes out into the room one sees more of that, and before all that stands further back. So it gets dark there
// little by little, or something black would hang down into the room.
void FortressWall::upper(const std::vector<CastleBay>& bays) const {
    constexpr double kBack = -2, kFades = 62, kFurther = 24, kLight = 0.60, kLost = 0.0080;
    static const Outline kEight{{-1, 0}, {-1, 0.42}, {-0.42, 1}, {0.42, 1}, {1, 0.42}, {1, 0}};
    const double top = this->top(), dark = kCornice + kFades;
    const bool comes_out = is_north() && std::any_of(site_.runs.begin(), site_.runs.end(), [&](const Run& run) { return run.side == run_.side && run.at < run_.at - kFurther; });
    Modeller model = comes_out ? StoreyMason(site_, run_, to_, {kLost, 0, 0.05}).at(kLight + kLost * kCornice) : at(0.82);
    std::vector<Modeller::Slice> slices{{kCornice - 1, 4.4, 3.8}, {kCornice + 5, 4.4, 3.8}, {kCornice + 7, 3.2, 2.8}, {top, 3.2, 2.8}};
    if (comes_out) {
        const double west = run_.from + run_.begins * kBack, east = run_.to - run_.ends * kBack;
        model.surface(1, 2, stone(2, 0.86), [&](double across, double below) { return Vector{west + (east - west) * across, kBack, below > 0.75 ? kCornice - 2 : below > 0.25 ? dark : top}; });
        slices.insert(slices.end() - 1, {dark, 3.2, 2.8});
    } else {
        flat(run_.from, run_.to, kCornice - 2, top, kBack, stone(2, 0.74));
    }
    const Paint rock = stone(2, comes_out ? 0.90 : 0.78);
    const auto pier = [&](double place) { model.pillar(right_of(place), kBack, kEight, slices, rock); };
    for (const CastleBay& bay : bays) pier(bay.from);
    if (!bays.empty()) pier(bays.back().to);
}

void FortressWall::build(const std::vector<CastleBay>& bays) const {
    for (const CastleBay& bay : bays) niche(bay);
    for (const CastleBay& bay : bays) arch(bay);
    finish();
    const double first = bays.empty() ? run_.to : bays.front().from, last = bays.empty() ? run_.to : bays.back().to;
    if (first - run_.from > 1) courses(run_.from, first, kFoot, kBeam, 0, stone(2, 0.92), kBlocks);
    if (run_.to - last > 1) courses(last, run_.to, kFoot, kBeam, 0, stone(2, 0.92), kBlocks);
    const std::vector<double> places = ends_of(run_, std::vector<UpperStorey::Bay>(bays.begin(), bays.end()));
    moulding({{0.05, UpperStorey::kBehind + 0.5}, {0.05, 1.4}}, places, stone(3, 0.95));
    moulding({{0, 1.5}, {6.0, 1.5}, {kFoot, 0.4}, {kFoot, -0.6}}, places, stone(2, 1));
    for (const CastleBay& bay : bays) {
        if (bay.has_window()) sill(bay);
    }
    for (const CastleBay& bay : bays) shaft(bay.from);
    if (!bays.empty()) shaft(bays.back().to);
    beam(bays);
    for (const CastleBay& bay : bays) {
        if (!bay.cloth) continue;
        const double which = chance(bay.middle + run_.at, 3), low = 13 + 34 * chance(bay.middle + run_.at, 4);
        chain(bay.middle + (which - 0.5) * 3, is_plain(bay) ? 2.6 : 1.2, std::max(low, bay.above_gate + 1), which > 0.45);
    }
    for (const CastleBay& bay : bays) {
        Modeller hangs = at(0.86);
        if (bay.great) hang_torn_cloth(hangs, right_of(bay.middle), std::min((bay.to - bay.from) / 2 - 9, 25.0), std::max(kFoot + 2, bay.above_gate), kBeam - 2.6, 4.2, site_.fine);
    }
    upper(bays);
}

// One wall after the other
bool raise(const StoreySite& site, int part, std::vector<Corner>& to) {
    const size_t at = static_cast<size_t>(part), count = site.runs.size();
    if (at < count) FortressWall(site, site.runs[at], to).build(lay_castle_bays(site, site.runs[at]));
    return at + 1 < count;
}

void frame(const StoreySite& site, std::vector<Corner>& to) { add_sharp_piers(site.runs, WallMass(site.walls).front(), site.walls.base(), site.kind, site.fine, to); }

constexpr Hall make_hall() {
    Hall hall;
    hall.surround = lay_slabs;
    hall.raise = raise;
    hall.frame = frame;
    hall.windows = RoomWindow::kNarrow;
    hall.carries = 1.23;
    hall.flash = 1;
    hall.back = {0.006f, 0.004f, 0.008f};
    return hall;
}

}  // namespace

const Hall& hall_of_the_fortress() {
    static constexpr Hall kHall = make_hall();
    return kHall;
}

}  // namespace beyond
