// What lies on the walls of a house (houses.h): slopes of tiles, the caps on their ridges, the wood below their eaves, chimneys and dormers.
#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/houses.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846, kPitch = Props::kRoofPitch, kEaves = House::kWall;
constexpr double kTileWide = 5.2;                       // as lay_tiles() in body_shaders.h has it
constexpr double kOverlap = 14;                         // two roofs one behind the other meet above their eaves
constexpr double kThin = 0.1;                           // the point of a triangle is so wide, that the way it faces is known there, too

struct Covering {
    PaintBox::Colour tiles, ridge;
    double light, ridge_light;
    uint8_t flags;
};
Covering covering_of(House::Cover cover) {
    switch (cover) {
        case House::Cover::kRed: return {Box::kRed, Box::kRed, 1, 1.0, 0};
        case House::Cover::kGreen: return {Box::kGreen, Box::kGreen, 0.85, 0.95, 0};
        case House::Cover::kGolden: return {Box::kDarkSlate, Box::kGold, 1, 0.9, 0};
        case House::Cover::kPlanks: return {Box::kBrown, Box::kDark, 1, 1.0, kShingled};
        case House::Cover::kLeaves: return {Box::kDark, Box::kDark, 0.7, 0.7, kShingled};
        default: return {Box::kSlate, Box::kSlate, 0.9, 1.0, 0};
    }
}

class RoofMaker {
public:
    RoofMaker(Modeller& to, const House& house) : to_(to), house_(house), covering_(covering_of(house.cover)) {}
    void make();
    const Vector& smoke() const { return smoke_; }

private:
    double roll(int which) const { return chance(house_.seed, which, 61); }
    Paint tiles(double light = 1) const { return painted(covering_.tiles, Matter::kRoof, covering_.light * light, 1, covering_.flags); }
    double height_at(double x, double y) const;
    void add_slope(const Vector& ridge_from, const Vector& ridge_to, const Vector& eave_from, const Vector& eave_to, double sag = 0);
    void add_eaves(const Props::Roof& part, bool has_front, bool has_back);
    void add_part(const Props::Roof& part, double first, double last);
    void add_gabled(const Props::Roof& part);
    void add_noses(const Props::Roof& part);
    void add_caps(const Vector& low, const Vector& high, double sag, double thick);
    void add_chimney(double x, double y);
    void add_cat(double x, double y, double side);
    void add_dormer(double x, double y);
    void add_skylight(const Props::Roof& part);

    Modeller& to_;
    const House& house_;
    const Covering covering_;
    std::vector<Props::Roof> parts_;
    Vector smoke_{0, 0, -1};
};

double RoofMaker::height_at(double x, double y) const {
    double rise = 0;
    for (const Props::Roof& part : parts_) rise = std::max(rise, part.rise(x, y));
    return kEaves + rise;
}

// From the ridge down to the eaves. Old rafters have bent, so its ridge hangs through between its ends.
void RoofMaker::add_slope(const Vector& ridge_from, const Vector& ridge_to, const Vector& eave_from, const Vector& eave_to, double sag) {
    const double wide = std::max(length(ridge_to - ridge_from), length(eave_to - eave_from)), high = length((ridge_from + ridge_to - eave_from - eave_to) * 0.5);
    const int columns = to_.is_fine() ? std::max(static_cast<int>(wide / 8), 1) : sag > 0 ? 2 : 1, rows = to_.is_fine() ? std::max(static_cast<int>(high / 8), 1) : 1;
    to_.surface(columns, rows, tiles(), [&](double across, double below) {
        const Vector ridge = ridge_from * (1 - across) + ridge_to * across, eave = eave_from * (1 - across) + eave_to * across;
        Vector at = ridge * (1 - below) + eave * below;
        at.z -= sag * 4 * across * (1 - across) * (1 - below);
        return at;
    });
}

