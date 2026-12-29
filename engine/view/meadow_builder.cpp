#include "view/meadow_builder.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/forest_trees.h"
#include "view/matter.h"
#include "view/own_chance.h"
#include "view/pieces.h"
#include "view/plants.h"
#include "view/raked_leaves.h"
#include "view/season_meadow.h"
#include "view/wood_stock.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;
constexpr double kFar = 1000;    // from everything

double smooth(double from, double to, double x) {
    const double part = std::clamp((x - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

}  // namespace

// --- The ground ------------------------------------------------------------------------------------------------------

MeadowBuilder::MeadowBuilder(const CellGrid& grid, const Props& props, const std::vector<GrassEdge>& edges, const Flora::Wayside& wayside, std::vector<Rectangle> hung, std::vector<Door> doors, double further,
                             const GroundForm::Land* land, bool is_low)
    : grid_(grid), props_(props), edges_(edges), wayside_(wayside), hung_(std::move(hung)), doors_(std::move(doors)), land_(land && !land->empty() ? land : nullptr), is_low_(is_low), rows_(props.height + (land_ && further > 0 ? kEnds : 0)), patches_(18),
      planter_(props.y, props.height * kTile + further, props.snows, props.season) {
    planter_.set_hue(wayside.hue);
    if (land_) planter_.set_land(*land_, props.x);
}

size_t MeadowBuilder::index(int column, int row) const {
    // Beside the room its picture goes on in a mirror, as that of the scenery does.
    if (column < 0) column = -1 - column;
    if (column >= props_.width) column = 2 * props_.width - 1 - column;
    row = std::clamp(row, 0, props_.height - 1);
    return static_cast<size_t>(row * props_.width + std::clamp(column, 0, props_.width - 1));
}

MeadowBuilder::Ground MeadowBuilder::read_tile(int column, int row) const {
    const size_t at = grid_.at(column + kRim, row + kRim);
    const uint16_t cell = grid_.cells[at];
    const bool cover = cell & kCellCover;
    const PropCell& here = props_.cell(cover ? Props::kUpper : Props::kLower, column, row);
    const PropCell& over = props_.cell(Props::kOver, column, row);
    // A tree hides the ground, except between its roots and where its crown ends.
    bool roots = false, hidden = false;
    for (const PropCell* const one : {&here, &over}) {
        if (one->prop.shape == Prop::kFlat) continue;
        const Piece* const piece = one->prop.piece ? &kPieceTable[one->prop.piece - 1] : nullptr;
        if (!piece || !find_tree(piece->left, piece->top)) {
            hidden = true;
            continue;
        }
        const int down = one->prop.at / piece->width, across = one->prop.at % piece->width;
        if (down * 10 >= piece->height * 7 || down + 1 == piece->height) roots = true;
        else hidden = hidden || (down > 0 && across > 0 && across + 1 < piece->width);
    }
    Ground ground;
    ground.lower = !cover;
    ground.shut = roots || hidden || (cell & (cover ? kCellWall : kCellUnder));
    ground.grows = here.grows;
    const size_t storey = grid_.cells.size() * (cover ? CellGrid::kUpper : CellGrid::kLower);
    ground.free = !hidden && !(cell & (kCellWall | kCellWay | kCellWater)) && (cover || (cell & kCellBed));
    ground.matter = grid_.matters.empty() ? uint8_t{Matter::kNone} : grid_.matters[storey + at];
    // Nothing else grows below a bush. It would come out between the leaves.
    const bool is_below_bush = here.grows == kGrowsStump || here.grows == kGrowsPetalStump || here.grows == kGrowsPart;
    ground.grass = ground.free && ground.matter == Matter::kGrass && !is_below_bush;
    return ground;
}

void MeadowBuilder::read_ground() {
    for (int row = 0; row < props_.height; row++) {
        for (int column = 0; column < props_.width; column++) grounds_.push_back(read_tile(column, row));
    }
    has_lawn_ = std::any_of(grounds_.begin(), grounds_.end(), [](const Ground& ground) { return ground.grass; });
    for (const Ground& ground : grounds_) {
        to_shut_.push_back(ground.shut ? 0 : static_cast<float>(kFar));
        to_path_.push_back(ground.grass || ground.shut || ground.grows >= kGrowsEdge ? static_cast<float>(kFar) : 0);
    }
    measure(to_shut_);
    measure(to_path_);
}

// The way from tile to tile, there and back again over all of them.
void MeadowBuilder::measure(std::vector<float>& far) const {
    constexpr float kStraight = kTile, kAcross = kTile * 1.4142f;
    const auto pass = [&](int column, int row, int way) {
        float& here = far[index(column, row)];
        const auto from = [&](int across, int down, float length) {
            const int x = column + across * way, y = row + down * way;
            if (x >= 0 && y >= 0 && x < props_.width && y < props_.height) here = std::min(here, far[index(x, y)] + length);
        };
        from(-1, 0, kStraight);
        from(0, -1, kStraight);
        from(-1, -1, kAcross);
        from(1, -1, kAcross);
    };
    for (int at = 0; at < props_.width * props_.height; at++) pass(at % props_.width, at / props_.width, 1);
    for (int at = props_.width * props_.height; at-- > 0;) pass(at % props_.width, at / props_.width, -1);
}

double MeadowBuilder::between_tiles(const std::vector<float>& far, double x, double y) const {
    const double across = (x - props_.x) / kTile - 0.5, down = (y - props_.y) / kTile - 0.5;
    const int column = static_cast<int>(std::floor(across)), row = static_cast<int>(std::floor(down));
    const double right = across - column, below = down - row;
    const auto at = [&](int i, int j) { return static_cast<double>(far[index(column + i, row + j)]); };
    return (at(0, 0) * (1 - right) + at(1, 0) * right) * (1 - below) + (at(0, 1) * (1 - right) + at(1, 1) * right) * below;
}

bool MeadowBuilder::is_in_trunk(double x, double y, bool lower) const {
    return std::any_of(props_.trunks.begin(), props_.trunks.end(), [&](const Props::Trunk& trunk) {
        return trunk.lower == lower && std::hypot((x - trunk.x) / 1.35, y - trunk.y) < trunk.wide;
    });
}

// The roots of a tree end where the game stops whoever walks against it. So the grass before them is low, or he would seem to stop on a meadow.
double MeadowBuilder::highest_at(double x, double y, bool lower) const {
    constexpr double kAside = 2.5, kSouth = 1.6;    // half of the ellipse on which they end, for a trunk that is 1 wide
    constexpr double kLow = 1.5, kSteeply = 1.1;    // between them, and how it gets higher behind that line
    double high = kFar;
    for (const Props::Trunk& trunk : props_.trunks) {
        const double across = (x - trunk.x) / (trunk.wide * kAside), down = (y - trunk.y) / trunk.wide;
        if (trunk.lower != lower || down < 0 || std::fabs(across) >= 1) continue;
        high = std::min(high, kLow + kSteeply * trunk.wide * std::max(down - kSouth * std::sqrt(1 - across * across), 0.0));
    }
    return high;
}

// --- What grows ------------------------------------------------------------------------------------------------------

bool MeadowBuilder::step() {
    constexpr int kTreesAtOnce = 8;
    if (stage_ == 0 && find_next_roots()) return true;
    const int rows_at_once = land_ ? 2 : 16;  // in a forest there is much more on each
    const int stage = stage_++, parts = (rows_ + rows_at_once - 1) / rows_at_once, last = parts + (static_cast<int>(props_.trunks.size()) + kTreesAtOnce - 1) / kTreesAtOnce;
    if (stage == 0) {
        read_ground();
    } else if (stage <= parts) {
        for (int row = (stage - 1) * rows_at_once; row < std::min(stage * rows_at_once, rows_); row++) {
            for (int column = -kBeside; column < props_.width + kBeside; column++) grow_tile(column, row);
        }
    } else if (stage <= last) {
        const size_t first = static_cast<size_t>((stage - parts - 1) * kTreesAtOnce);
        for (size_t i = first; i < std::min(first + kTreesAtOnce, props_.trunks.size()); i++) {
            const Props::Trunk& trunk = props_.trunks[i];
            land_ && !trunk.lower ? grow_roots(trunk) : grow_trunk(trunk);
            if (trunk.of_forest && forest_kind_at(trunk.x, trunk.y) == ForestKind::kAncient) {
                planter_.go_to(trunk.lower ? Meadow::kOnLower : Meadow::kOnUpper, trunk.lower ? kLowerFloor : 0);
                planter_.add_fern(trunk.x - 13, trunk.y - 31, 10);
                planter_.add_fern(trunk.x + 9, trunk.y - 28, 12);
                planter_.add_fern(trunk.x - 16, trunk.y - 17, 8);
                planter_.add_fern(trunk.x + 14, trunk.y - 11, 7);
                planter_.add_fern(trunk.x - 3, trunk.y - 36, 11);
                planter_.add_fern(trunk.x + 2, trunk.y - 19, 9);
            }
        }
    } else if (stage == last + 1) {
        for (const GrassEdge& edge : edges_) grow_cliff(edge);
        for (const Props::Coping& coping : props_.copings) hang_ivy(coping);
    } else {
        return false;
    }
    return true;
}

// What grows in a forest asks where the roots of its trees lie. They need more than one step to grow themselves, and the first question about each of their
// variants takes longer than all others. False if everything is known about them.
bool MeadowBuilder::find_next_roots() {
    for (const Props::Trunk& trunk : props_.trunks) {
        const uint32_t variant = 1u << trunk.wood;
        if (!land_ || trunk.lower || (known_roots_ & variant)) continue;
        if (WoodStock::all().grow(trunk.wood, {})) return true;
        wood_over(trunk.wood, trunk.turned, 0, 0);
        known_roots_ |= variant;
        return true;
    }
    return false;
}

void MeadowBuilder::grow_tile(int column, int row) {
    if (row >= props_.height) return grow_wood(column, row);
    const Ground& here = ground(column, row);
    const GrowthLine* const line = line_of(here.grows);
    const double left = props_.x + column * kTile, top = props_.y + row * kTile;
    const bool beside = column < 0 || column >= props_.width;
    if ((here.grows == kGrowsStump || here.grows == kGrowsPetalStump) && !beside) {
        planter_.go_to(here.lower ? Meadow::kOnLower : Meadow::kOnUpper, here.lower ? kLowerFloor : 0);
        planter_.add_stump(left + kTile, top + kTile + 3, here.grows == kGrowsPetalStump, !is_low_);
    }
    if (!beside) grow_small(column, row);
    if (!has_lawn_) {
        if (!beside) drop_petals(column, row);
        grow_wayside(column, row);
        return;
    }
    if (land_ && !here.lower) return grow_wood(column, row);
    if (!here.grass && !line) return;
    planter_.go_to(here.lower ? Meadow::kOnLower : Meadow::kOnUpper, here.lower ? kLowerFloor : 0, to_path_[index(column, row)] < 1.5 * kTile);
    if (line && !beside) grow_edge(*line, left, top);

    constexpr int kAcross = 2, kDown = 3;
    for (int i = 0; i < kAcross * kDown; i++) {
        const Own place(left + i % kAcross * 4, top + i / kAcross * 2);
        const double x = left + (i % kAcross + 0.5 + (place(0) - 0.5) * 0.9) * kTile / kAcross;
        const double y = top + (i / kAcross + 0.25 + 0.5 * (i % kAcross) + (place(1) - 0.5) * 1.1) * kTile / kDown;
        if (line && !line->has_grass(x - left, y - top, 0.8)) continue;
        if (is_in_trunk(x, y, here.lower)) continue;
        // Grass is thick below the trees and along walls. The open field stays calm: short turf, on which a few tufts stand together here and
        // there, and in some places clover.
        const double wild = 1 - smooth(3, 15, between_tiles(to_shut_, x, y));
        const double patch = patches_.at(std::fmod(std::fabs(x), 256), std::fmod(std::fabs(y), 256));
        if (place(9) < 0.92 * wild) {
            constexpr double kLeast = 2.2;
            const double highest = highest_at(x, y, here.lower), high = std::min(2.8 + 1.0 * place(2) + wild * wild * place.between(3, 1.6, 4.4), highest);
            if (high < kLeast) continue;
            planter_.add_blades(x, y, high, 1 - 0.36 * wild);
            // Single blades stand higher.
            if (place(6) < 0.40 * wild && high < highest) planter_.add_blade(x + (place(7) - 0.5) * 4, y + 0.6, high * place.between(8, 1.2, 1.7) + 0.6, (place(10) - 0.5) * 6, 0.8);
        } else if (patch > 0.77) {
            if (place(4) < 0.42) planter_.add_clover(x + (place(5) - 0.5) * 4, y + 0.8);
        } else if (place(4) < 0.10 * smooth(0.50, 0.66, patch)) {
            planter_.add_tuft(x, y, place.between(5, 2.0, 3.6), 4 + static_cast<int>(3 * place(7)), place.between(8, 3.6, 7.0));
        }
    }

    // What the game itself has painted there
    const Own own(left, top);
    const double middle = beside ? kTile - 4.5 : 4.5;
    if (here.grows == kGrowsLeft || here.grows == kGrowsRight) planter_.add_tuft(left + (here.grows == kGrowsLeft ? 4.5 : 3.5), top + 6.5, 4.2, 7, 8.6);
    if (here.grows != kGrowsFlower) return;
    const double kind = own(20);
    planter_.add_tuft(left + middle - 0.5, top + 7, 3.4, 5, 5);
    planter_.add_flower(left + middle, top + 7.6, 8.6, kind);
    if (own(21) > 0.4 && !beside) planter_.add_flower(left + 9.5, top + 5 + 5 * own(22), 6, kind);
}

// The mushrooms of the mines, where and as large as the game has them
void MeadowBuilder::grow_small(int column, int row) {
    for (const Props::Plane plane : {Props::kLower, Props::kUpper}) {
        const Prop& prop = props_.cell(plane, column, row).prop;
        if (prop.shape != Prop::kSmall) continue;
        const bool lower = plane == Props::kLower, wet = grid_.cells[grid_.at(column + kRim, row + kRim)] & kCellWater;
        planter_.go_to(lower ? Meadow::kOnLower : Meadow::kOnUpper, lower ? kLowerFloor : 0);
        for (const Small& small : kSmallTable) {
            if (!small.is_mushroom() || small.column != Small::kLeft + prop.across || small.row != Small::kTop + prop.gap % Small::kHeight) continue;
            const double half = (small.right - small.left) / 2.0, middle = (small.left + small.right) / 2.0;
            const double x = props_.x + column * kTile + (prop.gap >= Small::kHeight ? kTile - middle : middle), y = props_.y + row * kTile + small.bottom;
            const int cap = (small.row < Small::kTop + 2 ? int{MeadowCard::kRosy} : int{MeadowCard::kYellow}) + (small.column < Small::kMushrooms + 4 ? 0 : 1);
            planter_.add_mushroom(x, y, half * 1.05, (small.bottom - small.top) * 1.05, static_cast<MeadowCard::Cap>(cap), wet ? 0.45 : 1);
        }
    }
}

// Blades hang over the edges of a path.
void MeadowBuilder::grow_edge(const GrowthLine& line, double left, double top) {
    for (int part = 0; part + 1 < line.count; part++) {
        const double from_x = line.points[part].x / 2.0, from_y = line.points[part].y / 2.0;
        const double way_x = line.points[part + 1].x / 2.0 - from_x, way_y = line.points[part + 1].y / 2.0 - from_y;
        const int count = static_cast<int>(std::hypot(way_x, way_y) / 1.25 + 0.5);
        for (int i = 0; i < count; i++) {
            const Own own(left + i, top + part * 2);
            const double along = (i + own(30)) / count;
            planter_.add_blade(left + from_x + way_x * along, top + from_y + way_y * along + (own(31) - 0.5) * 2.4, own.between(32, 3, 7.5), (own(33) - 0.5) * 4.5,
                               own.between(34, 0.65, 0.95));
        }
    }
}

// Ferns beside the roots, a few mushrooms before them, and around them leaves that have fallen.
void MeadowBuilder::grow_trunk(const Props::Trunk& trunk) {
    const Own own(trunk.x, trunk.y);
    planter_.go_to(trunk.lower ? Meadow::kOnLower : Meadow::kOnUpper, trunk.lower ? kLowerFloor : 0);
    const auto is_free = [&](double x, double y) {
        const int column = static_cast<int>(std::floor((x - props_.x) / kTile)), row = static_cast<int>(std::floor((y - props_.y) / kTile));
        const bool inside = column >= -kBeside && column < props_.width + kBeside && row >= 0 && row < props_.height;
        return inside && ground(column, row).free && ground(column, row).lower == trunk.lower && !is_in_trunk(x, y, trunk.lower);
    };
    for (int side = -1; side <= 1; side += 2) {
        const int which = 40 + side * 5;
        const double x = trunk.x + side * trunk.wide * own.between(which, 1.7, 2.3), y = trunk.y + trunk.wide * own.between(which + 1, 0.0, 0.9);
        if (own(which + 2) < 0.7 && is_free(x, y)) planter_.add_fern(x, y, own.between(which + 3, 7, 10));
    }
    for (int i = 0; i < 3 && own(50) < 0.35; i++) {
        const double x = trunk.x + (own(51) - 0.5) * trunk.wide * 2.6 + (i - 1) * 3.1, y = trunk.y + trunk.wide * 1.45 + (own(52 + i) - 0.5) * 2;
        if ((i == 0 || own(56 + i) < 0.7) && is_free(x, y)) planter_.add_mushroom(x, y);
    }
    for (int i = 0; i < 7; i++) {
        const double turn = own(80 + i) * 2 * kPi, far = own.between(90 + i, 1.6, 3.6) * trunk.wide;
        const double x = trunk.x + std::cos(turn) * far, y = trunk.y + std::sin(turn) * far * 0.8;
        if (is_free(x, y)) planter_.add_fallen(x, y);
    }
}

void MeadowBuilder::grow_cliff(const GrassEdge& edge) {
    planter_.go_to(Meadow::kOnWalls, edge.z);
    const double way_x = edge.x1 - edge.x0, way_y = edge.y1 - edge.y0, length = std::fabs(way_x) + std::fabs(way_y);
    const Own place(edge.x0 + edge.x1, edge.y0 + edge.y1);
    // Over the village the turf is short and dark, and only here and there some of it stands higher.
    const double light = wayside_.still ? 0.42 : 1;
    if (length < 1 && RakedLeaves::lie_at(props_, edge.x0, edge.y0)) return;
    if (length < 1 && wayside_.still) {
        if (place(0) < 0.20) planter_.add_blades(edge.x0 + (place(1) - 0.5) * 7, edge.y0 + (place(2) - 0.5) * 7, place.between(12, 2.0, 3.4), light);
        grow_on_turf(props_.season, planter_, edge.x0, edge.y0);
        return;
    }
    if (length < 1) {
        constexpr int kCards = 4;
        for (int i = 0; i < kCards; i++) {
            planter_.add_blades(edge.x0 + (i % 2 - 0.5 + (place(i) - 0.5) * 0.9) * 4, edge.y0 + (i / 2 - 0.5 + (place(i + 4) - 0.5) * 0.9) * 4, place.between(i + 12, 3.2, 5.2));
        }
        if (place(30) < 0.030) planter_.add_tuft(edge.x0, edge.y0, 4.2, 7, 9);
        if (place(30) < 0.030 || place(30) > 0.043) return;
        // Flowers of one kind stand together, and no two are as large.
        const int count = 2 + static_cast<int>(place(32) * 3);
        for (int i = 0; i < count; i++) {
            const double turn = 2.4 * i + 6 * place(33), far = 1.4 + 1.5 * i;
            planter_.add_flower(edge.x0 + std::cos(turn) * far, edge.y0 + std::sin(turn) * far * 0.7, place.between(34 + i, 3.4, 6.4), place(31), place.between(40 + i, 1.4, 2.2));
        }
        return;
    }
    // It hangs over here and there, and in other places the turf just ends. In the north nobody sees more than that end, so there blades hide it.
    // Between boulders there is not much room for it.
    const int count = static_cast<int>(length / (edge.rocky ? 3.6 : edge.north ? 0.8 : 1.15));
    for (int i = 0; i < count; i++) {
        const double along = (i + place(40 + i)) / count, x = edge.x0 + way_x * along, y = edge.y0 + way_y * along;
        const double thick = smooth(0.34, 0.66, patches_.at(std::fmod(std::fabs(x) * 1.7, 256), std::fmod(std::fabs(y) * 1.7, 256)));
        if (place(140 + i) > (edge.north ? 0.7 : 0.35) + 0.65 * thick) continue;
        const double high = place.between(80 + i, 2.2, 5.0) * (0.75 + 0.5 * thick), aside = edge.north ? 0.2 + 2 * place(60 + i) : (place(60 + i) - 0.35) * 1.8;
        planter_.add_blade(x - edge.out * 1.2 * place(160 + i), y + aside, high, edge.out * place.between(180 + i, 0.4, 3.2) + (place(100 + i) - 0.5) * 3.4, place.between(120 + i, 0.7, 1.0), Planter::kGreen, light);
    }
    if (edge.out != 0 || edge.north) return;
    // From the south one would see the turf end in a line. What grows out of the rock right below breaks it, here more and there less.
    for (int i = 0; i < count; i++) {
        const double x = edge.x0 + way_x * (i + place(200 + i)) / count;
        const double thick = smooth(0.30, 0.62, patches_.at(std::fmod(std::fabs(x) * 1.3 + 40, 256), std::fmod(std::fabs(edge.y0) * 1.7, 256)));
        if (place(220 + i) > 0.25 + 0.70 * thick) continue;
        const double below = place.between(240 + i, 0.5, 1.4 + 2.2 * thick);
        planter_.go_to(Meadow::kOnWalls, edge.z - below);
        planter_.add_blade(x, edge.y0 + 0.4 + 0.24 * below, below + place.between(260 + i, 1.0, 2.6), (place(280 + i) - 0.5) * 4, place.between(300 + i, 0.7, 1.0), Planter::kGreen, light);
    }
}

}  // namespace beyond
