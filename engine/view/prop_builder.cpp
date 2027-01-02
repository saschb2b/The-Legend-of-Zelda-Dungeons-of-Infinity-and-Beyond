#include "view/prop_builder.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <tuple>
#include <utility>

#include "view/all_around.h"
#include "view/bridges.h"
#include "view/cells.h"
#include "view/cactus.h"
#include "view/chance.h"
#include "view/coal_pits.h"
#include "view/counters.h"
#include "view/fallen_bough.h"
#include "view/forest_trees.h"
#include "view/furniture.h"
#include "view/hen.h"
#include "view/houses.h"
#include "view/jails.h"
#include "view/kerb_boards.h"
#include "view/lanterns.h"
#include "view/meals.h"
#include "view/models.h"
#include "view/palisades.h"
#include "view/pieces.h"
#include "view/pumpkins.h"
#include "view/raked_leaves.h"
#include "view/rampart.h"
#include "view/season_leaves.h"
#include "view/snowman.h"
#include "view/stature.h"
#include "view/tracks.h"
#include "view/valley.h"
#include "view/village_models.h"
#include "view/weathercock.h"
#include "view/wall_niches.h"
#include "view/wholes.h"
#include "view/wood_stock.h"
#include "view/young_wood.h"

namespace beyond {

namespace {
constexpr int kEdge = 3;      // tiles that are shown once more, mirrored, past both sides of the room
constexpr int kTallest = 16;  // tiles
static_assert(Meadow::kRow == Props::kRow);
constexpr int kAtOnce = 16;   // rows of tiles in one step: some rooms are full of things
constexpr int kLater = static_cast<int>(Meadow::kInFront / Meadow::kRow);  // so many rows after other scenery comes what grows

// The piece that the uppermost tile of a cell begins, counted from 1, if that has a body of its own. 0: none
int find_piece_before(int tile) {
    for (int number = 1; tile && number <= kPieceCount; number++) {
        const Piece& piece = kPieceTable[number - 1];
        if (piece.tile(0) == tile && find_village_body(piece.left, piece.top)) return number;
    }
    return 0;
}

template <void (*kBuild)(PropBuilder&, Props&, bool)>
bool build_at_once(PropBuilder& builder, Props& props, int, bool fine) { return kBuild(builder, props, fine), false; }

constexpr double kLargeSnow = 4;  // pixels, as large as a face of it is in the lighter qualities

// Whether coarse snow would find no place on it, as on the end of a stake
bool is_thin(const std::vector<Corner>& corners) {
    constexpr float kThin = 8;
    const auto [left, right] = std::minmax_element(corners.begin(), corners.end(), [](const Corner& one, const Corner& other) { return one.x < other.x; });
    const auto [back, front] = std::minmax_element(corners.begin(), corners.end(), [](const Corner& one, const Corner& other) { return one.y < other.y; });
    return std::min(right->x - left->x, front->y - back->y) < kThin;
}

}  // namespace

bool PropBuilder::step() {
    // Each of them looks for its own kind of scenery in the whole room. Of some there is so much that they build one part after the other, until none is left.
    constexpr bool (*kBuilders[])(PropBuilder&, Props&, int, bool) = {build_house, build_at_once<build_huts>, build_at_once<build_palisades>, build_bridges, build_at_once<build_tracks>,
                                                                             build_at_once<build_coal_pits>, build_kerb_boards};
    constexpr bool (PropBuilder::*kParts[])(int) = {&PropBuilder::at_once<&PropBuilder::find_trees>, &PropBuilder::add_pieces, &PropBuilder::at_once<&PropBuilder::add_jails>,
        &PropBuilder::at_once<&PropBuilder::add_upons>, &PropBuilder::at_once<&PropBuilder::add_counters>, &PropBuilder::at_once<&PropBuilder::add_rampart>, &PropBuilder::at_once<&PropBuilder::add_season>,
        &PropBuilder::at_once<&PropBuilder::add_young_wood>};
    constexpr int kFirst = static_cast<int>(std::size(kBuilders)), kAll = kFirst + static_cast<int>(std::size(kParts));
    if (next_tree_ < standing_.size()) {
        if (!grow_wood()) add_next_tree();
        return true;
    }
    const int stage = stage_, part = part_++;
    bool goes_on = false;
    if (stage < kFirst) goes_on = kBuilders[stage](*this, props_, part, fine_);
    else if (stage < kAll) goes_on = (this->*kParts[stage - kFirst])(part);
    else if (stage < kAll + Props::kPlanes) goes_on = add_plane(stage - kAll, part);
    if (!goes_on) stage_++, part_ = 0;
    return stage < kAll + Props::kPlanes;
}

// After all pieces: those that stand before a counter look for its tiles.
void PropBuilder::add_counters() { build_counters(*this, props_, fine_); }

// The room of the square has them.
void PropBuilder::add_season() {
    build_snowman(*this, props_, fine_);
    build_raked_leaves(*this, props_, fine_);
    hang_lanterns(*this, props_, fine_);
}

void PropBuilder::add_young_wood() {
    for (const Props::Trunk& trunk : props_.trunks) {
        if (trunk.of_forest && forest_kind_at(trunk.x, trunk.y) == ForestKind::kAncient) add_fallen_bough(*this, trunk, leaves_);
    }
    build_young_wood(*this, props_, fine_);
}

void PropBuilder::add_rampart() {
    if (Rampart::is_there(props_)) Rampart(*this, props_, fine_).build();
}

bool PropBuilder::add_plane(int plane, int part) {
    if (AllAround::is_on() && hedges_.empty()) find_hedges();
    const int till = std::min((part + 1) * kAtOnce, props_.height);
    for (int row = part * kAtOnce; row < till; row++) {
        for (int column = 0; column < props_.width; column++) {
            const PropCell& cell = props_.cell(plane, column, row);
            if (cell.prop.shape == Prop::kFlat || cell.whole || cell.inside) continue;
            // Of a house only the leaves on its roof grow tile by tile.
            if (cell.house && !is_leafy(plane, column, row)) continue;
            add_tile(plane, column, row);
            if (!is_at_edge(column, 1)) continue;
            copies_ = true;
            add_tile(plane, column, row);
            copies_ = false;
        }
    }
    return till < props_.height;
}

// The tilted camera sees a little past both sides of the room. What stands there is shown a second time behind them, unless another room is.
bool PropBuilder::is_at_edge(int column, int columns) {
    const bool right = column >= kEdge;
    if (right && column + columns <= props_.width - kEdge) return false;
    mirror_ = right ? props_.x + props_.width * kTile : props_.x;
    return !props_.adjoins[right];
}

int PropBuilder::row_of(double y) const { return static_cast<int>(std::ceil((y - props_.y) / kTile)); }

void PropBuilder::add(const Order& order, const Corner (&corners)[4]) { keep(order, corners, 4); }

void PropBuilder::add_body(const Order& order, const std::vector<Corner>& corners, SnowCap cap) {
    if (corners.empty()) return;
    if (!props_.snows || order.turn == kRoofTurn) return keep(order, corners.data(), corners.size());
    std::vector<Corner> snowy = corners;
    if (!fine_ && cap.joins == 1) cap.cell *= is_thin(corners) ? 1 : 2, cap.joins = kLargeSnow / cap.cell;
    cover_with_snow(snowy, cap);
    keep(order, snowy.data(), snowy.size());
}

void PropBuilder::keep(const Order& order, const Corner* corners, size_t count) {
    const size_t first = corners_.size();
    faces_.push_back({order, static_cast<uint32_t>(first), static_cast<uint32_t>(count), own_});
    if (order.foot < 0) faces_.back().order.foot = order.row;
    corners_.append(corners, count);
    for (size_t at = first; at + 4 <= corners_.size(); at += 4) {
        for (size_t i = 0; copies_ && i < 4; i++) {
            Corner& c = corners_[at + i];
            const uint32_t across = c.colour & 0xff;
            c.x = static_cast<float>(mirror_ * 2) - c.x;
            if (order.group < Props::kFeetLower) c.colour = (c.colour & ~0xffu) | (across ? 256 - across : 255);
        }
        // Now they go around it. Slopes meet along the diagonal that joins the higher corners, and a quad's triangles meet between its first
        // and third corner.
        const bool falling = corners_[at].z + corners_[at + 3].z > corners_[at + 1].z + corners_[at + 2].z;
        if (falling) std::swap(corners_[at + 2], corners_[at + 3]);
        else std::swap(corners_[at], corners_[at + 1]);
    }
}

void PropBuilder::add_plant(Order order, const std::vector<Corner>& corners, Props::Kind kind) {
    if (corners.empty()) return;
    order.kind = kind;
    if (order.foot < 0) order.foot = order.row;
    faces_.push_back({order, static_cast<uint32_t>(corners_.size()), static_cast<uint32_t>(corners.size()), own_});
    corners_.append(corners.data(), corners.size());
}

void PropBuilder::add_whole(const Order& order, const std::vector<Corner>& leaves, const std::vector<Corner>& wood) {
    own_ = kTrees + planted_++;
    add_plant(order, leaves);
    add_plant(order, wood, Props::kWood);
    own_ = -1;
}

void PropBuilder::add_foot(int row, double x, double y, double z, double wide, double deep, int dark, bool round) {
    Corner corners[4];
    for (int i = 0; i < 4; i++) {
        const float across = i % 2 ? 1 : -1, down = i / 2 ? 1 : -1;
        corners[i] = {static_cast<float>(x + across * wide), static_cast<float>(y + down * deep), static_cast<float>(z),
                      static_cast<uint32_t>(dark) | (round ? 0xff0000u : 0u), across, down};
    }
    add({z < 0 ? Props::kFeetLower : Props::kFeetUpper, row, kSideTurn, 0, 0}, corners);
}

void PropBuilder::add_tile(int plane, int column, int row) {
    if (props_.cell(plane, column, row).rampart) return;
    Tile tile{plane, column, row, props_.foot_of(plane, column, row), Props::kOnUpper, 0,
              plane == Props::kOver && !props_.cell(plane, column, row).rampart};
    const Prop& here = prop(plane, column, row);
    if (here.shape == Prop::kStairs) {
        // They are built at once from the upper tile of the left column of steps.
        constexpr int kStepsNorth = 4, kStepsSouth = 6;
        if (here.gap == 0 && (here.across == kStepsNorth || here.across == kStepsSouth)) add_stairs(tile);
        return;
    }
    if (props_.is_on_lower(plane, column, tile.foot)) {
        tile.group = props_.cell(plane, column, row).cover ? Props::kReachingUp : Props::kOnLower;
        tile.base = kLowerFloor;
    }
    switch (here.shape) {
        case Prop::kStand:
        case Prop::kBars: add_stand(tile); break;
        case Prop::kFront: add_front(tile); break;
        case Prop::kSmall: add_small(tile); break;
        case Prop::kLow: add_low(tile); break;
        case Prop::kSlope: add_slope(tile); break;
        case Prop::kLog: add_log(tile); break;
        case Prop::kStep: add_steps(tile); break;
        default: is_leafy(plane, column, row) ? add_hedge(tile) : add_top(tile); break;
    }
}

// --- Whole pieces ----------------------------------------------------------------------------------------------------

// Whether a tile of a piece is there. One with a body of its own may stand before a counter: then it is the uppermost tile.
bool PropBuilder::has_part(int plane, int column, int row, int number, int at, bool mirrored) const {
    const Piece& piece = kPieceTable[number - 1];
    const PropCell& cell = props_.cell(plane, column + at % piece.width, row + at / piece.width);
    const Prop& here = cell.prop;
    if (here.shape == Prop::kStand && here.piece == number && here.at == at && here.mirrored == mirrored) return true;
    return !mirrored && cell.decor && cell.decor == piece.tile(at) && find_village_body(piece.left, piece.top);
}

// Posts can stand so close behind each other that the upper tile of one lies where the lower one of another would be.
bool PropBuilder::is_behind_post(int plane, int column, int row, const Piece& piece) const {
    const Prop& below = prop(plane, column, row + 1);
    if (piece.width != 1 || piece.height != 2 || !below.piece || below.at) return false;
    const Piece& other = kPieceTable[below.piece - 1];
    return other.width == 1 && other.height == 2 && find_village_body(other.left, other.top);
}

// Whether every tile of a piece lies on this plane or over it. Of what has a body of its own most are enough: the level has a wrong tile here
// and there. But one of them has to be on the plane, unless all lie over it.
bool PropBuilder::find_whole(int plane, int column, int row, int number) const {
    const Piece& piece = kPieceTable[number - 1];
    const int all = piece.width * piece.height;
    const bool mirrored = is_mirrored(plane, column, row, number);
    int found = 0, own = 0;
    for (int at = 0; at < all; at++) {
        const bool here = has_part(plane, column, row, number, at, mirrored);
        own += here;
        found += here || has_part(Props::kOver, column, row, number, at, mirrored);
    }
    if (!find_village_body(piece.left, piece.top)) return found == all;
    return (found * 4 >= all * 3 && (own || found == all)) || (own && is_behind_post(plane, column, row, piece));
}

// Whether the room has the one that begins there, on this plane or over it, the other way round
bool PropBuilder::is_mirrored(int plane, int column, int row, int number) const {
    const Prop &here = prop(plane, column, row), &over = prop(Props::kOver, column, row);
    return here.piece == number ? here.mirrored : over.piece == number && over.mirrored;
}

void PropBuilder::turn(double x, std::vector<Corner>& corners) {
    const auto around = [&](float at, double middle) { return static_cast<float>(2 * middle - static_cast<double>(at)); };
    for (Corner& corner : corners) {
        // Its picture is turned around, too. A colour of this view is none.
        if (corner.u < Props::kOnCanvas) {
            const float pixel = WoodGrain::without(corner).u, there = around(pixel, x + (corner.u >= Props::kOverhead ? static_cast<double>(Props::kOverhead) : 0));
            if (WoodGrain::is_told(corner)) WoodGrain::move(corner, there - pixel, 0);
            else corner.u = there;
        }
        corner.x = around(corner.x, x);
        const uint32_t across = corner.colour & 0xff;
        corner.colour = (corner.colour & ~0xffu) | (across ? 256 - across : 255);
    }
}

// A hall has four of the same pillars, so they are built once.
void PropBuilder::place_model(Model model, const Vector& at, double u, double v, std::vector<Corner>& to) {
    auto built = std::find_if(models_.begin(), models_.end(), [&](const Built& one) { return one.model == model; });
    if (built == models_.end()) {
        built = models_.insert(built, {model, {}});
        ModelSpace space = space_on_floor(0, 0, 0, 0, 0);
        space.aside = 0.45;  // One sees their form in a dark corner, too.
        Modeller maker(space, fine_, built->corners);
        model(maker);
    }
    to.reserve(to.size() + built->corners.size());
    for (Corner corner : built->corners) {
        corner.x += static_cast<float>(at.x);
        corner.y += static_cast<float>(at.y);
        corner.z += static_cast<float>(at.z);
        if (corner.u < Props::kOnCanvas) WoodGrain::move(corner, u, v);
        to.push_back(corner);
    }
}

void PropBuilder::add_faces(const SolidFaces& faces, const Order& order, bool is_clean) {
    for (const SolidFaces::Foot& foot : faces.feet) add_foot(order.row, foot.x, foot.y, foot.z, foot.wide, foot.deep, 200, foot.round);
    if (is_clean) keep(order, faces.corners.data(), faces.corners.size());
    else add_body(order, faces.corners);
}

bool PropBuilder::add_pieces(int part) {
    const int all = Props::kOver * props_.height, till = std::min((part + 1) * kAtOnce, all);
    for (int at = part * kAtOnce; at < till; at++) {
        const int plane = at / props_.height, row = at % props_.height;
        for (int column = 0; column < props_.width; column++) {
            for (const int on : {static_cast<int>(Props::kOver), plane}) {
                const PropCell& cell = props_.cell(on, column, row);
                if (cell.whole) continue;
                const int number = cell.prop.piece ? (cell.prop.at ? 0 : cell.prop.piece) : cell.taken ? 0 : find_piece_before(cell.decor);
                if (number && find_whole(plane, column, row, number)) add_piece(plane, column, row, number);
            }
        }
    }
    return till < all;
}

// Whether a tile belongs to something with a body of its own of which too little is there to build it: the level has half a kerb here and there.
bool PropBuilder::is_torn(int plane, int column, int row) const {
    const Prop& here = prop(plane, column, row);
    const Piece& piece = kPieceTable[here.piece - 1];
    if (!find_village_body(piece.left, piece.top)) return false;
    for (int below = 0; below < Props::kOver; below++) {
        if (find_whole(below, column - here.at % piece.width, row - here.at / piece.width, here.piece)) return false;
    }
    return true;
}

// All of its tiles, and those of its mirrored half beside it. What one with a body of its own stands on or before is hidden, too.
void PropBuilder::mark_piece(int plane, int column, int row, int number) {
    const Piece& piece = kPieceTable[number - 1];
    const bool has_body = find_village_body(piece.left, piece.top) != nullptr, mirrored = is_mirrored(plane, column, row, number);
    for (int half = 0; half <= int{piece.doubled}; half++) {
        for (int at = 0; at < piece.width * piece.height; at++) {
            const int from = at % piece.width, across = column + half * piece.width + from, down = row + at / piece.width;
            if (across >= props_.width || down >= props_.height) continue;
            const int tile = piece.tile(mirrored != (half > 0) ? at - from + piece.width - 1 - from : at);
            for (const int on : {plane, static_cast<int>(Props::kOver)}) {
                PropCell& cell = props_.cells[static_cast<size_t>((on * props_.height + down) * props_.width + across)];
                if (has_body && cell.decor && cell.decor == tile) cell.taken = cell.over;
                if (cell.prop.shape != Prop::kStand || !cell.prop.piece) continue;
                const bool is_own = cell.prop.piece == number && cell.prop.at == at;
                if (!is_own && !(has_body && is_torn(on, across, down))) continue;
                cell.whole = true;
                if (!has_body) break;
            }
        }
    }
}

// A body without a foot. One that is shown once more past the edge lies outside of the room.
void PropBuilder::add_beam(const std::vector<Corner>& corners) {
    if (corners.empty() || copies_) return;
    Props::Beam beam{corners[0].x, corners[0].y, corners[0].x, corners[0].y, corners[0].z};
    for (const Corner& corner : corners) {
        beam.left = std::min(beam.left, corner.x), beam.right = std::max(beam.right, corner.x);
        beam.back = std::min(beam.back, corner.y), beam.front = std::max(beam.front, corner.y);
        beam.low = std::min(beam.low, corner.z);
    }
    props_.beams.push_back(beam);
}

// Number a straight fence by its first tile. Where two runs meet the post belongs to neither, so either can go
// without leaving the end of the other in the air. A single rectangle around both would include the whole yard.
PropBuilder::Fence PropBuilder::fence_at(int plane, int column, int row) const {
    const auto at = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= props_.width || y >= props_.height) return 0;
        for (const int on : {plane, static_cast<int>(Props::kOver)}) {
            const PropCell& cell = props_.cell(on, x, y);
            const int number = cell.prop.piece ? (cell.prop.at ? 0 : cell.prop.piece) : find_piece_before(cell.decor);
            if (!number) continue;
            const Piece& piece = kPieceTable[number - 1];
            if (piece.top == 84 && piece.left >= 26 && piece.left <= 29) return static_cast<int>(piece.left);
        }
        return 0;
    };
    const auto rail = [](int tile) { return tile == 27 || tile == 28; };
    const bool across = rail(at(column - 1, row)) || rail(at(column + 1, row));
    const auto before = [&](int y) { return at(column, y - 1) == 29 ? 1 : at(column, y - 2) == 29 ? 2 : 0; };
    const bool down = at(column, row) == 29 || before(row);
    if (down) {
        while (const int step = before(row)) row -= step;
    } else {
        while (at(column - 1, row)) column--;
    }
    return {kFences + 2 * (row * props_.width + column) + int{down}, across && down};
}

