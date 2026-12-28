#include "view/hedges.h"

#include "view/all_around.h"
#include "view/cells.h"
#include "view/chance.h"
#include "view/hedge_form.h"
#include "view/leaves.h"
#include "view/season_leaves.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kLeaf = 4.9, kTwig = 4.6;  // how long most leaves of the vine on roofs are, and the twigs of hedges

// The pictures: a stretch of the top of a hedge from the darkest to the lightest one, two of them with a blossom, of its sides, and of a roof,
// the last one with a blossom, what hangs over its edge, and the dark inside.
enum Pictures { kTop = 0, kFlowering = 6, kBeside = 8, kRoof = 11, kFloweringRoof = 13, kEaves = 14, kDark = 15, kPictures };
constexpr int kTops = kFlowering - kTop;

class Hedge {
public:
    // The two numbers make one differ from the next.
    Hedge(const HedgeTile& tile, int first, int second) : tile_(tile), first_(first), second_(second) {}
    Plant grow();
    std::vector<Corner> draw(int picture);

private:
    double own(int which) const { return chance(first_, second_, 700 + which); }  // a number from 0 to 1 that stays the same
    double between(int which, double least, double most) const { return least + (most - least) * own(which); }
    PlantCorner start(const Vector& at, double light) const;
    void add_inside();
    void add_top(double tone);
    void add_rim(HedgeTile::Side side);
    void add_side(HedgeTile::Side side);
    void add_face(HedgeTile::Side side);
    void add_roof();
    void add_eaves(HedgeTile::Side side);
    struct Grown {  // a twig or a leaf: where it starts, the way that it points, and the one that its place faces
        Vector root, way, facing;
        double light, bright, size, depth;
    };
    void add(const Grown& grown, LeafForm form, int which);
    void add_flower(const Vector& at, int which);
    void add_blossoms();
    double patch_at(const Vector& at) const { return patch_ < 0 ? season_patch_at(at.x, at.y) : patch_; }

    const HedgeTile& tile_;
    const int first_, second_;
    double patch_ = -1;  // of a picture, which has no place: how far it is ahead of others in a season
    Leaves inside_, leaves_;
};

Plant Hedge::grow() {
    const bool roof = tile_.deep <= 0;
    add_inside();
    roof ? add_roof() : add_top(hedge_tone_at(tile_.x + kTile / 2.0, tile_.y + kTile / 2.0));
    for (const HedgeTile::Side side : {HedgeTile::kNorth, HedgeTile::kEast, HedgeTile::kSouth, HedgeTile::kWest}) {
        if (tile_.meets[side]) add_side(side);
        if (!tile_.open[side]) continue;
        if (!roof) add_rim(side);
        if (side != HedgeTile::kNorth || AllAround::is_on()) roof ? add_eaves(side) : add_side(side);
    }
    if (tile_.season.is(Season::kSpring)) {
        add_blossoms();
    } else if (!tile_.snows && !tile_.season.is(Season::kAutumn) && own(300) < (roof ? 0.30 : 0.45)) {
        const double across = between(301, 0.2, 0.8), down = between(302, 0.2, 0.8);
        const double over = roof ? hedge_lobe_at(tile_.x + across * kTile, tile_.y + down * kTile).high * kHedgeThick : 0;
        add_flower({tile_.x + across * kTile, tile_.y + down * kTile, tile_.z + hedge_rise_at(tile_, across, down) + 1.2 + over}, 303);
    }
    return {inside_.take(), leaves_.take()};
}

