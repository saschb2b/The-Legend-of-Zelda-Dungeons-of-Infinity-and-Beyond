// What grows over the ancient ruins (storey_ruins.h): the wood of the game's first floor, whose grass, leaves and ivy one knows from there. All of it stands on
// the crown of the walls and on the ground around them (wood_floor.h), and none of it hangs over what somebody may look for on a wall.
#include <algorithm>
#include <cmath>

#include "view/corner_light.h"
#include "view/own_chance.h"
#include "view/planter.h"
#include "view/storey_ruins.h"

namespace beyond {

namespace {

constexpr double kRim = UpperStorey::kBehind;  // so far before what stands on it does a wall end at its top

bool is_behind_tree(const Ruins& ruins, double x, double y);

// The sun falls into the breach, brightest in its middle.
double sun_at(const Ruins::Breach& breach, double x, double y) {
    constexpr double kDeep = 34, kShade = 0.5;
    const double half = (breach.to - breach.from) / 2, aside = std::fabs(x - breach.middle()) / half;
    return kShade + (1 - kShade) * (1 - eased((aside - 0.35) / 0.8)) * (1 - eased((breach.at - y) / kDeep));
}

void hang_ivy(double x, double y, double z, double high, double light, int which, Planter& to) {
    const Own own(x, y + which);
    MeadowCard card;
    card.kind = MeadowCard::kFrond;
    card.count = MeadowCard::kIvy;
    card.x = x;
    card.y = y;
    card.wide = own.between(302, 2.3, 3.2);
    card.high = high;
    card.lean = (own(304) - 0.5) * 2.4;
    card.number = own(305);
    card.hue = own.between(306, 0.25, 0.75);
    card.light = light;
    to.go_to(Meadow::kOnWalls, z);
    to.add(card);
}

void grow_in_breach(const Ruins& ruins, bool fine, Planter& to) {
    constexpr double kBack = 26, kRow = 2.6, kApart = 3.1;
    const Ruins::Breach& breach = ruins.breach;
    const double left = breach.from - 1, right = breach.to + 1, rim = breach.at + kRim;
    to.go_to(Meadow::kOnWalls, ruins.crown);
    // Short in the middle, where the sun comes in and one looks at the edge, and longer beside the stones
    for (double y = breach.at - kBack; y < rim - 0.6; y += kRow) {
        for (double x = left; x < right; x += kApart) {
            const Own own(x, y);
            const double at_x = x + own(1) * kApart, at_y = std::min(y + own(2) * kRow, rim - 0.6), aside = eased((std::fabs(at_x - breach.middle()) - 9) / 12);
            if (own(3) > (fine ? 0.82 : 0.45)) continue;
            if (is_behind_tree(ruins, at_x, at_y)) continue;
            const double light = sun_at(breach, at_x, at_y);
            to.add_blades(at_x, at_y, own.between(4, 2.4, 3.6) + 2.2 * aside * own(5), light);
            if (own(6) < 0.10 + 0.18 * aside) to.add_blade(at_x + 1, at_y + 0.4, own.between(7, 5, 7.5), (own(8) - 0.5) * 5, 0.85, Planter::kGreen, light);
            if (fine && own(9) < 0.07) to.add_clover(at_x, at_y + 0.5);
        }
    }
    // Over the edge it hangs down here and there. Without that the stone would end in a line.
    for (double x = left; x < right; x += 1.5) {
        const Own own(x, rim);
        const double at_x = x + own(10) * 1.5, light = sun_at(breach, at_x, rim), below = own.between(11, 0.3, 2.4);
        if (own(12) > 0.72) continue;
        to.go_to(Meadow::kOnWalls, ruins.crown - below);
        to.add_blade(at_x, rim + 0.24 * below, below + own.between(13, 1.2, 3.4), (own(14) - 0.5) * 4, own.between(15, 0.7, 1.0), Planter::kGreen, light);
    }
    to.go_to(Meadow::kOnWalls, ruins.crown);
    const Own own(breach.from, breach.at);
    to.add_fern(breach.from + own.between(20, 2, 5), breach.at - 4.5, own.between(21, 7, 9.5));
    to.add_fern(breach.to - own.between(22, 2, 5), breach.at - 6, own.between(23, 7, 9.5));
    constexpr int kFlowers = 4, kLeaves = 5;
    for (int i = 0; i < kFlowers; i++) to.add_flower(breach.middle() - 11 + 2.6 * i + 3 * own(30 + i), breach.at - 3.5 - 6 * own(35 + i), own.between(40 + i, 4, 6.2), 0.12, 2.2);
    for (int i = 0; i < kLeaves; i++) to.add_fallen(left + (right - left) * own(50 + i), breach.at + 1.6 - 8 * own(56 + i));
    // At both ends, longest at the stones
    constexpr int kVines = 5;
    constexpr double kReaches = 11, kWide = 4, kOverCrack = 9;  // so long it may be over one, which begins 11 below the crown of a low wall
    for (const double way : {1.0, -1.0}) {
        for (int i = 0; i < kVines; i++) {
            const Own there(way > 0 ? breach.from : breach.to, i * 7.0);
            const double part = (i + 0.6 * there(60)) / kVines, x = (way > 0 ? breach.from : breach.to) + way * (kReaches * part - 3);
            // A lamp hung high on a deep wall reaches almost to its rim. Only the short tips of ivy survive above the flames.
            const auto burns = [&](const Ruins::Taken& one) {
                const double up = breach.at - one.across;
                return one.what == Ruins::Taken::kLight && one.side == breach.side && up > 2 * kTile && up < Ruins::kNear && one.from < x + kWide && one.to > x - kWide;
            };
            const double most = std::any_of(ruins.taken.begin(), ruins.taken.end(), burns) ? 4 : ruins.has_crack(breach.side, breach.at, x - kWide, x + kWide) ? kOverCrack : MeadowCard::kHighest;
            hang_ivy(x, rim + 0.3 + 0.02 * i, ruins.crown + 0.8 * there(61), std::min((15 - 9 * part) * there.between(62, 0.8, 1.05), most), 0.95 * sun_at(breach, x, rim), i, to);
        }
    }
}

// Whether a tree hides it, or its roots on the crown of the wall: nobody draws them after what grows behind them.
bool is_behind_tree(const Ruins& ruins, double x, double y) {
    constexpr double kUp = 0.68, kTrunk = 8, kBack = 12, kRoots = 9, kCovers = 13;  // so far behind the edge the trunk stands, and so far its roots reach and hide
    return std::any_of(ruins.trees.begin(), ruins.trees.end(), [&](const Ruins::Tree& tree) {
        const bool is_north = tree.side == WallFrame::kNorth;
        const double way = tree.side == WallFrame::kEast ? 1 : -1, edge = tree.at - way * kRim, place = is_north ? x : y, out = is_north ? edge - y : (x - edge) * way;
        const double from_trunk = is_north ? std::fabs(x - tree.trunk) : std::fabs(out - kBack), behind = is_north ? out - kBack : tree.trunk - y;
        if (from_trunk < (is_north ? kTrunk : 21) && behind > -2 && behind < (is_north ? kUp : 0.9) * tree.body.high) return true;
        return place > tree.from && place < tree.to && out > 1.5 && out < (is_north ? kCovers : kRoots);
    });
}

// Whether the stones that still stand hide it: they reach up the picture, and further out than their feet.
bool is_hidden(const Ruins& ruins, double x, double y) {
    constexpr double kUp = 0.72, kOut = 0.35;
    if (is_behind_tree(ruins, x, y)) return true;
    return std::any_of(ruins.runs.begin(), ruins.runs.end(), [&](const UpperStorey::Run& run) {
        const bool is_north = run.side == WallFrame::kNorth;
        const double place = is_north ? x : y, out = is_north ? run.at - y : run.side == WallFrame::kWest ? run.at - x : x - run.at;
        if (out < 0 || place < run.from - Ruins::kDeep || place > run.to) return false;
        const double high = Ruins::foot_of(std::ceil(std::max(ruins.left_of(run, std::clamp(place, run.from, run.to)), 0.0)));
        return high > 0 && out < Ruins::kDeep + 3 + (is_north ? kUp : kOut) * high;
    });
}

// Six fronds, those behind first (Planter::add_fern), as dark as their place
void add_fern(double x, double y, double size, double light, double hue, bool fine, Planter& to) {
    const int fronds = fine ? 6 : 4;
    for (int i = 0; i < fronds; i++) {
        const Own own(x + i, y);
        const double part = (i % 2 ? fronds - 1 - i / 2 : i / 2) / (fronds - 1.0) * 2 - 1;
        MeadowCard card;
        card.kind = MeadowCard::kFrond;
        card.count = MeadowCard::kFern;
        card.x = x + part * 0.8;
        card.y = y + i * 0.45;
        card.wide = size * 0.24;
        card.high = size * own.between(90, 0.85, 1.1);
        card.lean = std::clamp(part * size * 0.85, -MeadowCard::kFarthest, MeadowCard::kFarthest);
        card.number = own(91);
        card.hue = hue;
        card.light = light;
        to.add(card);
    }
}

// All that grows out there: greener and lighter close to the walls and where the sun gets through, and dark in the haze
class Slope {
public:
    Slope(const Ruins& ruins, const WoodFloor& wood, const WoodPlaces& places, bool fine, Planter& to) : ruins_(ruins), wood_(wood), places_(places), fine_(fine), to_(to) {}
    void add_grass() const;
    void add_ferns() const;
    void add_litter() const;

private:
    double light_at(double x, double y) const {
        constexpr double kLight = 0.86, kHazy = 0.55;  // The haze shines by itself, and what grows in it is no darker than that.
        return kLight * std::min(wood_.light_at(x, y) * (1 - kHazy * wood_.haze_at(x, y)) + 0.6 * places_.sun_at(x, y), 1.0);
    }
    double hue_at(double x, double y) const { return std::clamp(0.42 - 0.34 * wood_.haze_at(x, y) + 0.4 * places_.sun_at(x, y), 0.0, 1.0); }
    bool is_free(double x, double y) const;
    double way_to_foot(double x, double y) const;  // of the nearest trunk

