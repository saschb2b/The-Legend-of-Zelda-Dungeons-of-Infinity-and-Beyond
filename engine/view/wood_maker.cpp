#include "view/wood_maker.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/bark_picture.h"
#include "view/chance.h"
#include "view/leaves.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979, kDegree = kPi / 180;

double between(double from, double to, double part) { return from + (to - from) * part; }
Vector out_of(double turn) { return {std::sin(turn), std::cos(turn), 0}; }  // to that side, so many radians from the south to the east

// The skin: how large its quads are, seen from above, from all sides and from below, where three times as many trees are in a picture, and what faces away
// from the camera by more than this is not there. That stands a little aside for most trees.
constexpr double kFine = 1.5, kFineAround = 1.80, kCoarseAround = 2.70, kFineBelow = 1.98, kRough = 3.0, kBehind = -0.36;
constexpr double kAside = 28.8;
constexpr double kFlows = 1.06;  // so much further than its strand is thick the skin lies from its line, where it flows into others, too

// The damp ground is a grid around the middle of the trunk.
constexpr double kCell = 3.2, kReaches = 4.0;
constexpr int kColumns = 18, kRows = 11, kRowsBehind = 4;  // The camera does not see the last ones.

// For an eye that goes around crowns hang higher. A tall trunk ends in one of them, and so do its first boughs, which leave it further down, about there.
constexpr double kTall = 96, kForks = 52;
constexpr double kCrown = 88, kInside = 26;  // The middle of such a crown, and so far around it is dark.
// Both edges of a trunk's bark meet on its far side. A rib that goes straight up lies over that, so many degrees from the south.
constexpr double kSeam = 152;

}  // namespace

WoodMaker::WoodMaker(const Tree& tree, int variant, const PlantSight& sight, bool is_rough)
    : tree_(tree), plan_(kTreePlans[variant % kTreeVariants]), seed_(variant % kTreeVariants * 7919 + 17), is_low_(sight.is_low()), is_around_(sight.around), is_rough_(is_rough), eye_{0, sight.sine, sight.cosine},
      top_(is_around_ ? kTall : is_low_ ? 40 : 21),
      skin_(form_, {{-kAside, is_around_ ? -26.0 : -17.0, -0.8}, {kAside, 20, top_}}, is_rough ? kRough : is_around_ ? (sight.coarse ? kCoarseAround : kFineAround) : is_low_ ? kFineBelow : kFine, eye_, is_around_ ? -2 : kBehind) {
    add_trunk();
    for (int i = 0; i < plan_.roots; i++) add_root(plan_.root[i], i);
    for (int i = 0; i < plan_.branches; i++) add_branch(plan_.branch[i], i);
    if (plan_.guests.burl.thick > 0) add_burl(plan_.guests.burl.turn, plan_.guests.burl.up, plan_.guests.burl.thick);
    if (is_around_) add_far_side(), row_ = -kRowsBehind;
}

double WoodMaker::own(int which) const { return chance(seed_, which, 581); }

// A tall one winds a little on its way up, and one that leans comes back below its crown.
Vector WoodMaker::heart(double up) const {
    const double leans = plan_.leans * std::max(up, 0.0);
    if (!is_around_) return {leans, 0, up};
    const double winds = 1.7 * softly(8, 30, up);
    return {std::min(up, 34.0) * plan_.leans * (up < 0 ? 0 : 1) * (1 - 0.8 * softly(30, 70, up)) + winds * std::sin(up * 0.075 + 6 * own(95)), winds * std::sin(up * 0.062 + 6 * own(96)), up};
}

// --- Its strands -----------------------------------------------------------------------------------------------------