// Half round tiles in mortar. The lower end of each is wider and lies over the next one, and one sees how thick it is.
void RoofMaker::add_caps(const Vector& low, const Vector& high, double sag, double thick) {
    const bool fine = to_.is_fine();
    const Vector way = unit(high - low), aside = unit(cross(way, {0, 0, 1})), up = cross(aside, way);
    const double far = length(high - low);
    const int pieces = fine ? std::max(static_cast<int>(far / 5), 1) : sag > 0 ? 2 : 1, steps = fine ? 5 : 3;
    const auto on = [&](double part) {
        Vector at = low + (high - low) * part;
        at.z -= sag * 4 * part * (1 - part);
        return at;
    };
    const Matter::Kind matter = covering_.ridge == Box::kGold ? Matter::kGold : Matter::kClay;
    const auto ring = [&](const Vector& at, double angle, double wide) { return at + aside * (std::cos(angle) * wide) + up * (std::sin(angle) * wide * 0.8 - 0.25); };
    for (int i = pieces - 1; i >= 0; i--) {
        const Vector from = on(static_cast<double>(i) / pieces), to = on((i + 1.0) / pieces);
        const double own = covering_.ridge_light * (0.76 + 0.24 * chance(house_.seed + i, static_cast<int>(low.x + low.y), 62));
        to_.surface(steps, 1, painted(covering_.ridge, matter, own, 1), [&](double across, double below) {
            return ring(from * (1 - below) + to * below + up * (fine ? 0.8 * (1 - below) : 0), kPi * (1 - across), thick * (fine ? 1.18 - 0.38 * below : 1));
        });
        // Nobody sees the ends that point to the north.
        if (!fine || way.y * kTowardsY + way.z * kTowardsZ > 0) continue;
        to_.surface(steps, 1, painted(covering_.ridge, matter, own * 0.42, 1), [&](double across, double below) {
            return ring(from + up * 0.8, kPi * (1 - across), thick * (0.72 + 0.46 * below));
        });
    }
}

// What the rafters end in, and what the tiles lie on there. All of it is seen from the south only.
void RoofMaker::add_eaves(const Props::Roof& part, bool has_front, bool has_back) {
    const Paint board = painted(Box::kBrown, Matter::kWood, 0.9), rafter = painted(Box::kDark, Matter::kWood, 0.9);
    const double back = has_back ? part.back : part.back + kOverlap / 2, front = has_front ? part.front : part.front - kOverlap / 2;
    for (const double x : {part.left + 0.8, part.right - 2.4}) to_.block({x, back + 1, kEaves - 2.8}, {x + 1.6, front - 1, kEaves - 0.2}, 0.4, board);
    if (!has_front) return;
    to_.block({part.left + 1, part.front - 2.4, kEaves - 2.9}, {part.right - 1, part.front - 0.8, kEaves - 0.3}, 0.4, board);
    if (!to_.is_fine()) return;
    const int count = static_cast<int>((part.right - part.left) / 8);
    for (int i = 0; i < count; i++) {
        const double x = part.left + (i + 0.5) * (part.right - part.left) / count;
        to_.block({x - 1, part.front - 4, kEaves - 3.3}, {x + 1, part.front + 0.2, kEaves - 1.3}, 0.4, rafter);
    }
}

// The round ends of the lowest tiles look out below the row that lies on them.
void RoofMaker::add_noses(const Props::Roof& part) {
    if (!to_.is_fine() || covering_.flags & kShingled) return;
    const double first = std::ceil((house_.x + part.left) / kTileWide - 0.3) * kTileWide - house_.x;
    for (double x = first; x + kTileWide <= part.right + 1.4; x += kTileWide) {
        to_.surface(4, 1, tiles(0.92), [&](double across, double below) {
            const double angle = kPi * across, out = std::sin(angle) * 1.5 * below;
            return Vector{x + kTileWide / 2 - std::cos(angle) * 2.5, part.front + out * 0.85, kEaves - out * 0.53};
        });
    }
}