std::vector<Corner> Hedge::draw(int picture) {
    const bool flowers = !tile_.snows && !tile_.season.is(Season::kAutumn), spring = tile_.season.is(Season::kSpring);
    if (picture < kBeside) {
        const bool flowering = picture >= kFlowering;
        const double tone = flowering ? 0.3 + 0.4 * (picture - kFlowering) : (picture + 0.5) / kTops;
        patch_ = tone;
        add_top(tone);
        if (spring) add_blossoms();
        else if (flowering && flowers) add_flower({picture == kFlowering ? 2.0 : -1.5, 0.5, 1.2}, 303);
    } else if (picture < kRoof) {
        patch_ = (picture - kBeside + 0.5) / (kRoof - kBeside);
        add_side(HedgeTile::kSouth);
    } else if (picture < kEaves) {
        patch_ = (picture - kRoof + 0.5) / (kEaves - kRoof);
        add_roof();
        if (spring) add_blossoms();
        else if (picture == kFloweringRoof && flowers) add_flower({1.5, -1, 1.2}, 303);
    } else if (picture == kEaves) {
        add_eaves(HedgeTile::kSouth);
    } else {
        PlantCorner corners[4];
        for (int k = 0; k < 4; k++) {
            corners[k] = start({}, 0.35);
            corners[k].shape = PlantShape::kHollow;
            corners[k].x = k == 1 || k == 2 ? 7 : -7;
            corners[k].y = k < 2 ? -7 : 7;
            corners[k].along = 0.5;
        }
        leaves_.add(0, corners);
    }
    return leaves_.take();
}

PlantCorner Hedge::start(const Vector& at, double light) const {
    PlantCorner corner;
    corner.colours = tile_.deep > 0 ? kHedgeColours : kVineColours;
    corner.light = light;
    corner.sway = 0.30;
    corner.flex = 0.45;
    corner.bough = static_cast<int>(std::floor(at.x / kHedgeLump) + std::floor(at.y / kHedgeLump) * 9) & (PlantCorner::kBoughs - 1);
    return corner;
}

// Where the dark inside of a tile lies. It reaches below the leaves of the next tile, and starts behind those of the last one.
Vector inside_at(const HedgeTile& tile, bool east, bool south) {
    constexpr double kBelow = 1.8, kIn = 1.5, kOver = 4;
    const double across = east ? kTile - (tile.open[HedgeTile::kEast] ? kIn : 0) : tile.open[HedgeTile::kWest] ? kIn : 0;
    const double over = tile.deep > 0 ? kOver : 0, down = south ? kTile + (tile.open[HedgeTile::kSouth] ? 0 : over) : tile.open[HedgeTile::kNorth] ? kIn : over;
    return {tile.x + across, tile.y + down, tile.z + hedge_rise_at(tile, across / kTile, down / kTile) - kBelow};
}

void Hedge::add_inside() {
    const auto put = [&](const Vector (&places)[4]) {
        PlantCorner corners[4];
        for (int k = 0; k < 4; k++) {
            PlantCorner& corner = corners[k];
            corner.shape = PlantShape::kHollow;
            corner.colours = kNeedleColours;
            corner.x = places[k].x;
            corner.y = places[k].y;
            corner.z = places[k].z;
            corner.light = 0.35;
            corner.along = 0.5;
        }
        inside_.add(0, corners);
    };
    const Vector top[4] = {inside_at(tile_, false, false), inside_at(tile_, true, false), inside_at(tile_, true, true), inside_at(tile_, false, true)};
    put(top);
    if (!AllAround::is_on() || tile_.deep <= 0) return;
    // Behind the leaves of its sides it goes down to the stones.
    constexpr double kIn = 1.6, kPast = 0.8;
    const double x0 = tile_.x, y0 = tile_.y, x1 = x0 + kTile, y1 = y0 + kTile, foot = tile_.z - tile_.deep + HedgeTile::kStones - 0.6, high = tile_.z - 1.2;
    const auto wall = [&](HedgeTile::Side side, double from_x, double from_y, double to_x, double to_y) {
        if (tile_.open[side] || tile_.meets[side]) put({{from_x, from_y, high}, {to_x, to_y, high}, {to_x, to_y, foot}, {from_x, from_y, foot}});
    };
    const bool east = tile_.open[HedgeTile::kEast], west = tile_.open[HedgeTile::kWest], north = tile_.open[HedgeTile::kNorth], south = tile_.open[HedgeTile::kSouth];
    const double left = west ? x0 + kIn : x0 - kPast, right = east ? x1 - kIn : x1 + kPast, upper = north ? y0 + kIn : y0 - kPast, lower = south ? y1 - kIn : y1 + kPast;
    wall(HedgeTile::kNorth, left, y0 + kIn, right, y0 + kIn);
    wall(HedgeTile::kSouth, left, y1 - kIn, right, y1 - kIn);
    wall(HedgeTile::kEast, x1 - kIn, upper, x1 - kIn, lower);
    wall(HedgeTile::kWest, x0 + kIn, upper, x0 + kIn, lower);
}