// Along a smooth line through `bends`
void WoodMaker::add_strand(const std::vector<Bend>& bends, const Like& like) {
    constexpr int kSteps = 5;
    std::vector<Bend> line;
    line.reserve(bends.size() * kSteps);
    const auto bend = [&](size_t i, int by) -> const Bend& { return bends[static_cast<size_t>(std::clamp(static_cast<int>(i) + by, 0, static_cast<int>(bends.size()) - 1))]; };
    for (size_t i = 0; i + 1 < bends.size(); i++) {
        const Bend &a = bend(i, -1), &b = bend(i, 0), &c = bend(i, 1), &d = bend(i, 2);
        for (int step = 0; step < kSteps; step++) {
            const double t = static_cast<double>(step) / kSteps, two = t * t, three = two * t;
            const double before = -0.5 * three + two - 0.5 * t, first = 1.5 * three - 2.5 * two + 1, second = -1.5 * three + 2 * two + 0.5 * t, after = 0.5 * three - 0.5 * two;
            line.push_back({a.at * before + b.at * first + c.at * second + d.at * after, a.thick * before + b.thick * first + c.thick * second + d.thick * after});
        }
    }
    line.push_back(bends.back());
    // Beads that lie about as far from each other
    constexpr double kApart = 1.7;
    double left = 0;
    size_t kept = 1;
    for (size_t i = 1; i + 1 < line.size(); i++) {
        left += length(line[i].at - line[i - 1].at);
        if (left < kApart) continue;
        left = 0;
        line[kept++] = line[i];
    }
    line[kept++] = line.back();
    line.resize(kept);

    const int number = static_cast<int>(form_.count()) * 16;
    WoodForm::Strand strand;
    strand.soft = like.soft;
    Vector up = like.up;
    double way = 0;
    const double twist = own(1012 + number, -0.8, 0.8), twists = own(1013 + number, -0.10, 0.10), turned = own(1014 + number, -0.05, 0.05);
    for (size_t i = 0; i < line.size(); i++) {
        if (i > 0) way += length(line[i].at - line[i - 1].at);
        const Vector along = unit(line[std::min(i + 1, line.size() - 1)].at - line[i > 0 ? i - 1 : 0].at);
        up = unit(up - along * dot(up, along));
        WoodForm::Bead bead;
        bead.at = line[i].at;
        bead.up = up;
        bead.thick = line[i].thick;
        bead.way = way;
        bead.broad = like.tall * softly(9, 5, 0) + like.tall * softly(12, 7, std::hypot(bead.at.x, bead.at.y));
        bead.turned = turned;
        bead.ridged = like.ridged;
        bead.twisted = twist + twists * way;
        strand.beads.push_back(bead);
    }
    if (like.folded > 0) {
        double at = way - bends.back().thick * own(1002 + number, 0.2, 1.0);
        for (int i = 0; i < 5 && at > way * 0.38; i++) {
            const double side = (own(1007 + number + i) - 0.5) * 4.4;
            WoodForm::Fold fold;
            fold.way = at;
            fold.deep = like.folded * own(1003 + number + i, 0.45, 1.05);
            fold.up = std::cos(side);
            fold.beside = std::sin(side);
            fold.slant_up = own(1100 + number + i, -0.36, 0.36);
            fold.slant_beside = own(1104 + number + i, -0.45, 0.45);
            strand.folds.push_back(fold);
            at -= own(1108 + number + i, 3.8, 7.6);
        }
    }
    form_.add(std::move(strand));
    starts_.push_back({18 + own(1000 + number) * 28, own(1001 + number) * 20, like.is_knot, like.light});
}

void WoodMaker::add_trunk() {
    std::vector<Bend> bends;
    if (is_around_) {
        for (const auto& [up, part] : {std::pair{kTall - 9, 0.34}, {kTall - 18, 0.46}, {kTall - 29, 0.62}, {kForks + 5, 0.78}, {kForks - 6, 0.88}, {kForks - 18, 0.92}}) bends.push_back({heart(up), plan_.thick * part});
    }
    for (const double up : {top_ + 5, top_, top_ * 0.7, 10.5, 7.5, 4.5, 2.0, -1.0}) {
        if (up <= plan_.ends) break;
        if (is_around_ && up > 15) continue;
        const double flares = std::exp(-std::max(up, 0.0) / 3.8);
        bends.push_back({is_around_ ? heart(up) : Vector{plan_.leans * up, -0.3 * flares, up}, plan_.thick * (1 - (is_low_ ? 0.60 : 0.12) * softly(is_low_ ? 13 : 8, is_low_ ? 27 : 34, up)) + plan_.foot * flares});
    }
    if (plan_.ends > 0) bends.push_back({{plan_.leans * plan_.ends, 0, plan_.ends}, plan_.thick * 0.62});
    Like like;
    like.up = is_around_ ? out_of(kSeam * kDegree) * -1 : Vector{0, 1, 0};
    like.ridged = 0.04;
    like.soft = 1.8;
    add_strand(bends, like);
}

