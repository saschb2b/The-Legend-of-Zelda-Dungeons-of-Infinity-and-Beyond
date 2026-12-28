#include "view/storey_sewers.h"

#include <algorithm>
#include <cmath>

#include "view/corner_light.h"
#include "view/drain_drawing.h"
#include "view/hall.h"
#include "view/paint_box.h"
#include "view/storey_mason.h"
#include "view/storm_drain.h"
#include "view/wall_mass.h"

namespace beyond {

namespace {

using Run = UpperStorey::Run;
using Mark = UpperStorey::Mark;

constexpr double kPi = 3.14159265358979;
constexpr double kPier = SewerArch::kPier;
constexpr UpperStorey::Rhythm kRhythm{45, 33, 45, 17.5, 17.5, kPier, false, true};
// Out of the wall: the kerb of the channel, the arches, and what one sees in them
constexpr double kKerbOut = 2.95, kKerbIn = SewerChannel::kFront, kFace = SewerArch::kFace, kBack = SewerChannel::kBack;
// Over the crown of the wall below: the kerb, where the arches begin and how much they rise, the ring of stones around them, the course over that, and the vault
constexpr double kKerb = 3.2, kSprings = SewerArch::kSprings, kRise = SewerArch::kRise, kRing = SewerArch::kRing, kCourse = 49, kVault = kCourse + 4;
constexpr double kSill = SewerArch::kSill, kBarsOut = kFace + 1 - SewerBars::kBehind;
constexpr double kMouth = 27, kWide = 9, kStands = 3;  // the middle of a pipe's mouth, half as wide as it is, and how far it comes out of its arch
constexpr StoreyMason::Dusk kDusk{0.0052, 0.036, 0.05};

// Round, along a line of its own: `place(along, x, y)` says where that is, with x and y across it.
template <typename Place>
class Tube {
public:
    using Paint = Modeller::Paint;
    Tube(const Modeller& model, int sides, Place place) : model_(model), sides_(sides), place_(place) {}
    void around(double from, double to, double wide, const Paint& paint) const {
        model_.shell(sides_, 1, paint, [&](double a, double b) { return at(b < 0.5 ? from : to, a, wide); });
    }
    void inside(double from, double to, double wide, const Paint& paint) const {
        model_.shell(sides_, 1, paint, [&](double a, double b) { return at(b < 0.5 ? to : from, a, wide); });
    }
    void end(double along, double inner, double outer, const Paint& paint) const {
        model_.shell(sides_, 1, paint, [&](double a, double b) { return at(along, a, b < 0.5 ? outer : inner); });
    }

private:
    Vector at(double along, double part, double wide) const { return place_(along, wide * std::cos(2 * kPi * part), wide * std::sin(2 * kPi * part)); }
    mutable Modeller model_;
    const int sides_;
    const Place place_;
};

// A pipe that goes up from there, with a collar wherever two pieces of it meet. Only that half of it is there which the eye sees, turned by so much.
void stand_pipe(Modeller model, double x, double y, double thick, double turned, double first, bool fine, bool has_foot, const Modeller::Paint& paint) {
    constexpr double kOver = 0.25, kCollar = 3.4, kPiece = 34, kFoot = 1.58;  // so much thicker are a collar and its foot
    const int pieces = fine ? 12 : 6;
    Outline half;
    for (int i = 0; i <= pieces; i++) half.push_back({-std::cos(kPi * i / pieces + turned), std::sin(kPi * i / pieces + turned)});
    std::vector<Modeller::Slice> slices;
    if (has_foot) slices = {{0, kFoot * thick, kFoot * thick}, {2, kFoot * thick, kFoot * thick}, {2, thick, thick}};
    else slices = {{0, thick, thick}};
    for (double high = first; high < UpperStorey::kHigh; high += kPiece) {
        for (const auto& [up, more] : {std::pair{0.0, 0.0}, std::pair{0.0, kOver}, std::pair{kCollar, kOver}, std::pair{kCollar, 0.0}}) slices.push_back({high + up, thick * (1 + more), thick * (1 + more)});
    }
    slices.push_back({UpperStorey::kHigh, thick, thick});
    model.pillar(x, y, half, slices, paint);
}

class SewerWall : public StoreyMason {
public:
    SewerWall(const StoreySite& site, const Run& run, std::vector<Corner>& to) : StoreyMason(site, run, to, kDusk) {}
    void build(const std::vector<SewerBay>& bays) const;
    void before(const std::vector<SewerBay>& bays) const;

private:
    // Of an arch, as one sees that wall
    struct Opening {
        double left, right, middle, half;
    };
    Opening opening_of(const SewerBay& bay) const {
        const double left = std::min(right_of(bay.from), right_of(bay.to)) + kPier, right = std::max(right_of(bay.from), right_of(bay.to)) - kPier;
        return {left, right, (left + right) / 2, (right - left) / 2};
    }
    static double high_at(const Opening& at, double x, double more) {  // its edge there, or that of its ring
        const double part = std::min(std::fabs(x - at.middle) / (at.half + more), 0.975);
        return kSprings + (kRise + more) * std::sqrt(1 - part * part);
    }
    Paint brick(double light) const { return painted(PaintBox::kRustyOre, Matter::kStone, light, 1); }
    Paint iron(double light = 1) const { return painted(PaintBox::kPaleIron, Matter::kIron, 0.8 * light, 1); }
    Paint rust(double light = 1) const { return painted(PaintBox::kUmber, Matter::kIron, 0.9 * light, 1); }
    static double own_of(double place) { return std::fabs(std::fmod(std::sin(place * 12.9898) * 43.7585, 1)); }  // a number from 0 to 1
    static Paint dimmed(Paint paint, double light) { return paint.light *= light, paint; }