// --- A hedge ---------------------------------------------------------------------------------------------------------

void Hedge::add(const Grown& grown, LeafForm form, int which) {
    const Vector beside = unit(cross(grown.facing, grown.way));
    const double tilt = (own(which) - 0.5) * 0.9;
    Vector normal = grown.facing - grown.way * dot(grown.facing, grown.way);
    normal = unit(normal * std::cos(tilt) + beside * std::sin(tilt));
    if (dot(normal, AllAround::is_on() ? grown.facing : kPlantEye) < 0) normal = normal * -1;
    PlantCorner like = start(grown.root, grown.light);
    like.form = form;
    // Where the light reaches it, it turns first.
    if (tile_.season.is(Season::kAutumn)) like.colours = leaf_of_hedge(tile_.season, tile_.deep <= 0, patch_at(grown.root) + 0.35 * (grown.light - 0.7), own(which + 900)).colours;
    like.own = std::clamp(grown.bright, 0.0, 1.0);
    const bool lobed = form == LeafForm::kLobed;
    leaves_.add({like, grown.root, grown.way, normal, (lobed ? kLeaf : kTwig) * grown.size, lobed ? 0.98 : 0.86, 0.4}, grown.depth);
}

// Cut flat: twigs that lie in every direction, those further down in the shade of the others.
void Hedge::add_top(double tone) {
    constexpr int kAcross = 4, kDown = 5;
    const double depth = dot({tile_.x + kTile / 2.0, tile_.y + kTile / 2.0, tile_.z}, kPlantEye);
    for (int i = 0; i < kAcross * kDown; i++) {
        const int which = i * 9;
        const double order = own(which), turn = own(which + 1) * 2 * kPi;
        const double across = (i % kAcross + 0.5 + between(which + 2, -0.45, 0.45)) / kAcross * kTile, down = (i / kAcross + 0.5 + between(which + 3, -0.45, 0.45)) / kDown * kTile;
        // Twigs start before their middle.
        const Vector way = unit({std::cos(turn), std::sin(turn), between(which + 4, 0.05, 0.40)});
        const Vector root = Vector{tile_.x + across, tile_.y + down, tile_.z + order * 0.9 - 0.6} - way * (kTwig * 0.4);
        add({root, way, {0, 0, 1}, 0.60 + 0.40 * order, 0.34 + 0.22 * tone + 0.34 * order * own(which + 5), between(which + 6, 0.84, 1.14), depth + order * 2}, LeafForm::kSprig, which + 7);
    }
}

// The way that a side faces, and a place on it
struct Beside {
    Vector out, middle;
};
Beside beside(const HedgeTile& tile, HedgeTile::Side side, double along, double down) {
    if (side == HedgeTile::kSouth) return {{0, 1, 0}, {tile.x + along, tile.y + kTile, tile.z - down}};
    if (side == HedgeTile::kNorth) return {{0, -1, 0}, {tile.x + along, tile.y, tile.z - down}};
    const bool east = side == HedgeTile::kEast;
    return {{east ? 1.0 : -1.0, 0, 0}, {tile.x + (east ? kTile : 0), tile.y + along, tile.z - down}};
}
constexpr double kSouthDown = 6.4;  // Below that one sees the stones that the hedge stands on.