// It begins as a rib high up on the trunk, comes down on it, turns away and lies on the ground up to its end.
void WoodMaker::add_root(const Root& root, int number) {
    const double thick = root.thick * own(20 + number, 0.95, 1.05), end = root.far * own(30 + number, 0.98, 1.02) - thick * root.ends * 0.70, away = std::min(8.6, end - 3.2);
    const double turned = root.turn + own(50 + number, -3, 3), side = own(60 + number) < 0.5 ? -1 : 1, first = own(40 + number, 0, 1.4), lies = own(70 + number, -0.45, 0.05) + (std::fabs(root.turn) < 20 ? 0.45 : 0);
    struct Step {
        double out, up, thick;
    };
    const auto out_to = [&](double part) { return between(away, end, part); };
    const auto thin_to = [&](double part) { return between(1, root.ends, part); };
    std::vector<Step> steps;
    // Seen from below, the ribs go on as the first boughs. On a tall trunk only some do, and the others end in it.
    const double forks = kForks + 22 * (own(100 + number) - 0.6);
    if (is_around_) {
        // Each leaves the trunk at another height, reaches out and turns up.
        const bool is_bough = own(110 + number) < 0.62;
        const double far = own(105 + number, 19, 23), slim = own(115 + number, 0.88, 1.12);
        if (is_bough) {
            for (const double part : {1.0, 0.82, 0.64, 0.46, 0.30, 0.16, 0.04}) steps.push_back({between(5.6, far, std::sin(part * kPi / 2)), between(forks, kTall - 3, part), (0.66 - 0.17 * part - 0.18 * part * part * part) * slim});
        } else {
            steps.push_back({2.5, forks - 2, 0.50});
        }
        steps.insert(steps.end(), {{is_bough ? 5.8 : 4.8, between(26, forks, 0.55), 0.62}, {5.7, 26, 0.66}});
    } else if (is_low_) steps.insert(steps.end(), {{22.0, 45, 0.50}, {17.0, 36, 0.58}, {12.4, 29, 0.66}, {8.6, 23, 0.72}, {6.1, 18, 0.74}});
    else steps.insert(steps.end(), {{5.2, top_ + 4, 0.60}, {5.5, top_, 0.64}});
    steps.insert(steps.end(), {{5.7, 14.5, 0.70}, {6.2 + root.lifts * 0.2, 8.8 + root.lifts * 0.8, 0.86}, {away, 4.7 + root.lifts, 1}, {out_to(0.30), 2.8 + root.lifts * 0.8, thin_to(0.35)}, {out_to(0.58), 1.2 + root.lifts * 0.3, thin_to(0.58)},
                               {out_to(0.82), thick * thin_to(0.78) * -0.30 + lies * 0.6, thin_to(0.78)}, {out_to(1.03), thick * thin_to(0.92) * -0.72, thin_to(0.92)}, {end + 3.0, thick * root.ends * -1.22, root.ends * 0.92}});
    std::vector<Bend> bends;
    for (const Step& at : steps) {
        const double turn = (turned + root.twists * (softly(4, 26, at.up) + (is_around_ ? 0.8 * softly(20, 56, at.up) : 0))) * kDegree, free = softly(away - 1, away + 4, at.out) * (at.up < 12 ? 1 : 0);
        const double aside = side * (root.winds * std::sin(first + (at.out - away) * 0.46) * free + (is_around_ ? 1.8 * std::sin(first + (at.up - forks) * 0.15) * softly(forks, forks + 16, at.up) : 0));
        const Vector out = out_of(turn), beside{out.y, -out.x, 0};
        bends.push_back({out * at.out + beside * aside + heart(at.up), thick * at.thick});
    }
    Like like;
    like.up = out_of((turned + root.twists) * kDegree);
    like.folded = 1;
    like.ridged = 0.075;
    like.tall = 0.10;
    like.soft = 1.9;
    add_strand(bends, like);
    const Vector from = bends[bends.size() - 2].at, to = bends.back().at;
    ends_.push_back({{from.x, from.y, 0}, std::atan2(to.x - from.x, to.y - from.y)});
}