void PropBuilder::add_village_body(const VillageBody& body, const Piece& piece, Order order, double x, double y, double z, bool mirrored, Fence fence) {
    const double top = y - (piece.height + piece.under) * kTile, wide = piece.width * kTile;
    const auto place = [&](double across) { return x + (mirrored ? wide - across : across); };
    const auto build = [&](VillageModel model, double over = 0) {
        std::vector<Corner> corners;
        Modeller to(space_on_floor(x, top, z + over, 0, 0), fine_, corners);
        model(to, static_cast<int>(chance(static_cast<int>(x), static_cast<int>(y), 151) * 4096));
        if (model == body.carved) add_candle_light(corners, z);
        if (mirrored) turn(x + wide / 2, corners);
        return corners;
    };
    constexpr double kOnSand = 0.4;  // For an eye behind the player the ground has a body (ground_bodies.h), and what lies loose there lies on that.
    if (body.around) add_body({order.group, row_of(top)}, build(body.around, AllAround::is_on() ? kOnSand : 0));
    order.row -= body.early;
    const VillageModel winter = body.snowed ? body.snowed : body.frozen;
    VillageModel model = props_.snows && winter ? winter : props_.pumpkins && body.carved ? body.carved : body.model;
    if (fence.corner && piece.left == 29) {
        own_ = fence.run;
        add_body(order, build(add_south_rail));
        model = find_wooden_body(26, 84)->model;
    }
    const std::vector<Corner> corners = build(model);
    if (niches_ && !copies_) niches_->add(corners);
    SnowCap cap;
    if (body.snowed) cap.level = 2;  // Nothing is as level as that.
    // A cut end is only six pixels across. Four-pixel faces would leave a notch through its snow.
    if (!fine_ && body.row == 84 && (body.column == 26 || body.column == 29)) cap.joins = 1.5;
    if (body.seat) cap.much = [&](const Vector& at) { return std::clamp((std::fabs(at.x - place(body.x)) + 0.9 * std::sin(at.y * 1.1 + at.x * 0.3) - 6.8) / 1.6, 0.0, 1.0); };
    own_ = fence.corner ? kFixedPost : fence.run;
    if (piece.left == 30 && (piece.top == 86 || piece.top == 89)) own_ = kSquareGate;
    add_body(order, corners, cap);
    if (body.wide > 0) note_neighbour(x, x + wide, top + body.y - body.deep, top + body.y + body.deep);
    own_ = -1;
    if (body.wide > 0) add_foot(order.row, place(body.x), top + body.y, z, body.wide, body.deep, 200, body.round);
    else add_beam(corners);
    if (Weathercock::is_drawn_at(piece.left, piece.top) && z < 0 && !mirrored && !copies_) props_.pole = {x + Weathercock::kPole.x, top + Weathercock::kPole.y, true};
    const Hearth* const hearth = copies_ ? nullptr : find_hearth(piece.left, piece.top);
    if (hearth) props_.fires.push_back({place(hearth->x), top + hearth->y, z + hearth->z, order.y, z < 0, hearth->kind});
}