// A darker edge goes around the light top, as the game draws it, so that one sees where it ends.
void Hedge::add_rim(HedgeTile::Side side) {
    if (AllAround::is_on()) {
        // The last shoots on top turn down in front of those on the side. At the ends
        // spread them around the corner, so both faces share the same fringe.
        constexpr int kSprigs = 7;
        for (int i = 0; i < kSprigs; i++) {
            const int which = 4800 + side * 64 + i * 8;
            const double along = (i + between(which, -0.22, 0.22)) * kTile / (kSprigs - 1);
            const Beside at = beside(tile_, side, along, -between(which + 1, 0.65, 1.17));
            const Vector across{at.out.y, at.out.x, 0};
            const double turn = i == 0 ? -0.60 : i == kSprigs - 1 ? 0.60 : between(which + 2, -0.54, 0.54);
            const Vector out = unit(at.out + across * turn);
            const Vector way = unit(out - Vector{0, 0, between(which + 3, 0.72, 1.48)});
            const Vector root = at.middle - out * between(which + 4, 0.1, 0.55);
            add({root, way, unit(out + Vector{0, 0, 1}), 0.73, between(which + 5, 0.13, 0.42), between(which + 6, 0.84, 1.08), dot(root, kPlantEye) + 2.5}, LeafForm::kSprig, which + 7);
        }
        return;
    }
    constexpr int kCount = 4;
    for (int i = 0; i < kCount; i++) {
        const int which = 400 + side * 40 + i * 6;
        const Beside at = beside(tile_, side, (i + 0.5 + between(which, -0.3, 0.3)) / kCount * kTile, 0.5);
        const Vector along{at.out.y, at.out.x, 0}, way = unit(at.out + along * between(which + 1, -0.9, 0.9) + Vector{0, 0, between(which + 2, -0.1, 0.5)});
        const Vector root = at.middle - at.out * 2.6;
        add({root, way, unit(at.out * 0.3 + Vector{0, 0, 1}), 0.72, between(which + 3, 0.0, 0.16), between(which + 4, 0.75, 0.95), dot(root, kPlantEye) + 2.5}, LeafForm::kSprig, which + 5);
    }
}

// Twigs that hang over each other, the lower ones in the shade
void Hedge::add_side(HedgeTile::Side side) {
    if (AllAround::is_on() && patch_ < 0) return add_face(side);
    const bool south = side == HedgeTile::kSouth || side == HedgeTile::kNorth;
    const bool around = AllAround::is_on();
    const int rows = around ? 4 : south ? 2 : 3;
    constexpr int kInRow = 4;
    const double most = around ? tile_.deep - HedgeTile::kStones + 0.4 : south ? kSouthDown : tile_.deep * 0.80;
    for (int i = 0; i < rows * kInRow; i++) {
        const int which = 600 + side * 120 + i * 7;
        const double down = (rows - 1 - i / kInRow + between(which, 0.1, 0.6)) / rows * most;
        const Beside at = beside(tile_, side, (i % kInRow + 0.5 + between(which + 1, -0.4, 0.4)) / kInRow * kTile, down);
        const Vector along{at.out.y, at.out.x, 0}, way = unit(at.out * between(which + 2, 0.3, 0.8) + along * between(which + 3, -0.9, 0.9) - Vector{0, 0, 0.6});
        const Vector root = at.middle - at.out * 1.2;
        const double light = around ? 0.66 - 0.30 * down / most : 0.55 - 0.38 * down / most;
        add({root, way, unit(at.out + Vector{0, 0, 0.35}), light, 0.02 + 0.16 * hedge_tone_at(root.x, root.y) + 0.16 * own(which + 4), between(which + 5, 0.8, 1.05), dot(root, kPlantEye)}, LeafForm::kSprig, which + 6);
    }
}

