#include "view/wood.h"

#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/leaves.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;

uint32_t whole(double part, int most) { return static_cast<uint32_t>(std::lround(std::clamp(part, 0.0, 1.0) * most)); }

// --- Corners ---------------------------------------------------------------------------------------------------------

constexpr uint32_t kPlaces = 1024, kTurns = 128;  // on the picture of the bark, eight for each pixel of the game, and ways along the wood
constexpr int kFolds = 14;                     // steps from one side of a fold to the other,
constexpr uint32_t kKnot = 15;                 // and what says that there is a knot
constexpr uint32_t kInCrown = kBarkSorts;             // after all sorts of bark come those of boughs in crowns (WoodCorner::is_aloft).
constexpr uint32_t kBelow = 7;                 // in place of WoodKind::kBark: it faces the ground. A corner only says how far it faces to the east and to the south.

// Two ways at right angles to a third one, the same for everything that faces alike: what is east and south for something level, tilted with it.
void find_sides(const Vector& normal, Vector& east, Vector& south) {
    const double part = 1 / (1 + std::max(normal.z, -0.999)), both = -normal.x * normal.y * part;
    east = {1 - normal.x * normal.x * part, both, -normal.x};
    south = {both, 1 - normal.y * normal.y * part, -normal.y};
}

uint32_t bits(const Corner& corner, uint32_t from, uint32_t most) { return static_cast<uint32_t>(corner.v) / from % most; }
void set_bits(Corner& corner, uint32_t from, uint32_t most, uint32_t value) {
    corner.v += static_cast<float>(static_cast<int>(value % most * from) - static_cast<int>(bits(corner, from, most) * from));
}

}  // namespace

// The shader takes them apart in the same order (kPlantCorner).
Corner WoodCorner::packed() const {
    Vector east, south;
    find_sides(normal, east, south);
    const double turn = std::atan2(dot(along, south), dot(along, east)) / (2 * kPi);
    const uint32_t first = whole(around / kLongest, static_cast<int>(kPlaces)) % kPlaces | whole(way / kLongest, static_cast<int>(kPlaces)) % kPlaces << 10 | whole(moss, 15) << 20;
    const uint32_t second = whole(turn - std::floor(turn), static_cast<int>(kTurns)) % kTurns | (kind == WoodKind::kBark && normal.z < 0 ? kBelow : static_cast<uint32_t>(kind)) << 7 | whole(there, 7) << 10 | (is_closed && high >= kHighest ? 15 : whole(high / kHighest, 14)) << 13 |
        (is_knot ? kKnot : whole(fold / kFarthest * 0.5 + 0.5, kFolds)) << 17 | whole(folded, 7) << 21;
    const uint32_t colour = whole((normal.x * 127 + 128) / 255, 255) | whole((normal.y * 127 + 128) / 255, 255) << 8 | whole(light, 255) << 16 |
        (static_cast<uint32_t>(PlantShape::kBark) | (kBarkColours + static_cast<uint32_t>(sort) + (is_aloft ? kInCrown : 0)) << 3) << 24;
    return {static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), colour, static_cast<float>(first), static_cast<float>(second)};
}

bool is_wood(const Corner& corner) { return (corner.colour >> 24 & 7) == static_cast<uint32_t>(PlantShape::kBark); }
WoodKind kind_of_wood(const Corner& corner) {
    const uint32_t kind = bits(corner, 1 << 7, 8);
    return kind == kBelow ? WoodKind::kBark : static_cast<WoodKind>(kind);
}

bool is_aloft(const Corner& corner) { return is_wood(corner) && (corner.colour >> 27) >= kBarkColours + kInCrown; }
void set_bark(std::vector<Corner>& wood, BarkSort sort) {
    for (Corner& corner : wood) {
        if (is_wood(corner)) corner.colour = (corner.colour & 0x07ffffffu) | (kBarkColours + static_cast<uint32_t>(sort) + (is_aloft(corner) ? kInCrown : 0)) << 27;
    }
}

// Takes away whatever quads begin with such a corner.
template <typename Is>
static void clear(std::vector<Corner>& wood, Is&& is_one) {
    size_t kept = 0;
    for (size_t i = 0; i + 3 < wood.size(); i += 4) {
        if (is_one(wood[i])) continue;
        for (size_t k = 0; k < 4; k++) wood[kept++] = wood[i + k];
    }
    wood.resize(kept);
}

void clear_grass(std::vector<Corner>& wood) {
    clear(wood, [](const Corner& corner) { return is_wood(corner) && kind_of_wood(corner) == WoodKind::kBlade; });
}

void open_top(std::vector<Corner>& wood) {
    clear(wood, [](const Corner& corner) { return !is_wood(corner) && static_cast<PlantShape>(corner.colour >> 24 & 7) == PlantShape::kHollow; });
}

// Its bark goes on and on. That of a knot lies around one place.
static bool has_bark(const Corner& corner) { return kind_of_wood(corner) == WoodKind::kBark && bits(corner, 1 << 17, 16) != kKnot; }