// One with four slopes. Between `first` and `last` it can be seen: there it meets the one before it or behind it.
void RoofMaker::add_part(const Props::Roof& part, double first, double last) {
    const double left = part.left, right = part.right, middle = (part.back + part.front) / 2, half = (part.front - part.back) / 2, top = kEaves + kPitch * half;
    const double sag = std::min((right - left - 2 * half) * 0.030, 1.4), from_back = std::max(first - part.back, kThin), from_front = std::max(part.front - last, kThin);
    const Vector west{left + half, middle, top}, east{right - half, middle, top};
    // A corner of the eaves, or the place where a valley meets them
    const auto corner = [&](bool on_east, bool front) {
        const double in = front ? from_front : from_back;
        return Vector{on_east ? right - in : left + in, front ? part.front - in : part.back + in, kEaves + kPitch * in};
    };
    const auto eave = [&](bool on_east, double y) { return Vector{on_east ? right : left, y, kEaves}; };
    const bool has_back = first <= part.back, has_front = last >= part.front;
    add_eaves(part, has_front, has_back);
    add_slope(east, west, has_back ? Vector{right, part.back, kEaves} : corner(true, false), has_back ? Vector{left, part.back, kEaves} : corner(false, false), sag);
    // Those to the west and the east are two pieces, of which one reaches a little over the other.
    const Vector north{0, -kThin, 0}, south{0, kThin, 0};
    add_slope(corner(false, false), west + south, eave(false, std::max(first, part.back)), eave(false, middle) + south);
    add_slope(west + north, corner(false, true), eave(false, middle) + north, eave(false, std::min(last, part.front)));
    add_slope(east + south, corner(true, false), eave(true, middle) + south, eave(true, std::max(first, part.back)));
    add_slope(corner(true, true), east + north, eave(true, std::min(last, part.front)), eave(true, middle) + north);
    if (has_front) add_noses(part);
    add_slope(west, east, has_front ? Vector{left, part.front, kEaves} : corner(false, true), has_front ? Vector{right, part.front, kEaves} : corner(true, true), sag);
    const double thick = 1.7;
    add_caps(corner(false, false), west, 0, thick);
    add_caps(corner(true, false), east, 0, thick);
    add_caps(west, east, sag, thick * 1.15);
    add_caps(corner(false, true), west, 0, thick);
    add_caps(corner(true, true), east, 0, thick);
    for (const Vector& end : {west, east}) to_.ball(end + Vector{0, 0, 1}, {2.3, 2.3, 1.7}, painted(covering_.ridge, Matter::kClay, covering_.ridge_light * 0.95, 1));
}

// One with two slopes, between walls that go up to its ridge
void RoofMaker::add_gabled(const Props::Roof& part) {
    const double middle = (part.back + part.front) / 2, half = (part.front - part.back) / 2, top = kEaves + kPitch * half, sag = std::min((part.right - part.left) * 0.022, 2.2);
    const Paint wall = painted(Box::kCream, Matter::kPlaster, 0.9, 1), beam = painted(Box::kDark, Matter::kWood);
    for (const bool east : {false, true}) {
        const double x = east ? part.right - 3 : part.left + 3;
        to_.surface(2, 1, wall, [&](double across, double below) {
            const double y = part.back + 2 + (east ? 1 - across : across) * (2 * half - 4);
            return Vector{x, y, below > 0.5 ? kEaves - 2 : kEaves + part.rise(x, y)};
        });
        to_.rod({{{x + (east ? 0.3 : -0.3), middle, kEaves - 2}, 1}, {{x + (east ? 0.3 : -0.3), middle, top - 1.5}, 1}}, beam);
    }
    add_eaves(part, true, true);
    add_slope({part.right, middle, top}, {part.left, middle, top}, {part.right, part.back, kEaves}, {part.left, part.back, kEaves}, sag);
    add_slope({part.left, middle, top}, {part.right, middle, top}, {part.left, part.front, kEaves}, {part.right, part.front, kEaves}, sag);
    // Boards close the ends of the slopes, and two lie over the ridge.
    const Paint board = painted(Box::kBrown, Matter::kWood, 0.95);
    for (const double x : {part.left + 0.2, part.right - 0.2}) {
        for (const double y : {part.back, part.front}) to_.rod({{{x, y, kEaves + 0.2}, 0.8}, {{x, middle, top + 0.4}, 0.8}}, board);
    }
    const int pieces = to_.is_fine() ? 6 : 2;
    for (int i = 0; i < pieces; i++) {
        const auto on = [&](double t) { return Vector{part.left - 0.6 + (part.right - part.left + 1.2) * t, middle + 0.4, top + 0.7 - sag * 4 * t * (1 - t)}; };
        to_.rod({{on(static_cast<double>(i) / pieces), 1.25}, {on((i + 1.0) / pieces), 1.25}}, painted(Box::kDark, Matter::kWood, 0.9 + 0.1 * roll(40 + i)));
    }
    if (!to_.is_fine()) return;
    // Laths hold the shingles down where the wind gets below them, and stones lie on these.
    for (const double part_down : {0.36, 0.74}) {
        const double y = middle + half * part_down;
        std::vector<Modeller::Knot> lath;
        for (int i = 0; i <= 8; i++) {
            const double t = i / 8.0;
            lath.push_back({{part.left + 0.4 + (part.right - part.left - 0.8) * t, y, kEaves + kPitch * (part.front - y) + 0.7 - sag * 4 * t * (1 - t) * (1 - part_down)}, 0.62});
        }
        to_.rod(lath, painted(Box::kBark, Matter::kWood));
    }
}

