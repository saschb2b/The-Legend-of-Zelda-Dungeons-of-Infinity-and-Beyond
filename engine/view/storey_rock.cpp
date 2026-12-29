#include "view/storey_rock.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <memory>
#include <optional>
#include <utility>

#include "view/corner_light.h"
#include "view/fangs.h"
#include "view/fires.h"
#include "view/hall.h"
#include "view/openings.h"
#include "view/rock_shelves.h"
#include "view/storey_mason.h"
#include "view/veins.h"
#include "view/wall_mass.h"

namespace beyond {

namespace {

using Run = UpperStorey::Run;
using Mark = UpperStorey::Mark;

double mix(double a, double b, double part) { return a + (b - a) * part; }

constexpr double kBack = Fang::kBack, kReach = Vein::kReach;
constexpr double kBefore = 0.30;  // Most of the light stays inside the seam.

// Where all rocks of a room are, and what glows between them: the first parts of the storey find that out for the others (StoreySite::notes).
struct RockPlan {
    struct Wall {
        std::vector<FangRow> rows;
        Veins veins;
    };
    std::vector<Wall> walls;
    std::vector<std::vector<WallMass::Place>> bands;  // Until their shade is laid, before the walls rise.
};

class RockWall : public StoreyMason {
public:
    RockWall(const StoreySite& site, const Run& run, const RockPlan::Wall& plan, std::vector<Corner>& to)
        : StoreyMason(site, run, to, {0.0050, 0.030, 0.06}), rows_(plan.rows), veins_(plan.veins), cleft_(cleft_in(site, run)) {}
    // Each of them takes about as long as there is time for in one step.
    static int portions(const StoreySite& site, const std::vector<FangRow>& rows) { return kFixed + static_cast<int>(some_at_once(site, rows).size()); }
    void lay(int portion) const;

private:
    enum { kDark, kLedge, kRocks, kFixed };  // two portions under the layers, and one on the ledge before them
    struct Some {
        size_t row;
        int from, to;  // of its rocks in the order in which they are drawn
    };
    static std::vector<Some> some_at_once(const StoreySite& site, const std::vector<FangRow>& rows);
    enum Detail { kFar, kPlain, kFine };  // from three faces of a rock to all of them
    static Detail detail_of(const StoreySite& site, const FangRow& row);
    void lay_row(const FangRow& row, int from, int to) const;
    using Lit = std::array<double, 4>;    // how much light each corner of a face has, around it
    void face(const Vector& a, const Vector& b, const Vector& c, const Vector& d, const Paint& paint, const Lit& lit) const;
    void face(const Vector& a, const Vector& b, const Vector& c, const Paint& paint, const std::array<double, 3>& lit) const;
    void rock(const Fang& fang, Detail detail) const;
    void stump(const Fang& fang) const;
    void behind() const;
    void ledge() const;
    void split(const Cleft& cleft) const;
    void shoulders(const Cleft& cleft) const;
    void drift(const Cleft& cleft) const;
    void lips(const Vein& vein) const;
    void vein(const Vein& vein) const;
    void cracks() const;
    void stall_lamp(double x) const;
    struct Place { double left, right, foot, top; };  // of what was laid there
    void light_by(const Place& place, size_t first, double part) const;
    double back_end(bool at_its_end) const;