// From the path every side has the same close weave as the top. The stems start in the
// shade behind the outer leaves. They spread sideways as they droop towards the ground.
void Hedge::add_face(HedgeTile::Side side) {
    constexpr int kAcross = 5;
    const int rows = static_cast<int>(std::ceil(tile_.deep / 1.8));
    // Where the last row thins, a fork of the bush shows through instead of two more sprigs.
    const int gap = static_cast<int>(between(1780 + side, 0, kAcross - 1.01));
    const Beside foot = beside(tile_, side, (gap + 1.0) * kTile / kAcross, tile_.deep);
    const Vector along{foot.out.y, foot.out.x, 0};
    const Vector base = foot.middle + foot.out * 0.72, tip = base + along * between(1790 + side, -1.6, 1.6) + Vector{0, 0, 3.8};
    const auto twig = [&](const Vector& from, const Vector& to, double width) {
        PlantCorner corners[4];
        for (int k = 0; k < 4; k++) {
            const Vector at = (k < 2 ? from : to) + along * ((k == 1 || k == 2 ? width : -width) * (k < 2 ? 1 : 0.4));
            PlantCorner& p = corners[k];
            p.shape = PlantShape::kHollow;
            p.colours = kBarkColours;
            p.x = at.x;
            p.y = at.y;
            p.z = at.z;
            p.turned_x = foot.out.x;
            p.turned_y = foot.out.y;
            p.light = 0.44;
            p.own = 0.48;
        }
        leaves_.add(dot(from, kPlantEye), corners);
    };
    twig(base, tip, 0.21);
    twig(base + (tip - base) * 0.33, tip + along * (dot(tip - base, along) < 0 ? 1.7 : -1.7), 0.13);
    for (int i = 0; i < rows * kAcross; i++) {
        if (i / kAcross == rows - 1 && (i % kAcross == gap || i % kAcross == gap + 1)) continue;
        const int which = 1800 + side * 600 + i * 8;
        const double down = (i / kAcross + between(which, -0.25, 0.35)) * (tile_.deep - 0.8) / rows - 0.55;
        const double across = (i % kAcross + between(which + 1, 0.15, 0.85)) * kTile / kAcross;
        const Beside at = beside(tile_, side, across, down);
        const Vector way = unit(along * between(which + 2, -0.95, 0.95) + at.out * between(which + 3, 0.16, 0.42) - Vector{0, 0, 0.86});
        const Vector root = at.middle + at.out * between(which + 4, 0.32, 1.05);
        const double low = std::clamp((down + 5 - tile_.deep) / 4, 0.0, 1.0);
        const double light = 0.61 - 0.48 * down / tile_.deep - 0.12 * low, tone = 0.09 + 0.20 * hedge_tone_at(root.x, root.y) + 0.24 * own(which + 5) - 0.13 * low;
        const double size = std::min(between(which + 6, 0.9, 1.17), (tile_.deep - down + 0.5 - low * own(which + 2)) / (-way.z * kTwig));
        add({root, way, at.out, light, tone, size, dot(root, kPlantEye)}, LeafForm::kSprig, which + 7);
    }
}

// --- A roof ----------------------------------------------------------------------------------------------------------

// A vine: large leaves that hang down the sides of its lobes, each over the next one. Between the lobes it is dark.
void Hedge::add_roof() {
    constexpr int kAcross = 3, kDown = 4;
    const double (&rise)[4] = tile_.rise;
    const Vector up = unit(Vector{(rise[0] + rise[2] - rise[1] - rise[3]) / (2 * kTile), (rise[0] + rise[1] - rise[2] - rise[3]) / (2 * kTile), 1});
    for (int i = 0; i < kAcross * kDown; i++) {
        const int which = i * 9;
        const double across = (i % kAcross + 0.5 + between(which, -0.45, 0.45)) / kAcross * kTile, down = (i / kAcross + 0.5 + between(which + 1, -0.45, 0.45)) / kDown * kTile;
        // Towards an edge it bends down.
        const auto past = [&](HedgeTile::Side side, double inside) { return tile_.open[side] ? std::max(kHedgeRound - inside, 0.0) : 0; };
        const Vector out{past(HedgeTile::kEast, kTile - across) - past(HedgeTile::kWest, across), past(HedgeTile::kSouth, kTile - down) - past(HedgeTile::kNorth, down), 0};
        const double far = std::min(length(out) / kHedgeRound, 1.0), turn = far * kPi / 2, order = own(which + 2);
        const HedgeLobe lobe = hedge_lobe_at(tile_.x + across, tile_.y + down);
        const Vector edge = far > 0 ? unit(out) : Vector{}, facing = unit(up * std::cos(turn) + edge * std::sin(turn) + lobe.falls * 0.85);
        const Vector at = Vector{tile_.x + across, tile_.y + down, tile_.z + hedge_rise_at(tile_, across / kTile, down / kTile) + order * 1.0 + lobe.high * kHedgeThick - 1.4} - out +
            edge * (kHedgeRound * std::sin(turn) + (lobe.high - 0.4) * kHedgeThick * far) - Vector{0, 0, kHedgeRound * (1 - std::cos(turn))};
        const Vector falls = unit(Vector{up.x + between(which + 3, -0.7, 0.7), up.y + between(which + 4, -0.2, 0.8), 0} + lobe.falls * 1.6 + edge * (1.4 * far));
        Vector way = falls - facing * dot(falls, facing);
        way = unit(unit(way) + facing * between(which + 5, 0.02, 0.35) - Vector{0, 0, 0.8 * far});
        const Vector root = at - way * (kLeaf * 0.35);
        const double tone = hedge_tone_at(at.x, at.y), bright = 0.06 + 0.20 * tone + 0.30 * lobe.high + 0.30 * order * own(which + 6);
        const double light = (0.40 + 0.60 * softly(0, 0.65, lobe.high)) * (0.72 + 0.28 * order) * (1 - 0.18 * far);
        add({root, way, facing, light, bright, between(which + 7, 0.72, 1.12), dot(at, kPlantEye) + order * 1.5}, LeafForm::kLobed, which + 8);
    }
}