    const Ruins& ruins_;
    const WoodFloor& wood_;
    const WoodPlaces& places_;
    const bool fine_;
    Planter& to_;
};

// Not on a wall or over a way, which has a top of its own, and not where something would have to hide it that is drawn before it
bool Slope::is_free(double x, double y) const {
    constexpr double kTrunk = 8.5, kUp = 0.68, kHigh = 40, kFoot = 3;
    const RoomPlan& plan = ruins_.plan;
    if (plan.tile_at(x, y) != RoomPlan::kNothing || plan.is_over_way(static_cast<int>(std::floor((x - plan.x) / kTile)), static_cast<int>(std::floor((y - plan.y) / kTile))) || is_hidden(ruins_, x, y)) return false;
    return std::none_of(places_.feet.begin(), places_.feet.end(), [&](const WoodPlaces::Place& foot) { return std::fabs(x - foot.x) < kTrunk && y < foot.y + kFoot && y > foot.y - kUp * kHigh; });
}

double Slope::way_to_foot(double x, double y) const {
    double least = 1000;
    for (const WoodPlaces::Place& foot : places_.feet) least = std::min(least, std::hypot(x - foot.x, 1.6 * (y - foot.y)));
    return least;
}

// Grass stands in clumps, highest in their middle, with nothing between them. Each asks once how many tufts it has, and for the light of every one of them.
template <typename Free, typename Light>
void add_clump(double x, double y, double wide, double high, int tufts, const Free& is_free, const Light& light_at, Planter& to) {
    constexpr double kTurn = 6.28318530717959, kFlat = 0.6, kLower = 0.45;
    for (int i = 0; i < tufts; i++) {
        const Own own(x + i, y);
        const double far = std::sqrt((i + 0.4) / tufts), way = kTurn * (0.38 * i + 0.2 * own(77)), at_x = x + wide * far * std::cos(way), at_y = y + kFlat * wide * far * std::sin(way);
        if (!is_free(at_x, at_y)) continue;
        const double size = high * (1 - kLower * far) * own.between(74, 0.85, 1.15), light = light_at(at_x, at_y);
        if (own(73) < 0.8) to.add_blades(at_x, at_y, size, light);
        else to.add_blade(at_x, at_y, 1.4 * size, (own(76) - 0.5) * 5, 0.9, Planter::kGreen, light);
    }
}

// It is where there is moss, and hardly any on bare earth or far from the walls.
void Slope::add_grass() const {
    constexpr double kApart = 11, kNear = 2.5, kFar = 66, kSunny = 0.6, kWide = 4.6, kHigh = 4.6, kMost = 0.78;  // Never everywhere, or it would be a bed with edges.
    const RoomPlan& plan = ruins_.plan;
    for (double y = plan.y; y < plan.y + plan.height * kTile + kFar; y += kApart) {
        for (double x = plan.x; x < plan.x + plan.width * kTile; x += kApart) {
            const Own own(x, y);
            const double at_x = x + own(70) * kApart, at_y = y + own(71) * kApart, way = wood_.way_out(at_x, at_y), sun = places_.sun_at(at_x, at_y);
            if (way < kNear || way > kFar) continue;
            const double much = std::max(kMost * eased((WoodFloor::moss_at(at_x, at_y) - 0.4) / 0.4) * (1 - eased((way - 6) / (kFar - 6))), kSunny * sun);
            if (own(72) > much) {
                if (own(78) < 0.07 && way < 14 && is_free(at_x, at_y)) to_.go_to(Meadow::kOnWalls, wood_.high_at(at_x, at_y)), to_.add_fallen(at_x, at_y, true);  // The wood here is violet, and its twigs are not.
                continue;
            }
            const double size = own.between(79, 0.5, 1.2);
            to_.go_to(Meadow::kOnWalls, wood_.high_at(at_x, at_y));
            add_clump(at_x, at_y, kWide * size, kHigh * size, fine_ ? 3 + static_cast<int>(5 * size * own(75)) : 2, [&](double to_x, double to_y) { return is_free(to_x, to_y); },
                      [&](double to_x, double to_y) { return light_at(to_x, to_y); }, to_);
        }
    }
}

// Ferns, larger than all else there, so nobody takes them for something of the room. They stand in twos and threes of different sizes, at the foot of a trunk and where there
// is most moss, and further out there are none: the wood gets quieter there. None is so close to the wall in the south that it would reach over that.
void Slope::add_ferns() const {
    constexpr double kApart = 24, kFew = 32, kNear = 10, kFar = 64, kRoots = 13, kAtFoot = 26, kLeast = 5.5, kMost = 13, kMoss = 0.54;
    const RoomPlan& plan = ruins_.plan;
    const double apart = fine_ ? kApart : kFew;
    const auto plant = [&](double x, double y, double size) {
        const double way = wood_.way_out(x, y);
        if (way < kNear || way > kFar || way_to_foot(x, y) < kRoots || !is_free(x, y)) return;
        to_.go_to(Meadow::kOnWalls, wood_.high_at(x, y));
        add_fern(x, y, size, light_at(x, y), std::clamp(hue_at(x, y) + 0.16 * (Own(x, y)(97) - 0.5), 0.0, 1.0), fine_, to_);
    };
    for (double y = plan.y - kFar; y < plan.y + plan.height * kTile + kFar; y += apart) {
        for (double x = plan.x - kFar; x < plan.x + plan.width * kTile + kFar; x += apart) {
            const Own own(x, y);
            const double at_x = x + own(93) * apart, at_y = y + own(94) * apart, size = own.between(95, 0.75 * kMost, kMost);
            if (way_to_foot(at_x, at_y) > kAtFoot && WoodFloor::moss_at(at_x, at_y) < kMoss) continue;
            const double turned = own(96) < 0.5 ? -1 : 1;
            plant(at_x, at_y, size);
            plant(at_x + turned * own.between(98, 6, 9), at_y + own.between(99, -3.5, 4), own.between(89, kLeast, 0.8 * size));
            if (own(88) < 0.5) plant(at_x - turned * own.between(87, 5, 8), at_y + own.between(86, 1, 5), own.between(85, kLeast, 0.65 * size));
        }
    }
}

// The same moss, fallen leaves and ferns as in the wood. Their patches follow the hollows of the bank below the low wall.
void Slope::add_litter() const {
    const RoomPlan& plan = ruins_.plan;
    if (places_.has_fallen) {
        for (int i = 0; i < (fine_ ? 10 : 6); i++) {
            const Own own(places_.fallen.x + i, places_.fallen.y);
            const double along = own.between(197, -23, 18), x = places_.fallen.x + along, y = places_.fallen.y + along * places_.slope;
            to_.go_to(Meadow::kOnWalls, wood_.high_at(x, y) + 4.2);
            to_.add_moss(x, y, own.between(198, 1.6, 3.2), MeadowCard::kDeep);
        }
    }
    const double step = fine_ ? 11 : 15;
    for (double left = plan.x; left < plan.x + plan.width * kTile; left += step) {
        const double edge = plan.south_of(left);
        if (edge > 1e8) continue;
        for (double down = 6; down < 63; down += step) {
            const Own own(left, edge + down);
            const double x = left + step * own(190), y = edge + down + step * own(191);
            if (!is_free(x, y) || y < plan.south_of(x) + 6 || way_to_foot(x, y) < 9) continue;
            to_.go_to(Meadow::kOnWalls, wood_.high_at(x, y));
            if (own(192) < WoodFloor::moss_at(x, y)) to_.add_moss(x, y, own.between(193, 2.4, 5.2), MeadowCard::kDeep);
            if (own(194) < 0.22) add_fern(x, y, own.between(195, 6, 12), light_at(x, y), hue_at(x, y), fine_, to_);
            else if (own(196) < 0.7) to_.add_fallen(x, y);
        }
    }
}

// On what is left of the courses, between the cushions of moss
void grow_on_tops(const Ruins& ruins, bool fine, Planter& to) {
    constexpr double kLeast = 7, kMost = 27, kUp = 0.67, kFront = 1.2, kLight = 0.86, kWide = 3.4, kHigh = 4.2;  // from one clump to the next
    for (const Ruins::Top& top : ruins.tops()) {
        const bool is_north = top.run->side == WallFrame::kNorth;
        const double way = top.run->side == WallFrame::kEast ? 1 : -1;
        for (double along = top.from + kMost * 0.6 * Own(top.from, top.run->at + 3 * top.high)(100); along < top.to - 1; along += Own(along, top.run->at)(102) * (kMost - kLeast) + kLeast) {
            const Own own(along, top.run->at + 3 * top.high);
            const double out = top.back + own.between(101, kFront + 1, Ruins::kDeep - 2.5), size = own.between(104, 0.45, 1.2), x = is_north ? along : top.run->at + way * out, y = is_north ? top.run->at - out : along;
            const auto is_free = [&](double at_x, double at_y) {
                const double at = is_north ? at_x : at_y, from_edge = (is_north ? top.run->at - at_y : (at_x - top.run->at) * way) - top.back;
                return at > top.from + 0.5 && at < top.to - 0.5 && from_edge > kFront && from_edge < Ruins::kDeep - 1 && !is_behind_tree(ruins, at_x, at_y - kUp * top.high);
            };
            to.go_to(Meadow::kOnWalls, ruins.crown + top.high);
            add_clump(x, y, kWide * size, kHigh * size, fine ? 3 + static_cast<int>(4 * size * own(105)) : 2, is_free, [](double, double) { return kLight; }, to);
        }
    }
}

// Where the lowest course of a wall at a side breaks off in the south one would look straight at the end of a block. It has sunk into the ground there: grass, and a fern.
void grow_at_ends(const Ruins& ruins, bool fine, Planter& to) {
    constexpr double kStep = 2, kLight = 0.72, kOut = 9;
    constexpr int kTufts = 7;
    for (const UpperStorey::Run& run : ruins.runs) {
        if (run.side == WallFrame::kNorth) continue;
        const double way = run.side == WallFrame::kEast ? 1 : -1;
        const auto stands = [&](double place) { return ruins.left_of(run, place) > 0.5; };
        for (double place = run.from + Ruins::kLong; place < run.to; place += kStep) {
            if (!stands(place) || stands(place + kStep)) continue;
            const Own there(run.at, place);
            to.go_to(Meadow::kOnWalls, ruins.crown);
            for (int i = 0; i < (fine ? kTufts : kTufts / 2); i++) {
                const Own own(run.at + i * 3.0, place);
                const double x = run.at + way * (0.5 + (kOut + 1.5) * (i + own(80)) / (fine ? kTufts : kTufts / 2)), y = place + own.between(81, -1, 5);
                if (!is_behind_tree(ruins, x, y)) to.add_blades(x, y, own.between(82, 3.4, 6.2), kLight);
            }
            const double x = run.at + way * there.between(107, 3, kOut), y = place + there.between(108, 3, 6);
            if (!is_behind_tree(ruins, x, y)) add_fern(x, y, there.between(109, 7.5, 9.5), kLight, 0.4, fine, to);
        }
    }
}

// Where no tree holds a curtain of roots one does not see where it comes from: ferns and grass stand close behind the edge of its wall, and hang a little over that.
void grow_over_roots(const Ruins& ruins, bool fine, Planter& to) {
    constexpr double kDeep = 12, kRow = 2.6, kApart = 3, kBeside = 3, kAside = 4, kLight = 0.84, kShade = 0.62;  // The edge of a wall at a side is so far behind the middle of what hangs there
    constexpr int kFerns = 3;
    for (const Ruins::Taken& one : ruins.bare) {
        if (one.side == WallFrame::kSouth) continue;
        const bool is_north = one.side == WallFrame::kNorth;
        const double way = one.side == WallFrame::kEast ? 1 : -1, edge = one.across + (is_north ? 0 : way * kAside);
        const auto x_of = [&](double place, double out) { return is_north ? place : edge + way * out; };
        const auto y_of = [&](double place, double out) { return is_north ? edge - out : place; };
        to.go_to(Meadow::kOnWalls, ruins.crown);
        for (double out = kDeep; out > 0; out -= kRow) {
            for (double place = one.from - kBeside; place < one.to + kBeside; place += kApart) {
                const Own own(x_of(place, out), y_of(place, out));
                const double at = place + own(110) * kApart, back = std::max(out - own(111) * kRow, 0.4), light = kLight - (kLight - kShade) * back / kDeep;
                const double ends = std::min(at - one.from, one.to - at);
                if (own(112) > (fine ? 0.80 : 0.48) * eased((ends + kBeside) / 10) * (1 - 0.8 * eased((back - 5) / 7))) continue;
                if (own(113) < 0.86) to.add_blades(x_of(at, back), y_of(at, back), own.between(114, 2.8, 4.8), light);
                else to.add_blade(x_of(at, back), y_of(at, back), own.between(115, 5, 7.5), (own(116) - 0.5) * 5, 0.9, Planter::kGreen, light);
            }
        }
        for (int i = 0; i < kFerns; i++) {
            const Own own(one.from + 7.0 * i, edge);
            const double place = one.from + (one.to - one.from) * (i + own.between(117, 0.25, 0.75)) / kFerns, out = own.between(118, 2.5, 6);
            add_fern(x_of(place, out), y_of(place, out), own.between(119, 6.5, 8.5), kLight, 0.42, fine, to);
        }
        for (double place = one.from; is_north && place < one.to; place += kApart) {
            const Own own(place, edge);
            if (own(120) < 0.6) hang_ivy(place + own(121) * kApart, edge + 0.3, ruins.crown + 0.6 * own(122), own.between(123, 2.6, 5.4), kLight, static_cast<int>(place), to);
        }
    }
}

// Where the wall in the south ends at a high one, a piece of its top lies on the ground like a plate, and the ledge comes down there. Tufts stand close together, and a fern.
void grow_in_corners(const Ruins& ruins, const WoodFloor& wood, bool fine, Planter& to) {
    constexpr double kPlate = 12, kLight = 0.72;
    constexpr int kTufts = 9;
    const RoomPlan& plan = ruins.plan;
    for (int row = 1; row < plan.height; row++) {
        for (int column = 0; column < plan.width; column++) {
            if (plan.tile(column, row) != RoomPlan::kNothing || plan.tile(column, row - 1) != RoomPlan::kLow) continue;
            for (const int way : {-1, 1}) {
                if (plan.tile(column + way, row) != RoomPlan::kBuilt) continue;
                const double corner = plan.x + (column + (way > 0 ? 1 : 0)) * kTile, edge = plan.y + row * kTile;
                for (int i = 0; i < (fine ? kTufts : kTufts / 2); i++) {
                    const Own own(corner + i * 3.0, edge);
                    const double part = (i + own(80)) / (fine ? kTufts : kTufts / 2), x = corner - way * kPlate * part, y = edge + own.between(81, -Walls::kCut + 0.8, 2);
                    to.go_to(Meadow::kOnWalls, wood.high_at(x, edge + 1));
                    to.add_blades(x, y, own.between(82, 3.4, 5.6) * (1 - 0.35 * part), kLight * wood.light_at(x, y));
                }
                const Own own(corner, edge);
                const double x = corner - way * own.between(107, 5, 8), y = edge + own.between(108, 7, 9);
                to.go_to(Meadow::kOnWalls, wood.high_at(x, y));
                add_fern(x, y, own.between(109, 7.5, 9), 0.7, 0.35, fine, to);
            }
            // Where the high one ends there as well the ground goes up beside both. It would be a smooth ramp.
            for (const int way : {-1, 1}) {
                if (plan.tile(column + way, row - 1) != RoomPlan::kBuilt || plan.tile(column + way, row) != RoomPlan::kNothing) continue;
                constexpr int kOnRamp = 22, kAtEnd = 13, kOnBank = 9;
                const double corner = plan.x + (column + (way > 0 ? 1 : 0)) * kTile, edge = plan.y + row * kTile;
                for (int i = 0; i < (fine ? kOnRamp : kOnRamp / 2); i++) {
                    const Own own(corner + i * 3.0, edge + 1);
                    const double x = corner + way * own.between(125, -13, 26), y = edge + own.between(126, 1.5, 17);
                    if (plan.tile_at(x, y) != RoomPlan::kNothing || is_hidden(ruins, x, y)) continue;
                    to.go_to(Meadow::kOnWalls, wood.high_at(x, y));
                    to.add_blades(x, y, own.between(127, 2.8, 5.2), kLight * wood.light_at(x, y));
                }
                // Moss covers the break at the height of the last course. Behind the loose stones the soil is already lower.
                to.go_to(Meadow::kOnWalls, ruins.crown + 0.5);
                for (int i = 0; i < (fine ? 9 : 5); i++) {
                    const Own own(corner - i, edge);
                    const double x = corner + way * own.between(135, 2, 18), y = edge - Walls::kCut + own.between(136, 0.3, 3.5);
                    if (plan.tile_at(x, edge + 1) != RoomPlan::kNothing) continue;
                    to.add_moss(x, y, own.between(137, 2.5, 4), MeadowCard::kFresh);
                    to.add_blades(x, y, own.between(138, 2.8, 5), kLight);
                    if (!i) add_fern(x, y, 9, kLight, 0.55, fine, to);
                }
                // The top of the high wall would end there in a line, and the bank between the two look like a board. So most of them stand on those.
                const auto stand = [&](int i, double x, double y) {
                    const Own own(corner + i * 3.0, edge + 7);
                    if (plan.tile_at(x, y) != RoomPlan::kNothing || is_hidden(ruins, x, y)) return;
                    to.go_to(Meadow::kOnWalls, wood.high_at(x, y));
                    to.add_blades(x, y, own.between(132, 3.2, 5.8), kLight * wood.light_at(x, y));
                };
                const int at_end = fine ? kAtEnd : kAtEnd / 2;
                for (int i = 0; i < at_end; i++) stand(i, corner + way * (kPlate + 3) * (i + Own(corner + i, edge)(130)) / at_end, edge + Own(corner + i, edge).between(131, 0.3, 2.4));
                for (int i = 0; i < (fine ? kOnBank : kOnBank / 2); i++) stand(i + kAtEnd, corner - way * Own(corner - i, edge).between(133, 0.5, 9), edge + Own(corner - i, edge).between(134, 0.4, 5));
            }
        }
    }
}

}  // namespace

void Ruins::grow(const WoodFloor& wood, const WoodPlaces& places, bool fine, Planter& to) const {
    if (has_roof) {
        const Breach gap = roof_gap();
        if (!gap.is_there()) return;
        for (int i = 0; i < 6; i++) {
            const double x = gap.middle() - 13 + 4.8 * i;
            const Own own(x, gap.at);
            hang_ivy(x, gap.at + 0.8, crown + (i < 3 ? 23 : 15.5), own.between(300, 6, 14), 0.95, i, to);
        }
        return;
    }
    const Slope slope(*this, wood, places, fine, to);
    slope.add_litter();
    slope.add_grass();
    slope.add_ferns();
    grow_on_tops(*this, fine, to);
    grow_at_ends(*this, fine, to);
    grow_in_corners(*this, wood, fine, to);
    // The short roots disappear under grass at the foot of a tree.
    for (const Tree& tree : trees) {
        if (tree.side == WallFrame::kNorth) continue;
        const double way = tree.side == WallFrame::kWest ? -1 : 1;
        to.go_to(Meadow::kOnWalls, crown);
        for (int i = 0; i < (fine ? 7 : 4); i++) {
            const Own own(tree.at + i, tree.trunk);
            const double x = tree.at + way * own.between(149, 6, 18), y = tree.trunk + own.between(150, 9, 13);
            to.add_blades(x, y, own.between(151, 3.2, 5.4), 0.64);
            if (!i) add_fern(x, y, 8.5, 0.67, 0.42, fine, to);
        }
    }
    grow_over_roots(*this, fine, to);
    if (breach.is_there()) grow_in_breach(*this, fine, to);
}

}  // namespace beyond