void PropBuilder::add_piece(int plane, int column, int row, int number) {
    const Piece& piece = kPieceTable[number - 1];
    const int foot = row + piece.height + piece.under, middle = column + piece.width / 2;
    const bool low = props_.is_on_lower(plane, middle, foot);
    if (low != (plane == Props::kLower)) return;
    mark_piece(plane, column, row, number);
    const bool cover = props_.cell(plane, middle, std::min(foot, props_.height) - 1).cover;
    const double x = props_.x + column * kTile, y = props_.y + foot * kTile, z = low ? kLowerFloor : 0;
    // What lies on others comes after them.
    Order order{!low ? Props::kOnUpper : cover ? Props::kReachingUp : Props::kOnLower, foot, kBodyTurn, y, piece.under ? 1.0 : 0.0};
    order.stays = piece.top == 0 && piece.left == 36;  // the rod charger
    const bool at_edge = is_at_edge(column, piece.width), mirrored = is_mirrored(plane, column, row, number);
    if (const VillageBody* body = find_village_body(piece.left, piece.top)) {
        // A keg beside the crate and mugs. The same piece elsewhere is a closed barrel.
        const auto beside = [&](int offset, int left, int top) {
            const int near = prop(plane, column + piece.width + offset, foot - 1).piece;
            return near && kPieceTable[near - 1].left == left && kPieceTable[near - 1].top == top;
        };
        VillageBody own;
        const bool keg = piece.left == 76 && piece.top == 90 && beside(0, 48, 91) && beside(2, 62, 80);
        const Meal* const meal = find_meal(props_.home, piece.left, piece.top);
        if (keg || (meal && meal->model)) {
            own = *body;
            own.model = keg ? add_tapped_keg : meal->model;
            body = &own;
        }
        if (meal && meal->much > 0) {
            const double wide = piece.width * kTile, top = y - (piece.height + piece.under) * kTile;
            props_.hot.push_back({x + (mirrored ? wide - meal->hot.x : meal->hot.x), top + meal->hot.y, z + meal->hot.z, meal->much, meal->high, order.y, low});
        }
        // The smith's board hangs in front of the projecting teeth of the mine wall.
        const double front = AllAround::is_on() && piece.left == 80 && piece.top == 90 ? y + 4.4 : y;
        const bool fence = AllAround::is_on() && piece.top == 84 && piece.left >= 26 && piece.left <= 29;
        order.is_barrier = fence;
        add_village_body(*body, piece, order, x, front, z, mirrored, fence ? fence_at(plane, column, row) : Fence{});
        if (!at_edge) return;
        copies_ = true;
        add_village_body(*body, piece, order, x, front, z, mirrored, {});
        copies_ = false;
        return;
    }
    SolidFaces faces;
    SolidPlace place{x, y, z, x, props_.y + row * kTile, piece.height * kTile, 0};
    if (const Model model = find_piece_model(piece.left, piece.top)) {
        const double wide = piece.width * kTile, deep = piece.height * kTile, stands = piece.below ? wide : deep;
        place_model(model, {x, y - deep, z}, place.u, place.v, faces.corners);
        faces.feet.push_back({x + wide / 2, y - stands / 2 + 2, z, wide / 2 + 3, stands / 2 + 1, false});
        if (const double from = slender_from(piece.left, piece.top); from > 0) props_.bars.push_back({static_cast<float>(x), static_cast<float>(y - deep), static_cast<float>(x + wide), static_cast<float>(y), static_cast<float>(z + from), true});
    } else if (piece.shape == ThingShape::kNone) {
        const int beside = mirrored ? -piece.width : piece.width;
        if (find_whole(plane, column - beside, row, number)) place.joined[0] = 0;
        if (find_whole(plane, column + beside, row, number)) place.joined[1] = piece.width * kTile;
        add_solids(piece.parts, piece.count_parts(), place, faces);
    } else {
        ShapeFaces shape;
        place.walls = walls_;
        add_shape(piece.shape, place, fine_ ? kFineShapes : kCoarseShapes, shape);
        faces = {std::move(shape.seen), std::move(shape.feet)};
    }
    if (mirrored) {
        const double aside = x + piece.width * kTile / 2.0;
        turn(aside, faces.corners);
        for (SolidFaces::Foot& there : faces.feet) there.x = 2 * aside - there.x;
    }
    const bool is_clean = piece.shape == ThingShape::kPlate;  // Somebody comes for the pots, so no snow stays there. One has to see where it is.
    add_faces(faces, order, is_clean);
    note_neighbour(x, x + piece.width * kTile, props_.y + row * kTile, y);
    if (!at_edge) return;
    copies_ = true;
    add_faces(faces, order, is_clean);
    copies_ = false;
}