void WoodMaker::add_branch(const Branch& branch, int number) {
    std::vector<Bend> bends;
    // One that leaves the ground is as thick as its quads are wide, or its skin has holes.
    const double side = own(80 + number, -1.1, 1.1), thick = std::max(branch.thick * own(90 + number, 0.92, 1.08), branch.high > 0 && !is_rough_ ? skin_.cell() : 0);
    const auto add = [&](double part, double up, double thin) {
        const double turn = between(branch.turn, branch.to_turn, part * (2 - part)) * kDegree, far = between(branch.from, branch.far, part);
        const Vector out = out_of(turn), beside{out.y, -out.x, 0};
        bends.push_back({out * far + beside * (side * std::sin(std::clamp(part, 0.0, 1.0) * kPi * 1.3)) + heart(up), thick * thin});
    };
    Like like;
    like.up = {0, 0, 1};
    like.light = 0.70;  // They lie in the dark between the thick ones, which one can count even on a small screen.
    like.folded = thick > 1.45 ? 0.5 : 0;
    like.ridged = 0.05;
    like.soft = 1.1;
    if (branch.climbs > 0) {
        const auto rib = [&](double out, double up, double thin) { bends.push_back({out_of(branch.turn * kDegree) * out + heart(up), thick * thin}); };
        rib(5.6, branch.climbs + 3, 0.70);
        rib(6.2, branch.climbs, 0.80);
        rib(6.9, branch.climbs * 0.60, 0.95);
        rib(7.7, branch.climbs * 0.33, 1.05);
        add(0.12, 2.1, 1.05);
        add(0.40, 1.0, 1);
        add(0.72, 0.30, 0.88);
        add(1, -0.75, 0.66);
        like.up = out_of(branch.turn * kDegree);
    } else if (branch.high > 0) {
        add(-0.10, -0.6, 1.1);
        add(0.06, branch.high * 0.60, 1.05);
        add(0.32, branch.high, 1);
        add(0.62, branch.high * 0.80, 0.95);
        add(0.88, 0.6, 0.92);
        add(1, -1.2, 0.85);
        like.up = out_of(branch.turn * kDegree) * -1;
    } else {
        add(0, 1.6, 0.90);
        add(0.25, 1.6, 1.02);
        add(0.55, 1.0, 0.92);
        add(0.80, 0.35, 0.82);
        add(1, -0.60, 0.68);
    }
    add_strand(bends, like);
}

// The tree has grown around an old wound there.
void WoodMaker::add_burl(double turn, double up, double thick) {
    const Vector out = out_of(turn * kDegree) * (is_around_ ? 0.84 : 1), middle = heart(up);
    Like like;
    like.up = {0, 0, 1};
    like.folded = 0.7;
    like.ridged = 0.12;
    like.soft = 2.4;
    like.is_knot = true;
    add_strand({{middle + out * 3.0 + Vector{0, 0, -0.8}, thick * 0.80}, {middle + out * 5.6, thick}, {middle + out * 7.4 + Vector{0, 0, 0.3}, thick * 0.94}}, like);
}

// What the game's camera never sees: the roots to the north, and what has grown on a tall trunk.
void WoodMaker::add_far_side() {
    const auto turned = [&](int which, double turn) { return turn + own(which, -7, 7); };
    const double lifts = plan_.ends > 0 ? 2.4 : 0;
    int root = plan_.roots, branch = plan_.branches;
    add_root({kSeam, own(121, 18.5, 21), own(122, 3.6, 4.2), 0.78, 1.3, 0, lifts}, root++);
    add_root({turned(123, -156), own(124, 18.5, 21), own(125, 3.3, 4.0), 0.78, 1.3, own(126, -12, 14), lifts}, root++);
    for (const double turn : {132.0, 180.0, -136.0, 164.0}) {
        const double from = turned(140 + branch, turn);
        add_branch({from, 11, from + own(146 + branch, -16, 16), own(152 + branch, 16.5, 19.5), own(158 + branch, 1.5, 2.2), 0, branch % 2 ? 0.0 : own(164 + branch, 10, 15)}, branch);
        branch++;
    }
    for (int i = 0; i < 2; i++) add_burl(own(170 + i, -180, 180), own(172 + i, 20, 44), own(174 + i, 2.4, 3.4));
}

// --- Its skin --------------------------------------------------------------------------------------------------------

// The crown hangs over it: only what reaches out to the south and to both sides has all of the light.
double WoodMaker::shade_of_crown(const Vector& at) const {
    // Between tall trunks light comes from the side, too. None gets to where they go into the dark of the crown, or one would see them end there.
    if (is_around_) return (0.66 + 0.34 * softly(5, 14.5, std::hypot(at.x, at.y))) * (1 - 0.30 * softly(34, 66, at.z)) * (1 - 0.92 * softly(kInside + 13, kInside, length(at - Vector{0, 0, kCrown})));
    const double least = is_low_ ? 0.46 : 0.56, out = std::hypot(at.x * 0.74, at.y);
    return (least + (1 - least) * softly(5.0, 14.5, out)) * (1 - (is_low_ ? 0.70 : 0.55) * softly(6, is_low_ ? 36 : 21, at.z));
}

