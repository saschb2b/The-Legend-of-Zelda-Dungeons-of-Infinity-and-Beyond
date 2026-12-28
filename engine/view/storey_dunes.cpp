#include "view/storey_dunes.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "view/hall.h"
#include "view/paint_box.h"
#include "view/storey_mason.h"
#include "view/wall_mass.h"

namespace beyond {

namespace {

using Run = UpperStorey::Run;
using Mark = UpperStorey::Mark;
using Bay = UpperStorey::Bay;

constexpr double kPi = 3.14159265358979;
constexpr UpperStorey::Rhythm kRhythm{46, 34, 46, 10, 7, 6, false};
constexpr double kBack = -5;                 // So far behind the storey of other floors its wall stands: that is the ledge on which the sand lies
constexpr double kHead = 2.4;                // The heads of the pilasters below reach so far over the crown (Hall::carries)
constexpr double kBeam = 74, kCornice = 88;  // over that crown
constexpr double kHalf = 5.6, kStands = 7;   // half as wide as the shaft of a pilaster, and so far it stands out
constexpr double kLong = 31, kTall = 13;     // a stone,
constexpr double kJoints = kBack - 1.9;      // and how far back the joints are
constexpr double kGap = 6.5, kGapLow = 3, kGapHigh = 32, kGapDeep = 11;  // where stones are missing: half as wide as that is, from where to where, and how thick the wall is
constexpr double kFace = 23;                // half as wide as the head,
constexpr double kHollow = 25, kHollowHigh = 3 * kTall;  // with a hole in the wall that is half as wide and as high as that

double noise(double at) { return std::fmod(std::fabs(std::sin(at * 12.9898 + 4.137) * 43758.5453), 1.0); }
// From 0 to 1, about `wide` pixels from one of its hills to the next
double waves(double at, double wide, double own) {
    const double place = at / wide + own * 7.31, cell = std::floor(place), part = place - cell, soft = part * part * (3 - 2 * part);
    return noise(cell) * (1 - soft) + noise(cell + 1) * soft;
}
double bell(double at) { return std::exp(-0.5 * at * at); }

class DunesWall : public StoreyMason {
public:
    DunesWall(const StoreySite& site, const Run& run, std::vector<Corner>& to) : StoreyMason(site, run, to, {0.0062, 0.03, 0.04}), own_(site.dice % 97 + static_cast<int>(run.side) * 13.0 + run.at * 0.01) {}
    void build(bool front) const;

private:
    bool has_place(std::vector<Bay>& bays) const;
    void backing(const std::vector<Bay>& bays, bool has_head) const;
    static Paint painted_as(PaintBox::Colour colour, double light, Matter::Kind matter = Matter::kStone) {
        Paint paint = painted(colour, matter, light);
        paint.foot = 1;
        return paint;
    }
    static Paint plum(double light) { return painted_as(PaintBox::kWine, light); }
    static Paint sand(double light) { return painted_as(PaintBox::kStraw, light, Matter::kSand); }

    void wall(const Bay& bay, bool is_open) const;
    void stones(double from, double to, double low, double high) const;
    void gap(double place) const;
    void head(double place, double sand_there) const;
    void hollow(double place, double sand_there) const;
    void pilaster(double place) const;
    void post(bool last) const;
    bool stands_free(double place) const;
    void drift(const std::vector<double>& pilasters, double head) const;
    double high_at(double place, const std::vector<double>& pilasters, double head) const;
    // Where one that stands so far out ends in the corners of the room
    double begin_of(double out) const { return run_.from + run_.begins * out; }
    double end_of(double out) const { return run_.to - run_.ends * out; }