// The front of a cell is as wide as its room needs it. Its beam lies over the player, from one wall to the other.
void PropBuilder::add_jails() {
    enum { kFirst, kBetween, kLast = 5 };  // tiles of the drawing
    const auto shows = [&](int column, int row, int at) {
        const Prop& here = prop(Props::kOver, column, row);
        return here.shape == Prop::kBars && here.at == at;
    };
    for (int row = 0; row < props_.height; row++) {
        for (int column = 0; column < props_.width; column++) {
            if (!shows(column, row, kFirst)) continue;
            int tiles = 1;
            while (shows(column + tiles, row, kBetween)) tiles++;
            if (tiles > 2 * Jail::kAside && shows(column + tiles, row, kLast)) add_jail(column, row, tiles + 1);
        }
    }
}

void PropBuilder::add_jail(int column, int row, int tiles) {
    Jail jail{tiles, true};
    const int foot = row + Jail::kRows, half = jail.half();
    for (int plane = 0; plane < Props::kPlanes; plane++) {
        for (int at = 0; at < Jail::kRows * tiles; at++) {
            const int there = column + at % tiles, down = row + at / tiles;
            if (there < 0 || there >= props_.width || down >= props_.height || prop(plane, there, down).shape != Prop::kBars) continue;
            props_.cells[static_cast<size_t>((plane * props_.height + down) * props_.width + there)].whole = true;
            if (at / tiles == Jail::kRows - 1 && at % tiles == half) jail.is_open = false;
        }
    }
    const int middle = column + Jail::kAside;
    const bool low = props_.is_on_lower(Props::kOver, middle, foot), cover = props_.cell(Props::kLower, middle, std::min(foot, props_.height) - 1).cover;
    const double x = props_.x + column * kTile, y = props_.y + row * kTile, z = low ? kLowerFloor : 0;
    SolidFaces faces;
    Modeller to(space_on_floor(x, y, z, x, y), fine_, faces.corners);
    build_jail(to, jail);
    for (int part = 0; part < (jail.is_open ? 2 : 1); part++) {
        const JailFoot on = jail_foot(jail, part);
        faces.feet.push_back({x + (on.left + on.right) / 2, y + (on.top + on.bottom) / 2 + 1, z, (on.right - on.left) / 2 + 2, (on.bottom - on.top) / 2 + 3, false});
    }
    const JailFoot sill = jail_foot({tiles, false}, 0);
    props_.bars.push_back({static_cast<float>(x), static_cast<float>(y + sill.top), static_cast<float>(x + tiles * kTile), static_cast<float>(y + sill.bottom), static_cast<float>(z + Jail::kStones)});
    // Light gets below the wall over its way, or that would be black.
    if (jail.is_open) props_.beams.push_back({props_.bars.back().left, props_.bars.back().back, props_.bars.back().right, props_.bars.back().front, static_cast<float>(z + Jail::kOver - 0.1)});
    // Nothing of it is needed past the edge of the room, for it ends on a wall there.
    add_faces(faces, {!low ? Props::kOnUpper : cover ? Props::kReachingUp : Props::kOnLower, foot, kBodyTurn, y, x});
}