    const std::vector<FangRow>& rows_;
    const Veins& veins_;
    const std::optional<Cleft> cleft_;
};

std::vector<RockWall::Some> RockWall::some_at_once(const StoreySite& site, const std::vector<FangRow>& rows) {
    std::vector<Some> all;
    for (size_t i = 0; i < rows.size(); i++) {
        const Detail detail = detail_of(site, rows[i]);
        const int count = static_cast<int>(rows[i].fangs.size()), most = detail == kFine ? 12 : 40;
        for (int from = 0; from < count; from += most) all.push_back({i, from, std::min(from + most, count)});
        if (detail == kFar) break;  // All rows above that come with it.
    }
    return all;
}

// Further up it is too dark to see how an edge is broken, and then whether there is any.
RockWall::Detail RockWall::detail_of(const StoreySite& site, const FangRow& row) {
    const double near = site.fine ? 60 : -1, far_up = site.fine ? 100 : 36;
    return row.low >= far_up ? kFar : row.low < near ? kFine : kPlain;
}

// In a corner it goes a little into the other wall, so that no gap is left there.
double RockWall::back_end(bool at_its_end) const {
    constexpr double kInto = 0.2 - kBack;
    return at_its_end ? run_.to + (run_.ends > 0 ? kInto : 0) : run_.from - (run_.begins > 0 ? kInto : 0);
}

// Its upper left corner first, and then to the right, down and back
void RockWall::face(const Vector& a, const Vector& b, const Vector& c, const Vector& d, const Paint& paint, const Lit& lit) const {
    const size_t first = to_.size();
    at(0.86).surface(1, 1, paint, [&](double across, double below) { return below < 0.5 ? (across < 0.5 ? a : b) : (across < 0.5 ? d : c); });
    const double by_corner[] = {lit[0], lit[1], lit[3], lit[2]};  // in the order in which Modeller puts them
    size_t at = 0;
    darken(to_, first, [&](const Corner&) { return by_corner[at++ % 4]; });
}
void RockWall::face(const Vector& a, const Vector& b, const Vector& c, const Paint& paint, const std::array<double, 3>& lit) const {
    face(a, b, c, (a + c) * 0.5, paint, {lit[0], lit[1], lit[2], (lit[0] + lit[2]) / 2});
}

// A layer breaks across its thickness. The broad front has a shoulder at either end, then a short bevel where pieces have broken away.
// Each strip has the same corners as the next one, including where the lower edge leans a different way.
void RockWall::rock(const Fang& fang, Detail detail) const {
    const RockLots any(fang.seed, site_.dice);
    const double wide = fang.to - fang.from, left = left_end(fang.from, fang.to), high = fang.top - fang.foot;
    if (wide < 0.1) return;
    const bool cold = fang.beside && !site_.is_dark;
    const double own = mix(0.72, 1.12, any(15)), slant = std::clamp(fang.slant, -0.22 * high, 0.22 * high);
    const Paint front = own_stone(own, any(36)), edge = own_stone(1.13 * own, any(36)), shade = own_stone(0.52 * own, any(36));
    const Paint top = cold ? painted(PaintBox::kSnow, Matter::kSand, 0.80, 1) : front;
    struct Section { Vector back, rim, bevel, waist, foot; };
    const int count = detail == kFar ? (site_.fine ? 1 : 2) : detail == kPlain ? 3 : 5;
    const auto section = [&](int i) {
        const int seed = 60 + i * 8;
        const bool end = !i || i == count;
        const double t = i == 0 ? 0 : i == count ? 1 : count == 2 ? 0.5 + any.around(seed, 0.16) : i == 1 ? 0.12 : i == count - 1 ? 0.87 : (i + any.around(seed, 0.23)) / count;
        const double x = left + t * wide, z = fang.top + (2 * t - 1) * slant + high * any.around(seed + 1, 0.058);
        const double reach = (fang.out - kBack) * (end && count > 1 ? mix(0.04, 0.25, any(seed + 2)) : mix(0.62, 1, any(seed + 2)));
        const double out = kBack + reach, chip = std::min(high * 0.14, mix(0.45, 1.95, any(seed + 3)));
        const double shift = end ? 0 : std::min(wide * 0.06, 3.0) * (any(seed + 4) * 2 - 1);
        const double low = std::max(0.08, fang.foot + any.around(seed + 5, 0.08 * high));
        return Section{{x, kBack - 0.2, z + any.around(seed + 6, 0.6)}, {x, out - 0.24 * chip, z},
                       {x + shift * 0.18, out, z - chip}, {x + shift, out - reach * any(seed + 7) * 0.34, mix(low, z, 0.46)},
                       {x + shift * 0.6, out - reach * mix(0.12, 0.40, any(seed)), low}};
    };
    Section a = section(0);
    for (int i = 1; i <= count; i++) {
        const Section b = section(i);
        const bool broken = count > 2 && (i == 1 || i == count);
        const Paint& side = broken && site_.fine ? shade : front;
        if (detail == kFine) {
            // The bed has shifted along this fracture. A sloping lip takes the light over the recessed stone.
            const auto under = [](const Section& one) { return one.waist + (one.foot - one.waist) * 0.18 - Vector{0, 0.62, 0}; };
            face(under(a), under(b), b.foot, a.foot, side, {0.58, 0.58, 0.29, 0.34});
            face(a.waist, b.waist, under(b), under(a), shade, {0.84, 0.84, 0.46, 0.46});
            face(a.bevel, b.bevel, b.waist, a.waist, side, {0.94, 0.94, 0.80, 0.80});
        } else {
            // In Low let the broad faces turn into and away from the light even where there is no bevel left.
            const Vector normal = unit(cross(b.bevel - a.bevel, a.foot - a.bevel));
            const double light = site_.fine ? 1 : std::clamp(0.86 - 1.14 * normal.x + 0.72 * normal.z, 0.38, 1.06);
            face(a.bevel, b.bevel, b.foot, a.foot, side, {0.94 * light, 0.94 * light, 0.40 * light, 0.40 * light});
        }
        if (detail != kFar) {
            face(a.rim, b.rim, b.bevel, a.bevel, broken ? front : edge, {1, 1, 0.90, 0.90});
            face(a.back, b.back, b.rim, a.rim, top, {0.48, 0.48, 0.96, 0.96});
        }
        a = b;
    }
}

// A few smaller stones at the foot of the break, with a flat face where they have split off.
void RockWall::stump(const Fang& fang) const {
    const RockLots any(fang.seed, site_.dice);
    const double middle = left_end(fang.from, fang.to) + (fang.to - fang.from) / 2;
    for (int i = 0; i < (site_.fine ? 3 : 1); i++) {
        const int seed = 100 + i * 8;
        const double x = middle + any.around(seed, 5), half = mix(0.8, 3.8, any(seed + 1)), out = mix(1.3, 3.2, any(seed + 2));
        const double z = 0.8 + half * mix(0.34, 0.80, any(seed + 3));
        const Vector a{x - half, out - 0.5, 0.2}, b{x + half, out, 0.2}, c{x + half * 0.52, out, z * 0.72}, d{x - half * 0.72, out - 0.3, z};
        face(d, c, b, a, own_stone(0.78, any(seed + 4)), {0.8, 0.8, 0.38, 0.38});
        face({x - half * 0.33, out - 1, z}, {x + half * 0.6, out - 1.3, z * 0.84}, c, d, stone(3), {0.6, 0.65, 1, 1});
    }
}

// Broken rock far back, all but lost in the dark. One sees it where two of the others leave a gap, and best where a vein runs over it.
void RockWall::behind() const {
    const double wide = site_.fine ? 11 : 17, tall = site_.fine ? 9 : 14, until = site_.fine ? 64 : 42, from = back_end(false), to = back_end(true);
    const int columns = std::max(static_cast<int>(std::lround((to - from) / wide)), 1), rows = static_cast<int>(std::lround(until / tall));
    const RockLots any(static_cast<int>(std::lround(run_.at)) * 4 + run_.side + 9000, site_.dice);
    const auto place = [&](int column, int row) {
        const int seed = (row * 64 + column) * 4;
        const bool inside = column > 0 && column < columns;
        const double along = mix(from, to, static_cast<double>(column) / columns) + (inside ? any.around(seed, 0.34 * wide) : 0);
        return Vector{right_of(along), kBack - 0.1 - (inside ? any(seed + 1) * 1.8 : 0), row * tall + (row > 0 ? any.around(seed + 2, 0.32 * tall) : 0)};
    };
    const bool west = run_.side == WallFrame::kWest;
    for (int i = 0; i < columns; i++) {
        const int left = west ? columns - i : i, right = west ? left - 1 : left + 1;
        const size_t first = to_.size();
        for (int row = 0; row < rows; row++) {
            const double fades = 1 - static_cast<double>(row) / rows, next = 1 - static_cast<double>(row + 1) / rows;
            face(place(left, row + 1), place(right, row + 1), place(right, row), place(left, row), stone(2, mix(0.56, 0.78, any((row * 64 + i) * 4 + 3))), {next, next, fades, fades});
        }
        light_by({place(left, 0).x - wide, place(right, 0).x + wide, 0, until + tall}, first, 1);
    }
}

// Nobody has laid it: it has cracked across at any angle, each piece has sunk or tilted by itself, and some have fallen.
void RockWall::ledge() const {
    constexpr double kFront = UpperStorey::kBehind + 1.25, kCorner = kFront + 0.2, kAsideMost = 3.2;
    moulding({{0.04, kFront}, {0.42, kFront - 0.35}, {0.18, kBack - 0.15}}, {run_.from, run_.to}, stone(2, 0.77));  // a little into the back, so that nothing is open there
    const RockLots any(static_cast<int>(std::lround(run_.at)) * 4 + run_.side + 7000, site_.dice);
    const double begin = left_end(run_.from, run_.to), end = begin + run_.to - run_.from, first = begin + kCorner, last = end - kCorner;
    struct Crack { double back, front; };  // where it begins and ends
    Crack before{first, first};
    for (int i = 16; before.back < last && before.front < last; i += 16) {
        const double middle = (before.back + before.front) / 2 + (site_.fine ? 9 : 16) * mix(0.4, 1.7, any(i)), slant = any.around(i + 1, kAsideMost);
        const bool is_last = middle + kAsideMost + 4 > last;
        const Crack after = is_last ? Crack{last, last} : Crack{middle + slant, middle - slant};
        const double high = mix(0.15, 1.5, any(i + 2)), own = mix(0.76, 1.10, any(i + 3)), leans = any.around(i + 4, 0.45), wide = mix(0.12, 0.5, any(i + 5));
        const auto back = [&](int which) { return mix(-1.3, 0.3, any(i + which)); };
        const auto front = [&](int which) { return mix(1.5, 3.0, any(i + which)); };
        const Vector at[] = {{before.back + wide, back(6), std::max(high - leans, 0.1)}, {after.back - wide, back(7), std::max(high + leans, 0.1)},
                             {after.front - wide, front(8), std::max(high * 0.7 + leans, 0.1)}, {before.front + wide, front(9), std::max(high * 0.7 - leans, 0.1)}};
        if (any(i + 10) > 0.10 && at[1].x - at[0].x > 1 && at[2].x - at[3].x > 1) {
            const Vector foot[] = {{at[3].x + 0.1, at[3].y + 0.45, 0.06}, {at[2].x - 0.1, at[2].y + 0.45, 0.06}};
            // A crack goes across some of them.
            const bool whole = any(i + 11) < 0.5;
            const Paint paint = stone(any(i + 12) < 0.35 ? 3 : 2, 0.84 * own), other = stone(2, 0.84 * own * mix(0.80, 1.1, any(i + 13)));
            face(at[0], at[1], at[2], paint, {0.6, 0.66, 1});
            face(at[0], at[2], at[3], whole ? paint : other, {0.6, 1, 0.95});
            if (site_.fine) face(at[3], at[2], foot[1], foot[0], stone(2, 0.80 * own), {0.9, 0.9, 0.55, 0.55});
        }
        before = after;
    }
}

// Between two shoulders of rock one looks into the mountain: snow lies on its floor, and the further back a rock hangs in there the more it has of the light that falls in
// from above. Behind all of them is its far side. One sees no sky, for that one looks down too steeply. In a dark room it is as black as all of the rock.
void RockWall::split(const Cleft& cleft) const {
    constexpr double kDeep = 7, kSteep = 1.48;  // how much higher in the picture something lies that is one further back
    constexpr double kFloor = Cleft::kFoot + kSteep * kDeep;
    const RockLots any(static_cast<int>(std::lround(cleft.at)), site_.dice);
    const bool dark = site_.is_dark;
    constexpr double kTall = Cleft::kTop - Cleft::kFoot;
    // Something as far back as this, where one sees it: as if it stood in the front of the cleft.
    const auto behind = [&](double across, double up, double deep) { return Vector{across, kBack - deep, std::max(up - kSteep * deep, 0.1)}; };
    const auto day = [&](PaintBox::Colour colour) { return dark ? stone(0, 0.30) : steady_glow(colour, 1); };
    const auto lit = [&](double a, double b, double c, double d) { return dark ? Lit{1, 1, 1, 1} : Lit{a, b, c, d}; };

    const int rows = site_.fine ? 10 : 4;
    const auto line_of = [&](int i) { return mix(kFloor - 2, Cleft::kTop, std::pow(static_cast<double>(i) / rows, 1.2)); };
    for (int i = 0; i < rows; i++) {
        const double low = line_of(i), high = line_of(i + 1);
        const auto [left, right] = cleft.edges(low);
        const auto [over_left, over_right] = cleft.edges(high);
        const double lean = any.around(12 + i, 0.08), under = mix(0.56, 0.66, any(i)) * Cleft::light(low), over = mix(0.56, 0.66, any(i + 1)) * Cleft::light(high);
        face(behind(over_left, high, kDeep), behind(over_right, high, kDeep), behind(right, low, kDeep), behind(left, low, kDeep), day(PaintBox::kIce), lit(over * (1 - lean), over * (1 + lean), under * (1 + lean), under * (1 - lean)));
    }
    if (!dark) {
        const auto [left, right] = cleft.edges(kFloor);
        const auto [near_left, near_right] = cleft.edges(Cleft::kFoot);
        const double middle = mix(left, right, mix(0.35, 0.65, any(28)));
        const Vector front = {(near_left + near_right) / 2, kBack, Cleft::kFoot};
        face(behind(left, kFloor + 1.5, kDeep), behind(middle, kFloor - 1, kDeep), front, day(PaintBox::kSnow), {0.62, 0.80, 0.52});
        face(behind(middle, kFloor - 1, kDeep), behind(right, kFloor + 0.8, kDeep), front, day(PaintBox::kSnow), {0.80, 0.55, 0.44});
    }
    // They hang there as in all of the tower: flat on top, and falling back to a point below.
    struct Layer { double deep, reach, above, below; };
    constexpr Layer kLayers[] = {{4.6, 0.46, 0.24, 0.13}, {2.0, 0.27, 0.095, 0.040}};
    constexpr double kPast = -0.30;  // of its width: behind the shoulders, which are laid later
    for (size_t k = 0; k < (site_.fine ? std::size(kLayers) : 1); k++) {
        const Layer& layer = kLayers[k];
        const int count = site_.fine ? 8 : 4;
        for (const int way : {-1, 1}) {
            const int own = 100 + static_cast<int>(k) * 64 + (way > 0 ? 32 : 0);
            const auto line = [&](int i) { return Cleft::kFoot + kTall * std::pow((i + (i > 0 && i < count ? any.around(own + i, 0.3) : 0)) / count, 1.3); };
            for (int i = 0; i < count; i++) {
                const double low = line(i), high = line(i + 1);
                const auto edge = [&](double up, double part) {
                    const auto [left, right] = cleft.edges(up);
                    return way < 0 ? mix(left, right, part) : mix(right, left, part);
                };
                const double reach = layer.reach * mix(0.6, 1.15, any(own + 8 + i)), drop = (high - low) * mix(0.08, 0.30, any(own + 16 + i)), tone = mix(0.8, 1.2, any(own + 24 + i));
                const Vector root = behind(edge(high, kPast), high, layer.deep), tip = behind(edge(high - drop, reach), high - drop, layer.deep), point = behind(edge(low, reach * 0.12), low, layer.deep),
                             foot = behind(edge(low, kPast), low, layer.deep);
                const double left = Cleft::light(high), above = layer.above * tone * left, below = layer.below * tone * left;
                if (way < 0) face(root, tip, point, foot, day(PaintBox::kIce), lit(above * 0.8, above, below, below * 0.8));
                else face(tip, root, foot, point, day(PaintBox::kIce), lit(above, above * 0.8, below * 0.8, below));
            }
        }
    }
}

// The rock is broken open there: two slabs of it stand a little out of the wall, and their edges beside the cleft have some of its light.
void RockWall::shoulders(const Cleft& cleft) const {
    const int rows = site_.fine ? 11 : 5;
    const RockLots any(static_cast<int>(std::lround(cleft.at)) + 256, site_.dice);
    using Line = std::array<Vector, 4>;  // from the cleft to the wall beside it
    for (const int way : {-1, 1}) {
        std::vector<Line> lines;
        for (int i = 0; i <= rows; i++) {
            // Its lower part is what one sees in most rooms.
            const double part = std::pow(static_cast<double>(i) / rows, 1.4), up = Cleft::kTop * part, rough = i > 0 ? std::min(3.4, 0.6 + up * 0.14) : 0;
            const std::pair<double, double> edges = cleft.edges(up);
            const double edge = way < 0 ? edges.first : edges.second;
            const auto own = [&](int which) { return any(i * 32 + (way > 0 ? 16 : 0) + which); };
            const auto spot = [&](double beside, double out, int which) { return Vector{edge + way * beside, out, up + rough * (own(which) - 0.5)}; };
            const double narrow = 1 - 0.45 * std::min(2 * part, 1.0), out = mix(1.0, 2.7, own(0));
            lines.push_back({spot(-0.4, kBack, 1), spot(mix(0.4, 1.4, own(2)), out, 3), spot(mix(4, 8, own(4)) * narrow, out * mix(0.5, 1.1, own(5)), 6), spot(mix(11, 17, own(7)) * narrow, kBack + 0.1, 8)});
        }
        for (int i = 0; i < rows; i++) {
            const Line &low = lines[static_cast<size_t>(i)], &high = lines[static_cast<size_t>(i) + 1];
            const auto lay = [&](size_t at, const Paint& paint, double near, double far) {
                if (way < 0) face(high[at + 1], high[at], low[at], low[at + 1], paint, {far, near, near, far});
                else face(high[at], high[at + 1], low[at + 1], low[at], paint, {near, far, far, near});
            };
            const double own = mix(0.78, 1.08, any(i * 32 + (way > 0 ? 16 : 0) + 9));
            lay(2, stone(1, 0.95 * own), 0.8, 0.3);
            lay(1, stone(any(i * 32 + (way > 0 ? 16 : 0) + 10) < 0.4 ? 3 : 2, 0.80 * own), 0.9, 0.9);
            if (site_.is_dark) lay(0, stone(1, 0.5), 1, 1);
            else lay(0, steady_glow(PaintBox::kIce, Cleft::light(Cleft::kTop * std::pow((i + 0.5) / rows, 1.4))), 0.06, way < 0 ? 0.10 : 0.17);
        }
    }
}

// Snow that has blown in: highest in the foot of the cleft, and along the back of the ledge further to one side than to the other
void RockWall::drift(const Cleft& cleft) const {
    if (site_.is_dark) return;
    const auto [left, right] = cleft.edges(0);
    const RockLots any(static_cast<int>(std::lround(cleft.at)) + 512, site_.dice);
    const double middle = (left + right) / 2, way = any(0) < 0.5 ? 1 : -1, near = mix(6, 9, any(1)), far = mix(17, 27, any(2));
    const int count = site_.fine ? 12 : 6;
    const double second = mix(0.56, 0.68, any(3)), lower = mix(0.24, 0.42, any(4));
    const auto heap = [](double aside) {
        const double rest = 1 - std::min(aside * aside, 1.0);
        return rest * rest;
    };
    std::vector<Vector> back, crest, front;
    for (int i = 0; i <= count; i++) {
        const double at = mix(-near, far, static_cast<double>(i) / count);
        // One heap before the cleft, and a lower one beside it. Both of them end flat, as what the wind has laid down.
        const double full = heap(at < 0 ? at / near : at / (0.55 * far)) + lower * heap((at / far - second) / (1 - second)), out = std::sqrt(std::min(1.6 * full, 1.0)) * mix(0.8, 1, any(60 + i));
        back.push_back({middle + way * at, kBack, 0.07 + 4.2 * full});
        crest.push_back({middle + way * at, mix(kBack, 1.2, out), 0.07 + 2.4 * full});
        front.push_back({middle + way * at, mix(kBack + 0.1, 3.0, out), 0.07});
    }
    if (way < 0) std::reverse(back.begin(), back.end()), std::reverse(crest.begin(), crest.end()), std::reverse(front.begin(), front.end());
    for (size_t i = 0; i < static_cast<size_t>(count); i++) {
        const Paint snow = painted(PaintBox::kSnow, Matter::kSand, mix(0.70, 0.78, any(100 + static_cast<int>(i))), 1);
        face(back[i], back[i + 1], crest[i + 1], crest[i], snow, {0.86, 0.86, 1, 1});
        face(crest[i], crest[i + 1], front[i + 1], front[i], snow, {1, 1, 0.62, 0.62});
    }
}

// A deep cut between shelves. The upper and lower lips catch most light on their inward faces.
// From there the stone rolls back to meet the layer. The seam itself stays behind the two edges.
void RockWall::lips(const Vein& vein) const {
    struct Lip { Vector inside, edge, outside; };
    for (const int side : {-1, 1}) {
        const auto lip = [&](const Vein::End& end) {
            const RockLots any(static_cast<int>(std::lround(16 * end.at.x)) * 2 + side, site_.dice);
            const double half = end.wide * 0.5, deep = mix(0.36, 1.18, any(1)), rise = side > 0 ? 1.75 : 0.38;
            const auto at = [&](double out, double up) { return Vector{end.at.x, end.at.y + out - (is_north() ? 0 : 0.83 * side * half), std::max(0.2, end.at.z + side * (half + up))}; };
            if (!is_north()) {
                const double reach = mix(2.4, 5.8, any(3)) * (0.42 + end.hot);
                return Lip{at(0, 0), at(-side * 0.35 * deep, deep), at(-side * 0.48 * reach, reach)};
            }
            return Lip{at(0, 0), at(deep, deep * rise + any(2) * 0.65), at(0.12, mix(2.8, 6.6, any(3)))};
        };
        const Lip a = lip(vein.from), b = lip(vein.to);
        const auto band = [&](Vector left, Vector right, Vector below_left, Vector below_right, double high, double low) {
            const size_t first = to_.size();
            if (side > 0) face(left, right, below_right, below_left, stone(2), {0.68, 0.68, 0.55, 0.55});
            else face(below_left, below_right, right, left, stone(2), {0.55, 0.55, 0.68, 0.68});
            lit(first, [&](const Vector& at, const Vector&) {
                const bool first_end = std::fabs(at.x - left.x) < 0.1;
                return (first_end ? vein.from.hot : vein.to.hot) * (std::fabs(at.z - (first_end ? left : right).z) < 0.01 ? high : low);
            });
        };
        const double edge = is_north() ? 0.25 : 0.48;
        band(a.outside, b.outside, a.edge, b.edge, 0, edge);
        band(a.edge, b.edge, a.inside, b.inside, edge, 0.95);
    }
}

void RockWall::vein(const Vein& vein) const {
    const size_t first = to_.size();
    at(1).surface(1, 1, glow(PaintBox::kPumpkin, Vein::is_hot(site_) ? 1 : 0.94), [&](double across, double below) {
        const Vein::End& end = below < 0.5 ? vein.from : vein.to;
        const double above = (0.5 - across) * end.wide;
        return end.at + Vector{0, is_north() ? 0 : -0.83 * above, above};
    });
    size_t i = 0;
    darken(to_, first, [&](const Corner&) { return i++ % 4 < 2 ? vein.from.hot : vein.to.hot; });
}

// Most rocks are near none of them.
void RockWall::light_by(const Place& place, size_t first, double part) const {
    std::vector<Veins::Stretch> near;
    for (const Veins::Stretch& one : veins_.light) {
        const bool beside = std::min(one.from.x, one.to.x) > place.right + kReach || std::max(one.from.x, one.to.x) < place.left - kReach;
        if (!beside && std::min(one.from.z, one.to.z) < place.top + kReach && std::max(one.from.z, one.to.z) > place.foot - kReach) near.push_back(one);
    }
    if (near.empty()) return;
    // Much weaker than the veins themselves: a large rock that is as red as they are would be the brightest thing in a dark room.
    const double strong = part * (Vein::is_hot(site_) ? 0.80 : 0.68);
    // The back of a rock looks right into one, and in the north one sees it as a long thin line. Across a vein that would be a cross.
    const auto flat_on = [&](const Vector& facing) {
        constexpr Vector kViewer{0, 0.559, 0.829};
        constexpr double kEdge = 0.3, kLeast = 0.25;
        const double seen = std::clamp(dot(facing, kViewer) / kEdge, 0.0, 1.0);
        return is_north() ? mix(kLeast, 1, seen * seen) : 1;
    };
    lit(first, [&](const Vector& at, const Vector& facing) { return near_veins(near, at, facing) * strong * flat_on(facing); });
}

void RockWall::cracks() const {
    // The broad break covers the root of its branch.
    for (auto i = veins_.pieces.rbegin(); i != veins_.pieces.rend(); ++i) lips(*i);
    for (const Vein& one : veins_.pieces) vein(one);
}

void RockWall::lay_row(const FangRow& row, int from, int to) const {
    const Detail detail = detail_of(site_, row);
    const auto put = [&](const Fang& fang, auto&& make) {
        const size_t first = to_.size();
        make(fang);
        const double left = left_end(fang.from, fang.to);
        light_by({left, left + fang.to - fang.from, fang.foot, fang.top}, first, is_north() ? kBefore : 0.75);
    };
    if (from == 0 && row.low > 0) {
        for (const Fang& small : row.behind) {
            if (site_.fine) put(small, [&](const Fang& fang) { rock(fang, kPlain); });
        }

    }
    // In the north those in the middle stand before the ones further out, and at a side those in the south.
    const int count = static_cast<int>(row.fangs.size());
    for (int i = from; i < to; i++) {
        const int which = !is_north() ? i : i % 2 ? count - 1 - i / 2 : i / 2;
        const Fang& fang = row.fangs[static_cast<size_t>(which)];
        if (!fang.missing) put(fang, [&](const Fang& one) { rock(one, detail); });
    }
}

// Hang the light the rug already has from the nearest north wall. A hood keeps it off the higher shelves.
constexpr double kOut = 8.5, kUp = 20;  // High enough for the foot of the lantern to clear the rim seen from above.
void hang_lamp(StoreySite& site, RoomFire& stall) {
    const double middle = site.walls.x() + site.walls.width() * kTile / 2.0;
    const Run* wall = nullptr;
    for (const Run& run : site.runs) {
        if (run.side != WallFrame::kNorth || run.at >= stall.y || run.from > stall.x || run.to < stall.x) continue;
        if (!wall || run.at > wall->at) wall = &run;
    }
    if (!wall) return;
    for (double offset : {-28.0, 28.0, -36.0, 36.0, -24.0, 24.0}) {
        const double x = stall.x + offset;
        if (x < wall->from + 10 || x > wall->to - 10 || std::fabs(x - middle) < kBesideAxis) continue;
        const auto near = [&](const Mark& mark) {
            return mark.side == wall->side && std::fabs(mark.across - wall->at) < 40 && std::fabs(mark.at - x) < (mark.what == Mark::kNothing ? 7 : 16);
        };
        if (std::any_of(site.marks.begin(), site.marks.end(), near) || std::any_of(site.cracks.begin(), site.cracks.end(), near)) continue;
        site.marks.push_back({wall->side, x, wall->at, Mark::kStall});
        stall.x = x;
        stall.y = wall->at + kOut;
        stall.z += site.walls.base() + site.walls.high() + kUp - stall.lamp().z;
        return;
    }
}

// A short iron crook driven into the rock, a flared copper hood and a yellow glass between two ribs.
void RockWall::stall_lamp(double x) const {
    Modeller lamp = at(1);
    const Paint iron = painted(PaintBox::kIron, Matter::kIron), copper = painted(PaintBox::kCopper, Matter::kIron);
    const double y = kOut, z = kUp;
    lamp.rod({{{x, 0, z + 9}, 0.7}, {{x, y - 1, z + 9}, 0.7}, {{x, y, z + 8}, 0.6}, {{x, y, z + 5}, 0.6}}, iron);
    lamp.turned(x, y, {{0.01, z - 5}, {3, z - 4.1}, {3, z - 3.5}, {2.3, z - 3.1}}, iron);
    lamp.turned(x, y, {{2.1, z - 3.3}, {2.5, z - 2}, {2.5, z + 2.5}, {2, z + 3}}, steady_glow(PaintBox::kDimGlow, 0.92));
    for (double side : {-1.0, 1.0}) {
        lamp.rod({{{x + side * 2.5, y + 0.8, z - 3.5}, 0.35}, {{x + side * 2.7, y + 0.8, z + 3}, 0.38}}, iron);
    }
    lamp.turned(x, y, {{3.8, z + 2.5}, {3.8, z + 3}, {1.5, z + 5}, {1.1, z + 5.5}, {0.01, z + 5.5}}, copper);
    lamp.gleam({x, y + 2.6, z - 0.5}, {8, 0, 0}, {0, 0, 8}, painted(PaintBox::kEmber, Matter::kFire, 0.22));
}

void RockWall::lay(int portion) const {
    constexpr double kOnLedge = 0.60;  // They come out of it.
    if (portion == kDark) {
        flat(back_end(false), back_end(true), -0.2, top(), kBack - 0.1, stone(0, 0.30));
        behind();
        return finish();
    }
    if (portion == kLedge) {
        const double left = left_end(run_.from, run_.to);
        size_t first = to_.size();
        ledge();
        light_by({left, left + run_.to - run_.from, 0, 2}, first, kOnLedge);
        if (!cleft_) return;
        split(*cleft_);
        first = to_.size();
        shoulders(*cleft_);
        // In a lit room the day falls on them. In a dark one it is black between them, and one sees the mountain split where it glows.
        if (site_.is_dark) light_by({cleft_->at - kReach, cleft_->at + kReach, 0, Cleft::kTop}, first, kBefore);
        return;
    }
    if (portion == portions(site_, rows_) - 1) {
        for (const Fang& small : rows_.front().behind) stump(small);
        if (cleft_) drift(*cleft_);
        cracks();
        for (const Mark& mark : site_.marks) {
            if (mark.what == Mark::kStall && is_north() && mark.across == run_.at && mark.at > run_.from && mark.at < run_.to) stall_lamp(mark.at);
        }
        return;
    }
    const Some some = some_at_once(site_, rows_)[static_cast<size_t>(portion - kRocks)];
    lay_row(rows_[some.row], some.from, some.to);
    if (detail_of(site_, rows_[some.row]) != kFar) return;
    for (size_t i = some.row + 1; i < rows_.size(); i++) lay_row(rows_[i], 0, static_cast<int>(rows_[i].fangs.size()));
}

// First the plan of all walls, and then one after the other
bool raise(const StoreySite& site, int part, std::vector<Corner>& to) {
    if (site.runs.empty()) return false;
    if (part == 0) site.notes = std::make_shared<RockPlan>();
    RockPlan& plan = *static_cast<RockPlan*>(site.notes.get());
    if (static_cast<size_t>(part) < site.runs.size()) {
        const Run& run = site.runs[static_cast<size_t>(part)];
        plan.walls.push_back({lay_fangs(site, run), lay_veins(site, run)});
        return true;
    }
    part -= static_cast<int>(site.runs.size());
    for (size_t i = 0; i < site.runs.size(); i++) {
        const int portions = RockWall::portions(site, plan.walls[i].rows);
        if (part < portions) {
            RockWall(site, site.runs[i], plan.walls[i], to).lay(part);
            return part + 1 < portions || i + 1 < site.runs.size();
        }
        part -= portions;
    }
    return false;
}

// At rest a fifth of their light is there. Every seven seconds a long swell runs through all of the room, 1.25 pixels in a step. When the worm is dead it beats once
// more, faintly, and dies on its way. What is always there goes out with it, and then the mountain is cold.
StoreyGlow::Beat beat_of_the_mountain(const StoreyGlow::Clock& clock) {
    using Beat = StoreyGlow::Beat;
    constexpr int kPeriod = 420, kFirst = 180;  // The first one begins three seconds after he has come to this floor, when he can see and has begun to look around.
    constexpr float kAll = kPeriod, kRest = 0.2f, kSwell = 0.8f, kPace = 1.25f, kFaint = 0.36f, kGoesOut = 600;
    const bool is_last = clock.boss_gone >= 0;
    Beat beat;
    beat.part = static_cast<float>((is_last ? clock.boss_gone : clock.steps + kPeriod - kFirst) % kPeriod) / kAll;
    beat.per_row = 1 / (kPace * kAll);
    beat.rest = kRest;
    beat.swell = kSwell * clock.calm;
    if (is_last) {
        const float gone = static_cast<float>(clock.boss_gone), dying = gone - kAll * (1 - Beat::kDown);
        beat.swell = kFaint * std::min(gone / (kAll * Beat::kUp), 1.0f) * std::clamp(1 - dying / (kAll * Beat::kDown), 0.0f, 1.0f);
        beat.rest *= std::clamp(1 - dying / kGoesOut, 0.0f, 1.0f);
    }
    return beat;
}

// What these rooms are broken out of, as low as their walls in the south: two faces for each tile of it, tilted as chance will have it and in tones of their own. Where
// it ends before a wall or in the dark its corners stay where they are.
bool lay_broken(const StoreySite& site, int part, std::vector<Corner>& to) {
    constexpr double kLightest = 0.26, kMoved = 2.6, kRough = 2.4;  // the first as in lay_slabs
    const WallMass mass(site.walls);
    const int count = mass.bands();
    if (part >= 2 * count) return false;
    if (part == 0) site.notes = std::make_shared<RockPlan>();
    auto& bands = static_cast<RockPlan*>(site.notes.get())->bands;
    // A broken edge can reach over the preceding band. If its shade is there already, the edge shows as a pale splinter.
    if (part >= count) {
        mass.lose_in_the_dark(bands[static_cast<size_t>(part - count)], to);
        // Where the walls are two floors high, leave their backs and broad crowns a step of their own.
        return part + 1 < 2 * count || WallMass::lies_deep(site.walls);
    }
    // Neighbours share the corners at their edges. Look one band ahead and keep the places for their shade.
    while (static_cast<int>(bands.size()) < std::min(part + 2, count)) {
        bands.push_back(mass.places(site.runs, WallMass::kBeside, static_cast<int>(bands.size())));
    }
    std::vector<WallMass::Place> places = bands[static_cast<size_t>(part)];
    if (places.empty()) return true;
    std::vector<WallMass::Place> all = places;
    for (const int beside : {part - 1, part + 1}) {
        if (beside < 0 || beside >= count) continue;
        const auto& more = bands[static_cast<size_t>(beside)];
        all.insert(all.end(), more.begin(), more.end());
    }
    ModelSpace space{};
    space.right = {1, 0, 0};
    space.down = {0, 1, 0};
    space.out = {0, 0, 1};
    Modeller model(space, false, to);
    lay_shelves(site, places, all, model);
    if (places.empty()) return true;
    // Only what four of them share is moved. The others go on a little under those that come after them.
    std::vector<std::pair<double, double>> corners;
    corners.reserve(4 * all.size());
    for (const WallMass::Place& place : all) {
        for (const double x : {place.left, place.right}) {
            corners.emplace_back(x, place.top);
            corners.emplace_back(x, place.bottom);
        }
    }
    std::sort(corners.begin(), corners.end());
    const auto corner_of = [&](double x, double y, double under_x, double under_y) {
        const auto [first, last] = std::equal_range(corners.begin(), corners.end(), std::pair{x, y});
        if (last - first < 4) return Vector{x + under_x, y + under_y, mass.top()};
        const RockLots any(static_cast<int>(std::lround(x)) * 512 + static_cast<int>(std::lround(y)), site.dice);
        return Vector{x + any.around(1, kMoved), y + any.around(2, kMoved), mass.top() - any(3) * kRough};
    };
    for (const WallMass::Place& place : places) {
        const Vector around[] = {corner_of(place.left, place.top, -place.under_left, -place.under_top), corner_of(place.right, place.top, place.under_right, -place.under_top),
                                 corner_of(place.right, place.bottom, place.under_right, place.under_bottom), corner_of(place.left, place.bottom, -place.under_left, place.under_bottom)};
        const RockLots any(static_cast<int>(std::lround(place.left)) * 512 + static_cast<int>(std::lround(place.top)), site.dice);
        const size_t first = any(4) < 0.5 ? 0 : 1;
        for (const size_t begin : {first, first + 2}) {
            const Vector &a = around[begin % 4], &b = around[(begin + 1) % 4], &c = around[(begin + 2) % 4];
            Modeller::Paint paint = wall_paint(site.kind, 3, kLightest * mix(0.66, 1.16, any(5 + static_cast<int>(begin))));
            paint.foot = 1;
            model.surface(1, 1, paint, [&](double across, double below) { return below < 0.5 ? (across < 0.5 ? a : b) : (across < 0.5 ? (a + c) * 0.5 : c); });
        }
    }
    return true;
}

// The day would show what the game hides in a dark room.
std::vector<UpperStorey::Opening> opens(const StoreySite& site) {
    const std::optional<Cleft> cleft = find_cleft(site);
    if (!cleft || site.is_dark) return {};
    const RoomWindow::Shape& shape = shape_of(RoomWindow::kCleft);
    return {{WallFrame::kNorth, cleft->at, cleft->across, site.walls.base() + site.walls.high() + Cleft::kFoot, 2 * static_cast<double>(shape.tall), static_cast<double>(shape.half), true}};
}

// Only bare stone is below these places. Keep them with the room after the builder has gone.
std::vector<UpperStorey::Seam> seams(const StoreySite& site) {
    std::vector<UpperStorey::Seam> all;
    if (!site.notes) return all;
    const auto& walls = static_cast<const RockPlan*>(site.notes.get())->walls;
    for (size_t i = 0; i < walls.size(); i++) {
        const Run& run = site.runs[i];
        if (run.side != WallFrame::kNorth) continue;
        for (const auto& line : walls[i].veins.light) all.push_back({(line.from.x + line.to.x) / 2, run.at + UpperStorey::kBehind});
    }
    return all;
}

constexpr Hall make_hall() {
    Hall hall;
    hall.surround = lay_broken;
    hall.raise = raise;
    hall.opens = opens;
    hall.hang = hang_lamp;
    hall.seams = seams;
    hall.windows = RoomWindow::kCleft;
    hall.back = {0.006f, 0.005f, 0.006f};
    hall.glow = {{0.80f, 0.30f, 0.17f}, beat_of_the_mountain};  // warmer than the veins, and far from the gold of torches
    return hall;
}

}  // namespace

const Hall& hall_of_the_tower() {
    static constexpr Hall kHall = make_hall();
    return kHall;
}

}  // namespace beyond
