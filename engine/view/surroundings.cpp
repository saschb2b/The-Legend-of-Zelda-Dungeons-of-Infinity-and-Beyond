#include "view/surroundings.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/chance.h"
#include "view/kept_floor.h"
#include "view/matter.h"
#include "view/rampart.h"
#include "view/room_cells.h"
#include "view/valley.h"
#include "view/wood.h"

namespace beyond {

namespace {

constexpr double kMiddle = (KeptFloor::kLeft + KeptFloor::kRight) / 2;
constexpr double kLeft = KeptFloor::kLeft - kRim * kTile, kRight = KeptFloor::kRight + kRim * kTile;  // so far the room's ground reaches
constexpr double kMiddleRow = (KeptFloor::kTop + KeptFloor::kBottom) / 2;  // between the two rooms of the game
constexpr double kPath = 888;
constexpr double kPassed = 1800;  // The camera passes the trees behind that on its way to the hero.

float number(double value) { return static_cast<float>(value); }

double smooth(double low, double high, double at) {
    const double part = std::clamp((at - low) / (high - low), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

struct Edges {
    double left, top, right, bottom;
};

// To and fro between 0 and `length`.
double back_and_forth(double at, double length) {
    const double part = std::fmod(std::fabs(at), 2 * length);
    return part < length ? part : 2 * length - part;
}

// The castle's wall goes on as in a mirror at first. Then its pieces stand as high as the ground, and the tower of each hides the step.
constexpr int kFlat = 13, kWide = 23;  // columns
constexpr double kPast = 32;           // so far the room's wall goes on by itself
constexpr double kWestEnds[] = {656, 480, 296, 120, -48, -224}, kEastEnds[] = {1144, 1320, 1496, 1680, 1848, 2024};

Rampart::Annex annex_of(size_t which) {
    constexpr int kColumns = KeptFloor::kColumns;
    if (which == 0) return {KeptFloor::kLeft, KeptFloor::kWestLine, kColumns, 0, kFlat, 0, KeptFloor::kLeft - kPast, false};
    if (which == 1) return {KeptFloor::kLeft, KeptFloor::kEastLine, kColumns, kColumns - kFlat, kColumns, 0, KeptFloor::kRight + kPast, false};
    which -= 2;
    if (which < std::size(kWestEnds)) {
        const double end = kWestEnds[which];
        return {end - kWide * kTile, KeptFloor::kWestLine, kWide + 1, 0, kWide, Valley::ground(end - 50, KeptFloor::kWestLine), 0, true};
    }
    const double end = kEastEnds[which - std::size(kWestEnds)];
    return {end - kWide * kTile, KeptFloor::kEastLine, kWide + 1, 0, kWide, Valley::ground(end + 50, KeptFloor::kEastLine), end, true};
}
constexpr size_t kAnnexes = 2 + std::size(kWestEnds) + std::size(kEastEnds);

// The path goes on, as if in mirrors between its last row in the room and the place where it gets wide: which of the room's rows is shown there.
constexpr double kLastRow = KeptFloor::kBottom - 4, kFirstRow = 1500;
double row_like(double y) { return kLastRow - back_and_forth(std::max(y - kLastRow, 0.0), kLastRow - kFirstRow); }

// From 0 to 1, in patches that come and go
double patch_at(double x, double y) { return 0.5 + 0.5 * std::sin(x * 0.037 + 2.1 * std::sin(y * 0.021)) * std::sin(y * 0.043 + 1.3 * std::sin(x * 0.019)); }

// So much of one colour and the rest of the other, byte by byte.
uint32_t mixed(uint32_t from, uint32_t to, float part) {
    uint32_t colour = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        const float one = static_cast<float>(from >> shift & 0xff), other = static_cast<float>(to >> shift & 0xff);
        colour |= static_cast<uint32_t>(std::lrint(one + (other - one) * part)) << shift;
    }
    return colour;
}

// Two corners of a level piece, the northern ones from 0 on or the southern ones from 2 on, go to another row between it and the others.
void end_at(Corner* quad, int first, double row) {
    for (int i = first; i < first + 2; i++) {
        Corner& corner = quad[i];
        const Corner& other = quad[3 - i];  // on the same side
        const float part = (number(row) - corner.y) / (other.y - corner.y);
        corner.z += (other.z - corner.z) * part;
        corner.v += (other.v - corner.v) * part;
        corner.colour = mixed(corner.colour, other.colour, part);
        corner.y = number(row);
    }
}

}  // namespace

// Where it ends at both sides, which is no straight line (GroundForm::Land)
class Surroundings::PathEnds {
public:
    PathEnds(const GroundForm::Land& land, double top) {
        constexpr double kFarthest = 60, kStep = 0.5;
        for (const bool east : {false, true}) {
            for (int row = 0; row < kRows; row++) {
                double x = kPath;
                while (std::fabs(x - kPath) < kFarthest && land.at(x - KeptFloor::kLeft, kFirstRow + row - top).lawn < 0) x += east ? kStep : -kStep;
                at_[east][row] = x;
            }
        }
    }
    double at(double y, bool east) const { return at_[east][static_cast<int>(std::lround(row_like(y) - kFirstRow))]; }
    double way_to(double x, double y) const { return std::max(at(y, false) - x, x - at(y, true)); }  // from there. Below 0 that is on it

private:
    static constexpr int kRows = static_cast<int>(kLastRow - kFirstRow) + 1;
    double at_[2][kRows];
};

// --- The path --------------------------------------------------------------------------------------------------------

// It goes on, as if in mirrors between its last row in the room and the place where it gets wide: piece by piece as the room has it there, with its edges
// and all that they show (Relief::kTrodden).
void Surroundings::add_land(Relief& relief) const {
    constexpr double kOver = 1;  // so far grass lies over the edge of the room's own ground and under the path, or there would be gaps between them here and there
    // The flat picture is empty behind the room, so whoever looks for edges on it (structure.h) finds one in its last rows. The room's own ground ends before them.
    constexpr double kLast = kLastRow, kFirst = kFirstRow, kLong = kLast - kFirst;
    constexpr double kPathLeft = 864, kPastPath = 928;
    // Where nothing but grass grows. The game has only those rows on its flat picture that its camera sees.
    constexpr double kGrassLeft = 776, kGrassWide = 64, kGrassTop = 1104, kSeenTop = 1328, kGrassBottom = 1392;
    constexpr double kGrassEnds = kPathLeft + kOver, kGrassBegins = kPastPath - kOver;
    if (room_ == kNorth) return;
    relief.goes_on = number(kLast);
    std::vector<Corner> path;
    for (const Relief::Part& part : relief.parts) {
        const bool is_ground = part.pass == Relief::kUpper && part.layer == Relief::kLevel;  // what lies over the player shows other tiles at the same place
        for (size_t at = part.first; at < part.first + part.count; at++) {
#if defined(__3DS__)
            Corner* const quad = relief.quad_at(at * 4);
#else
            Corner* const quad = &relief.corners[at * 4];
#endif
            const bool is_level = part.layer == Relief::kLevel && std::all_of(quad, quad + 4, [](const Corner& corner) { return corner.z > -1; });
            if (!is_level || static_cast<double>(quad[2].y) <= KeptFloor::kBottom - kRim * kTile) continue;
            // Nothing takes light away from its last rows.
            for (int i = 0; i < 4; i++) {
                if (static_cast<double>(quad[i].y) > KeptFloor::kBottom - kRim * kTile) quad[i].colour |= 0x00ff0000u;
            }
            if (static_cast<double>(quad[2].y) > kLast) end_at(quad, 2, std::max(kLast, static_cast<double>(quad[0].y)));
            const double left = static_cast<double>(quad[1].x), right = static_cast<double>(quad[0].x);
            if (!is_ground || static_cast<double>(quad[2].y) <= kFirst || static_cast<double>(quad[0].y) >= kLast || left < kPathLeft || right > kPastPath) continue;
            path.insert(path.end(), quad, quad + 4);
            if (static_cast<double>(quad[0].y) < kFirst) end_at(&path[path.size() - 4], 0, kFirst);
        }
    }
#if defined(__3DS__)
    const uint32_t first = static_cast<uint32_t>(relief.corner_count() / 4);
#else
    const uint32_t first = static_cast<uint32_t>(relief.corners.size() / 4);
#endif
    const auto add = [&](const Edges& place, const Edges& shown, uint8_t matter) {
        const float row = Relief::kMatter * static_cast<float>(matter);
        for (int i = 0; i < 4; i++) {
            const bool is_east = i == 1 || i == 2, is_south = i >= 2;
            const Corner corner{number(is_east ? place.right : place.left), number(is_south ? place.bottom : place.top), 0, 0xffff8080u,
                                number(is_east ? shown.right : shown.left), number(is_south ? shown.bottom : shown.top) + row};
#if defined(__3DS__)
            relief.push_corner(corner);
#else
            relief.corners.push_back(corner);
#endif
        }
    };
    // Beside the path that would show tufts on which no blade grows. Its pieces end where the picture turns back, or that would be drawn out there.
    const double grass = room_ == kBoth ? kGrassTop : kSeenTop, high = kGrassBottom - grass;
    const auto turn_after = [](double at, double length) { return (std::floor(at / length) + 1) * length; };
    for (double y = kLast - kOver, south = 0; y < Valley::kSouth; y = south) {
        south = std::min(turn_after(y, high), Valley::kSouth);
        for (double x = kLeft, east = 0; x < kRight; x = east) {
            if (x == kGrassEnds) x = kGrassBegins;
            east = std::min(kLeft + turn_after(x - kLeft, kGrassWide), x < kGrassEnds ? kGrassEnds : kRight);
            add({x, y, east, south}, {kGrassLeft + back_and_forth(x - kLeft, kGrassWide), grass + back_and_forth(y, high),
                                      kGrassLeft + back_and_forth(east - kLeft, kGrassWide), grass + back_and_forth(south, high)}, Matter::kGrass);
        }
    }
    const double seen = room_ == kBoth ? Valley::kSouth : std::min(KeptFloor::kBottom + seen_.bottom + kRim * kTile, Valley::kSouth);
    bool turns_back = false;
    for (double begin = kLast; begin < seen; begin += kLong) {
        turns_back = !turns_back;
        for (size_t at = 0; at < path.size(); at += 4) {
            for (size_t i = 0; i < 4; i++) {
                Corner corner = path[at + (turns_back ? 3 - i : i)];
                const double from = static_cast<double>(corner.y);
                corner.y = number(begin + (turns_back ? kLast - from : from - kFirst));
                if (turns_back) corner.colour = (corner.colour & 0xffff00ffu) | std::min<uint32_t>(256 - (corner.colour >> 8 & 0xff), 255u) << 8;
#if defined(__3DS__)
                relief.push_corner(corner);
#else
                relief.corners.push_back(corner);
#endif
            }
        }
    }
#if defined(__3DS__)
    const uint32_t count = static_cast<uint32_t>(relief.corner_count() / 4) - first;
#else
    const uint32_t count = static_cast<uint32_t>(relief.corners.size() / 4) - first;
#endif
    relief.parts.push_back({Relief::kUpperRim, Relief::kLevel, first, count, number(kLast - kOver), number(Valley::kSouth)});
}

Surroundings::Home Surroundings::home_of(float x, float y) {
    constexpr double kThins = kRim * kTile, kEnds = 88;  // so far beside the rooms
    const double left = KeptFloor::kLeft, right = KeptFloor::kRight, across = static_cast<double>(x), down = static_cast<double>(y), aside = std::max({left - across, across - right, 0.0});
    Home home;
    home.x = number(across < left ? left + aside : across > right ? right - aside : across);
    home.y = number(down < kLastRow ? down : row_like(down));
    home.z = number(Valley::ground(across, down));
    home.part = 1 - number(smooth(kThins, kEnds, aside));
    home.is_here = home.x == x && home.y == y;
    return home;
}

// --- What stands there -----------------------------------------------------------------------------------------------

std::vector<Props::Trunk> Surroundings::trunks_of_rooms() {
    std::vector<uint32_t> maps[RoomTiles::kMaps];
    RoomTiles tiles;
    for (int map = 0; map < RoomTiles::kMaps; map++) {
        maps[map] = KeptFloor::tiles(map);
        if (!maps[map].empty()) tiles.maps[map] = {maps[map].data(), KeptFloor::kColumns, KeptFloor::kRows};
    }
    Props props;
    props.width = tiles.columns = KeptFloor::kColumns;
    props.height = tiles.rows = KeptFloor::kRows;
    props.x = tiles.x = KeptFloor::kLeft;
    props.y = tiles.y = KeptFloor::kTop;
    props.cells = read_cells(Sheet(), tiles).props;
    return PropBuilder::find_trunks(props);
}

double Surroundings::further() const { return room_ == kNorth ? 0 : Valley::kWoods - KeptFloor::kBottom; }

// Whether a window of the game's shows something of it. The title sees all of them on its way.
bool Surroundings::is_seen(const GroveTree& tree) const {
    constexpr double kCrown = 64, kBelow = 96;  // so far one reaches to its sides, and to the north for a camera that looks down on it
    if (room_ == kBoth) return true;
    return tree.x > KeptFloor::kLeft - seen_.left - kCrown && tree.x < KeptFloor::kRight + seen_.right + kCrown && tree.y < KeptFloor::kBottom + seen_.bottom + kBelow;
}

bool Surroundings::step(PropBuilder& builder, Props& props) {
    size_t step = static_cast<size_t>(step_++);
    if (room_ == kSouth) step += kAnnexes;
    if (step < kAnnexes) {
        Rampart::add_annex(builder, props, annex_of(step));
        return room_ == kBoth || seen_.left > 0 || step + 1 < kAnnexes;
    }
    step -= kAnnexes;
    if (step == 0) {
        if (!woods_) woods_ = std::make_unique<WoodsBuilder>(room_ == kBoth ? props.trunks : trunks_of_rooms());
        if (woods_->step()) {
            step_--;
            return true;
        }
        trees_ = woods_->take();
        woods_.reset();
        if (!builder.is_fine() || room_ == kNorth) return false;
        for (const GroveTree& tree : trees_) {
            if (tree.beside && is_seen(tree)) models_.push_back(&tree);
        }
        return !models_.empty();
    }
    for (const StemKind kind : {StemKind::kTrunk, StemKind::kBough, StemKind::kPlain}) {
        std::vector<Corner>& stem = stem_[static_cast<int>(kind)];
        if (!stem.empty()) continue;
        if (!prepare_stem(sight_, kind)) stem = grow_stem(sight_, kind);
        step_--;
        return true;
    }
    const GroveTree& tree = *models_[step - 1];
    add_tree(builder, tree, false);
    if (room_ == kBoth && tree.y > Valley::kFromAbove && tree.y <= kPassed) add_tree(builder, tree, true);
    return step < models_.size();
}

const std::vector<Corner>& Surroundings::leaves(LobeKind kind, int variant, bool later) {
    std::vector<Corner>& all = leaves_[later][static_cast<int>(kind)][variant];
    if (all.empty()) all = grow_lobe(kind, variant, later ? PlantSight() : sight_);
    return all;
}

// With the same crowns as its picture has. They only have leaves where the camera sees them while it waits, and those that it passes at last are
// turned to its way. On those that are left the game's camera looks down, so they give way to others with leaves for that (grove.h).
void Surroundings::add_tree(PropBuilder& builder, const GroveTree& tree, bool later) {
    constexpr double kTurned = 45;
    const bool from_above = later || room_ != kBoth;
    const GroveLook& look = kGroveLook[tree.look];
    const int x = static_cast<int>(tree.x), y = static_cast<int>(tree.y), boughs = static_cast<int>(chance(x, y, 263) * PlantCorner::kBoughs);
    std::vector<Corner> wood, corners;
    const auto add = [&](Corner corner, const Vector& at, std::vector<Corner>& to) {
        corner.x = number(at.x);
        corner.y = number(at.y);
        corner.z = number(at.z);
        to.push_back(corner);
    };
    const auto add_stems = [&](bool is_plain, std::vector<Corner>& to) {
        for (const GroveLook::Stem& stem : look.stems()) {
            const double wide = stem.wide / kStemWide, up = stem.high / kStemHigh;
            for (Corner corner : stem_[static_cast<int>(is_plain ? StemKind::kPlain : stem.is_bough ? StemKind::kBough : StemKind::kTrunk)]) {
                const double z = static_cast<double>(corner.z) * up;
                if (is_wood(corner)) stretch_wood(corner, wide, up);
                add(corner, {static_cast<double>(corner.x) * wide + stem.aside * z / std::max(stem.high, 1.0), static_cast<double>(corner.y) * wide, z}, to);
            }
        }
    };
    add_stems(false, wood);
    add_stems(true, corners);
    for (int i = 0; i < look.count(); i++) {
        const Lobe& lobe = look.lobes[i];
        const double radius = static_cast<double>(lobe.radius), scale = radius / lobe_tree(look.kind(lobe)).radius, tall = is_whole(look.kind(lobe)) ? scale : scale * static_cast<double>(lobe.stretch);
        const Vector middle{static_cast<double>(lobe.across), static_cast<double>(lobe.toward), static_cast<double>(lobe.up)};
        for (Corner corner : leaves(look.kind(lobe), (tree.look + i) % variants_of(look.kind(lobe)), from_above)) {
            const Vector at = middle + Vector{static_cast<double>(corner.x) * scale, static_cast<double>(corner.y) * scale, static_cast<double>(corner.z) * tall};
            if (!is_wood(corner)) corner.v += static_cast<float>(((bough_of(corner) + boughs + i * 11) % PlantCorner::kBoughs - bough_of(corner)) * 32);  // for its own time in the wind
            darken(corner, light_in(look, i, at));
            add(corner, at, corners);
        }
    }
    tint_leaves(corners, 0.4 * tree.tone);
    const int row = builder.row_of(tree.y);
    PropBuilder::Order order{later ? Props::kNearTrees : Props::kReachingUp, row, PropBuilder::kBodyTurn, tree.y, tree.x};
    order.trunk = tree.x;
    const auto plant = [&](std::vector<Corner>& all, Props::Kind kind) {
        if (tree.y > kPassed && !from_above) turn_plant(all, 0, tree.x > kPath ? kTurned : -kTurned);
        for (Corner& corner : all) {
            const double z = static_cast<double>(corner.z);
            corner.x = number(tree.x + (static_cast<double>(corner.x) + tree.leans * z) * tree.size);
            corner.y = number(tree.y - tree.stands + static_cast<double>(corner.y) * tree.size);
            corner.z = number(tree.z + z * tree.size);
        }
        builder.add_plant(order, all, kind);
    };
    plant(wood, Props::kWood);
    plant(corners, Props::kPlants);
    if (later) return;
    const double wide = std::max(static_cast<double>(look.stem), 4.0) * 2.5 * tree.size;
    builder.add_foot(row, tree.x, tree.y - tree.stands + 2, tree.z, wide, wide * 0.6, 200, true);
}

// --- The meadow ------------------------------------------------------------------------------------------------------

// What grows at one place, thick below the trees and in patches between them. The rooms have their own, which reaches a little to both sides of them.
void Surroundings::grow_at(Planter& planter, const PathEnds& path, double x, double y, int number, int series) const {
    constexpr double kBeside = 3 * kTile;
    const auto own = [&](int which) { return chance(number, which, series); };
    const bool is_south = y > KeptFloor::kBottom;
    if (!is_south && x > KeptFloor::kLeft - kBeside && x < KeptFloor::kRight + kBeside) return;
    const double from_path = is_south ? path.way_to(x, y) : 1000;
    if (from_path < 0) return;
    double nearest = 1e6;
    for (const GroveTree& tree : trees_) {
        const double across = tree.x - x, down = (tree.y - y) * 1.3;
        nearest = std::min(nearest, across * across + down * down);
    }
    nearest = std::sqrt(nearest);
    if (nearest < 11) return;
    const double wild = std::max({1 - smooth(20, 46, nearest), 0.9 * smooth(0.55, 0.85, patch_at(x, y)), 0.8 * (1 - smooth(2, 16, from_path))});
    if (own(3) > 0.12 + 0.88 * wild) return;
    planter.go_to(Meadow::kOnUpper, Valley::ground(x, y), is_south && from_path < 24);
    const double kind = own(4);
    if (kind < 0.09 * wild) planter.add_fern(x, y, 7 + 5 * own(5));
    else if (kind > 0.985) planter.add_flower(x, y, 6 + 3 * own(5), own(6));
    else if (kind > 0.55) planter.add_tuft(x, y, 2.4 + 1.8 * own(5), 4 + static_cast<int>(3 * own(6)), 5 + 5 * own(7));
    else planter.add_blades(x, y, 3.4 + 3.6 * own(5), 1 - 0.3 * wild);
}

// As far as one can tell blades apart
void Surroundings::add_meadow(Planter& planter, const GroundForm::Land& land, bool is_fine) const {
    constexpr double kFirst = 1300, kAside = 330;
    const int throws = is_fine ? 2600 : 1100;
    const PathEnds path(land, room_ == kBoth ? KeptFloor::kTop : kMiddleRow);
    const auto at = [](int number, int which, int series, double from, double to) { return from + chance(number, which, series) * (to - from); };
    if (seen_.left > 0) {
        // Beside one of the game's rooms, as far as the window shows it, just as thick
        constexpr double kFarther = 1.15, kEach = 2 * kAside * (Valley::kWoods - kFirst);  // At the far end of the picture one sees more.
        const double left = KeptFloor::kLeft - seen_.left * kFarther, right = KeptFloor::kRight + seen_.right * kFarther;
        const double top = room_ == kNorth ? KeptFloor::kTop : kMiddleRow, bottom = room_ == kNorth ? kMiddleRow : KeptFloor::kBottom + seen_.bottom;
        for (int i = 0; i < static_cast<int>(throws * (right - left) * (bottom - top) / kEach); i++) {
            const double x = at(i, 1, 252, left, right), y = at(i, 2, 252, top, bottom);
            if (y > Valley::wall_line(x) + kTile && (y < kFirst || std::fabs(x - kMiddle) > kAside)) grow_at(planter, path, x, y, i, 252);
        }
    }
    if (room_ == kNorth) return;
    for (int i = 0; i < throws; i++) grow_at(planter, path, at(i, 1, 251, kMiddle - kAside, kMiddle + kAside), at(i, 2, 251, kFirst, Valley::kWoods - 20), i, 251);
    // They lean over both edges of the path, as they do in the room: thick here, and trodden down there.
    constexpr double kApart = 0.9, kOnPath = 1.4, kReach = 5.2, kLength = Valley::kWoods - KeptFloor::kBottom;
    constexpr int kCount = static_cast<int>(kLength / kApart);
    planter.go_to(Meadow::kOnUpper, 0, true);
    for (const bool east : {false, true}) {
        const double out = east ? 1 : -1;
        for (int i = 0; i < kCount; i++) {
            const auto own = [&](int which) { return chance(i, which, east ? 254 : 253); };
            const double y = KeptFloor::kBottom + kLength * (i + 0.8 * own(1)) / kCount, x = path.at(y, east) + out * (kReach * own(2) - kOnPath), thick = smooth(0.3, 0.7, patch_at(x, y));
            if (own(6) > 0.35 + 0.65 * thick) continue;
            planter.add_blade(x, y, 2.4 + (2.0 + 3.6 * thick) * own(3), (own(4) - 0.5) * 4 - out * 2.6 * own(7), 0.60 + 0.35 * own(5));
        }
    }
}

}  // namespace beyond