// Trees stand so close that one hides a part of the next, and the room's edges cut them off. A few of its tiles are enough to know where one
// is.
void PropBuilder::find_trees() {
    std::vector<Standing>& all = standing_;
    for (int plane = 0; plane < Props::kPlanes; plane++) {
        for (int row = 0; row < props_.height; row++) {
            for (int column = 0; column < props_.width; column++) {
                PropCell& cell = props_.cells[static_cast<size_t>((plane * props_.height + row) * props_.width + column)];
                if (cell.prop.shape != Prop::kStand || !cell.prop.piece) continue;
                const Piece& piece = kPieceTable[cell.prop.piece - 1];
                const Tree* tree = find_tree(piece.left, piece.top);
                if (!tree) continue;
                const int left = column - cell.prop.at % piece.width, top = row - cell.prop.at / piece.width;
                if (tree == &large_tree()) tree = &forest_tree(forest_kind_at(props_.x + left * kTile + tree->middle, props_.y + (top + piece.height) * kTile - tree->stands));
                auto one = std::find_if(all.begin(), all.end(), [&](const Standing& found) { return found.tree == tree && found.column == left && found.row == top; });
                if (one == all.end()) one = all.insert(one, {tree, &piece, left, top, plane});
                one->has_foot = one->has_foot || cell.prop.at / piece.width >= std::min(piece.height * 0.7, piece.height - 1.0);
                cell.whole = true;
            }
        }
    }
    choose_wood();
}

// No two trees beside each other stand on the same roots: each gets those whose next like is the furthest away. It begins in the south, because the title
// has the first field of the game there and another one behind it, and what is in the game's first room has to be the same in both. One of another kind (forest_trees.h) gets
// a trunk that suits it, unless the one beside it already has that.
void PropBuilder::choose_wood() {
    constexpr double kBeside = 10;  // tiles
    std::vector<Standing*> order;
    for (Standing& one : standing_) {
        if (one.tree->trunk > 0) order.push_back(&one);
    }
    std::sort(order.begin(), order.end(), [](const Standing* one, const Standing* other) { return std::tie(other->row, one->column) < std::tie(one->row, other->column); });
    for (size_t i = 0; i < order.size(); i++) {
        Standing& one = *order[i];
        double nearest[kTreeVariants];
        std::fill(std::begin(nearest), std::end(nearest), 1e6);
        for (size_t k = 0; k < i; k++) nearest[order[k]->wood] = std::min(nearest[order[k]->wood], std::hypot(order[k]->column - one.column, order[k]->row - one.row));
        const int first = static_cast<int>(chance(one.column, props_.height - one.row, 144) * kTreeVariants);
        double most = -1;
        const auto choose = [&](bool from_all) {
            for (int k = 0; k < kTreeVariants; k++) {
                const int wood = (first + k) % kTreeVariants;
                if (nearest[wood] <= most || !(from_all ? can_stand_on(*one.tree, wood) : suits(*one.tree, wood))) continue;
                one.wood = wood;
                most = nearest[wood];
            }
        };
        choose(false);
        if (most <= kBeside) choose(true);
    }
}

// A little more of what the next tree stands on. False when that is there.
bool PropBuilder::grow_wood() const {
    const Standing& next = standing_[next_tree_];
    if (!leaves_ || next.tree->trunk <= 0) return false;
    WoodStock& all = WoodStock::all();
    return all.grow(next.wood, sight_) || (is_low() && (all.grow(next.wood, sight_, true) || all.grow(next.wood, {})));
}

// The light in the pictures comes from one side.
bool PropBuilder::is_turned(double x, double y) const { return leaves_ && chance(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)), 142) < 0.5; }

// Each in a step of its own, for one with all its leaves takes long to grow.
void PropBuilder::add_next_tree() {
    const Standing& one = standing_[next_tree_++];
    const int foot = one.row + one.piece->height, middle = std::clamp(one.column + one.piece->width / 2, 0, props_.width - 1);
    const bool low = props_.is_on_lower(one.plane, middle, std::clamp(foot, 1, props_.height));
    const bool cover = props_.cell(Props::kLower, middle, std::clamp(foot, 1, props_.height) - 1).cover;
    const Order order{!low ? Props::kOnUpper : cover ? Props::kReachingUp : Props::kOnLower, foot, kBodyTurn, props_.y + foot * kTile, 0};
    const double x = props_.x + one.column * kTile, y = props_.y + foot * kTile;
    const bool has_foot = one.has_foot || shows_feet_ || is_low();  // for the title the land always goes on
    add_tree(*one.tree, one.wood, has_foot, one.column, order, x, y, low ? kLowerFloor : 0);
    if (has_foot && one.tree->trunk > 0) add_trunk(one, low);
}

void PropBuilder::add_trunk(const Standing& one, bool low) {
    const double x = props_.x + one.column * kTile, y = props_.y + (one.row + one.piece->height) * kTile;
    props_.trunks.push_back({x + one.tree->middle, y - one.tree->stands, one.tree->trunk, low, one.wood, is_turned(x, y), is_of_forest(*one.tree)});
}

std::vector<Props::Trunk> PropBuilder::find_trunks(Props& props) {
    PropBuilder builder(props, false);
    builder.find_trees();
    for (const Standing& one : builder.standing_) {
        if (one.tree->trunk > 0) builder.add_trunk(one, false);
    }
    return std::move(props.trunks);
}

PlantSight PropBuilder::all_around(PlantSight sight, bool coarse) {
    sight.around = AllAround::is_on();
    sight.coarse = sight.around && coarse;
    return sight;
}

// Those of the title have leaves where its low camera sees them. On the way into the game each of them gives way to the one that the game has
// there (grove.h). In the lighter qualities only that is made here: the others are painted together with the forest around them.
void PropBuilder::add_tree(const Tree& tree, int wood, bool has_foot, int column, Order order, double x, double y, double z) {
    const bool gives_way = is_low() && tree.trunk > 0;
    if (leaves_ || !gives_way) plant_tree(tree, wood, sight_, is_low() ? Valley::tree_size(x + tree.middle, y) : 1, has_foot, column, order, x, y, z);
    if (!gives_way || (leaves_ && y < Valley::kFromAbove)) return;
    order.group = Props::kNearTrees;
    plant_tree(tree, wood, {}, 1, has_foot, column, order, x, y, z);
}