WoodMaker::Spot WoodMaker::spot_of(const WoodSkin::Spot& spot) const {
    const Vector &at = spot.at, &normal = spot.normal;
    Spot known;
    if (!spot.is_seen) return known;
    const double open = form_.open(at, normal);
    known.light = open * shade_of_crown(at) * starts_[spot.strand].light;
    known.place = form_.place_on(spot.strand, at);
    // Moss lies on what is turned up and to the north, close to the ground, and in folds that stay damp.
    const double north = std::max(-normal.y, 0.0), upper = softly(0.35, 0.90, normal.z + 0.20 * north), low = 1 - 0.70 * softly(2.5, 11, at.z);
    const double patch = 0.5 + 0.5 * std::sin(at.x * 0.33 + own(90) * 6 + 1.3 * std::sin(at.y * 0.27)) * std::sin(at.y * 0.38 + own(91) * 6);
    const double damp = (1 - open) * softly(0.1, 0.6, normal.z);
    known.moss = std::clamp(upper * low * between(0.35, 1.15, patch) + 0.35 * damp * low + 0.30 * (1 - softly(0.2, 2.4, at.z)) + (is_around_ ? 0.62 * north * patch * (1 - softly(12, 46, at.z)) : 0), 0.0, 1.0);
    return known;
}

// The picture of the bark goes on over its edges, so each quad lies where its numbers are small. Those of the title have to stay as they are, because some of
// them are stretched later (stretch_wood), and they are short enough. A tall trunk is one piece from its foot to its forks: some barks are longer than their
// picture (wood_shaders.h), and one would see where they begin again.
void WoodMaker::lay(WoodCorner (&corners)[4]) const {
    const auto place = [&](double WoodCorner::*number, double period, double most, bool is_one) {
        double least = 1e9;
        for (const WoodCorner& corner : corners) least = std::min(least, corner.*number);
        const double begins = is_low_ || is_one ? 0 : std::floor(least / period) * period;
        for (WoodCorner& corner : corners) corner.*number = std::clamp(corner.*number - begins, 0.0, most);
    };
    place(&WoodCorner::around, kBarkAround, WoodCorner::kLongest / 2, false);
    place(&WoodCorner::way, kBarkAlong, WoodCorner::kLongest * (is_around_ ? 0.998 : 0.75), is_around_);
}

// Where on a knot it lies: so far from its middle along the skin, and to that side
void WoodMaker::ring(WoodCorner& corner, size_t strand, const WoodForm::Place& place) const {
    const WoodForm::Bead& end = form_.beads(strand).back();
    const double out = std::max(end.way + end.thick * kPi / 2 - place.line, 0.0);
    const Vector around = cross(place.along, corner.normal);
    if (length(around) > 0.02) corner.along = unit(around);
    const int number = static_cast<int>(strand);
    const double turn = place.turn + 2 * kPi * own(1200 + number);
    corner.around = WoodCorner::kHeart + out * std::cos(turn);
    corner.way = WoodCorner::kHeart + out * std::sin(turn);
    corner.is_knot = true;
    corner.folded = own(1300 + number);  // No two of them are the same.
}

// Where two strands meet both cover the quad: the first one all of it, and the next one only its own part, so that no gap is left between them.
void WoodMaker::cover(const WoodSkin::Quad& quad) {
    std::array<size_t, 4> strands{};
    size_t count = 0;
    Vector middle;
    for (const uint32_t spot : quad.spots) {
        const size_t strand = skin_.spots()[spot].strand;
        bool is_new = true;
        for (size_t i = 0; i < count; i++) is_new = is_new && strands[i] != strand;
        if (is_new) strands[count++] = strand;
        middle = middle + skin_.spots()[spot].at * 0.25;
    }
    for (size_t i = 1; i < count; i++) {
        for (size_t k = i; k > 0 && strands[k] < strands[k - 1]; k--) std::swap(strands[k], strands[k - 1]);
    }
    for (size_t i = 0; i < count; i++) {
        WoodForm::Place places[4];
        double nearest = 1e9;
        int fold = -1;  // the next one to any of them
        for (int k = 0; k < 4; k++) {
            const WoodSkin::Spot& at = skin_.spots()[quad.spots[k]];
            places[k] = at.strand == strands[i] ? spots_[quad.spots[k]].place : form_.place_on(strands[i], at.at);
            const int next = form_.next_fold(strands[i], places[k]);
            const double far = next < 0 ? 1e9 : std::fabs(form_.fold_from(strands[i], next, places[k]));
            if (far < nearest) nearest = far, fold = next;
        }
        WoodCorner corners[4];
        for (int k = 0; k < 4; k++) {
            const uint32_t number = quad.spots[k];
            const WoodSkin::Spot& at = skin_.spots()[number];
            const Spot& spot = spots_[number];
            const WoodForm::Place& place = places[k];
            const double turn = place.turn - 2 * kPi * std::round((place.turn - places[0].turn) / (2 * kPi));
            WoodCorner& corner = corners[k];
            corner.at = at.at;
            corner.normal = at.normal;
            corner.along = place.along;
            corner.light = spot.light;
            if (starts_[strands[i]].is_knot) {
                ring(corner, strands[i], place);
            } else {
                corner.around = starts_[strands[i]].around + turn * place.wide * kFlows;
                corner.way = starts_[strands[i]].way + place.way;
                if (fold >= 0) corner.fold = form_.fold_from(strands[i], fold, place), corner.folded = form_.fold_deep(strands[i], fold, place);
            }
            corner.moss = spot.moss;
            corner.high = std::max(at.at.z - mound_at(at.at), 0.0);
            corner.is_closed = is_around_ && at.at.z < kForks - 8;
            if (i > 0) {
                double others = 1e9;
                for (size_t other = 0; other < count; other++) {
                    if (other != i) others = std::min(others, form_.far_from(strands[other], at.at));
                }
                corner.there = std::clamp(0.5 + (others - form_.far_from(strands[i], at.at)) / 1.6, 0.0, 1.0);
            }
        }
        if (!corners[0].is_knot) lay(corners);
        add(dot(middle, eye_), corners);
    }
}