// What hangs over its edge: single leaves, and now and then a short shoot. What the wall below has to show stays free.
void Hedge::add_eaves(HedgeTile::Side side) {
    constexpr int kCount = 3, kShoot = 2;
    const auto put = [&](double along, double down, double size, double bright, double light, int which) {
        const Beside at = beside(tile_, side, along, kHedgeRound + down);
        const double rise = side == HedgeTile::kSouth || side == HedgeTile::kNorth ? hedge_rise_at(tile_, along / kTile, side == HedgeTile::kSouth) : hedge_rise_at(tile_, side == HedgeTile::kEast, along / kTile);
        const double lobe = hedge_lobe_at(at.middle.x, at.middle.y).high;
        const Vector root = at.middle + at.out * ((lobe - 0.4) * kHedgeThick - 0.6) + Vector{0, 0, rise + 2.4 - lobe}, beside{at.out.y, at.out.x, 0};
        const Vector way = unit(at.out * between(which, 0.2, 0.6) + beside * between(which + 1, -0.8, 0.8) - Vector{0, 0, 1});
        add({root, way, unit(at.out + Vector{0, 0, 0.5}), light, bright, size, dot(root, kPlantEye)}, LeafForm::kLobed, which + 2);
    };
    for (int i = 0; i < kCount; i++) {
        const int which = 400 + side * 60 + i * 7;
        put((i + 0.5 + between(which, -0.4, 0.4)) / kCount * kTile, between(which + 1, -0.6, 1.6), between(which + 2, 0.7, 0.95), between(which + 3, 0.10, 0.55), 0.72, which + 4);
    }
    const int first = 700 + side * 60;
    if (own(first) > 0.22) return;
    const double along = between(first + 1, 1.5, kTile - 1.5);
    for (int i = kShoot - 1; i >= 0; i--) {
        const int which = first + 2 + i * 7;
        put(along + between(which, -0.9, 0.9), 1.5 + i * 2.6, 0.72 - 0.09 * i, 0.35 + 0.13 * i, 0.80 - 0.06 * i, which + 1);
    }
}

void Hedge::add_flower(const Vector& at, int which) {
    PlantCorner like = start(at, 1);
    like.shape = PlantShape::kBlossom;
    like.colours = kWhiteColours;
    like.own = between(which, 0.6, 1);
    leaves_.add_blossom(like, at, unit(Vector{0, 0.35, 1}), tile_.deep > 0 ? between(which + 1, 0.75, 1.0) : between(which + 1, 1.0, 1.4), 4);
}

// In spring they stand close together in some places, and in others there are none.
void Hedge::add_blossoms() {
    const bool roof = tile_.deep <= 0;
    const int count = count_hedge_blossoms(tile_.season, patch_at({tile_.x + kTile / 2.0, tile_.y + kTile / 2.0, 0}), own(1200));
    for (int i = 0; i < count; i++) {
        const int which = 1210 + i * 5;
        const double across = between(which, 0.05, 0.95), down = between(which + 1, 0.05, 0.95);
        const double over = roof ? hedge_lobe_at(tile_.x + across * kTile, tile_.y + down * kTile).high * kHedgeThick : 0;
        add_flower({tile_.x + across * kTile, tile_.y + down * kTile, tile_.z + hedge_rise_at(tile_, across, down) + 1.1 + 0.3 * own(which + 2) + over}, which + 3);
    }
}

// --- Its pictures ----------------------------------------------------------------------------------------------------