void mirror_wood(Corner& corner) {
    set_bits(corner, 1, kTurns, kTurns / 2 + kTurns - bits(corner, 1, kTurns));
    const uint32_t first = static_cast<uint32_t>(corner.u), around = first % kPlaces, whole_way = has_bark(corner) ? kPlaces / 2 : kPlaces - 1;
    corner.u = static_cast<float>(first - around + (whole_way - std::min(around, whole_way)));
}

void turn_wood(Corner& corner, double to_west) {
    const int by = static_cast<int>(std::lround(to_west / 360 * kTurns));
    set_bits(corner, 1, kTurns, bits(corner, 1, kTurns) + static_cast<uint32_t>(by + static_cast<int>(kTurns)));
}

void stretch_wood(Corner& corner, double wide, double tall) {
    if (!has_bark(corner)) return;
    const uint32_t first = static_cast<uint32_t>(corner.u), around = first % kPlaces, way = first / kPlaces % kPlaces;
    const auto longer = [](uint32_t place, double by) { return static_cast<uint32_t>(std::lround(std::min(place * by, kPlaces - 1.0))); };
    corner.u = static_cast<float>(first - around - way * kPlaces + longer(around, wide) + longer(way, tall) * kPlaces);
}

void number_wood(Corner& corner, int number, bool is_tall) {
    if (!has_bark(corner)) return;
    const uint32_t around = static_cast<uint32_t>(number) * 37 % 64, way = is_tall ? 0 : static_cast<uint32_t>(number) * 23 % 32;
    corner.u += static_cast<float>(around * (kPlaces / 128) + way * (kPlaces / 128) * kPlaces);
}

// --- Stakes ----------------------------------------------------------------------------------------------------------

// Only the fixed eye can leave out the back. Keep a little past its outline for the soft edge of the bark.
void add_stake(std::vector<Corner>& to, const Vector& foot, const Vector& top, double thick, int seed) {
    constexpr int kSides = 12, kRings = 4;
    constexpr double kFiner = 2.3, kLonger = 1.5;  // The bark of a young tree is finer than that of an old one, and most of its furrows go up.
    constexpr double kUp[kRings] = {0, 0.5, 0.93, 1}, kThick[kRings] = {1.05, 0.97, 1.0, 0.86}, kRises[kRings] = {0, 0, 0.3, 1.2};
    const auto own = [&](int which) { return chance(seed, which, 397); };
    const Vector way = top - foot, along = unit(way), south = unit(Vector{0, 1, 0} - along * along.y), east = cross(south, along);
    const double tall = length(way), first = 16 + 30 * own(1), first_way = 20 * own(2), oval = 2 * kPi * own(3), lumps = 2 * kPi * own(4);
    const auto corner_at = [&](int side, int ring) {
        const double turn = (static_cast<double>(side) / kSides * 2 - 1) * kPi, wide = thick * kThick[ring] * (1 + 0.07 * std::sin(2 * turn + oval) + 0.05 * std::sin(3 * turn + lumps));
        const Vector out = east * std::sin(turn) + south * std::cos(turn);
        WoodCorner corner;
        corner.at = foot + way * kUp[ring] + out * wide;
        corner.normal = unit(out + along * kRises[ring]);
        corner.along = along;
        corner.light = 0.60 + 0.40 * kUp[ring];
        corner.around = first + turn * thick * kFiner;
        corner.way = first_way + kUp[ring] * tall * kLonger;
        corner.moss = 0.34 * (1 - kUp[ring]) * own(5);
        corner.high = corner.at.z;
        return corner;
    };
    const auto add = [&](const WoodCorner& corner) { to.push_back(corner.packed()); };
    for (int side = 0; side < kSides; side++) {
        if (!AllAround::is_on() && std::max(dot(corner_at(side, 0).normal, kPlantEye), dot(corner_at(side + 1, 0).normal, kPlantEye)) < -0.36) continue;
        for (int ring = kRings - 1; ring > 0; ring--) {
            add(corner_at(side, ring));
            add(corner_at(side + 1, ring));
            add(corner_at(side + 1, ring - 1));
            add(corner_at(side, ring - 1));
        }
    }
    // Its rings are not quite in its middle.
    const Vector heart{0.25 * (own(6) - 0.5) * thick, 0.25 * (own(7) - 0.5) * thick, 0};
    const auto cut_at = [&](int side) {
        WoodCorner corner = side < 0 ? WoodCorner{} : corner_at(side, kRings - 1);
        if (side < 0) corner.at = top;
        const Vector out = corner.at - top;
        corner.kind = WoodKind::kCut;
        corner.normal = along;
        corner.along = south;
        corner.light = 1;
        corner.moss = 0.35 * own(8);
        corner.high = WoodCorner::kHighest;
        corner.around = WoodCorner::kHeart + (dot(out, east) - heart.x) * kLonger;
        corner.way = WoodCorner::kHeart + (dot(out, south) - heart.y) * kLonger;
        corner.fold = side < 0 ? thick : 0;
        return corner;
    };
    for (int side = 0; side < kSides; side += 2) {
        for (const int at : {-1, side, side + 1, side + 2}) add(cut_at(at));
    }
}

}  // namespace beyond
