#include "view/storey_castle.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/gate_arch.h"
#include "view/hall.h"
#include "view/hall_dressing.h"
#include "view/storey_mason.h"
#include "view/wall_mass.h"

namespace beyond {

namespace {

using Run = UpperStorey::Run;
using Mark = UpperStorey::Mark;

constexpr double kPi = 3.14159265358979;
constexpr UpperStorey::Rhythm kRhythm{25.5, 19, 38, 8, 12, 4.5, false};
constexpr double kHalf = kRhythm.niche, kPane = kRhythm.pane, kStout = kRhythm.pier, kSlim = 3.3;  // half as wide as a niche, a window, a column over a pilaster and any other one
// Over the crown of the wall below: the end of its foot, where the arches of its niches begin, the beam, and what stands on that
constexpr double kFoot = 8, kSprings = 56, kApex = kSprings + kHalf, kBeam = 68, kCornice = 85;
constexpr double kDeep = 5;             // of a niche
constexpr double kWindowSprings = 52;   // A window goes through here as well, and makes its own frame (tall_windows.h). Here it gets round

class CastleWall : public StoreyMason {
public:
    CastleWall(const StoreySite& site, const Run& run, std::vector<Corner>& to) : StoreyMason(site, run, to, {}) {}
    void build(const std::vector<CastleBay>& bays) const;

private:
    // At the sides, where one looks along the wall, there are no niches: one would see more of their reveals than of their backs.
    bool is_plain(const CastleBay& bay) const { return bay.great || (!bay.has_window() && !is_north()); }
    void niche(const CastleBay& bay) const;
    void arch(const CastleBay& bay) const;
    void sill(const CastleBay& bay) const;
    void column(double place) const;
    void upper(const std::vector<CastleBay>& bays) const;
};

// The stones at its back, its sides, and a sill that slopes, which one sees from above. Without one the wall goes on.
void CastleWall::niche(const CastleBay& bay) const {
    if (is_plain(bay)) return courses(bay.from, bay.to, kFoot, kBeam, 0, stone(2, 0.96), {});
    if (bay.has_window()) return;
    const double middle = right_of(bay.middle), left = middle - kHalf, right = middle + kHalf, end = kDeep + 0.5;  // as far back as its joints
    courses(bay.middle - kHalf, bay.middle + kHalf, kFoot, kApex, -kDeep, stone(2, 0.74), {});
    Modeller model = at(0.82);
    for (const bool at_left : {true, false}) {
        const double side = at_left ? left : right;
        model.surface(1, 2, stone(2, 0.85), [&](double across, double below) { return Vector{side, at_left ? -end * (1 - across) : -end * across, kApex + (kFoot - kApex) * below}; });
    }
    model.surface(1, 1, stone(2, 1), [&](double across, double below) { return Vector{left + (right - left) * across, -end * (1 - below), kFoot + 1.4 * (1 - below)}; });
}

// The wall between a column and a niche and over that, with a ring of stones around the arch
void CastleWall::arch(const CastleBay& bay) const {
    if (is_plain(bay)) return;
    const double half = bay.has_window() ? kPane : kHalf, springs = bay.has_window() ? kWindowSprings : kSprings, middle = right_of(bay.middle);
    const double west = std::min(right_of(bay.from), right_of(bay.to)), east = std::max(right_of(bay.from), right_of(bay.to));
    const Paint wall = stone(2, 0.94), ring = stone(3, 0.86);
    Modeller model = at(0.82);
    for (const bool at_left : {true, false}) {
        const double left = at_left ? west : middle + half, right = at_left ? middle - half : east;
        model.surface(1, 2, wall, [&](double across, double below) { return Vector{left + (right - left) * across, 0, kBeam + (kFoot - kBeam) * below}; });
    }
    const int pieces = site_.fine ? 14 : 8;
    const auto angle_of = [](double across) { return kPi * (1 - across); };
    model.surface(pieces, 1, wall, [&](double across, double below) {
        const double angle = angle_of(across);
        return Vector{middle + half * std::cos(angle), 0, below < 0.5 ? kBeam : springs + half * std::sin(angle)};
    });
    if (bay.has_window()) return;  // its frame goes all the way down to its sill
    // From its outer edge to its inner one
    constexpr Point kRing[] = {{2.6, 0}, {2.3, 0.9}, {0.7, 0.9}, {0, 0.2}, {0, -1.2}};
    constexpr int kSteps = static_cast<int>(std::size(kRing)) - 1;
    model.mantle(pieces, kSteps, ring, [&](double across, double above) {
        const Point& point = kRing[kSteps - static_cast<int>(std::lround(above * kSteps))];
        const double angle = angle_of(across), far = half + point.high;
        return Vector{middle + far * std::cos(angle), point.out, kSprings + far * std::sin(angle)};
    });
    // What it rests on
    for (const int side : {-1, 1}) {
        const double inner = middle + side * (half - 0.4), outer = middle + side * (half + 2.8);
        model.block({std::min(inner, outer), -1.2, kSprings - 2.4}, {std::max(inner, outer), 1.2, kSprings}, 0.4, ring);
    }
}

// It lies on the crown of the wall below, a little before that of the window.
void CastleWall::sill(const CastleBay& bay) const {
    constexpr double kWide = kPane + 2.6, kLow = -0.4, kTall = 2.1, kOut = 3.4;
    const double middle = right_of(bay.middle);
    at(0.9).block({middle - kWide, -1, kLow}, {middle + kWide, kOut, kTall}, 0.7, stone(3, 0.95));
}

// One over a pilaster of the wall below is stouter, and stands on the head of that.
void CastleWall::column(double place) const {
    const bool stands = std::any_of(site_.marks.begin(), site_.marks.end(), [&](const Mark& mark) { return mark.what == Mark::kPillar && mark.side == run_.side && std::fabs(mark.at - place) < 1; });
    constexpr double kHead = 2.4;
    Modeller model = at(0.9);
    add_hall_column(model, {right_of(place), stands ? kStout : kSlim, stands ? 4.1 : 2.9, stands ? kHead : 0, kBeam}, site_.kind, site_.fine);
}

// Over the beam: the columns go on, and tall fields between them, into the dark.
void CastleWall::upper(const std::vector<CastleBay>& bays) const {
    constexpr double kBack = -2, kField = 6, kInner = -4.6, kNearCorner = 6;
    const double top = this->top();
    flat(run_.from, run_.to, kCornice - 2, top, kBack, stone(2, 0.92));
    Modeller model = at(0.82);
    const Outline plain{{-1, 0}, {-1, 1}, {1, 1}, {1, 0}};
    const auto pier = [&](double place) { model.pillar(right_of(place), kBack, plain, {{kCornice - 1, 3.4, 3.0}, {kCornice + 4, 3.4, 3.0}, {kCornice + 5, 2.8, 2.4}, {top, 2.8, 2.4}}, stone(2, 0.8)); };
    for (const CastleBay& bay : bays) {
        const double wide = bay.to - bay.from, half = std::min(wide / 2 - kNearCorner, kHalf), left = right_of((bay.from + bay.to) / 2) - half, right = left + 2 * half;
        if (bay.great) continue;
        const Paint inner = stone(2, 0.52), side = stone(2, 0.64);
        model.surface(1, 1, inner, [&](double a, double b) { return Vector{left + (right - left) * a, kInner, top + (kCornice + kField - top) * b}; });
        for (const bool at_left : {true, false}) {
            model.surface(1, 1, side, [&](double a, double b) {
                return Vector{at_left ? left : right, at_left ? kInner + (kBack - kInner) * (1 - a) : kInner + (kBack - kInner) * a, top + (kCornice + kField - top) * b};
            });
        }
        // Three stones lie across it.
        for (const double high : {40.0, 80.0, 120.0}) {
            if (kCornice + high + 4 >= top) continue;
            const Point ledge[] = {{0, kBack + 0.8}, {3, kBack + 0.8}, {3, kInner}};
            model.mantle(1, 2, stone(2, 0.76), [&](double across, double above) {
                const Point& point = ledge[std::lround(above * 2)];
                return Vector{left + (right - left) * across, point.out, kCornice + high + point.high};
            });
        }
    }
    for (const CastleBay& bay : bays) pier(bay.from);
    if (!bays.empty()) pier(bays.back().to);
}

void CastleWall::build(const std::vector<CastleBay>& bays) const {
    for (const CastleBay& bay : bays) {
        niche(bay);
        if (!bay.cloth) continue;
        Modeller hangs = at(0.86);
        const bool plain = is_plain(bay);
        hang_cloth(hangs, right_of(bay.middle), plain ? std::min((bay.to - bay.from) / 2 - kStout - 2, 6.6) : kHalf - 2.2, std::max(bay.above_gate, 15.0), plain ? kBeam - 4 : kSprings - 1, plain ? 1.3 : -1.6, site_.fine);
    }
    for (const CastleBay& bay : bays) arch(bay);
    finish();
    // Between the last columns and the corners
    const double first = bays.empty() ? run_.to : bays.front().from, last = bays.empty() ? run_.to : bays.back().to;
    if (first - run_.from > 1) courses(run_.from, first, kFoot, kBeam, 0, stone(2, 0.96), {});
    if (run_.to - last > 1) courses(last, run_.to, kFoot, kBeam, 0, stone(2, 0.96), {});
    // The ledge of the wall below goes back to where this one stands.
    const std::vector<double> places = ends_of(run_, std::vector<UpperStorey::Bay>(bays.begin(), bays.end()));
    moulding({{0.05, UpperStorey::kBehind + 0.5}, {0.05, 1.4}}, places, stone(3, 0.95));
    moulding({{0, 1.5}, {6.0, 1.5}, {7.2, 0.5}, {kFoot, 0.5}, {kFoot, -0.6}}, places, stone(2, 1));
    for (const CastleBay& bay : bays) {
        if (bay.has_window()) sill(bay);
    }
    for (const CastleBay& bay : bays) column(bay.from);
    if (!bays.empty()) column(bays.back().to);
    for (const CastleBay& bay : bays) {
        Modeller hangs = at(0.86);
        if (bay.great) hang_great_cloth(hangs, right_of(bay.middle), std::min((bay.to - bay.from) / 2 - 9, 25.0), std::max(bay.above_gate, kFoot), kBeam - 2.6, 4.2, site_.fine);
    }
    upper(bays);
    moulding({{kBeam, 1.6}, {kBeam + 3, 1.6}, {kBeam + 3, 2.1}, {kBeam + 5, 2.1}, {kBeam + 5, 1.1}, {kBeam + 11, 1.1}, {kBeam + 11.6, 2.4}, {kBeam + 13, 3.6}, {kBeam + 14, 4.6}, {kCornice, 4.6}, {kCornice + 0.6, 4.2}}, places, stone(3, 0.86));
    moulding({{kCornice + 0.6, 4.2}, {kCornice + 1.2, -2}}, places, stone(2, 0.42));  // hardly any light gets up there
}

// Makes one of those that lie between two windows.
void join_between_windows(std::vector<CastleBay>& bays) {
    constexpr double kWidest = 100;
    for (size_t i = 0; i < bays.size(); i++) {
        if (!bays[i].has_window()) continue;
        size_t next = i + 1;
        while (next < bays.size() && !bays[next].has_window()) next++;
        if (next >= bays.size()) break;
        const double from = bays[i].to, to = bays[next].from;
        if (next == i + 1 || to - from > kWidest) continue;
        bays.erase(bays.begin() + static_cast<std::ptrdiff_t>(i) + 1, bays.begin() + static_cast<std::ptrdiff_t>(next));
        CastleBay great;
        great.from = from;
        great.to = to;
        great.middle = (from + to) / 2;
        great.great = true;
        bays.insert(bays.begin() + static_cast<std::ptrdiff_t>(i) + 1, great);
    }
}

// In every second one. In the north they are alike on both sides of the middle, and some hang beside every window.
void lay_cloth(std::vector<CastleBay>& bays, bool mirrored) {
    const int count = static_cast<int>(bays.size());
    if (!mirrored) {
        for (int i = 1; i < count; i += 2) bays[static_cast<size_t>(i)].cloth = !bays[static_cast<size_t>(i)].has_window();
        return;
    }
    for (const int way : {-1, 1}) {
        bool hangs = count % 2 == 0;
        for (int i = way < 0 ? (count - 1) / 2 : count / 2; i >= 0 && i < count; i += way) {
            CastleBay& bay = bays[static_cast<size_t>(i)];
            if (bay.has_window() || bay.great) hangs = true;
            else bay.cloth = bay.cloth || hangs, hangs = !hangs;
        }
    }
}

// One wall after the other
bool raise(const StoreySite& site, int part, std::vector<Corner>& to) {
    const size_t at = static_cast<size_t>(part), count = site.runs.size();
    if (at < count) CastleWall(site, site.runs[at], to).build(lay_castle_bays(site, site.runs[at]));
    return at + 1 < count;
}

void frame(const StoreySite& site, std::vector<Corner>& to) { add_piers(site.runs, WallMass(site.walls).front(), site.walls.base(), site.kind, site.fine, to); }

constexpr Hall make_hall() {
    Hall hall;
    hall.surround = lay_slabs;
    hall.raise = raise;
    hall.frame = frame;
    hall.windows = RoomWindow::kTall;  // the storm
    hall.carries = 1.23;
    hall.flash = 1;
    hall.back = {0.008f, 0.006f, 0.004f};
    return hall;
}

}  // namespace

const Hall& hall_of_the_castle() {
    static constexpr Hall kHall = make_hall();
    return kHall;
}

std::vector<CastleBay> lay_castle_bays(const StoreySite& site, const Run& run) {
    std::vector<CastleBay> bays;
    for (const UpperStorey::Bay& bay : lay_bays(run, site.marks, kRhythm)) {
        CastleBay one;
        static_cast<UpperStorey::Bay&>(one) = bay;
        bays.push_back(one);
    }
    if (run.side == WallFrame::kNorth) join_between_windows(bays);
    lay_cloth(bays, run.side == WallFrame::kNorth);
    // After joining the bays between windows, leave room for every gate under the great cloth.
    for (const Mark& mark : site.marks) {
        if (!mark.gate || mark.side != run.side || std::abs(mark.across - run.at) > kTile) continue;
        for (CastleBay& bay : bays) {
            if (bay.from < mark.at + mark.gate / 2.0 && bay.to > mark.at - mark.gate / 2.0) {
                bay.above_gate = std::max(bay.above_gate, kGateCornice * mark.gate / Door::kWide + 6 - kWallHeight);
            }
        }
    }
    return bays;
}

}  // namespace beyond