class HedgeNet {
public:
    explicit HedgeNet(const HedgeTile& tile) : tile_(tile), column_(static_cast<int>(std::floor(tile.x / kTile))), row_(static_cast<int>(std::floor(tile.y / kTile))) {}
    Plant make();

private:
    double own(int which) const { return chance(column_, row_, 760 + which); }
    int one_of(int first, int count, double part) const { return first + std::clamp(static_cast<int>(part * count), 0, count - 1); }
    // Its corners lie so far aside of `middle` and up as in the picture, of which `part` is shown.
    void add(std::vector<Corner>& to, int picture, const Vector& middle, const Vector& aside, const Vector& up, const Vector& normal);
    void add_dark();

    const HedgeTile& tile_;
    const int column_, row_;
    Plant plant_;
};

void HedgeNet::add(std::vector<Corner>& to, int picture, const Vector& middle, const Vector& aside, const Vector& up, const Vector& normal) {
    const PlantCell& cell = kPlantCells[kHedgePicture];
    for (int k = 0; k < 4; k++) {
        PlantCorner corner;
        corner.shape = PlantShape::kPicture;
        corner.colours = static_cast<PlantColours>(kHedgePicture);
        corner.across = k == 1 || k == 2 ? 1 : -1;
        corner.along = k < 2 ? 0 : 1;
        corner.own = picture / 63.0;
        const Vector at = middle + aside * (corner.across * cell.width / 2) + up * (cell.above - corner.along * cell.height);
        corner.x = at.x;
        corner.y = at.y;
        corner.z = at.z;
        corner.turned_x = normal.x;
        corner.turned_y = normal.y;
        corner.sway = 0.30;
        corner.flex = 0.45;
        to.push_back(corner.packed());
    }
}

// Only the middle of its picture is dark without an edge.
void HedgeNet::add_dark() {
    for (int k = 0; k < 4; k++) {
        const bool east = k == 1 || k == 2, south = k >= 2;
        const Vector at = inside_at(tile_, east, south);
        PlantCorner corner;
        corner.shape = PlantShape::kPicture;
        corner.colours = static_cast<PlantColours>(kHedgePicture);
        corner.across = east ? 1.0 / 3 : -1.0 / 3;
        corner.along = south ? 0.6 : 0.4;
        corner.own = int{kDark} / 63.0;
        corner.x = at.x;
        corner.y = at.y;
        corner.z = at.z;
        plant_.foot.push_back(corner.packed());
    }
}

Plant HedgeNet::make() {
    const bool roof = tile_.deep <= 0;
    const bool changes = tile_.season.is(Season::kSpring) || tile_.season.is(Season::kAutumn);
    const double tone = (changes ? season_patch_at : hedge_tone_at)(tile_.x + kTile / 2.0, tile_.y + kTile / 2.0) + (changes ? 0.25 : 0.4) * (own(0) - 0.5);
    const Vector east{1, 0, 0}, away = Vector{0, -kPlantEye.z, kPlantEye.y};
    add_dark();
    const bool around = AllAround::is_on();
    for (const HedgeTile::Side side : {HedgeTile::kNorth, HedgeTile::kEast, HedgeTile::kWest, HedgeTile::kSouth}) {
        if (!(tile_.open[side] || tile_.meets[side]) || (side == HedgeTile::kNorth && !around)) continue;
        const bool south = side == HedgeTile::kSouth || side == HedgeTile::kNorth;
        const Beside at = beside(tile_, side, kTile / 2.0, roof ? kHedgeRound + 1 : south ? kSouthDown * 0.5 : tile_.deep * 0.45);
        const int picture = roof ? kEaves : one_of(kBeside, kRoof - kBeside, changes ? tone : own(1 + side));
        const double rise = !roof ? 0 : south ? hedge_rise_at(tile_, 0.5, side == HedgeTile::kSouth) : hedge_rise_at(tile_, side == HedgeTile::kEast, 0.5);
        // Those beside it are seen from the side.
        const Vector middle = at.middle + Vector{0, 0, rise};
        if (south && !around) add(plant_.crown, picture, middle, east, away, unit({0, 0.8, 0.6}));
        else add(plant_.crown, picture, middle, Vector{at.out.y, -at.out.x, 0}, {0, 0, 1.3}, unit(at.out + Vector{0, 0, 0.5}));
    }
    const double (&rise)[4] = tile_.rise;
    // What falls to the north would end as a line. It keeps a part of its height there.
    constexpr double kSteepest = 0.5;
    const double slope_x = (rise[1] + rise[3] - rise[0] - rise[2]) / (2 * kTile), slope_y = std::min((rise[2] + rise[3] - rise[0] - rise[1]) / (2 * kTile), kSteepest);
    const bool flowering = own(5) < 0.22;
    const int picture = roof ? (changes ? one_of(kRoof, kEaves - kRoof, tone) : flowering ? int{kFloweringRoof} : one_of(kRoof, kFloweringRoof - kRoof, own(6)))
                             : flowering && !changes ? one_of(kFlowering, 2, tone) : one_of(kTop, kTops, tone);
    const Vector middle{tile_.x + kTile / 2.0 + (own(7) - 0.5) * (roof ? 3 : 2), tile_.y + kTile / 2.0 + (own(8) - 0.5) * (roof ? 3 : 2), tile_.z + hedge_rise_at(tile_, 0.5, 0.5)};
    // It lies flat. So far north of its middle something is seen one pixel higher up. What falls to the south is seen longer: leaves have to reach the next tile.
    const double north = 1 / (kPlantEye.z - std::max(slope_y, 0.0) * kPlantEye.y);
    // Its leaves point everywhere, so the side of a roof that lies in the shade is hardly darker, and not blue.
    add(plant_.crown, picture, middle, {1, 0, slope_x}, {0, -north, -north * slope_y}, unit({-0.4 * slope_x, -slope_y, 1}));
    return std::move(plant_);
}

}  // namespace