// Of stone, with two pots of clay on it
void RoofMaker::add_chimney(double x, double y) {
    const double low = height_at(x, y + 3) - 3, high = height_at(x, (parts_.back().back + parts_.back().front) / 2) + 8.5;
    const int courses = 4;
    for (int i = 0; i < courses; i++) {
        const double from = low + (high - low) * i / courses, to = low + (high - low) * (i + 1) / courses, aside = 0.5 * roll(70 + i) - 0.25;
        to_.block({x - 3.7 + aside, y - 3.2, from}, {x + 3.7 + aside, y + 3.2, to + 0.3}, 0.7, painted(i % 2 ? Box::kCream : Box::kTan, Matter::kStone, 0.70 + 0.12 * roll(80 + i), 0.9));
    }
    to_.block({x - 4.8, y - 4.2, high}, {x + 4.8, y + 4.2, high + 1.9}, 0.7, painted(Box::kCream, Matter::kStone, 0.86));
    for (const double side : {-1.8, 1.8}) {
        to_.turned(x + side, y, {{1.5, high + 1.6}, {1.35, high + 5}, {1.65, high + 5.6}, {1.1, high + 5.8}, {1.0, high + 4.6}}, painted(Box::kRed, Matter::kClay));
    }
    smoke_ = {x, y, high + 6};
}

// It sits on the ridge in the last sun, and its tail hangs down over the tiles. It looks to one side.
void RoofMaker::add_cat(double x, double y, double side) {
    const double z = height_at(x, y) + 1.4;
    const bool is_dark = roll(92) < 0.5;
    const Paint fur = painted(is_dark ? Box::kSoot : Box::kHoney, Matter::kCloth, is_dark ? 0.9 : 0.8, 0.7), pale = painted(Box::kCream, Matter::kCloth, 0.95);
    to_.rod({{{x - side * 2.2, y + 0.8, z + 1}, 0.62}, {{x - side * 3.4, y + 1.9, z + 0.3}, 0.58}, {{x - side * 3.6, y + 3.6, z - 1.0}, 0.52}, {{x - side * 2.9, y + 5.0, z - 1.8}, 0.42}}, fur);
    to_.ball({x - side * 0.5, y + 0.3, z + 1.7}, {2.4, 1.7, 1.9}, fur);
    to_.ball({x + side * 0.9, y + 0.5, z + 2.9}, {1.4, 1.3, 2.1}, fur);
    to_.ball({x + side * 1.3, y + 1.4, z + 2.6}, {0.8, 0.6, 1.3}, pale);
    for (const double paw : {0.7, 1.7}) to_.ball({x + side * paw, y + 1.6, z + 0.5}, {0.5, 0.7, 0.45}, pale);
    const double head_x = x + side * 1.5, head_z = z + 5.6;
    for (const double ear : {-0.85, 0.85}) to_.turned(head_x + ear, y + 0.7, {{0.55, head_z + 0.7}, {0.35, head_z + 1.5}, {0.05, head_z + 2.1}}, fur);
    to_.ball({head_x, y + 0.9, head_z}, {1.55, 1.35, 1.3}, fur);
    to_.ball({head_x + side * 0.4, y + 2.0, head_z - 0.35}, {0.75, 0.5, 0.5}, pale);
}

// A window in the roof, below a small one of its own
void RoofMaker::add_dormer(double x, double y) {
    const double foot = height_at(x, y), walls = foot + 8, top = walls + 4.4, half = 6.4, front = house_.deep();
    const auto behind = [&](double z) { return front - (z - kEaves) / kPitch; };  // where the slope is as high as that
    to_.block({x - 5, behind(walls), foot - 1}, {x + 5, y, walls}, 0.3, painted(Box::kCream, Matter::kPlaster, 0.92));
    Modeller face = to_.upright({x, y, foot});
    const Paint beam = painted(Box::kDark, Matter::kWood), light_beam = painted(Box::kBrown, Matter::kWood);
    face.plate({{-5, -8}, {0, -12}, {5, -8}}, {0, -9.4}, -0.6, 0, 0.1, painted(Box::kCream, Matter::kPlaster, 0.86));
    face.block({-3.4, -7.4, 0}, {3.4, -1.4, 0.3}, 0.1, painted(Box::kGold, Matter::kFire));
    for (const double at : {-3.9, 3.9}) face.block({at - 0.7, -8, -0.2}, {at + 0.7, 0, 0.9}, 0.3, beam);
    if (to_.is_fine()) {
        face.block({-0.35, -7.4, 0.1}, {0.35, -1.4, 0.6}, 0.1, beam);
        face.block({-3.4, -4.7, 0.1}, {3.4, -4.1, 0.6}, 0.1, beam);
    }
    face.block({-5.4, -8.7, -0.2}, {5.4, -7.3, 1}, 0.3, light_beam);
    face.block({-4.8, -1.6, -0.2}, {4.8, -0.3, 1.5}, 0.4, light_beam);
    const double out = y + 1.6, eave = walls - 0.6;
    add_slope({x, behind(top), top}, {x, out, top}, {x - half, behind(eave), eave}, {x - half, out, eave});
    add_slope({x, out, top}, {x, behind(top), top}, {x + half, out, eave}, {x + half, behind(eave), eave});
    for (const double side : {-1.0, 1.0}) to_.rod({{{x + side * half, out - 0.4, eave}, 0.7}, {{x, out - 0.4, top + 0.2}, 0.7}}, light_beam);
    add_caps({x, out + 0.2, top}, {x, behind(top), top}, 0, 1.3);
}