void PropBuilder::plant_tree(const Tree& tree, int wood, const PlantSight& sight, double size, bool has_foot, int column, Order order, double x, double y, double z) {
    const int at_x = static_cast<int>(std::floor(x)), at_y = static_cast<int>(std::floor(y));
    int variant = static_cast<int>(chance(at_x, at_y, 141) * kTreeVariants);
    if (tree.kind == Tree::kCactus) variant = cactus_at(column, static_cast<int>(y - props_.y) / kTile);
    // The six yellow bushes have six different shapes. Keep them when their leaves turn.
    else if ((props_.season.is(Season::kSpring) || props_.season.is(Season::kAutumn)) && !(AllAround::is_on() && tree.picture == kYellowPicture)) variant = season_variant(x, y);
    if (tree.kind != Tree::kCactus) variant %= variants_of(tree);
    auto grown = std::find_if(trees_.begin(), trees_.end(), [&](const Grown& one) { return one.tree == &tree && one.variant == variant && one.size == size && one.is_low == sight.is_low(); });
    Tree own = tree;
    own.snows = props_.snows;
    own.season = props_.season;
    for (double* const part : {&own.high, &own.radius, &own.rise, &own.bulge}) *part *= size;
    const bool is_around = AllAround::is_on() && tree.trunk > 0, has_stature = is_around && is_of_forest(tree);
    if (is_around) own = tree_around(own);
    if (leaves_ && !fine_) own = with_large_leaves(own);
    if (grown == trees_.end()) {
        grown = trees_.insert(grown, {&tree, variant, size, sight.is_low(), leaves_ ? grow_tree(own, variant, sight) : grow_net(own, variant, sight, size)});
    }
    if (!leaves_) props_.plants |= has_foot ? tree.pictures() : only(tree.picture);
    const Plant net = !leaves_ && tree.trunk > 0 ? grow_net(own, wood, sight, size) : Plant();
    const bool has_wood = leaves_ && tree.trunk > 0;
    const bool is_rough = sight.is_low() && y < Valley::kFromAbove;  // The camera never comes near to those.
    const std::vector<Corner>& stands_on = tree.trunk <= 0 ? grown->look.foot : has_wood ? WoodStock::all().plain(wood, sight) : net.foot;
    const bool turned = tree.kind != Tree::kCactus && is_turned(x, y);
    const int number = static_cast<int>(chance(at_x, at_y, 143) * PlantCorner::kBoughs);
    const double wide = 2 * tree.middle;
    const auto add = [&](double left, bool mirrored) {
        const Vector foot{left + tree.middle, y - tree.stands, z};
        const Stature stature = has_stature ? stature_at(tree, foot.x, foot.y) : Stature{};
        std::vector<Corner> corners, crown;
        if (has_foot) plant_there(stands_on, mirrored ? left + wide : left, y, z, mirrored, number, corners);
        if (has_wood) set_bark(corners, tree.bark);
        if (has_stature && has_foot) shape_wood(corners, stature, tree, foot, true, WoodKind::kPlain);
        // For an eye that goes around it a crown is over its trunk.
        plant_there(grown->look.crown, mirrored ? left + wide : left, is_around ? foot.y : y, z, mirrored, number, crown);
        if (has_stature) shape_crown(crown, stature, tree, foot, sight);
        corners.insert(corners.end(), crown.begin(), crown.end());
        if (is_low()) order.trunk = left + tree.middle;
        own_ = kTrees + planted_++;
        add_plant(order, corners);
        if (has_foot && has_wood) {
            corners.clear();
            plant_there(WoodStock::all().wood(wood, sight, is_rough), mirrored ? left + wide : left, y, z, mirrored, number, corners);
            if (props_.snows) clear_grass(corners);
            set_bark(corners, tree.bark);
            if (tree.kind > Tree::kFlowers) open_top(corners);
            if (has_stature) shape_wood(corners, stature, tree, foot, sight.coarse);
            add_plant(order, corners, Props::kWood);
        }
        own_ = -1;
        if (!has_foot || order.group == Props::kBeyond || (leaves_ && order.group == Props::kNearTrees)) return;  // one shade is enough for both
        // What it stands on, or its crown if that lies on the ground
        const double dark = tree.trunk > 0 ? tree.trunk * 2.5 : (tree.tub > 0 ? tree.tub : tree.radius) * 1.45;
        add_foot(order.row, left + tree.middle, y - (tree.stands > 0 ? tree.stands - 2 : tree.radius * 0.7), z, dark, dark * 0.62, 200, true);
        if (tree.behind > 0) add_foot(order.row, left + tree.middle, y - tree.behind - tree.radius * 0.7, z, dark, dark * 0.62, 200, true);
    };
    add(x, turned);
    // Past the room's edge its picture goes on in a mirror.
    const int columns = static_cast<int>(wide) / kTile;
    if (column < kEdge && !props_.adjoins[0]) add(2 * props_.x - x - wide, !turned);
    if (column + columns > props_.width - kEdge && !props_.adjoins[1]) add(2 * (props_.x + props_.width * kTile) - x - wide, !turned);
}

bool PropBuilder::add_beyond(const Tree& tree, double size, double x, double y, double z) {
    const int wood = static_cast<int>(chance(static_cast<int>(x), static_cast<int>(y), 145) * kTreeVariants);
    if (leaves_ && WoodStock::all().grow(wood, sight_)) return false;
    plant_tree(tree, wood, sight_, size, true, props_.width / 2, {Props::kBeyond, row_of(y), kBodyTurn, y, x}, x - tree.middle, y, z);
    return true;
}

void PropBuilder::add_upons() {
    for (int plane = 0; plane < Props::kOver; plane++) {
        for (int row = 0; row < props_.height; row++) {
            for (int column = 0; column < props_.width; column++) {
                if (props_.cell(plane, column, row).upon) add_upon(plane, column, row);
            }
        }
    }
    lay_tables(*this, props_, fine_);
    lay_nest(*this, props_, fine_);
}

// What stands on the furniture, or on the floor. It darkens what carries it.
void PropBuilder::add_upon(int plane, int column, int row) {
    const int shown = props_.cell(plane, column, row).upon, tile = shown & ~PropCell::kMirrored;
    const bool mirrored = shown & PropCell::kMirrored;
    for (const Upon& upon : kUponTable) {
        if (tile != upon.top * Sheet::kColumns + upon.left + (mirrored ? upon.width - 1 : 0)) continue;
        const double wide = upon.width * kTile, x = props_.x + column * kTile, top = props_.y + row * kTile, foot = top + upon.part.foot;
        const auto place = [&](double across) { return x + (mirrored ? wide - across : across); };
        const bool lower = plane == Props::kLower, cover = props_.cell(plane, column, row + upon.height - 1).cover;
        Spot spot{foot, lower ? kLowerFloor : 0, foot, foot};
        const bool raised = props_.find_spot(place((upon.part.left + upon.part.right) / 2.0), foot - 1, lower, spot);
        const Order order{!lower ? Props::kOnUpper : cover ? Props::kReachingUp : Props::kOnLower, std::max(row_of(spot.order), row + 1), kBodyTurn, spot.order + 0.5, 0};
        const double y = spot.y + (raised ? 1 : 0);
        if (const VillageBody* const thing = find_table_thing(upon.left, upon.top)) {
            VillageBody own = *thing;
            const VillageBody* const body = &own;
            if (const Meal* const meal = find_meal(props_.home, upon.left, upon.top)) {
                own.model = meal->model;
                if (meal->much > 0) props_.hot.push_back({place(meal->hot.x), y + meal->hot.y, spot.z + meal->hot.z, meal->much, meal->high, order.y, lower});
            }
            add_table_thing(*body, order, {x, y, spot.z}, wide, mirrored, raised);
            if (const Hearth* const hearth = find_hearth(upon.left, upon.top)) props_.fires.push_back({place(hearth->x), y + hearth->y, spot.z + hearth->z, order.y, lower, hearth->kind});
            continue;
        }
        // Those of the dungeons lie with the tiles over the player, so that the tops below them are whole.
        // The two patients lie flat, just over the raised seam of the slab.
        const bool patient = upon.top == 20 && (upon.left == 120 || upon.left == 124);
        const double above = patient && AllAround::is_on() ? 0.6 : 0;
        const SolidPlace there{x, y, spot.z + above, x + static_cast<double>(Props::kOverhead), top, upon.part.foot, 0};
        SolidFaces faces;
        if (const Model model = find_upon_model(upon.left, upon.top)) {
            place_model(model, {x, y - upon.part.foot, spot.z}, there.u, there.v, faces.corners);
        } else {
            add_solids(&upon.part, 1, there, faces);
        }
        if (raised) faces.feet.clear();
        if (mirrored) turn(x + wide / 2, faces.corners);
        for (SolidFaces::Foot& foot_of : faces.feet) foot_of.x = place(foot_of.x - x);
        add_faces(faces, order);
    }
}