// A hedge hides the stones of its kerb. Behind its leaves one sees the shade of the inner
// branches all the way to the ground. A roof of leaves has no such foot.
static Plant on_ground(const HedgeTile& tile, Plant plant) {
    if (!AllAround::is_on() || tile.deep <= 0) return plant;
    for (const HedgeTile::Side side : {HedgeTile::kNorth, HedgeTile::kEast, HedgeTile::kSouth, HedgeTile::kWest}) {
        if (!tile.open[side]) continue;
        for (int k = 0; k < 4; k++) {
            const bool low = k >= 2;
            const Beside at = beside(tile, side, k == 1 || k == 2 ? kTile : 0, low ? tile.deep : 0.25);
            PlantCorner p;
            p.shape = PlantShape::kHollow;
            p.along = 0.5;
            p.colours = kNeedleColours;
            p.x = at.middle.x + at.out.x * 0.65;
            p.y = at.middle.y + at.out.y * 0.65;
            p.z = at.middle.z;
            p.turned_x = at.out.x;
            p.turned_y = at.out.y;
            p.light = low ? 0.04 : 0.12;
            plant.foot.push_back(p.packed());
        }
    }
    return plant;
}

Plant grow_hedge(const HedgeTile& tile) {
    return on_ground(tile, Hedge(tile, static_cast<int>(std::floor(tile.x / kTile)), static_cast<int>(std::floor(tile.y / kTile))).grow());
}

Plant grow_hedge_net(const HedgeTile& tile) { return on_ground(tile, HedgeNet(tile).make()); }

bool shows_vine(int number) { return number >= kRoof && number <= kEaves; }

std::vector<Corner> grow_hedge_picture(int number, bool snows, const Season& season) {
    static_assert(kPictures == kPlantCells[kHedgePicture].variants);
    // Around 0, or below the edge that it hangs over
    const bool below = number == kEaves || (number >= kBeside && number < kRoof);
    HedgeTile tile{-kTile / 2.0, below ? -static_cast<double>(kTile) : -kTile / 2.0, number == kEaves ? kHedgeRound + 1 : below ? kSouthDown * 0.5 : 0, number < kRoof ? kSouthDown * 2 : 0};
    tile.snows = snows;
    tile.season = season;
    return Hedge(tile, 100 + number, 7).draw(number);
}

bool is_inside_hedge(const Corner& corner) { return (static_cast<int>(corner.u) >> 7 & 63) == kDark; }

}  // namespace beyond
