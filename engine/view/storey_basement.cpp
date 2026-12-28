#include "view/storey_basement.h"

#include <algorithm>
#include <cmath>

#include "view/cellar_water.h"
#include "view/corner_light.h"
#include "view/hall.h"
#include "view/storey_mason.h"
#include "view/wall_mass.h"

namespace beyond {

namespace {

using Run = UpperStorey::Run;
using Mark = UpperStorey::Mark;

constexpr double kPi = 3.14159265358979;
constexpr UpperStorey::Rhythm kRhythm{44, 20, 44, 16, 16, 6, true};
// Over the crown of the wall below: the sill, how high an opening is from there, and as wide as the ring of stones around it
constexpr double kSill = 4, kArch = 17, kRing = 6;
constexpr double kProud = 1.3, kDeep = 3.2;                    // The ring stands out so far, and so deep is what it lies around.
constexpr double kBrick = 8, kRow = 3.4, kJoint = 0.24;        // as large as in the brickwork below
constexpr int kInside = 5, kRows = 14;                         // of them in an arch, and all in all
constexpr double kOver = kSill + kRows * kRow, kDark = kOver + 5 * 9.4;  // There the castle stands on them, with its own blocks, and up to there one tells those apart.
constexpr double kPale = 1.32;  // The bricks are so much lighter than the wall below, or one would not see them so far from its lamps.
// In a room with light a storey is no black band: it gets darker this slowly, and at its top this much is left. As much is left of the stone beside it.
constexpr StoreyMason::Dusk kDusk{0.0038, 0.03, 0.66};
constexpr double kSlabsEnd = 60, kGoingOn = 0.92;

class BasementWall : public StoreyMason {
public:
    BasementWall(const StoreySite& site, const Run& run, std::vector<Corner>& to) : StoreyMason(site, run, to, kDusk) {}
    void build(const std::vector<BasementBay>& bays) const;

private:
    // Half as wide is an arch so high over the sill, and so much further out
    static double wide_at(double half, double high, double more) {
        const double part = high / (kArch + more);
        return part >= 1 ? 0 : (half + more) * std::sqrt(1 - part * part);
    }
    void bricks(double from, double to, int row, double out, double light) const;
    void ground(const BasementBay& bay) const;
    void field(const BasementBay& bay) const;
    void niche(const BasementBay& bay) const;
    void yard(const BasementBay& bay) const;
    void ring(const BasementBay& bay) const;
    void foot(double place) const;
    void chain(double place) const;
};

// One row of them between two places. All of a wall lie in one bond, whatever is between them. The lighter qualities have them twice as long, and so has a wall at the
// side. One looks along that, and its level joints would be thinner than a pixel: a row lies on the next one there, and in the lighter qualities it is as high as two.
void BasementWall::bricks(double from, double to, int row, double out, double light) const {
    const int high = site_.fine || is_north() ? 1 : 2;
    if (row % high) return;
    const double left = std::min(right_of(from), right_of(to)), right = std::max(right_of(from), right_of(to)), wide = site_.fine && is_north() ? kBrick : 2 * kBrick;
    const double foot = kSill + row * kRow, tall = high * kRow, joint = is_north() ? kJoint : 0, moved = row / high % 2 ? wide / 2 : 0;
    Modeller model = at(0.82);
    for (double line = std::floor((left - moved) / wide) * wide + moved; line < right; line += wide) {
        const double begin = std::max(line + kJoint, left), end = std::min(line + wide - kJoint, right);
        if (end - begin < 0.6) continue;
        // No two of them are quite alike, and each is darker at its foot.
        const auto dice = [&](double which) { return std::fabs(std::fmod(std::sin(line * 1.713 + row * 5.31) * which, 1)); };
        const size_t first = to_.size();
        model.surface(1, 1, own_stone(light * (0.86 + 0.20 * dice(43.7585)), dice(91.3458)), [&](double across, double below) { return Vector{begin + (end - begin) * across, out, foot + tall - joint + (2 * joint - tall) * below}; });
        darken(to_, first, [&](const Corner& corner) { return static_cast<double>(corner.z) < static_cast<double>(to_[first].z) - 1 ? 0.72 : 1.0; });
    }
}

// The dark of the joints between them, around an arch and over it. That of all bays is behind all bricks: it lies a little further back, and seen from aside it goes on
// past its end.
void BasementWall::ground(const BasementBay& bay) const {
    const double middle = (bay.from + bay.to) / 2, around = kRing / 2;  // Its ring hides the edge of them.
    const int pieces = site_.fine ? 10 : 6, corner = pieces / 5;  // of its edge, and so many of them until the edge of the field turns
    const double centre = right_of(middle), half = (bay.to - bay.from) / 2;
    Modeller model = at(0.82);
    if (bay.half <= 0) {
        // Along a wall at the side an upright joint is as short as a pixel of the lighter qualities, and in the dark of all others it would be a black dot there.
        flat(into_corner(bay.from), into_corner(bay.to), kSill, kOver, -0.35, site_.fine || is_north() ? stone(0, 0.7) : own_stone(kPale * 0.70));
    } else {
        const double turns = std::cos(kPi * corner / pieces);
        model.surface(pieces, 1, stone(0, 0.7), [&](double across, double below) {
            const double angle = kPi * (1 - across), x = std::cos(angle);
            if (below > 0.5) return Vector{centre + (bay.half + around) * x, -0.35, kSill + (kArch + around) * std::sin(angle)};
            // Up along its sides first, and then along its top
            const int step = static_cast<int>(std::lround(across * pieces)), near = std::min(step, pieces - step);
            const bool aside = near <= corner;
            return Vector{centre + (aside ? std::copysign(half, x) : half * x / turns), -0.35, aside ? kSill + (kOver - kSill) * near / corner : kOver};
        });
    }
}

void BasementWall::field(const BasementBay& bay) const {
    const double middle = (bay.from + bay.to) / 2, around = kRing / 2;
    for (int row = 0; row < kRows; row++) {
        const double open = bay.half > 0 ? wide_at(bay.half, (row + 0.5) * kRow, around) : 0;
        if (open > 0.5) {
            bricks(bay.from, middle - open, row, 0, kPale);
            bricks(middle + open, bay.to, row, 0, kPale);
        } else {
            bricks(bay.from, bay.to, row, 0, kPale);
        }
    }
}

// The wall in a closed arch lies a little further back.
void BasementWall::niche(const BasementBay& bay) const {
    const double middle = (bay.from + bay.to) / 2, half = bay.half + kRing;  // One looks into it from aside, too, and past its edge.
    flat(middle - half, middle + half, kSill, kSill + kArch, -kDeep - 0.35, stone(0, 0.5));
    for (int row = 0; row < kInside; row++) {
        const double open = wide_at(bay.half, (row + 0.5) * kRow, kRing / 2);
        bricks(middle - open, middle + open, row, -kDeep, kPale * 0.86);
    }
    at(0.7).surface(1, 1, own_stone(0.9), [&](double across, double below) { return Vector{right_of(middle) - half + 2 * half * across, -(kDeep + 0.5) * (1 - below), kSill}; });
}

// Through an open one one sees the storm, behind bars, and its rain.
void BasementWall::yard(const BasementBay& bay) const {
    const double middle = right_of((bay.from + bay.to) / 2), half = bay.half, back = kDeep;
    Modeller model = at(0.86);
    model.surface(1, 1, glow(PaintBox::kSky), [&](double across, double below) { return Vector{middle - half + 2 * half * across, -back, kSill + kArch * (1 - below)}; });
    model.surface(1, 1, own_stone(1), [&](double across, double below) { return Vector{middle - half + 2 * half * across, -back * (1 - below), kSill}; });
    CellarWater::rain(site_, run_, (bay.from + bay.to) / 2, half, kSill, kSill + kArch, -back * 0.9, to_);
    Paint iron = painted(PaintBox::kDarkIron, Matter::kIron, 0.9);
    iron.foot = 1;
    const Outline round{{-1, 0}, {-0.6, 0.8}, {0.6, 0.8}, {1, 0}}, plain{{-1, 0.4}, {1, 0.4}};
    constexpr double kBetween = 5.3, kThick = 0.85;
    const int count = std::max(static_cast<int>(std::lround(2 * half / kBetween)) - 1, 3);
    constexpr double kCross = kSill + 8.5;
    model.surface(1, 1, iron, [&](double across, double below) { return Vector{middle - half + 2 * half * across, -back * 0.55, kCross + 0.7 - 1.4 * below}; });
    for (int i = 1; i <= count; i++) {
        const double x = -half + 2 * half * i / (count + 1), high = kArch * std::sqrt(1 - x * x / (half * half));
        model.pillar(middle + x, -back * 0.5, site_.fine ? round : plain, {{kSill, kThick, kThick}, {kSill + high + 0.6, kThick, kThick}}, iron);
    }
}

// Each stone has its upper side, which takes the light, and its face. Dark joints lie between them.
void BasementWall::ring(const BasementBay& bay) const {
    const double middle = right_of((bay.from + bay.to) / 2), half = bay.half;
    const int stones = site_.fine ? 11 : 7;
    const auto place = [&](double part, double more, double out) {
        const double angle = kPi * (1 - part);
        return Vector{middle + (half + more) * std::cos(angle), out, kSill + (kArch + more) * std::sin(angle)};
    };
    Modeller model = at(0.86);
    const Point edges[] = {{kRing, 0}, {kRing - 0.4, kProud}, {0.5, kProud}, {0, kProud - 0.6}};
    const int rows = site_.fine ? 3 : 2;
    for (int i = 0; i < stones; i++) {
        const double dice = std::fabs(std::fmod(std::sin((middle + 5 * i) * 1.713) * 91.3458, 1));
        model.surface(1, rows, own_stone(0.96, dice), [&](double across, double below) {
            const Point& edge = edges[std::lround(below * rows)];
            return place((i + across) / stones, edge.high, edge.out);
        });
    }
    // Where it goes into the wall, as far up as one sees that
    if (site_.fine) {
        for (const bool at_left : {true, false}) {
            model.surface(2, 1, own_stone(0.6), [&](double across, double below) {
                const double part = 2.0 / stones * (at_left ? 1 - across : across);
                Vector at = place(at_left ? part : 1 - part, 0, kProud - 0.6);
                if (at_left ? across > -1 && below > 0.5 : below > 0.5) at.y = -kDeep;
                return at;
            });
        }
    }
    const double thin = 0.012 * 11 / stones;
    for (int i = 1; i < stones; i++) {
        const double part = static_cast<double>(i) / stones;
        model.surface(1, 1, stone(0, 0.8), [&](double across, double below) { return place(part + (across - 0.5) * thin, kRing - 0.3 - (kRing - 0.5) * below, kProud + 0.05); });
    }
}

// Two of them stand on one stone. It ends where the wall does, and around a corner it meets that of the next one.
void BasementWall::foot(double place) const {
    constexpr double kWide = kRing + 0.7, kTall = 3, kOut = 2.3;
    const double from = std::max(place - kWide, run_.begins == 0 ? -1e9 : run_.from - (run_.begins < 0 ? kOut : 0)), to = std::min(place + kWide, run_.ends == 0 ? 1e9 : run_.to + (run_.ends < 0 ? kOut : 0));
    const double half = (to - from) / 2;
    if (half < 1) return;
    const Outline fine{{-1, 0}, {-1, 0.75}, {-0.9, 1}, {0.9, 1}, {1, 0.75}, {1, 0}}, plain{{-1, 0}, {-1, 1}, {1, 1}, {1, 0}};
    at(0.9).pillar(right_of((from + to) / 2), 0, site_.fine ? fine : plain, {{kSill - 0.2, half, kOut}, {kSill + kTall - 0.7, half, kOut}, {kSill + kTall, half - 0.7, kProud}}, own_stone(1));
}

// At the sides one looks down along the wall. An arch would be a hoop there, and all that stands out a slanted bar. So chains of large blocks go up between its bricks.
void BasementWall::chain(double place) const {
    constexpr double kLong = 8.5, kShort = 5.3, kBlock = 3 * kRow, kOut = 0.1, kLight = 1.12;
    const double thin = site_.fine ? 0.24 : 0;  // As in courses()
    for (int i = 0; kSill + i * kBlock < kOver - 1; i++) {
        const double half = i % 2 ? kShort : kLong, low = kSill + i * kBlock, high = std::min(low + kBlock, kOver), dice = std::fabs(std::fmod(std::sin((place + 5 * i) * 1.713) * 91.3458, 1));
        const double from = std::max(place - half, run_.from + 0.5), to = std::min(place + half, run_.to - 0.5);
        if (to - from < kShort) continue;
        if (site_.fine) flat(from, to, low, high, kOut, stone(0, 0.7));
        flat(from + thin, to - thin, low + thin, high - thin, 2 * kOut, own_stone(kLight * (0.92 + 0.16 * dice), dice));
    }
}

void BasementWall::build(const std::vector<BasementBay>& bays) const {
    const size_t begun = to_.size();
    for (const BasementBay& bay : bays) {
        if (bay.half <= 0) continue;
        if (bay.open) yard(bay);
        else niche(bay);
    }
    // Between the last arches and the corners there are only bricks.
    std::vector<BasementBay> fields = bays;
    const double first = bays.empty() ? run_.to : bays.front().from, last = bays.empty() ? run_.to : bays.back().to;
    BasementBay plain;
    if (first - run_.from > 0.5) plain.from = run_.from, plain.to = first, fields.push_back(plain);
    if (run_.to - last > 0.5) plain.from = last, plain.to = run_.to, fields.push_back(plain);
    for (const BasementBay& bay : fields) ground(bay);
    for (const BasementBay& bay : fields) field(bay);
    finish(kGoingOn);
    courses(into_corner(run_.from), into_corner(run_.to), kOver, kDark, 0, own_stone(1), {24, 9.4, 0.3, 0.8, 0.5});
    flat(into_corner(run_.from), into_corner(run_.to), kDark, top(), 0, own_stone(0.8));
    const std::vector<double> places = ends_of(run_, std::vector<UpperStorey::Bay>(bays.begin(), bays.end()));
    // The ledge of the wall below goes back to where this one stands.
    moulding({{0.05, UpperStorey::kBehind + 0.5}, {0.05, 1.6}}, places, own_stone(1));
    moulding({{0, 1.7}, {kSill - 1.1, 1.7}, {kSill, 0.6}, {kSill, -0.4}}, places, own_stone(1));
    for (const BasementBay& bay : bays) {
        if (bay.half > 0) ring(bay);
    }
    std::vector<double> feet;
    for (const BasementBay& bay : bays) feet.push_back(bay.from);
    if (!bays.empty()) feet.push_back(bays.back().to);
    for (const double place : feet) {
        if (is_north()) foot(place);
        else chain(place);
    }
    lose_in_gaps(begun);
}

// One wall after the other
bool raise(const StoreySite& site, int part, std::vector<Corner>& to) {
    const size_t at = static_cast<size_t>(part), count = site.runs.size();
    if (at < count) BasementWall(site, site.runs[at], to).build(lay_basement_bays(site, site.runs[at]));
    return at + 1 < count;
}

// Over the sill and its edge. In a dark room it comes out between the stones of a closed arch.
bool run_down(const StoreySite& site, int, std::vector<Corner>& to) {
    constexpr double kLip = 1.8;
    for (const Run& run : site.runs) {
        for (const BasementBay& bay : lay_basement_bays(site, run)) {
            if (!bay.wet) continue;
            std::vector<CellarWater::Step> sill{{-1.4, kSill + 0.1}};
            if (!bay.open) sill = {{-3.0, kSill + 9}, {-3.0, kSill + 0.1}};
            sill.insert(sill.end(), {{0.6, kSill + 0.1}, {kLip, kSill - 1.1}, {kLip, 0.1}});
            CellarWater::add(site, run, (bay.from + bay.to) / 2, sill, bay.open, to);
        }
    }
    return false;
}

// The floor is wet around its pool, first in the joints (ground_age.h).
void wet_the_floor(const StoreySite& site, std::vector<GroundTrace>& to) {
    constexpr float kReach = 36, kMuch = 0.9f;
    const double out = CellarWater::way_down(site).back().out + CellarWater::kPoolDeep;
    for (const Run& run : site.runs) {
        for (const BasementBay& bay : lay_basement_bays(site, run)) {
            if (bay.wet) to.push_back({GroundTrace::kWet, static_cast<float>(bay.middle), static_cast<float>(run.at + out), kReach, kMuch, site.walls.is_lower()});
        }
    }
}

std::vector<UpperStorey::Opening> openings(const StoreySite& site) {
    std::vector<UpperStorey::Opening> all;
    const double crown = site.walls.base() + site.walls.high();
    for (const Run& run : site.runs) {
        for (const BasementBay& bay : lay_basement_bays(site, run)) {
            if (bay.open) all.push_back({run.side, (bay.from + bay.to) / 2, run.at, crown + kSill, kArch, bay.half, true});
        }
    }
    return all;
}

// The stones around an open one have some of its light, and the more of it the closer they are.
std::vector<Lamp> beside_openings(const StoreySite& site) {
    constexpr float kOut = 9, kReach = 80;
    constexpr Colour kColour{0.66f, 0.936f, 1.2f};
    std::vector<Lamp> all;
    for (const UpperStorey::Opening& opening : openings(site)) {
        Lamp lamp;
        lamp.x = static_cast<float>(opening.at), lamp.y = static_cast<float>(opening.across) + kOut, lamp.z = static_cast<float>(opening.foot + 0.45 * opening.high);
        lamp.reach = kReach;
        lamp.colour = kColour;
        all.push_back(lamp);
    }
    return all;
}

bool surround(const StoreySite& site, int part, std::vector<Corner>& to) { return lay_slabs(site, part, kSlabsEnd, to); }

constexpr Hall make_hall() {
    Hall hall;
    hall.surround = surround;
    hall.raise = raise;
    hall.before = run_down;
    hall.opens = openings;
    hall.windows = RoomWindow::kYard;
    hall.traces = wet_the_floor;
    hall.lights = beside_openings;
    hall.carries = 1.23;
    hall.flash = 0.5f;
    hall.back = {0.004f, 0.004f, 0.007f};
    return hall;
}

}  // namespace

const Hall& hall_of_the_basement() {
    static constexpr Hall kHall = make_hall();
    return kHall;
}

namespace {

constexpr double kCorner = 1, kNarrow = 28, kLeast = 7;  // from the last foot to a corner, the narrowest arch with its ring, and half of the narrowest opening

// All of a wall's, and none of them open
std::vector<BasementBay> lay_closed_bays(const StoreySite& site, const Run& run) {
    std::vector<BasementBay> bays;
    for (const UpperStorey::Bay& bay : fill_with_bays(run, site.marks, kRhythm, kCorner, kNarrow)) {
        BasementBay one;
        static_cast<UpperStorey::Bay&>(one) = bay;
        one.half = (bay.to - bay.from) / 2 - kRing;
        if (one.half < kLeast || run.side != WallFrame::kNorth) one.half = 0;
        bays.push_back(one);
    }
    return bays;
}

// Which arches of a wall water may come in through. The first that has some counts: a closed one lies between them and every lamp, a lamp may be beside them, and they may be beside
// a corner, where the wall cuts off half of the light of an opening.
enum Wish { kFarFromLamps, kFarFromCorners, kAnywhere };
constexpr Wish kWishes[] = {kFarFromLamps, kFarFromCorners, kAnywhere};

// Nothing is below that somebody would want to see, and flames and doors are a hand away.
std::vector<double> free_places(const StoreySite& site, const Run& run, const std::vector<BasementBay>& bays, Wish wish) {
    constexpr double kAway = 12, kBeside = CellarWater::kHalf + kAway, kClosedBetween = 1.5 * kRhythm.wide;
    std::vector<double> places;
    for (size_t at = 0; at < bays.size(); at++) {
        const BasementBay& bay = bays[at];
        const bool is_last = at == 0 || at + 1 == bays.size(), is_beside = std::any_of(site.marks.begin(), site.marks.end(), [&](const Mark& mark) {
            const double away = wish == kFarFromLamps && mark.what == Mark::kLamp ? kClosedBetween : bay.half + kAway;
            return mark.side == run.side && std::fabs(mark.across - run.at) < 30 && std::fabs(mark.at - bay.middle) < away;
        });
        if (bay.half > 0 && !is_beside && site.is_bare(run, bay.middle - kBeside, bay.middle + kBeside) && (wish == kAnywhere || !is_last || bays.size() <= 3)) places.push_back(bay.middle);
    }
    return places;
}

std::vector<BasementBay> lay_open_bays(const StoreySite& site, const Run& run) {
    constexpr double kEvery = 4 * kRhythm.wide;  // Of so many arches one is open.
    std::vector<BasementBay> bays = lay_closed_bays(site, run);
    if (run.side != WallFrame::kNorth) return bays;
    // Only one wall in the north has some, the longest that has a place for them: one place of it is strong, and two are enough.
    const auto is_longer = [&](const Run& other) { return other.side == run.side && other.to - other.from > run.to - run.from; };
    std::vector<double> places;
    for (const Wish wish : kWishes) {
        const auto has_place = [&](const Run& other) { return !free_places(site, other, lay_closed_bays(site, other), wish).empty(); };
        places = free_places(site, run, bays, wish);
        if (std::any_of(site.runs.begin(), site.runs.end(), [&](const Run& other) { return (places.empty() ? other.side == run.side : is_longer(other)) && has_place(other); })) return bays;
        if (!places.empty()) break;
    }
    const int count = std::max(static_cast<int>((run.to - run.from) / kEvery), 1);
    for (const double place : site.draw_lots(run, places, count, 0.9 * kEvery)) {
        BasementBay& bay = *std::find_if(bays.begin(), bays.end(), [place](const BasementBay& each) { return each.middle == place; });
        bay.wet = true;
        bay.open = !site.is_dark;
    }
    return bays;
}

}  // namespace

std::vector<BasementBay> lay_basement_bays(const StoreySite& site, const Run& run) {
    if (!site.above) return lay_open_bays(site, run);
    std::vector<BasementBay> bays = lay_as_above(site, run, kCorner, lay_open_bays);
    for (BasementBay& bay : bays) {
        const double half = std::min(bay.half, (bay.to - bay.from) / 2 - kRing);
        if (half < bay.half) bay.half = half < kLeast ? 0 : half, bay.middle = (bay.from + bay.to) / 2;
        if (bay.half <= 0) bay.wet = bay.open = false;
    }
    return bays;
}

}  // namespace beyond