    double own_;
};

// The courses use the same cuts and tones as the boulders below. The joints shift by half a stone in alternate rows.
void DunesWall::stones(double from, double to, double low, double high) const {
    if (to - from < 1) return;
    constexpr StoneCut kSandstone{StoneCut::kHewn, 2.7, 1.6, 1.9, 2.2, 0.8, 0.10, 0.15, 0.8, 0.33, false, 0.82};
    const int count = std::max(1, static_cast<int>(std::lround((high - low) / kTall)));
    std::vector<WallCourse> courses;
    for (int i = 0; i < count; i++) {
        courses.push_back({double(i) / count, double(i + 1) / count, kLong, kSandstone, 3, 4, 0.0, 0.40, i % 2 == 1});
    }
    StoreyMason::stones({{courses.data(), count}, low, high - low, kBack, 0, 1, 0.94}, from, to);
}

void DunesWall::wall(const Bay& bay, bool is_open) const {
    constexpr double kLow = -0.5, kHigh = kBeam + 1;
    if (is_open) {
        stones(bay.from, bay.middle - kHollow, kLow, kHollowHigh);
        stones(bay.middle + kHollow, bay.to, kLow, kHollowHigh);
        return stones(bay.from, bay.to, kHollowHigh, kHigh);
    }
    if (bay.over != Mark::kWindow) return stones(bay.from, bay.to, kLow, kHigh);
    stones(bay.from, bay.middle - kGap, kLow, kGapHigh);
    stones(bay.middle + kGap, bay.to, kLow, kGapHigh);
    stones(bay.from, bay.to, kGapHigh, kHigh);
    gap(bay.middle);
}

// Two half stones have fallen out, one over the other. Behind them it is morning.
void DunesWall::gap(double place) const {
    const double middle = right_of(place), far = kBack - kGapDeep;
    Modeller model = at(1.0);
    model.surface(1, 1, glow(PaintBox::kWarmCream), [&](double across, double below) { return Vector{middle + kGap * (across * 2 - 1), far, kGapHigh + (kGapLow - kGapHigh) * below}; });
    for (const int side : {-1, 1}) {
        model.surface(1, 2, stone(4, 1.15), [&](double across, double below) {
            const double wave = 0.5 * std::sin(below * 9 + side);
            return Vector{middle + side * (kGap + wave), side < 0 ? kBack + (far - kBack) * across : far + (kBack - far) * across, kGapHigh + (kGapLow - kGapHigh) * below};
        });
    }
    model.surface(1, 1, sand(1.2), [&](double across, double below) { return Vector{middle + kGap * (across * 2 - 1), far + (kBack + 0.6 - far) * below, kGapLow + 2.4 * (1 - below)}; });
}

// Somebody of the same stone, whom one finds behind the wall where that has fallen in: up to the nose in the sand, with closed lids below heavy brows and a band around
// its forehead. Over one of its brows it is broken off.
void DunesWall::head(double place, double sand_there) const {
    constexpr double kAxis = -13, kDeep = 14, kTop = 39, kEye = 14, kApart = 8.6, kWay = 1.85;  // where it stands and how deep it is, and the angle that one sees
    const double middle = right_of(place);
    hollow(place, sand_there);
    const auto wide_at = [](double z) { return kFace * std::pow(std::max(1 - std::pow(std::max(z - 7, 0.0) / (kTop - 7), 2.6), 0.0), 0.5) * (1 - 0.0022 * std::pow(std::min(z - 7, 0.0), 2)); };
    const auto lid = [](double beside) { return kEye - 0.9 + 0.045 * beside * beside; };
    const auto out_of = [&](double x, double z) {
        const double aside = std::fabs(x), beside = aside - kApart;
        // The brows are drawn down to the nose, and below them it goes in at once.
        const double brow = 20 + 0.9 * std::cos(std::clamp(beside / 9, -1.5, 1.5)) - 0.9 * bell(aside / 2), over = z - brow;
        double out = 1.9 * bell(over > 0 ? over / 3.4 : over / 0.9) * bell(beside / 9.5);
        out -= 2.7 * bell(beside / 5.6) * bell((z - kEye - 1.6) / 3.0);
        const double ball = 1 - std::pow(beside / 6.6, 2) - std::pow((z - kEye) / 4.3, 2), line = lid(beside);
        if (ball > 0) out += 1.65 * std::sqrt(ball);
        out -= 0.35 * bell((z - line) / 0.55) * (std::fabs(beside) < 7 ? 1 : 0);
        const double down = std::clamp((20.5 - z) / 15, 0.0, 1.2);
        out += (0.9 + 5.0 * down) * bell(aside / (1.7 + 2.0 * down)) * (z < 21 ? 1 : bell((z - 21) / 2));
        if (z > 22.5 && z < 28.5) out += 1.1;
        if (z > 24 && z < 27) out -= 0.5;
        if (z >= 28.5) out += 0.55 * std::cos(x * 1.25);  // its hair
        return out;
    };
    Modeller model = at(1.0);
    const int columns = site_.fine ? 44 : 26, rows = site_.fine ? 34 : 23;
    const auto face = [&](double angle, double z) {
        const double wide = std::max(wide_at(z), 0.4), x = wide * std::sin(angle);
        const double more = std::cos(angle) > 0 ? out_of(x, z) * std::cos(angle) : 0, far = wide / kFace;
        Vector at{x + more * std::sin(angle), kAxis + kDeep * far * std::cos(angle) + more, z};
        // The plane along which it has broken
        const double rough = 0.9 * std::sin(at.x * 0.9 + at.z * 0.5) + 0.7 * std::sin(at.x * 0.37 - at.z * 1.1), beyond = 0.55 * at.x + 0.80 * at.z + 0.22 * (at.y - kAxis) - 28.5 - rough;
        if (beyond > 0) at = at - Vector{0.55, 0.22, 0.80} * beyond;
        // Turn out of the west wall and tilt up, so both eyes clear the lip of the sand.
        const double across = 0.68 * at.x, up = at.z - kEye, high = 13.0 + 0.72 * up + 0.72 * at.y;
        // The base ends inside the drift, above the room below.
        return Vector{middle + 0.72 * across + 0.52 * up - 0.48 * at.y,
                      std::min(-4.3 + 0.69 * across - 0.40 * up + 0.44 * at.y, 2.8),
                      high < 2 ? 2 + (high - 2) * 0.12 : high};
    };
    model.surface(columns, rows, stone(3, 1.18), [&](double across, double below) {
        const double angle = (across * 2 - 1) * kWay, low = sand_there - 0.6 + 2.2 * (1 - std::cos(angle));
        return face(angle, kTop - 0.2 + (low - kTop) * below);
    });
    // The thin joint between the lids follows their curve, even in the coarser carving.
    for (const int side : {-1, 1}) {
        model.surface(12, 1, stone(1, 0.44), [&](double across, double below) {
            const double beside = (across - 0.5) * 12.4, x = side * kApart + beside;
            const double z = lid(beside) + (0.5 - below) * 1.6 * (1 - beside * beside / 40);
            Vector edge = face(std::asin(x / wide_at(z)), z);
            edge.y += 0.32;
            edge.z += 0.56;
            return edge;
        });
    }
}

// A piece of the wall has fallen in, and behind it is nothing but the dark.
void DunesWall::hollow(double place, double sand_there) const {
    const double middle = right_of(place);
    const Paint dark = plum(0.10);
    constexpr double kFar = kBack - 26;
    at(1.0).surface(1, 1, dark, [&](double across, double below) { return Vector{middle + kHollow * (across * 2 - 1), kFar, kHollowHigh * (1 - below) - 2 * below}; });
    for (const int side : {-1, 1}) {
        at(0.8).surface(3, 1, stone(2, 0.8), [&](double across, double below) {
            const double in = side < 0 ? across : 1 - across;
            return Vector{middle + side * (kHollow - 1.2 * in), kBack + (kFar - kBack) * in, kHollowHigh * (1 - below) - 2 * below};
        });
    }
    // The sand goes on into it, and up a little.
    at(1.0).surface(site_.fine ? 6 : 2, 2, sand(0.96), [&](double across, double below) {
        return Vector{middle + kHollow * (across * 2 - 1), kFar + (kBack - 1 - kFar) * below, sand_there + 6 * (1 - below) + 0.8 * std::sin(across * 7) * (1 - below)};
    });
}

// Around a corner that reaches into the room both walls end on a square post. It stands over that of the wall below.
void DunesWall::post(bool last) const {
    constexpr double kThick = 9, kBefore = 4.8;
    const double sign = last ? 1 : -1, outer = (last ? end_of(kBack) : begin_of(kBack)) + sign * kBefore, inner = outer - sign * kThick;
    const double left = std::min(right_of(outer), right_of(inner)), right = left + kThick;
    Modeller model = at(0.9);
    model.block({left, kBack + kBefore - kThick, 0}, {right, kBack + kBefore, kBeam - 5}, 0.7, plum(0.98));
    model.block({left - 1.2, kBack + kBefore - kThick, kBeam - 5}, {right + 1.2, kBack + kBefore + 1.2, kBeam}, 0.7, stone(4, 0.84));
    model.block({left - 1.2, kBack + kBefore - kThick, 0}, {right + 1.2, kBack + kBefore + 1.2, 4}, 0.7, stone(4, 0.84));
}

// Not so close to a corner that it would stand in the next wall, or in the air
bool DunesWall::stands_free(double place) const {
    constexpr double kInner = 11, kOuter = 19;
    return place - run_.from > (run_.begins < 0 ? kOuter : kInner) && run_.to - place > (run_.ends < 0 ? kOuter : kInner);
}

// Half of a fluted column that goes into the wall: a cream slab, a plum ring, the shaft, and a cream head
void DunesWall::pilaster(double place) const {
    const bool stands = std::any_of(site_.marks.begin(), site_.marks.end(), [&](const Mark& mark) { return mark.what == Mark::kPillar && mark.side == run_.side && std::fabs(mark.at - place) < 1; });
    const auto half_round = [](int pieces, int hollows, double deep) {
        Outline plan;
        for (int i = 0; i <= pieces; i++) {
            const double angle = kPi * i / pieces, out = 1 - (hollows ? deep * std::sin(kPi * (i % hollows) / hollows) : 0);
            plan.push_back({-std::cos(angle) * out, std::sin(angle) * out});
        }
        return plan;
    };
    const Outline slab{{-1, 0}, {-1, 0.74}, {-0.7, 1}, {0.7, 1}, {1, 0.74}, {1, 0}}, round = half_round(site_.fine ? 12 : 8, 0, 0), fluted = site_.fine ? half_round(18, 3, 0.16) : half_round(12, 2, 0.13);
    const Paint cream = stone(4, 0.84), dark = plum(0.62), shaft = plum(0.98);
    const double foot = stands ? kHead : 0, neck = kBeam - 11, middle = right_of(place);
    Modeller model = at(0.9);
    const auto at = [&](double high, double more) { return Modeller::Slice{high, kHalf + more, kStands + more}; };
    const auto body = [&](const Outline& plan, const std::vector<Modeller::Slice>& slices, const Paint& paint) { model.pillar(middle, kBack - 0.5, plan, slices, paint); };
    body(slab, {at(foot, 1.6), at(foot + 2.4, 1.6), at(foot + 3.0, 1.0), at(foot + 3.0, 0.1)}, cream);
    body(round, {at(foot + 2.9, 0.8), at(foot + 4.1, 1.2), at(foot + 5.3, 0.9), at(foot + 5.8, -1.3)}, dark);
    body(fluted, {at(foot + 5.6, 0), at(neck, -0.7)}, shaft);
    body(round, {at(neck - 0.2, 0), at(neck + 0.8, 0.5), at(neck + 1.9, 0.1)}, dark);
    body(round, {at(neck + 1.8, -0.5), at(neck + 5.4, 1.2), at(neck + 6.6, 1.4)}, cream);
    body(slab, {at(neck + 6.4, 1.2), at(neck + 7.2, 2.0), at(kBeam - 0.8, 2.0), at(kBeam, 1.5)}, cream);
}

// How high the sand lies at the wall. It is higher in corners, at both sides of a pilaster and around the head.
double DunesWall::high_at(double place, const std::vector<double>& pilasters, double head) const {
    double high = 1.6 + 3.2 * waves(place, 26, own_) + 0.8 * waves(place, 9, own_ + 0.5);
    for (const double pilaster : pilasters) high += stands_free(pilaster) ? 1.5 * bell((place - pilaster) / 7) : 0;
    // In a corner two of them meet.
    const auto meet = [&](double corner, double way) {
        const double near = bell((place - corner) / 13);
        if (way != 0) high += ((way > 0 ? 9.5 : 3.0) - high) * near;
    };
    meet(run_.from, run_.begins);
    meet(run_.to, run_.ends);
    if (head > 0) high += 4.5 * (bell((place - head + kFace) / 8) + bell((place - head - kFace) / 8));
    return high;
}

// A slope of sand from the wall down to the edge of the ledge, over which it hangs a little here and there
void DunesWall::drift(const std::vector<double>& pilasters, double head) const {
    constexpr double kEdge = UpperStorey::kBehind - 0.1;
    const double step = site_.fine ? 4 : 9;
    const int count = std::max(static_cast<int>(std::lround((run_.to - run_.from) / step)), 2);
    const bool west = run_.side == WallFrame::kWest;
    struct Row {
        double out, part, more;  // from the wall, of its height there, and over the ledge
    };
    constexpr Row kFine[] = {{kBack - 1.2, 1.06, 0}, {-2.2, 0.62, 0}, {0.6, 0.24, 0.1}, {kEdge - 0.6, 0.0, 0.3}, {kEdge, 0.0, -1.0}}, kCoarse[] = {{kBack - 1.2, 1.06, 0}, {-0.6, 0.40, 0.1}, {kEdge, 0.0, -0.4}};
    const int rows = site_.fine ? 4 : 2;
    const Row* const over = site_.fine ? kFine : kCoarse;
    at(1.0).surface(count, rows, sand(1.0), [&](double across, double below) {
        const Row& row = over[std::lround(below * rows)];
        const double part = west ? 1 - across : across, from = begin_of(row.out), to = end_of(row.out), place = from + (to - from) * part;
        // The edge is scalloped. At the mitre both walls have the same section.
        const double away = std::clamp(std::min(place - from, to - place) / 12, 0.0, 1.0);
        const double crest = waves(place, 17, own_ + 0.3);
        const double hangs = row.out >= kEdge ? 4.5 * std::max(crest - 0.62, 0.0) / 0.38 : 0;
        const double lip = away * std::max(row.out / kEdge, 0.0);
        return Vector{right_of(place), row.out + lip * (1.45 * crest - 1.05), row.part * high_at(place, pilasters, head) + row.more + lip * (crest - hangs)};
    });
}

// At the far end of the west wall, in one room in eight. Two empty bays can be joined, but never across a pilaster below.
bool DunesWall::has_place(std::vector<Bay>& bays) const {
    if (run_.side != WallFrame::kWest || run_.begins <= 0 || site_.is_dark || (site_.dice >> 9) % 8 != 0) return false;
    const auto north = [](const Run& run) { return run.side == WallFrame::kNorth; };
    if (std::count_if(site_.runs.begin(), site_.runs.end(), north) != 1 || bays.empty() || bays.front().over != Mark::kNothing) return false;
    // Seen too nearly along the wall, the near column hides one eye.
    const Run& across = *std::find_if(site_.runs.begin(), site_.runs.end(), north);
    const double least = site_.walls.is_lower() ? 150 : 4 * kRhythm.wide;
    if (across.to - across.from < least) return false;
    const double from = run_.from + 2, end = from + 2 * kHollow + 6;
    for (const Mark& mark : site_.marks) {
        if (mark.side == run_.side && mark.at >= from && mark.at < end) return false;
    }
    if (bays.front().to < end) {
        if (bays.size() < 2 || bays[1].over != Mark::kNothing || bays[1].to < end) return false;
        bays.front().to = bays[1].to;
        bays.erase(bays.begin() + 1);
    }
    bays.front().from = from;
    bays.front().middle = (from + end) / 2;
    return true;
}

void DunesWall::backing(const std::vector<Bay>& bays, bool has_head) const {
    const double first = bays.empty() ? end_of(kBack) : bays.front().from, last = bays.empty() ? end_of(kBack) : bays.back().to;
    // The joints stop at the two reveals. A continuous backing would close the opening when seen from the side.
    double start = begin_of(kJoints);
    for (size_t i = 0; i < bays.size(); i++) {
        const Bay& bay = bays[i];
        const bool bed = has_head && i == 0;
        if (!bed && bay.over != Mark::kWindow) continue;
        const double half = bed ? kHollow : kGap;
        flat(start, bay.middle - half, -0.5, kBeam + 1, kJoints, plum(0.34));
        flat(bay.middle - half, bay.middle + half, bed ? kHollowHigh : kGapHigh, kBeam + 1, kJoints, plum(0.34));
        start = bay.middle + half;
    }
    flat(start, end_of(kJoints), -0.5, kBeam + 1, kJoints, plum(0.34));
    if (first - begin_of(kBack) > 1) stones(begin_of(kBack), first, -0.5, kBeam + 1);
    if (end_of(kBack) - last > 1) stones(last, end_of(kBack), -0.5, kBeam + 1);

    for (size_t i = 0; i < bays.size(); i++) wall(bays[i], has_head && i == 0);
}

void DunesWall::build(bool front) const {
    std::vector<Bay> bays = lay_bays(run_, site_.marks, kRhythm);
    const bool has_head = has_place(bays);
    if (!front) return backing(bays, has_head);
    const double sleeper = has_head ? bays.front().middle : 0;
    std::vector<double> pilasters;
    for (const Bay& bay : bays) pilasters.push_back(bay.from);
    if (!bays.empty()) pilasters.push_back(bays.back().to);
    finish();
    drift(pilasters, sleeper);
    if (has_head) head(sleeper, high_at(sleeper, pilasters, sleeper));
    if (run_.begins < 0) post(false);
    if (run_.ends < 0) post(true);
    for (const double place : pilasters) {
        if (stands_free(place)) pilaster(place);
    }
    // A heavy beam, and over that the dark
    std::vector<double> places{run_.from};
    places.insert(places.end(), pilasters.begin(), pilasters.end());
    places.push_back(run_.to);
    moulding({{kBeam, kBack + 1.5}, {kBeam, 2.4}, {kBeam + 5, 2.4}, {kBeam + 5.6, 1.2}, {kBeam + 11, 1.2}, {kBeam + 12, 3.2}, {kCornice, 3.6}}, places, stone(3, 0.74));
    moulding({{kCornice, 3.6}, {kCornice + 1, kBack}}, places, plum(0.4));
    // Looking along a recess, one sees beyond the end of the beam. Carry the shadow above it as far as the wall below.
    if (is_north() || run_.ends != 0) return flat(begin_of(kBack), end_of(kBack), kCornice, top(), kBack, stone(2, 0.8));
    // Only the first course still catches a little of the light at the cornice.
    const double from = begin_of(kBack), end = run_.to + UpperStorey::kGoesOn;
    flat(from, end, kCornice, kCornice + kTall, kBack, stone(2, 0.8));
    flat(from, end, kCornice + kTall, top(), kBack, stone(2, 0.8));
}

// Each wall owns its courses and then what stands in front. At a projecting corner the back of a block can be nearer to the other wall.
UpperStorey::Stand stands(const StoreySite& site) {
    UpperStorey::Stand stand{site.runs, {}, {}};
    for (size_t i = 0; i < site.runs.size(); i++) stand.of_part.insert(stand.of_part.end(), 2, i);
    return stand;
}

bool raise(const StoreySite& site, int part, std::vector<Corner>& to) {
    const size_t at = static_cast<size_t>(part) / 2;
    if (at >= site.runs.size()) return false;
    const bool front = part % 2 == 1;
    DunesWall(site, site.runs[at], to).build(front);
    return !front || at + 1 < site.runs.size();
}

// What trickles through a gap has heaped up on the floor below it.
void traces(const StoreySite& site, std::vector<GroundTrace>& to) {
    for (const Mark& mark : site.marks) {
        if (mark.what != Mark::kWindow) continue;
        const bool north = mark.side == WallFrame::kNorth;
        Walls::Place foot;
        if (site.walls.find_foot(north ? mark.at : mark.across, north ? mark.across : mark.at, foot)) to.push_back({GroundTrace::kSand, static_cast<float>(foot.x), static_cast<float>(foot.y), 17, 0.9f, false});
    }
}

// Sun on the inner edges of the gap and the sand below. Only the upper storey takes this light.
std::vector<Lamp> morning(const StoreySite& site) {
    std::vector<Lamp> lights;
    if (site.is_dark) return lights;
    for (const Mark& mark : site.marks) {
        if (mark.what != Mark::kWindow || mark.side != WallFrame::kEast) continue;
        Lamp lamp;
        lamp.x = static_cast<float>(mark.across - 7);
        lamp.y = static_cast<float>(mark.at);
        lamp.z = static_cast<float>(site.walls.base() + site.walls.high() + 13);
        lamp.reach = 35;
        lamp.colour = {2.15f, 1.48f, 0.81f};
        lights.push_back(lamp);
    }
    return lights;
}

constexpr Hall make_hall() {
    Hall hall;
    // The ledge reflects some light into the deep recesses beside narrow rooms.
    hall.surround = [](const StoreySite& site, int part, std::vector<Corner>& to) { return lay_slabs(site, part, 44, to); };
    hall.stands = stands;
    hall.raise = raise;
    hall.traces = traces;
    hall.lights = morning;
    hall.windows = RoomWindow::kGap;
    hall.carries = 1.23;
    hall.back = {0.009f, 0.005f, 0.004f};
    return hall;
}

}  // namespace

const Hall& hall_of_the_dunes() {
    static constexpr Hall kHall = make_hall();
    return kHall;
}

}  // namespace beyond