// Around the wood the ground is dark and damp, and moss begins there. It ends before the picture of the tree does (kForestTrunk).
void WoodMaker::add_ground(int row) {
    constexpr double kEast = 27.6, kSouth = 20.4, kBelow = 0.9;
    const auto place = [&](int column, int down) { return Vector{std::clamp(-kAside + column * kCell, -kEast, kEast), std::min(kSouth - (kRows - down) * kCell, kSouth), 0}; };
    std::vector<double> far;
    for (int column = 0; column <= kColumns; column++) {
        const bool is_edge = column == 0 || column == kColumns || row == kRows || soil_.empty();  // The first row is one, too.
        far.push_back(is_edge ? kReaches : form_.far(place(column, row) + Vector{0, 0, 0.4}));
    }
    for (size_t column = 0; !soil_.empty() && column < static_cast<size_t>(kColumns); column++) {
        const double around[4] = {soil_[column], soil_[column + 1], far[column + 1], far[column]};
        // None below the wood itself, and none far from it
        if (*std::max_element(std::begin(around), std::end(around)) < -kBelow || *std::min_element(std::begin(around), std::end(around)) >= kReaches) continue;
        WoodCorner corners[4];
        for (int k = 0; k < 4; k++) {
            WoodCorner& corner = corners[k];
            corner.at = place(static_cast<int>(column) + (k == 1 || k == 2), row - 1 + (k > 1));
            corner.along = {0, 1, 0};
            corner.kind = WoodKind::kSoil;
            corner.around = corner.at.x + WoodCorner::kHeart;
            corner.way = corner.at.y + WoodCorner::kHeart;
            corner.there = 1 - softly(-0.4, kReaches, around[k]);
            corner.light = (1 - 0.40 * corner.there) * shade_of_crown(corner.at + Vector{0, 0, 1});
            corner.moss = 0.5;
        }
        add(-1000 + row, corners);
        if (!is_low_ && !is_around_) add_grass(corners[0].at, corners[1].at.x - corners[0].at.x, around);
    }
    soil_ = std::move(far);
}

// Grass grows over the rim of that ground, so that it ends in single blades and not in a line. `around`: how far the wood is from the corners of this piece
void WoodMaker::add_grass(const Vector& from, double wide, const double (&around)[4]) {
    constexpr int kAcross = 2, kTries = 8;
    constexpr double kEast = 25.4, kSouth = 19.8;
    for (int i = 0; i < kTries; i++) {
        const int place = static_cast<int>(std::lround((from.x + 40) * 8)) * 512 + static_cast<int>(std::lround((from.y + 40) * 8));
        const auto one = [&](int which) { return chance(place + i, which, 587); };
        const double across = (i % kAcross + one(1)) / kAcross, down = (i / kAcross + one(2)) * kAcross / kTries;
        const double far = between(between(around[0], around[1], across), between(around[3], around[2], across), down);
        const Vector root{from.x + across * wide, from.y + down * kCell, 0};
        // In tufts, with bare earth in between, and none behind the trunk
        const double tuft = 0.5 + 0.5 * std::sin(root.x * 0.62 + own(92) * 6 + std::sin(root.y * 0.5)) * std::sin(root.y * 0.71 + own(93) * 6);
        if (one(3) > softly(0.4, 1.9, far) * (1 - 0.7 * softly(2.8, 5.0, far)) * between(0.10, 0.85, tuft) || std::fabs(root.x) > kEast || root.y > kSouth || root.y < 0.35 * std::fabs(root.x) - 8) continue;
        // None below a tree that stands on its roots, where it is dark
        if (std::min(form_.far(root + Vector{0, 0, 4}), form_.far(root + Vector{0, 0, 8})) < 0.4) continue;
        add_blade(root, place + i, std::min(2.1 + 2.8 * one(4) * one(5) + 1.0 * one(6), 1.5 + 1.1 * far), 0.58 + 0.10 * std::min(far, 3.0));
    }
}

