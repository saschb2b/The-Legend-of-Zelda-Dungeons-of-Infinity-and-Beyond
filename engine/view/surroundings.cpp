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
constexpr double kLastRow = KeptFloor::kBottom - 4, kFirstRow = 1498;
double row_like(double y) { return kLastRow - back_and_forth(std::max(y - kLastRow, 0.0), kLastRow - kFirstRow); }

// What the room's own ground is made of in the tiles of the path's last rows. Where it is painted its pictures are read in another way (Matter::kGround).
struct PathGround {
    static constexpr int kColumn = 864 / kTile, kRow = 1496 / kTile, kColumns = 8, kRows = 5, kGrass = 6;  // from that column on nobody walks
    uint8_t matters[kRows][kColumns];

    explicit PathGround(const Relief& relief) {
        for (auto& row : matters) {
            for (int column = 0; column < kColumns; column++) row[column] = column < kGrass ? Matter::kEarth : Matter::kGrass;
        }
        for (const Relief::Part& part : relief.parts) {
            if (part.pass != Relief::kUpper || part.layer == Relief::kUnder) continue;  // what lies over the player shows other tiles at the same place
            for (size_t at = part.first; at < part.first + part.count; at++) take(&relief.corners[at * 4]);
        }
    }

    void take(const Corner* quad) {
        if (quad[0].z != 0 || quad[2].z != 0) return;
        const float matter = std::floor(quad[0].v / Relief::kMatter), own = matter * Relief::kMatter;
        const auto [left, right] = std::minmax({quad[0].u, quad[2].u});
        const auto [top, bottom] = std::minmax({quad[0].v - own, quad[2].v - own});
        for (int row = 0; row < kRows; row++) {
            for (int column = 0; column < kColumns; column++) {
                const float x = (static_cast<float>(kColumn + column) + 0.5f) * kTile, y = (static_cast<float>(kRow + row) + 0.5f) * kTile;
                if (x > left && x < right && y > top && y < bottom) matters[row][column] = static_cast<uint8_t>(matter);
            }
        }
    }
};

}  // namespace

// --- The path --------------------------------------------------------------------------------------------------------