void PropBuilder::add_table_thing(const VillageBody& body, const Order& order, const Vector& at, double wide, bool mirrored, bool raised) {
    constexpr double kDark = 0.50, kOver = 0.15, kSmaller = 0.82;
    const double shade_x = at.x + (mirrored ? wide - body.x : body.x), shade_y = at.y + body.y;
    std::vector<Corner> corners;
    if (raised) {
        for (int i = 0; i < 4; i++) {
            const Look look{i % 2 ? 1.0 : -1.0, i / 2 ? 1.0 : -1.0, 1, Matter::kShade};
            corners.push_back(corner(shade_x + look.across * body.wide * kSmaller, shade_y + look.down * body.deep * kSmaller, at.z + kOver, look, kDark, 0, 0));
        }
    } else {
        add_foot(order.row, shade_x, shade_y, at.z, body.wide, body.deep, 200, body.round);
    }
    std::vector<Corner> built;
    Modeller to(space_on_floor(at.x, at.y, at.z, 0, 0), fine_, built);
    body.model(to, static_cast<int>(chance(static_cast<int>(at.x), static_cast<int>(at.y), 153) * 4096));
    if (mirrored) turn(at.x + wide / 2, built);
    corners.insert(corners.end(), built.begin(), built.end());
    add_body(order, corners);
}

// --- In order --------------------------------------------------------------------------------------------------------

// The body that was added last stands on this ground.
void PropBuilder::note_neighbour(double left, double right, double back, double front) {
    if (!eye_ || copies_) return;
    neighbours_.push_back({left, right, back, front, faces_.back().order.row});
    of_neighbours_.push_back(faces_.size() - 1);
}

void PropBuilder::place_neighbours() {
    if (!eye_) return;
    order_neighbours(neighbours_, *eye_);
    for (size_t i = 0; i < neighbours_.size(); i++) {
        Order& order = faces_[of_neighbours_[i]].order;
        order.row = order.foot = neighbours_[i].row;
        order.before = neighbours_[i].before;
    }
}

// Each body keeps its own faces, and the shades among them follow in a face of their own.
void PropBuilder::part_shades() {
    std::vector<Corner> shades;
    const size_t all = faces_.size();
    for (size_t i = 0; i < all; i++) {
        const Face face = faces_[i];
        if (face.order.kind != Props::kBodies) continue;
        shades.clear();
        uint32_t kept = 0;
        for (uint32_t quad = 0; quad < face.count; quad += 4) {
            if (is_soft(corners_[face.first + quad])) {
                for (uint32_t j = 0; j < 4; j++) shades.push_back(corners_[face.first + quad + j]);
            } else {
                if (kept != quad) {
                    for (uint32_t j = 0; j < 4; j++) corners_[face.first + kept + j] = corners_[face.first + quad + j];
                }
                kept += 4;
            }
        }
        if (shades.empty()) continue;
        for (size_t j = 0; j < shades.size(); j++) corners_[face.first + kept + j] = shades[j];
        Face rest = face;
        rest.order.kind = Props::kShades;
        rest.first = face.first + kept;
        rest.count = static_cast<uint32_t>(shades.size());
        if (kept == 0) {
            faces_[i] = rest;
            continue;
        }
        rest.body = face.first;
        faces_[i].count -= rest.count;
        faces_.push_back(rest);
    }
}

void PropBuilder::finish(const Meadow& meadow) {
    place_neighbours();
#if defined(__3DS__)
    // Release builder-only caches before allocating the ordered props_.corners buffer.
    std::vector<Standing>().swap(standing_);
    std::vector<Grown>().swap(trees_);
    std::vector<Built>().swap(models_);
    std::vector<Neighbour>().swap(neighbours_);
    std::vector<size_t>().swap(of_neighbours_);
    std::vector<int>().swap(hedges_);
#endif
    if (AllAround::is_on()) part_shades();
    const int kinds = AllAround::is_on() ? Props::kKinds : Props::kShades;
    // Faces of one kind do not overlap, except where a copy at the room's edge meets the room. There the place decides.
    std::sort(faces_.begin(), faces_.end(), [](const Face& a, const Face& b) {
        const auto key = [](const Face& face) {
            const Order& at = face.order;
            return std::make_tuple(at.kind, at.group, at.row, at.foot == at.row ? 0 : at.foot, at.turn, -at.before, at.y, at.x, face.first);
        };
        return key(a) < key(b);
    });
    constexpr int kRows = static_cast<int>(kTile / Props::kRow);  // of one tile
    int tiles = props_.height + kTallest;
    // Only around the floor of the title (valley.h) there is more.
    for (const Face& face : faces_) tiles = std::max(tiles, face.order.row + 1);
    if (!meadow.starts.empty()) tiles = std::max(tiles, (meadow.rows + kLater + kRows - 1) / kRows);
    props_.rows = tiles * kRows;
#if defined(__3DS__)
    if (!props_.chunked) props_.corners.reserve(corners_.size() + meadow.corners.size());
#else
    props_.corners.reserve(corners_.size() + meadow.corners.size());
#endif
    props_.starts.reserve(static_cast<size_t>(kinds * Props::kGroups * props_.rows + 1));
#if defined(__3DS__)
    // Release PropBuilder::corners_ chunks incrementally as their faces are copied into props_,
    // avoiding holding both the unsorted pool and the ordered destination pool simultaneously.
    std::vector<uint32_t> chunk_refs;
    if (!AllAround::is_on() && !corners_.chunks.empty()) {
        chunk_refs.assign(corners_.chunks.size(), 0);
        for (const Face& f : faces_) {
            if (f.count == 0) continue;
            const size_t first_chunk = f.first / CornerPool::kChunk;
            const size_t last_chunk = (f.first + f.count - 1) / CornerPool::kChunk;
            for (size_t c = first_chunk; c <= last_chunk; ++c) ++chunk_refs[c];
        }
        for (size_t c = 0; c < chunk_refs.size(); ++c) {
            if (chunk_refs[c] == 0) corners_.chunks[c].reset();
        }
    }
#endif
    std::vector<uint32_t> begins;
    auto face = faces_.begin();
    for (int kind = 0; kind < kinds; kind++) {
        for (int group = 0; group < Props::kGroups; group++) {
            Props::Spread& spread = props_.spreads[group];
            for (int row = 0; row < props_.rows; row++) {
#if defined(__3DS__)
                const size_t before = props_.corner_count();
#else
                const size_t before = props_.corners.size();
#endif
                props_.starts.push_back(count_quads());
                const auto is_here = [&](const Order& at) { return at.kind == kind && at.group == group && std::clamp(at.row, 0, tiles - 1) * kRows == row; };
                for (; face != faces_.end() && is_here(face->order); ++face) {
                    if (AllAround::is_on()) begins.push_back(count_quads());
                    put_face(*face);
#if defined(__3DS__)
                    if (!chunk_refs.empty() && face->count > 0) {
                        const size_t first_chunk = face->first / CornerPool::kChunk;
                        const size_t last_chunk = (face->first + face->count - 1) / CornerPool::kChunk;
                        for (size_t c = first_chunk; c <= last_chunk; ++c) {
                            if (--chunk_refs[c] == 0) corners_.chunks[c].reset();
                        }
                    }
#endif
                }
                if (kind == Props::kPlants) put_meadow(meadow, group, row);
                if (kind == Props::kBodies) continue;
                const float y = static_cast<float>(props_.y + row * Props::kRow);
#if defined(__3DS__)
                const size_t end_corners = props_.corner_count();
                for (size_t i = before; i < end_corners; i++) {
                    const float cy = props_.chunked ? props_.corner_chunks[i].y : props_.corners[i].y;
                    spread = {std::max(spread.north, y - cy), std::max(spread.south, cy - y)};
                }
#else
                for (size_t i = before; i < props_.corners.size(); i++) spread = {std::max(spread.north, y - props_.corners[i].y), std::max(spread.south, props_.corners[i].y - y)};
#endif
            }
        }
    }
    props_.starts.push_back(count_quads());
    if (AllAround::is_on()) put_wholes(begins);
}