void WoodMaker::add_blade(const Vector& root, int number, double high, double light) {
    constexpr double kMargin = 0.5;
    const auto one = [&](int which) { return chance(number, which, 587); };
    const Vector up = unit({0, -eye_.z, eye_.y});  // It stands as the cards of the meadow do, so that one sees all of its height.
    const double thick = 0.31 + 0.15 * one(7), leans = (one(8) - 0.5) * 2.4, bends = (one(9) - 0.5) * 2, aside = thick + 0.25 * std::fabs(bends) + kMargin;
    WoodCorner corners[4];
    for (int k = 0; k < 4; k++) {
        const double side = k == 1 || k == 2 ? aside : -aside, end = k < 2 ? 1 : 0;
        WoodCorner& corner = corners[k];
        corner.at = root + up * (high * end) + Vector{side + leans * end, 0, 0};
        corner.normal = {0, 0.30, 0.954};
        corner.kind = WoodKind::kBlade;
        corner.light = light;
        corner.around = WoodCorner::kHeart + side;
        corner.moss = end;
        corner.high = thick * 4;
        corner.fold = bends;
        corner.folded = one(10);
    }
    add(dot(root, eye_), corners);
}

// How much higher the ground is where a root goes into it
double WoodMaker::mound_at(const Vector& at) const {
    double high = 0;
    for (const End& end : ends_) {
        const Vector out = out_of(end.turn);
        const double along = (at.x - end.at.x) * out.x + (at.y - end.at.y) * out.y, aside = (at.x - end.at.x) * out.y - (at.y - end.at.y) * out.x;
        high = std::max(high, 1.5 * softly(-2.0, 2.4, along) * std::exp(-aside * aside / 14));
    }
    return high;
}

// Where a root goes into the ground grass stands around its end, and higher than elsewhere.
void WoodMaker::add_tufts() {
    constexpr int kBlades = 9;
    constexpr double kStep = 0.25, kFurthest = 6;
    for (size_t i = 0; i < ends_.size(); i++) {
        const End& end = ends_[i];
        for (int k = 0; k < kBlades; k++) {
            const int number = 90000 + static_cast<int>(i) * 64 + k;
            const double turn = end.turn + ((k + chance(number, 1, 587)) / kBlades - 0.5) * 3.2;
            const Vector out = out_of(turn);
            double far = 0;
            while (far < kFurthest && form_.far(end.at + out * far + Vector{0, 0, 0.5}) < 0.05) far += kStep;
            const Vector root = end.at + out * (far + 0.5 * chance(number, 2, 587));
            if (far >= kFurthest || std::fabs(root.x) > 25.4 || root.y > 19.8 || root.y < 0.35 * std::fabs(root.x) - 8 || form_.far(root + Vector{0, 0, 4}) < 0.4) continue;
            add_blade(root, number, 2.4 + 1.9 * chance(number, 3, 587), 0.60 + 0.15 * chance(number, 4, 587));
        }
    }
}

// It is dark where it goes up into the crown.
void WoodMaker::add_dark() {
    if (is_low_ || is_around_) return;
    const double wide = tree_.trunk * 1.05;
    Quad quad{-900, {}};
    for (int k = 0; k < 4; k++) {
        const double up = k < 2 ? wide : -wide;
        PlantCorner corner;
        corner.shape = PlantShape::kHollow;
        corner.colours = kBarkColours;
        corner.across = k == 1 || k == 2 ? 1 : -1;
        corner.along = k < 2 ? 0 : 1;
        corner.x = plan_.leans * top_ + corner.across * wide;
        corner.y = -up * eye_.z;
        corner.z = top_ - 1 + up * eye_.y;
        corner.turned_y = 0.3;
        corner.light = 0.2;
        quad.corners[k] = corner.packed();
    }
    quads_.push_back(quad);
}