// It goes on, as if in mirrors between its last row in the room and the place where it gets wide.
void Surroundings::add_land(Relief& relief) const {
    constexpr double kOver = 1;  // so far it lies over the edge of the room's own ground and the path over the grass, or there would be gaps between them here and there
    // The flat picture is empty behind the room, and a skin, the edge of a path and whoever looks for edges on it (structure.h) read it some pixels around each place.
    // So the room's own ground ends before its last rows.
    constexpr double kLast = kLastRow, kFirst = kFirstRow;
    constexpr double kPathLeft = PathGround::kColumn * kTile, kPastPath = kPathLeft + PathGround::kColumns * kTile, kNearly = 1e-6;
    // Where nothing but grass grows. The game has only those rows on its flat picture that its camera sees.
    constexpr double kGrassLeft = 776, kGrassWide = 64, kGrassTop = 1104, kSeenTop = 1328, kGrassBottom = 1392;
    constexpr double kGrassEnds = kPathLeft + kOver, kGrassBegins = kPastPath - kOver;
    if (room_ == kNorth) return;
    const PathGround own(relief);
    // Nothing takes light away from its last rows. Behind them the rim shows only empty ones, which the land covers.
    const uint32_t first = static_cast<uint32_t>(relief.corners.size() / 4);
    for (uint32_t i = 0; i < first; i++) {
        Corner* const quad = &relief.corners[i * 4];
        const bool is_in_room = std::any_of(quad, quad + 4, [](const Corner& corner) { return static_cast<double>(corner.y) < KeptFloor::kBottom; });
        for (Corner* corner = quad; corner < quad + 4; corner++) {
            if (corner->z != 0) continue;
            if (static_cast<double>(corner->y) > KeptFloor::kBottom - kRim * kTile) corner->colour |= 0x00ff0000u;
            if (is_in_room && static_cast<double>(corner->y) == KeptFloor::kBottom) corner->y = number(kLast), corner->v -= number(KeptFloor::kBottom - kLast);
        }
    }
    const auto add = [&](const Edges& place, const Edges& shown, uint8_t matter) {
        const float row = Relief::kMatter * static_cast<float>(matter);
        for (int i = 0; i < 4; i++) {
            const bool is_east = i == 1 || i == 2, is_south = i >= 2;
            relief.corners.push_back({number(is_east ? place.right : place.left), number(is_south ? place.bottom : place.top), 0, 0xffff8080u,
                                      number(is_east ? shown.right : shown.left), number(is_south ? shown.bottom : shown.top) + row});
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
    // The path tile by tile
    for (double y = kLast - kOver; y < Valley::kSouth;) {
        const double begin = std::max(y, kLast), from = row_like(begin);
        const bool goes_up = std::fmod(begin - kLast, 2 * (kLast - kFirst)) < kLast - kFirst - kNearly;
        const double end = goes_up ? std::max(std::ceil((from - kNearly) / kTile - 1) * kTile, kFirst) : std::min(std::floor((from + kNearly) / kTile + 1) * kTile, kLast);
        const double next = std::min(begin + std::fabs(end - from), Valley::kSouth);
        const uint8_t* const matters = own.matters[std::clamp(static_cast<int>((from + end) / 2 / kTile) - PathGround::kRow, 0, PathGround::kRows - 1)];
        for (int column = 0, last = 0; column < PathGround::kColumns; column = last) {
            while (last < PathGround::kColumns && matters[last] == matters[column]) last++;
            const double left = kPathLeft + column * kTile, right = kPathLeft + last * kTile;
            add({left, y, right, next}, {left, row_like(y), right, row_like(next)}, matters[column]);
        }
        y = next;
    }
    const uint32_t count = static_cast<uint32_t>(relief.corners.size() / 4) - first;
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
        const double radius = static_cast<double>(lobe.radius), scale = radius / lobe_tree(look.kind(lobe)).radius, tall = scale * static_cast<double>(lobe.stretch);
        const Vector middle{static_cast<double>(lobe.across), static_cast<double>(lobe.toward), static_cast<double>(lobe.up)};
        for (Corner corner : leaves(look.kind(lobe), (tree.look + i) % kLobeVariants, from_above)) {
            const Vector at = middle + Vector{static_cast<double>(corner.x) * scale, static_cast<double>(corner.y) * scale, static_cast<double>(corner.z) * tall};
            corner.v += static_cast<float>(((bough_of(corner) + boughs + i * 11) % PlantCorner::kBoughs - bough_of(corner)) * 32);  // for its own time in the wind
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
void Surroundings::grow_at(Planter& planter, double x, double y, int number, int series) const {
    constexpr double kBeside = 3 * kTile;
    const auto own = [&](int which) { return chance(number, which, series); };
    const bool is_south = y > KeptFloor::kBottom;
    if (!is_south && x > KeptFloor::kLeft - kBeside && x < KeptFloor::kRight + kBeside) return;
    const double from_path = is_south ? std::fabs(x - kPath) - 26 : 1000;
    if (from_path < 0) return;
    double nearest = 1e6;
    for (const GroveTree& tree : trees_) {
        const double across = tree.x - x, down = (tree.y - y) * 1.3;
        nearest = std::min(nearest, across * across + down * down);
    }
    nearest = std::sqrt(nearest);
    if (nearest < 11) return;
    const double patch = 0.5 + 0.5 * std::sin(x * 0.037 + 2.1 * std::sin(y * 0.021)) * std::sin(y * 0.043 + 1.3 * std::sin(x * 0.019));
    const double wild = std::max({1 - smooth(20, 46, nearest), 0.9 * smooth(0.55, 0.85, patch), 0.8 * (1 - smooth(2, 16, from_path))});
    if (own(3) > 0.12 + 0.88 * wild) return;
    planter.go_to(Meadow::kOnUpper, Valley::ground(x, y), is_south && from_path < 24);
    const double kind = own(4);
    if (kind < 0.09 * wild) planter.add_fern(x, y, 7 + 5 * own(5));
    else if (kind > 0.985) planter.add_flower(x, y, 6 + 3 * own(5), own(6));
    else if (kind > 0.55) planter.add_tuft(x, y, 2.4 + 1.8 * own(5), 4 + static_cast<int>(3 * own(6)), 5 + 5 * own(7));
    else planter.add_blades(x, y, 3.4 + 3.6 * own(5), 1 - 0.3 * wild);
}

// As far as one can tell blades apart
void Surroundings::add_meadow(Planter& planter, bool is_fine) const {
    constexpr double kFirst = 1300, kAside = 330;
    const int throws = is_fine ? 2600 : 1100;
    const auto at = [](int number, int which, int series, double from, double to) { return from + chance(number, which, series) * (to - from); };
    if (seen_.left > 0) {
        // Beside one of the game's rooms, as far as the window shows it, just as thick
        constexpr double kFarther = 1.15, kEach = 2 * kAside * (Valley::kWoods - kFirst);  // At the far end of the picture one sees more.
        const double left = KeptFloor::kLeft - seen_.left * kFarther, right = KeptFloor::kRight + seen_.right * kFarther;
        const double top = room_ == kNorth ? KeptFloor::kTop : kMiddleRow, bottom = room_ == kNorth ? kMiddleRow : KeptFloor::kBottom + seen_.bottom;
        for (int i = 0; i < static_cast<int>(throws * (right - left) * (bottom - top) / kEach); i++) {
            const double x = at(i, 1, 252, left, right), y = at(i, 2, 252, top, bottom);
            if (y > Valley::wall_line(x) + kTile && (y < kFirst || std::fabs(x - kMiddle) > kAside)) grow_at(planter, x, y, i, 252);
        }
    }
    if (room_ == kNorth) return;
    for (int i = 0; i < throws; i++) grow_at(planter, at(i, 1, 251, kMiddle - kAside, kMiddle + kAside), at(i, 2, 251, kFirst, Valley::kWoods - 20), i, 251);
    // They hang over both edges of the path, as they do in the room.
    constexpr double kEdges[] = {878, 912};
    planter.go_to(Meadow::kOnUpper, 0, true);
    for (const double edge : kEdges) {
        const int count = static_cast<int>((Valley::kWoods - KeptFloor::kBottom) / 1.25);
        for (int i = 0; i < count; i++) {
            const auto own = [&](int which) { return chance(i, which, static_cast<int>(edge)); };
            const double y = KeptFloor::kBottom + (Valley::kWoods - KeptFloor::kBottom) * (i + 0.8 * own(1)) / count;
            planter.add_blade(edge + (own(2) - 0.5) * 5, y, 3 + 4.5 * own(3), (own(4) - 0.5) * 4.5, 0.65 + 0.3 * own(5));
        }
    }
}

}  // namespace beyond