// Each face with the first of its quads. All that is in a house, or on it, goes with that, but not the ground below it.
void PropBuilder::put_wholes(const std::vector<uint32_t>& begins) {
    constexpr float kEaves = 5, kFlat = 1;
    constexpr uint32_t kFew = 4;  // quads, of a tile
    std::vector<WholePart> parts;
    std::map<int64_t, size_t> bodies;  // which of these has the body that begins with that corner
    for (size_t i = 0; i < begins.size(); i++) {
        const Face& face = faces_[i];
        const int group = face.order.group;
        if (face.order.stays || face.own == kFixedPost) continue;
        if (group > Props::kOnWalls && group != Props::kHungLower && group != Props::kHungUpper) continue;
        if (const auto its = bodies.find(face.body); its != bodies.end()) {
            WholePart& part = parts[its->second];
            part.shades = {begins[i], face.count / 4, static_cast<Props::Group>(group), face.order.kind};
            part.is_body = part.quads.count + part.shades.count > kFew;
            continue;
        }
        const Corner& first_corner = corners_[face.first];
        const bool is_plant = face.own >= kTrees && face.order.kind == Props::kPlants;
        const auto height_of = [&](const Corner& corner) { return corner.z + (is_plant ? static_cast<float>(high_of(corner)) : 0.0f); };  // The shader lifts a crown to its place.
        WholePart part{{begins[i], face.count / 4, static_cast<Props::Group>(group), face.order.kind}, {first_corner.x, first_corner.y, first_corner.x, first_corner.y}, height_of(first_corner), height_of(first_corner), face.count / 4 > kFew || face.order.is_part};
        for (uint32_t at = 1; at < face.count; at++) {
            const Corner& corner = corners_[face.first + at];
            part.place = {std::min(part.place.left, corner.x), std::min(part.place.top, corner.y), std::max(part.place.right, corner.x), std::max(part.place.bottom, corner.y)};
            part.low = std::min(part.low, height_of(corner));
            part.high = std::max(part.high, height_of(corner));
        }
        const float x = (part.place.left + part.place.right) / 2, y = (part.place.top + part.place.bottom) / 2;
        const auto house = std::find_if(props_.houses.begin(), props_.houses.end(), [&](const Rectangle& one) { return x > one.left - kEaves && x < one.right + kEaves && y > one.top - kEaves && y < one.bottom + kEaves; });
        if (is_plant) {
            float leaves = part.high;
            for (uint32_t at = 0; at < face.count; at++) {
                const Corner& corner = corners_[face.first + at];
                if (part_of(corner) == PlantPart::kCrown) leaves = std::min(leaves, height_of(corner));
            }
            part.leaves = leaves - part.low;
        }
        part.is_deck = face.own >= kDecks && face.own < kTrees;
        part.stays = face.own == kStays;
        part.is_barrier = face.order.is_barrier;
        part.hangs = face.order.hangs;
        if (face.own >= 0) part.own = static_cast<int>(props_.houses.size()) + face.own;
        else if (house != props_.houses.end()) part.own = part.house = static_cast<int>(house - props_.houses.begin());
        if (part.house >= 0 && part.high - part.low <= kFlat) continue;
        if (face.order.kind == Props::kBodies) bodies[face.first] = parts.size();
        parts.push_back(part);
    }
    find_wholes(parts, props_);
}

void PropBuilder::put_face(const Face& face) {
    const Order& at = face.order;
    if (at.foot != at.row && at.kind != Props::kShades) {
        // The walls of houses come one after another.
        const double order = props_.y + at.row * kTile, foot = props_.y + at.foot * kTile;
        std::vector<Props::Wall>& walls = props_.walls;
        if (walls.empty() || walls.back().group != at.group || walls.back().order != order || walls.back().foot != foot) {
            walls.push_back({at.group, order, foot, count_quads(), 0});
        }
        walls.back().count += face.count / 4;
    }
    if (at.trunk > 0) props_.grown.push_back({at.trunk, at.y, count_quads(), face.count / 4, at.group == Props::kNearTrees});
    if (at.hung >= 0) props_.hung.push_back({at.hung, count_quads(), face.count / 4});
    if (at.kind == Props::kWood && AllAround::is_on()) {
        uint32_t soil = 0;
        while (soil < face.count && kind_of_wood(corners_[face.first + soil]) == WoodKind::kSoil) soil += 4;
        if (soil > 0) props_.soils.push_back({count_quads(), soil / 4, static_cast<Props::Group>(at.group), Props::kWood});
    }
#if defined(__3DS__)
    if (props_.chunked) corners_.copy_to(face.first, face.count, props_.corner_chunks);
    else corners_.copy_to(face.first, face.count, props_.corners);
#else
    corners_.copy_to(face.first, face.count, props_.corners);
#endif
}

// The rows of a meadow are as wide. Those that stand before somebody come later than other scenery would.
void PropBuilder::put_meadow(const Meadow& meadow, int group, int row) {
    const Meadow::Layer layer = group == Props::kOnLower ? Meadow::kOnLower : group == Props::kOnUpper ? Meadow::kOnUpper : group == Props::kOnWalls ? Meadow::kOnWalls : Meadow::kLayers;
    if (layer == Meadow::kLayers) return;
    const Props::Range range = meadow.in_row(layer, row - kLater);
    if (range.count > 0) props_.plants |= kMeadowPlants;
    const Corner* const first = meadow.corners.data() + range.first * 4;
#if defined(__3DS__)
    if (props_.chunked) props_.corner_chunks.append(first, range.count * 4);
    else props_.corners.insert(props_.corners.end(), first, first + range.count * 4);
#else
    props_.corners.insert(props_.corners.end(), first, first + range.count * 4);
#endif
}

}  // namespace beyond