// The outline of a strand is soft (kWood). Where one of them stands before another one whose outline is there as well, both together would still let through
// what lies behind the tree, as a bright line. So it is dark inside of them all.
void WoodMaker::add_core() {
    constexpr size_t kLong = 2;
    constexpr double kWide = 0.70, kLowest = 3;
    for (size_t strand = 0; strand < form_.count() && !is_around_; strand++) {
        const std::vector<WoodForm::Bead>& beads = form_.beads(strand);
        for (size_t i = 0; i + 1 < beads.size(); i += kLong) {
            const WoodForm::Bead &from = beads[i], &to = beads[std::min(i + kLong, beads.size() - 1)];
            const Vector along = unit(to.at - from.at), aside = unit(cross(along, eye_));
            WoodCorner corners[4];
            bool is_free = from.at.z > kLowest && to.at.z > kLowest && std::max(from.at.z, to.at.z) < top_ - 0.5;
            for (int k = 0; k < 4; k++) {
                const WoodForm::Bead& bead = k < 2 ? from : to;
                WoodCorner& corner = corners[k];
                corner.at = bead.at + aside * (bead.thick * kWide * (k == 1 || k == 2 ? 1 : -1));
                corner.normal = eye_;
                corner.along = along;
                corner.kind = WoodKind::kDark;
                is_free = is_free && corner.at.z > 0;
            }
            if (is_free) add(dot((from.at + to.at) * 0.5, eye_) - from.thick * 0.6, corners);
        }
    }
}

// A roof over each strand but the thinnest, as wide as that is
void WoodMaker::add_plain() {
    constexpr size_t kLong = 3;
    constexpr double kThinnest = 1.5, kFalls = 0.35;
    const double highest = is_low_ || is_around_ ? top_ : 14;
    for (size_t strand = 0; strand < form_.count(); strand++) {
        const std::vector<WoodForm::Bead>& beads = form_.beads(strand);
        size_t last = beads.size() - 1;
        while (last > kLong && beads[last].at.z + beads[last].thick < 0) last--;  // The rest of it is in the ground.
        const auto corner_at = [&](size_t number, int side) {
            const WoodForm::Bead& bead = beads[number];
            const Vector along = unit(beads[std::min(number + kLong, last)].at - beads[number < kLong ? 0 : number - kLong].at), out = side == 0 ? bead.up : cross(along, bead.up) * side - bead.up * kFalls;
            WoodCorner corner;
            corner.at = bead.at + (out + (number == last ? along : Vector{0, 0, 0})) * bead.thick;  // Its end is round.
            corner.at.z = std::max(corner.at.z, 0.0);
            corner.normal = unit(out);
            corner.along = along;
            corner.light = shade_of_crown(corner.at) * (side == 0 ? 0.8 : 0.5);
            corner.kind = WoodKind::kPlain;
            return corner.packed();
        };
        for (size_t i = 0; i < last && beads[last / 2].thick > kThinnest; i += kLong) {
            const size_t next = std::min(i + kLong, last);
            if (std::min(beads[i].at.z, beads[next].at.z) > highest) continue;
            for (const int side : {-1, 1}) plain_.push_back({dot(beads[i].at + beads[next].at, eye_), {corner_at(i, 0), corner_at(next, 0), corner_at(next, side), corner_at(i, side)}});
        }
    }
}

// --- All of it -------------------------------------------------------------------------------------------------------

bool WoodMaker::step() {
    if (row_ <= kRows) {
        if (soil_.empty()) add_dark(), add_core(), add_plain();
        if (is_rough_) row_ = kRows + 1;
        else add_ground(row_++);
        if (row_ > kRows && !is_rough_ && !is_low_ && !is_around_) add_tufts();
        return true;
    }
    if (!is_found_) {
        is_found_ = !skin_.step();
        return true;
    }
    constexpr size_t kSpots = 24, kQuads = 24;
    if (spots_.size() < skin_.spots().size()) {
        for (size_t i = 0; i < kSpots && spots_.size() < skin_.spots().size(); i++) spots_.push_back(spot_of(skin_.spots()[spots_.size()]));
        return true;
    }
    if (net_.empty()) {
        net_ = skin_.quads();
        return !net_.empty();
    }
    if (covered_ < net_.size()) {
        for (size_t i = 0; i < kQuads && covered_ < net_.size(); i++) cover(net_[covered_++]);
        return true;
    }
    if (has_guests_ || is_rough_) return false;
    has_guests_ = true;
    add_guests();
    return true;
}

std::vector<Corner> WoodMaker::placed(std::vector<Quad>& quads) const {
    std::stable_sort(quads.begin(), quads.end(), [](const Quad& a, const Quad& b) { return a.depth < b.depth; });
    std::vector<Corner> all;
    all.reserve(quads.size() * 4);
    for (const Quad& quad : quads) {
        for (Corner corner : quad.corners) {
            corner.x += static_cast<float>(tree_.middle);
            corner.y -= static_cast<float>(tree_.stands);
            all.push_back(corner);
        }
    }
    return all;
}

}  // namespace beyond