// The jeweller works by the light of the sky.
void RoofMaker::add_skylight(const Props::Roof& part) {
    const double middle = (part.left + part.right) / 2, y = part.front - (part.front - part.back) * 0.22;
    Modeller pane = to_.leaning({middle, y, height_at(middle, y) + 0.2}, kPi / 2 - std::atan(kPitch));
    const Paint gold = painted(Box::kGold, Matter::kGold);
    const double half = 21, high = 11;
    pane.block({-half - 1.6, -high - 1.6, -1}, {half + 1.6, 1.6, 1.2}, 0.7, gold);
    const int columns = 7;
    for (int row = 0; row < 2; row++) {
        for (int i = 0; i < columns; i++) {
            const double left = -half + i * 2 * half / columns, top = -high + row * high / 2;
            pane.block({left + 0.35, top + 0.35, 1}, {left + 2 * half / columns - 0.35, top + high / 2 - 0.35, 1.5}, 0.2, painted((i + row) % 2 ? Box::kPaleIron : Box::kIron, Matter::kGlass, 1.1, 1));
        }
    }
}

void RoofMaker::make() {
    parts_ = roofs_of(house_);
    if (house_.overgrown()) {
        // The leaves of a vine lie over it (hedges.h).
        add_eaves(parts_.front(), true, true);
        return;
    }
    if (parts_.front().gable) {
        add_gabled(parts_.front());
    } else {
        for (size_t i = 0; i < parts_.size(); i++) {
            const double first = i ? (parts_[i - 1].front + parts_[i].back) / 2 : parts_[i].back;
            const double last = i + 1 < parts_.size() ? (parts_[i].front + parts_[i + 1].back) / 2 : parts_[i].front;
            add_part(parts_[i], first, last);
        }
    }
    const Props::Roof& front = parts_.back();
    const double wide = front.right - front.left, middle = (front.back + front.front) / 2;
    const bool west = roll(1) < 0.5;
    if (house_.cover == House::Cover::kGolden) {
        add_skylight(front);
        return;
    }
    const double in = front.gable ? 14 : (front.front - front.back) / 2 + 5;  // from the end of the ridge
    add_chimney(west ? front.left + in : front.right - in, middle - 1);
    // One cat is enough for many houses.
    if (house_.cover != House::Cover::kLeaves && wide > 80 && roll(90) < 0.2) add_cat(west ? front.right - in - 8 * roll(91) : front.left + in + 8 * roll(91), middle, west ? -1 : 1);
    if (parts_.size() > 1) {
        for (const double part : {0.3, 0.7}) add_dormer(front.left + wide * part, front.front - 11);
    }
}

}  // namespace

// A deep house has several, one behind the other, as nobody finds beams that are so long.
std::vector<Props::Roof> roofs_of(const House& house) {
    constexpr double kDeepest = 0.78;  // of how wide it is
    const double wide = house.wide(), deep = house.deep();
    const int count = std::max(static_cast<int>(std::ceil(deep / (wide * kDeepest))), 1);
    const double each = (deep + (count - 1) * kOverlap) / count;
    std::vector<Props::Roof> roofs;
    for (int i = 0; i < count; i++) {
        const double back = i * (each - kOverlap);
        roofs.push_back({0, back, wide, back + each, house.cover == House::Cover::kPlanks});
    }
    return roofs;
}

Vector add_roof(Modeller& to, const House& house) {
    RoofMaker maker(to, house);
    maker.make();
    return maker.smoke();
}

}  // namespace beyond