    template <typename Low> void bricks(double left, double right, double low, double high, double light, Low&& lowest) const;
    void inner(const SewerBay& bay) const;
    void within(const SewerBay& bay) const;
    void bars(const Opening& at, double out, int count, double half) const;
    void inlet(const Opening& at) const;
    void mouth(const Opening& at, bool before) const;
    void roots(const SewerBay& bay, bool before) const;
    void sill(const Opening& at) const;
    void arch(const SewerBay& bay) const;
    void pier(double place, bool before) const;
    void beside(double from, double to) const;
    void vault(const std::vector<SewerBay>& bays) const;
    void long_pipe(double high, double out, double thick, double piece, const Paint& paint) const;
    double begin() const { return run_.from + run_.begins * kFace; }  // Its face lies further back than the wall that the run is of.
    double end() const { return run_.ends == 0 ? run_.to : run_.to - run_.ends * kFace; }
};

// Each has the dark of a thin joint around it, a worn edge on top that takes the light, and leans a little its own way. In every second row they are moved by half of
// one. `lowest(x)` cuts off what lies below that.
template <typename Low>
void SewerWall::bricks(double left, double right, double low, double high, double light, Low&& lowest) const {
    constexpr double kTall = 4, kLong = 8.6, kJoint = 0.17, kIn = 0.35, kEdge = 0.6, kLeans = 0.24, out = kFace;
    Modeller model = at(0.82);
    const int rows = std::max(static_cast<int>(std::lround((high - low) / kTall)), 1), across = std::max(static_cast<int>(std::lround((right - left) / kLong)), 1);
    const double tall = (high - low) / rows, wide = (right - left) / across;
    const auto cut = [&](double x, double z) { return std::max(z, lowest(x)); };
    if (!site_.fine) {
        // At both ends it goes down to the foot: between the rings of two arches is nothing else.
        const int pieces = 8;
        const auto foot = [&](double a) { return a < 0.01 || a > 0.99 ? low : std::min(cut(left + (right - left) * a, low), high - 0.05); };
        model.surface(pieces, 1, brick(light * 0.9), [&](double a, double b) { return Vector{left + (right - left) * a, out, b < 0.5 ? high : foot(a)}; });
        return;
    }
    model.surface(12, 1, stone(1, light * 0.62), [&](double a, double b) { const double x = left + (right - left) * a; return Vector{x, out - kIn, b < 0.5 ? high : std::min(cut(x, low), high - 0.05)}; });
    for (int row = 0; row < rows; row++) {
        const double foot = low + row * tall + kJoint, top = foot + tall - 2 * kJoint, moved = row % 2 ? 0.5 : 0;
        for (int i = 0; i < across + (row % 2); i++) {
            const double west = left + wide * std::max(i - moved, 0.0) + kJoint, east = left + wide * std::min(i - moved + 1, static_cast<double>(across)) - kJoint;
            const double at_west = std::min(cut(west, foot), top), at_east = std::min(cut(east, foot), top);
            if (top - at_west < 0.2 && top - at_east < 0.2) continue;
            // No two of them are quite alike.
            const double own = own_of(west + 7.3 * row), other = own_of(east - 3.1 * row), leans = kLeans * (other - 0.5);
            const Paint paint = own < 0.82 ? brick(light * (0.90 + 0.20 * other)) : stone(2, light * (0.86 + 0.14 * other));
            const auto edge = [&](double bottom) { return std::max(top - kEdge, bottom); };
            model.surface(1, 1, paint, [&](double a, double b) { return Vector{a < 0.5 ? west : east, out + (a < 0.5 ? -leans : leans), b < 0.5 ? edge(a < 0.5 ? at_west : at_east) : (a < 0.5 ? at_west : at_east)}; });
            model.surface(1, 1, dimmed(paint, 1.18), [&](double a, double b) { return Vector{a < 0.5 ? west : east, out + (a < 0.5 ? -leans : leans) - (b < 0.5 ? kIn : 0), b < 0.5 ? top : edge(a < 0.5 ? at_west : at_east)}; });
        }
    }
}

// Behind an arch: its back and its sill, and later what is in it. Its sides are those of the piers.
void SewerWall::inner(const SewerBay& bay) const {
    const Opening at = opening_of(bay);
    Modeller model = this->at(0.82);
    const Paint back = stone(1, 0.62);
    model.surface(1, 1, back, [&](double a, double b) { return Vector{at.left + (at.right - at.left) * a, kBack, kSprings + kRise + 1 - (kSprings + kRise + 1) * b}; });
    sill(at);
}

// Three stones, whose worn edges take the light
void SewerWall::sill(const Opening& at) const {
    constexpr int kStones = 3;
    constexpr double kJoint = 0.17, kEdge = 0.8, kOut = kFace + 0.8;
    const double wide = (at.right - at.left) / kStones;
    Modeller model = this->at(0.9);
    model.surface(1, 1, stone(1, 0.55), [&](double a, double b) { return Vector{at.left + (at.right - at.left) * a, kOut - 0.35, kSill * (1 - b)}; });
    // Its top ends where that begins, so nothing is open in the joints.
    model.surface(1, 2, stone(2, 0.7), [&](double a, double b) { return Vector{at.left + (at.right - at.left) * a, kBack + (kOut - 0.35 - kBack) * b, kSill}; });
    for (int i = 0; i < kStones; i++) {
        const double left = at.left + i * wide + kJoint, right = left + wide - 2 * kJoint, tone = 0.90 + 0.12 * own_of(at.middle + 4.1 * i);
        model.surface(1, 1, stone(3, 1.05 * tone), [&](double a, double b) { return Vector{left + (right - left) * a, kOut - kEdge * (1 - b), kSill - 0.45 * b}; });
        model.surface(1, 1, stone(2, 0.92 * tone), [&](double a, double b) { return Vector{left + (right - left) * a, kOut, (kSill - 0.45) * (1 - b)}; });
    }
}

void SewerWall::within(const SewerBay& bay) const {
    if (bay.what == SewerBay::kInlet) inlet(opening_of(bay));
    if (bay.what == SewerBay::kMouth) mouth(opening_of(bay), false);
    if (bay.what == SewerBay::kGate) bars(opening_of(bay), kFace - 2, 4, 0.7);
    if (bay.what == SewerBay::kRoots) roots(bay, false);
}

// They stand before the dark, or before what is behind them in a dark room, and have light on one edge only.
void SewerWall::bars(const Opening& at, double out, int count, double half) const {
    const double apart = (at.right - at.left) / (count + 1);
    // His lamp is close to them, and lights all of what is not black.
    const Paint dark = site_.is_dark ? painted(PaintBox::kCoal, Matter::kIron, 0.3, 1) : painted(PaintBox::kUmber, Matter::kIron, 0.42, 1), edge = site_.is_dark ? painted(PaintBox::kIron, Matter::kIron, 0.3, 1) : iron(0.9);
    Modeller model = this->at(0.9);
    for (int i = 0; i < count; i++) {
        const double x = at.left + (i + 1) * apart;
        model.block({x - half, out - 1.2, kSill - 0.4}, {x + half, out, high_at(at, x, 0)}, 0.2, dark);
        if (site_.fine) model.surface(1, 1, edge, [&](double a, double b) { return Vector{x - half + 0.3 * a, out + 0.2, high_at(at, x, 0) + (kSill - high_at(at, x, 0)) * b}; });
    }
    for (const double high : {kSill + 4.5, SewerBars::kAcross}) {
        if (count == SewerBars::kCount && high < SewerBars::kAcross) continue;
        model.block({at.left, out - 1, high - 0.7}, {at.right, out + 0.3, high + 0.7}, 0.2, dark);
    }
}

// What stands before its day is drawn with that (drain_shaders.h). In a dark room there is none: it is choked with soil, which has run out between its bars, and one sees
// both in the light of his lamp.
void SewerWall::inlet(const Opening& at) const {
    Modeller model = this->at(0.9);
    const int pieces = site_.fine ? 10 : 6;
    if (!site_.is_dark) {
        model.surface(pieces, 1, glow(PaintBox::kDarkIron), [&](double a, double b) {
            const double x = at.left + (at.right - at.left) * a;
            return Vector{x, kBack + 0.4, b < 0.5 ? std::max(high_at(at, x, 0), kSprings) : kSill - 1};
        });
        return;
    }
    constexpr double kOut[] = {kBarsOut - 3, kBarsOut - 1.6, kBarsOut - 0.2, kBarsOut + 1.6}, kHigh[] = {kSprings + kRise, kSprings + 1, kSill + 5, kSill + 0.1};
    model.surface(pieces, 3, painted(PaintBox::kUmber, Matter::kEarth, 0.3, 1), [&](double a, double b) {
        const int row = static_cast<int>(std::lround(3 * b));
        const double x = at.left + (at.right - at.left) * a, own = row % 3 ? own_of(x + 5.7 * row) - 0.5 : 0;
        return Vector{x, kOut[row] + 0.9 * own, row ? kHigh[row] + 2.4 * own : std::max(high_at(at, x, 0), kSprings)};
    });
    bars(at, kBarsOut, SewerBars::kCount, SewerBars::kHalf);
}

// It comes out of the dark, a little wider than high. Its end stands before the arch with a collar around it, which has light on its edge, and one sees a little of
// its inside.
void SewerWall::mouth(const Opening& at, bool before) const {
    constexpr double kEnd = kFace + kStands, kInner = kWide - 1.6, kCollar = 3.2, kOver = 1.5, kDeep = 4, kFlat = 1.14, kLow = 0.95;
    const Tube tube(this->at(0.95), site_.fine ? 18 : 10, [&](double out, double x, double y) { return Vector{at.middle - kFlat * x, out, kMouth + kLow * y}; });
    if (!before) return tube.around(kBack + 1, kEnd - kCollar + 0.1, kWide, iron(0.7));
    tube.end(kEnd - kDeep, 0.05, kInner, stone(0, 0.3));
    tube.inside(kEnd - kDeep, kEnd, kInner, iron(0.36));
    tube.around(kEnd - kCollar, kEnd, kWide + kOver, iron(0.66));
    tube.end(kEnd, kInner, kWide + kOver, iron(0.62));
    if (site_.fine) tube.end(kEnd + 0.05, kWide + 0.25, kWide + 0.8, iron(1.15));
}

// The game's own mat hangs on the wall below, and here is where it comes from: six stems as thick as an arm, two and two of them crossed, grow down out of the dark of the
// arch and over the kerb. Each ends where one of the mat begins (wall_roots.cpp). What is in the arch comes before that, and the rest after the kerb.
// Right in a corner the next wall hides one of the two knots that the mat has. Then the stems of the other one have the arch for themselves.
void SewerWall::roots(const SewerBay& bay, bool before) const {
    struct Stem {
        double from, to, thick, high;  // from the middle of the arch to that of the mat, and how high it is over the sill
    };
    constexpr Stem kStems[] = {{-6, -8.6, 1.3, 15}, {5, 7.9, 1.3, 16}, {-3.5, -11.9, 1.8, 17}, {-13, -4, 1.9, 13}, {13.5, 3.8, 1.8, 14}, {2, 12.3, 1.9, 18}};
    constexpr Stem kHairs[] = {{-9, -6.4, 0.5, 12}, {8, 9.5, 0.45, 13}, {-1, -1.2, 0.5, 15}, {11, 15, 0.45, 12}};
    const Opening at = opening_of(bay);
    constexpr double kKnot = 8, kOfKnot = 6.8, kSpreads = 1.4, kCorner = 2;
    const double wide = std::min(at.half / (kRhythm.wide / 2 - kPier), 1.0), mat = right_of(bay.middle);
    const double first = std::min(right_of(run_.from), right_of(run_.to)), last = std::max(right_of(run_.from), right_of(run_.to));
    const auto is_hidden = [&](double side) { return mat + side * kKnot < first || mat + side * kKnot > last; };
    const bool is_alone = is_hidden(-1) || is_hidden(1);
    Modeller model = this->at(0.85);
    const auto grow = [&](const Stem& stem, double light) {
        const double side = stem.to < 0 ? -1 : 1, begins = wide * (is_alone ? kSpreads * (stem.from - side * kOfKnot) : stem.from);
        if (is_hidden(side)) return;
        const double over = stem.thick * 0.8, from = at.middle + begins, to = std::clamp(mat + stem.to, first + kCorner, last - kCorner);
        const auto along = [&](double part) { return from + (to - from) * part * part * (3 - 2 * part); };
        const Vector within{along(0.2), kFace - 4, stem.high + 1};
        const Modeller::Knot leaves{{along(0.36), kFace + 0.4, stem.high - 3.4}, stem.thick * 0.92};
        const Paint bark = painted(PaintBox::kDarkRed, Matter::kRoots, light, 1);  // the brown that the game draws them in
        if (!before) {
            std::vector<Modeller::Knot> comes{{{at.middle + 0.8 * begins, kBack + 2, kSprings + kRise + 4}, stem.thick * 0.8}, {{from, kBack + 2.5, stem.high + 9}, stem.thick * 0.7}, {within, stem.thick * 0.88}, leaves};
            // Where a rod has no round end the bend between its two pieces would be open.
            if (!site_.fine) comes.push_back({leaves.at + unit(leaves.at - within) * (0.6 * stem.thick), leaves.thick});
            model.rod(comes, bark);
            return;
        }
        model.rod({leaves, {{along(0.55), kFace + 3.4, stem.high - 7}, stem.thick * 1.08}, {{along(0.74), kKerbIn - 0.4, kKerb + 1.6 + over}, stem.thick * 0.95}, {{along(0.88), kKerbOut - 0.7, kKerb + 0.4 + over}, stem.thick},
                   {{along(0.96), kKerbOut + 0.4 + 0.7 * over, kKerb + 0.1 + 0.4 * over}, stem.thick * 0.97}, {{to, kKerbOut + 0.4 + over, kKerb - 1.6}, stem.thick * 0.92}, {{to, kKerbOut + 0.3 + over, site_.fine ? -0.6 : -0.6 - 0.8 * stem.thick}, stem.thick * 0.9}}, bark);
    };
    if (site_.fine) {
        for (const Stem& hair : kHairs) grow(hair, 0.46);
    }
    double light = 0.50;
    for (const Stem& stem : kStems) grow(stem, light), light += 0.04;
}

// The bricks beside and over an arch, and the ring of stones around it
void SewerWall::arch(const SewerBay& bay) const {
    constexpr int kStones = 13;
    constexpr double kWorn = 0.7;
    const Opening at = opening_of(bay);
    const double left = at.left - kPier, right = at.right + kPier;
    Modeller model = this->at(0.82);
    const int pieces = site_.fine ? kStones : 8;
    const auto place = [&](double part, double far, double out) {
        const double angle = kPi * (1 - part);
        return Vector{at.middle + (at.half + far) * std::cos(angle), out, kSprings + (kRise + far) * std::sin(angle)};
    };
    // The vault behind it, which only an eye from below sees, and which the wall covers for all others
    model.surface(pieces, 1, brick(0.72), [&](double a, double b) { return place(a, 0, b < 0.5 ? kBack : kFace + 1); });
    bricks(left, right, kSprings, kCourse, 0.9, [&](double x) { return high_at(at, x, kRing - 0.6); });
    if (site_.fine) model.surface(pieces, 1, stone(1, 0.55), [&](double a, double b) { return place(a, b < 0.5 ? kRing : 0, kFace + 0.7); });
    for (int i = 0; i < pieces; i++) {
        const double gap = site_.fine ? 0.0032 : 0, from = static_cast<double>(i) / pieces + gap, to = static_cast<double>(i + 1) / pieces - gap;
        const double tone = 0.92 + 0.14 * own_of(bay.from + 3.7 * i);
        const auto across = [&](double a) { return from + (to - from) * a; };
        model.surface(1, 1, stone(3, 0.82 * tone), [&](double a, double b) { return place(across(a), b < 0.5 ? kRing : (site_.fine ? kWorn : 0), kFace + 1); });
        if (site_.fine) model.surface(1, 1, stone(4, 0.80 * tone), [&](double a, double b) { return place(across(a), b < 0.5 ? kWorn : 0, b < 0.5 ? kFace + 1 : kFace + 0.4); });
        if (i > 0 && i + 1 < pieces) model.surface(1, 1, stone(4, 0.8 * tone), [&](double a, double b) { return place(across(a), kRing, b < 0.5 ? kFace : kFace + 1); });  // The next one begins beside its foot.
    }
}

// Three stones with a step at their foot, and the slab on which two arches rest. What stands before the wall comes after that, and the rest before it.
void SewerWall::pier(double place, bool before) const {
    const Outline plain{{-1, 0}, {-1, 1}, {1, 1}, {1, 0}};
    constexpr double kFoot = 5, kJoint = 11.2, kSlab = 0.9;
    const double back = before ? kFace - 0.1 : kBack, deep = kFace - back, x = right_of(place);
    Modeller model = at(0.84);
    std::vector<Modeller::Slice> slices{{0, kPier + 1.2, deep + 1.6}, {kFoot - 0.6, kPier + 1.2, deep + 1.6}, {kFoot, kPier + 0.7, deep + 1.1}, {kFoot, kPier, deep + 0.4}};
    if (site_.fine) {
        for (const auto& [up, in] : {std::pair{-0.5, 0.0}, std::pair{-0.15, 0.5}, std::pair{0.15, 0.5}, std::pair{0.5, 0.0}}) slices.push_back({kJoint + up, kPier - in, deep + 0.4 - in});
    }
    slices.push_back({kSprings - 3, kPier, deep + 0.4});
    model.pillar(x, back, plain, slices, stone(3, 0.86));
    model.pillar(x, back, plain, {{kSprings - 3, kPier + 1.3, deep + 1.6}, {kSprings - 0.4, kPier + 1.3, deep + 1.6}, {kSprings, kPier + kSlab, deep + 1.2}}, stone(3, 0.95));
    const double from = before ? kFace + 1 : kBack;
    model.surface(1, 1, stone(4, 0.86), [&](double a, double b) { return Vector{x + (kPier + kSlab) * (2 * a - 1), from + (kFace + 1.2 - from) * b, kSprings}; });
}

// Between the last pier and a corner there is no room for an arch.
void SewerWall::beside(double from, double to) const {
    if (to - from < 0.5) return;
    const double left = std::min(right_of(from), right_of(to)), right = std::max(right_of(from), right_of(to));
    bricks(left, right, 0, kCourse, 0.9, [](double) { return -100.0; });
    if (!site_.fine) return;
    // In a corner the joints of both walls lie so much deeper than their bricks.
    const auto fill = [&](double place, double way) { at(0.82).surface(1, 1, stone(0, 0.6), [&](double a, double b) { return Vector{right_of(place + (a < 0.5 ? 0 : way)), kFace - 0.4, kCourse * (1 - b)}; }); };
    if (from == begin() && run_.begins > 0) fill(from, -0.5);
    if (to == end() && run_.ends > 0) fill(to, 0.5);
}

// It leans in over the room, more in the north than at the sides, where it would cover some of that, and has a rib over every pier. In a corner it ends in every height
// where the other wall is there, which leans another way.
void SewerWall::vault(const std::vector<SewerBay>& bays) const {
    constexpr double kBends = 90, kRib = 3.5, kRibOut = 2.4, kOverNorth = 13, kOverSide = 5;
    const double top = this->top();
    const int rows = site_.fine ? 14 : 5;
    const auto leaning = [&](bool north, double high) { return kFace + (north ? kOverNorth : kOverSide) * std::pow(std::min((high - kVault) / kBends, 1.0), 2.0); };
    const auto out_at = [&](double high) { return leaning(is_north(), high); };
    const auto high_of = [&](double part) { return kVault + (top - kVault) * part * part; };  // lower rows are not as high
    const auto end_at = [&](bool first, double high) {
        const double other = leaning(!is_north(), high);
        return right_of(first ? run_.from + run_.begins * other : run_.to - run_.ends * other);
    };
    const bool west = run_.side == WallFrame::kWest;
    Modeller model = at(0.8);
    for (int row = 0; row < rows; row++) {
        const double low = high_of(static_cast<double>(row) / rows), high = high_of(static_cast<double>(row + 1) / rows);
        model.surface(1, 1, brick(row % 2 ? 0.8 : 0.9), [&](double a, double b) { const double z = b < 0.5 ? high : low; return Vector{end_at((a < 0.5) != west, z), out_at(z), z}; });
    }
    std::vector<double> places;
    for (const SewerBay& bay : bays) places.push_back(bay.from);
    if (!bays.empty()) places.push_back(bays.back().to);
    const Outline plain{{-1, -0.2}, {-1, 1}, {1, 1}, {1, -0.2}};
    for (const double place : places) {
        const int steps = site_.fine ? 6 : 3;
        for (const bool at_left : {true, false}) {
            const double side = right_of(place) + (at_left ? -kRib : kRib);
            model.surface(1, steps, stone(2, 0.7), [&](double a, double b) { const double z = high_of(1 - b); return Vector{side, out_at(z) + (at_left == (a < 0.5) ? 0 : kRibOut), z}; });
        }
        model.surface(1, steps, stone(3, 0.8), [&](double a, double b) { const double z = high_of(1 - b); return Vector{right_of(place) - kRib + 2 * kRib * a, out_at(z) + kRibOut, z}; });
    }
}

void SewerWall::build(const std::vector<SewerBay>& bays) const {
    finish();
    // The bed of the channel, up to the face of the arches: behind a sill nobody sees it. What moves on it lies over that (storm_drain.h).
    const std::vector<double> places = ends_of(run_, std::vector<UpperStorey::Bay>(bays.begin(), bays.end()));
    moulding({{SewerChannel::kWater, kKerbIn + 0.2}, {SewerChannel::kWater, kFace - 0.4}}, places, painted(PaintBox::kDarkIron, Matter::kGlaze, 0.42, 1));
    const double first = bays.empty() ? end() : bays.front().from, last = bays.empty() ? end() : bays.back().to;
    const auto piers = [&](bool before) {
        for (const SewerBay& bay : bays) pier(bay.from, before);
        if (!bays.empty()) pier(bays.back().to, before);
    };
    for (const SewerBay& bay : bays) inner(bay);
    piers(false);
    beside(begin(), first);
    beside(last, end());
    for (const SewerBay& bay : bays) within(bay);
    for (const SewerBay& bay : bays) arch(bay);
    piers(true);
    for (const SewerBay& bay : bays) {
        if (bay.what == SewerBay::kMouth) mouth(opening_of(bay), true);
    }
    vault(bays);
    moulding({{kCourse, kFace}, {kCourse, kFace + 1.4}, {kCourse + 0.7, kFace + 2.4}, {kVault - 0.6, kFace + 2.4}, {kVault, kFace + 1.8}, {kVault, kFace}}, places, stone(3, 0.9));
    if (!stands_alone(run_)) return;
    // One would see that it has no sides, so a pipe goes up before each of them.
    const double thick = std::min(4.2, (run_.to - run_.from) / 4 - 0.1);
    for (const double place : {run_.from + thick + 0.1, run_.to - thick - 0.1}) stand_pipe(at(0.95), right_of(place), kFace + thick + 0.2, thick, 0, place < (run_.from + run_.to) / 2 ? 24 : 38, site_.fine, false, iron(0.8));
}

// It is laid of pieces, each a little lighter or darker than the last one, with a collar where two of them meet. It goes along a side below the vault and through the
// wall in the north.
void SewerWall::long_pipe(double high, double out, double thick, double piece, const Paint& paint) const {
    constexpr double kCollar = 1.7;
    const bool is_thick = thick > 4;
    const double over = is_thick ? 0.9 : 0.7, first = run_.begins > 0 ? begin() : run_.from + 2, way = run_.side == WallFrame::kWest ? -1 : 1;
    const Tube tube(at(0.95), site_.fine ? (is_thick ? 16 : 10) : (is_thick ? 9 : 6), [&](double along, double x, double y) { return Vector{right_of(along), kFace + out + way * x, high + y}; });
    tube.end(first + 0.2, 0.1, thick + 2.6, dimmed(paint, 0.72));  // the plate around the hole
    double from = first;
    for (int i = 0; from < run_.to; i++) {
        const double to = std::min(first + piece * (i + 0.62), run_.to);
        const Paint own = dimmed(paint, 0.86 + 0.22 * own_of(run_.at + 5.3 * i));
        tube.around(from, to, thick, own);
        if (to < run_.to) {
            tube.around(to - kCollar, to + kCollar, thick + over, dimmed(own, 0.92));
            tube.end(to + kCollar, thick - 0.1, thick + over, own);
        }
        from = to;
    }
}

// The kerb stands before the water, and the pipes before everything.
void SewerWall::before(const std::vector<SewerBay>& bays) const {
    const std::vector<double> places = ends_of(run_, std::vector<UpperStorey::Bay>(bays.begin(), bays.end()));
    moulding({{0.05, UpperStorey::kBehind + 0.5}, {0.05, kKerbOut}, {kKerb - 0.7, kKerbOut}, {kKerb, kKerbOut - 0.7}, {kKerb, kKerbIn + 0.6}, {kKerb - 0.6, kKerbIn}, {SewerChannel::kWater - 0.2, kKerbIn}}, places, stone(3, 0.95));
    for (const SewerBay& bay : bays) {
        if (bay.what == SewerBay::kRoots) roots(bay, true);
    }
    if (is_north() || run_.to - run_.from < 90) return;
    const bool west = run_.side == WallFrame::kWest;
    // Close to the wall: until an eye does not see it any more nothing up there may cover what is below its crown.
    long_pipe(west ? 82 : 90, 4.7, 4.6, 47, iron(0.7));
    if (!west) long_pipe(76, 7.2, 2.2, 26, rust(0.7));
}

// One wall after the other. One that stands alone comes later, before the kerb of the wall behind it.
bool raise(const StoreySite& site, int part, std::vector<Corner>& to) {
    const size_t at = static_cast<size_t>(part), count = site.runs.size();
    if (at < count && !stands_alone(site.runs[at])) SewerWall(site, site.runs[at], to).build(lay_sewer_bays(site, site.runs[at]));
    return at + 1 < count;
}
bool before(const StoreySite& site, int part, std::vector<Corner>& to) {
    const size_t at = static_cast<size_t>(part), count = site.runs.size();
    if (at < count) {
        const std::vector<SewerBay> bays = lay_sewer_bays(site, site.runs[at]);
        const SewerWall wall(site, site.runs[at], to);
        if (stands_alone(site.runs[at])) wall.build(bays);
        wall.before(bays);
    }
    return at + 1 < count;
}
// Below the place where it comes in the floor is wet, and with the storm a few leaves have come down from the street.
void traces(const StoreySite& site, std::vector<GroundTrace>& to) {
    for (const SewerPour& pour : find_sewer_pours(site)) {
        const bool north = pour.run.side == WallFrame::kNorth;
        const double way = pour.run.side == WallFrame::kEast ? -1 : 1, foot = UpperStorey::kBehind + (north ? site.walls.lean() : site.walls.lean_aside()) * kTile;
        const auto lay = [&](GroundTrace::Kind kind, double aside, double out, double radius, double much) {
            const double along = (pour.from + pour.to) / 2 + aside, across = pour.run.at + way * (foot + out);
            to.push_back({kind, static_cast<float>(north ? along : across), static_cast<float>(north ? across : along), static_cast<float>(radius), static_cast<float>(much), false});
        };
        lay(GroundTrace::kWet, 0, 7, pour.is_inlet ? 24 : 14, 0.9);
        if (pour.is_inlet) lay(GroundTrace::kLeaves, 6, 9, 13, 0.3);
    }
}
// In both corners of the south a pipe goes down before the room, dark and close to the eye. It has a collar wherever two pieces of it meet. It stands in the line of the
// wall at the side, so it hides nothing of the room.
void frame(const StoreySite& site, std::vector<Corner>& to) {
    constexpr double kAside = -2.6, kBehind = 9, kThick = 5.2, kFirst = 18, kTurned = 0.57;
    for (const WallFrame::Side side : {WallFrame::kWest, WallFrame::kEast}) {
        // Beside the piece of that wall which stands furthest in the south
        const auto last = std::find_if(site.runs.rbegin(), site.runs.rend(), [side](const Run& run) { return run.side == side; });
        if (last == site.runs.rend()) continue;
        const double way = side == WallFrame::kWest ? 1 : -1;
        ModelSpace space{};
        space.corner = {last->at + way * kAside, WallMass(site.walls).front() + kBehind, site.walls.base()};
        space.right = {1, 0, 0};
        space.down = {0, 1, 0};
        space.out = {0, 0, 1};
        space.light = 0.40;
        space.light_down = -0.05;  // It comes from the inlets in the north, so only one edge of it is light.
        space.light_out = -0.002;
        space.least = 0.02;
        stand_pipe(Modeller(space, site.fine, to), 0, 0, kThick, way * kTurned, kFirst, site.fine, true, painted(PaintBox::kPaleIron, Matter::kIron, 0.9, 1));
    }
}

// The inlets that are none of the room's windows (lay_sewer_bays). In the dark all of them are choked.
std::vector<UpperStorey::Opening> more_inlets(const StoreySite& site) {
    std::vector<UpperStorey::Opening> all;
    if (site.is_dark) return all;
    const RoomWindow::Shape& shape = shape_of(RoomWindow::kStreet);
    const double tall = static_cast<double>(shape.tall), foot = site.walls.base() + site.walls.high() - static_cast<double>(shape.below) - tall;
    for (const Run& run : site.runs) {
        for (const SewerBay& bay : lay_sewer_bays(site, run)) {
            if (bay.what == SewerBay::kInlet && bay.over != Mark::kWindow) all.push_back({run.side, bay.middle, run.at, foot, 2 * tall, static_cast<double>(shape.half), true});
        }
    }
    return all;
}

constexpr Hall make_hall() {
    Hall hall;
    hall.surround = lay_slabs;
    hall.raise = raise;
    hall.before = before;
    hall.pours = StormDrain::build;
    hall.draws_water = draw_storm_drain;
    hall.traces = traces;
    hall.windows = RoomWindow::kStreet;
    hall.shows = more_inlets;
    hall.flash = 1;
    hall.frame = frame;
    hall.carries = 1.23;
    hall.back = {0.004f, 0.006f, 0.008f};
    return hall;
}

}  // namespace

const Hall& hall_of_the_sewers() {
    static constexpr Hall kHall = make_hall();
    return kHall;
}

bool stands_alone(const Run& run) { return run.side == WallFrame::kNorth && run.begins < 0 && run.ends < 0; }

// One inlet in every fourth arch and a pipe that pours between two of them, so that at most one wide fall and two narrow ones are in a picture. None is over a door.
std::vector<SewerBay> lay_sewer_bays(const StoreySite& site, const Run& run) {
    // Where a wall goes around a corner another one stands behind it, and there is only brick: an arch would go through both. Nor is there one in a wall that is too short.
    constexpr double kAround = 17;
    Run straight = run;
    straight.from += run.begins < 0 ? kAround : 0, straight.to -= run.ends < 0 ? kAround : 0;
    std::vector<SewerBay> bays;
    if (stands_alone(run)) return bays;
    for (const UpperStorey::Bay& bay : lay_bays(straight, site.marks, kRhythm)) {
        if (bay.from < straight.from || bay.to > straight.to) continue;
        SewerBay one;
        static_cast<UpperStorey::Bay&>(one) = bay;
        bays.push_back(one);
    }
    const int count = static_cast<int>(bays.size()), side = run.side == WallFrame::kNorth ? 0 : run.side == WallFrame::kWest ? 1 : 2;
    const auto at = [&](int i) -> SewerBay& { return bays[static_cast<size_t>(i)]; };
    const auto is_free = [&](int i) { return i >= 0 && i < count && at(i).over != Mark::kOpening && at(i).over != Mark::kCurtain; };
    // Those that the room has as windows, or else one where there is room, near the middle in the north
    bool has_any = false;
    for (int i = 0; i < count; i++) {
        if (at(i).over == Mark::kWindow) at(i).what = SewerBay::kInlet, has_any = true;
    }
    if (!has_any && side == 0) {
        int first = count / 2;
        while (first < count && !is_free(first)) first++;
        for (int i = first % 4; i < count; i += 4) {
            if (is_free(i)) at(i).what = SewerBay::kInlet;
        }
    }
    // What is in the others. The two sides are not alike.
    constexpr SewerBay::What kOthers[] = {SewerBay::kGate, SewerBay::kMouth, SewerBay::kDark, SewerBay::kMouth, SewerBay::kGate, SewerBay::kDark};
    int next = static_cast<int>((site.dice >> (4 * side)) % 6), since = side == 1 ? 1 : 3;
    for (int i = 0; i < count; i++, since++) {
        if (at(i).over == Mark::kCurtain) at(i).what = SewerBay::kRoots;
        if (at(i).what != SewerBay::kDark) continue;
        at(i).what = kOthers[next++ % 6];
        const bool beside_inlet = (i > 0 && at(i - 1).what == SewerBay::kInlet) || (i + 1 < count && at(i + 1).what == SewerBay::kInlet);
        const bool may = side == 0 ? !beside_inlet : side == 1 + static_cast<int>(site.dice % 2);
        if (is_free(i) && may && since >= 4) at(i).what = SewerBay::kMouth, at(i).pours = true, since = 0;
    }
    for (SewerBay& bay : bays) bay.pours = bay.pours || bay.what == SewerBay::kInlet, bay.has_day = bay.what == SewerBay::kInlet && !site.is_dark;
    return bays;
}

std::vector<SewerPour> find_sewer_pours(const StoreySite& site) {
    std::vector<SewerPour> pours;
    for (const Run& run : site.runs) {
        for (const SewerBay& bay : lay_sewer_bays(site, run)) {
            if (!bay.pours) continue;
            const bool is_inlet = bay.what == SewerBay::kInlet;
            const double half = is_inlet ? (bay.to - bay.from) / 2 - kPier - 0.4 : kWide * 0.70;
            SewerPour pour;
            pour.run = run;
            pour.from = bay.middle - half, pour.to = bay.middle + half;
            pour.top = is_inlet ? kSill : kMouth - kWide * 0.62, pour.foot = SewerChannel::kWater;
            pour.out = is_inlet ? kFace + 0.8 : kFace + kStands + 0.3;
            pour.lands = std::min(pour.out + (is_inlet ? 3.4 : 1.6), SewerChannel::kFront - 1.5);
            pour.runs = is_inlet ? pour.out - kBarsOut - 0.2 : 2.6;
            pour.is_inlet = is_inlet, pour.has_day = bay.has_day;
            pours.push_back(pour);
        }
    }
    return pours;
}

}  // namespace beyond
