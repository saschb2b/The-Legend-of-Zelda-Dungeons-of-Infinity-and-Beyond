#include "view/prop_builder.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <tuple>

#include "view/bridges.h"
#include "view/cells.h"
#include "view/chance.h"
#include "view/houses.h"
#include "view/models.h"
#include "view/palisades.h"
#include "view/pieces.h"
#include "view/rampart.h"
#include "view/village_models.h"

namespace beyond {

namespace {
constexpr int kEdge = 3;      // tiles that are shown once more, mirrored, past both sides of the room
constexpr int kTallest = 16;  // tiles
}  // namespace

bool PropBuilder::step() {
    const int stage = stage_++;
    if (stage == 0) {
        build_houses(*this, props_, leaves_);
        build_palisades(*this, props_, leaves_);
        build_bridges(*this, props_, leaves_);
        add_trees();
        add_pieces();
        add_upons();
        if (Rampart::is_there(props_)) Rampart(*this, props_, leaves_).build();
    } else if (stage <= Props::kPlanes) {
        add_plane(stage - 1);
    }
    return stage <= Props::kPlanes;
}

void PropBuilder::add_plane(int plane) {
    for (int row = 0; row < props_.height; row++) {
        for (int column = 0; column < props_.width; column++) {
            const PropCell& cell = props_.cell(plane, column, row);
            if (cell.prop.shape == Prop::kFlat || cell.whole || cell.inside) continue;
            // Of a house only the leaves on its roof grow tile by tile.
            if (cell.house && !is_leafy(plane, column, row)) continue;
            add_tile(plane, column, row);
            // The tilted camera sees a little past both sides of the room.
            if (column >= kEdge && column < props_.width - kEdge) continue;
            copies_ = true;
            mirror_ = column < kEdge ? props_.x : props_.x + props_.width * kTile;
            add_tile(plane, column, row);
            copies_ = false;
        }
    }
}

int PropBuilder::row_of(double y) const { return static_cast<int>(std::ceil((y - props_.y) / kTile)); }

void PropBuilder::add(const Order& order, const Corner (&corners)[4]) {
    // Slopes meet along the diagonal that joins the higher corners. A quad's triangles meet between its first and third corner.
    const bool falling = corners[0].z + corners[3].z > corners[1].z + corners[2].z;
    constexpr int kSequence[2][4] = {{1, 0, 2, 3}, {0, 1, 3, 2}};
    faces_.push_back({order, static_cast<uint32_t>(corners_.size())});
    if (order.foot < 0) faces_.back().order.foot = order.row;
    for (const int i : kSequence[falling]) {
        Corner corner = corners[i];
        if (copies_) {
            corner.x = static_cast<float>(mirror_ * 2) - corner.x;
            const uint32_t across = corner.colour & 0xff;
            if (order.group < Props::kFeetLower) corner.colour = (corner.colour & ~0xffu) | (across ? 256 - across : 255);
        }
        corners_.push_back(corner);
    }
}

void PropBuilder::add_body(Order order, const std::vector<Corner>& corners) {
    if (corners.empty()) return;
    const size_t first = faces_.size(), begin = corners_.size();
    for (size_t at = 0; at + 4 <= corners.size(); at += 4) add(order, {corners[at], corners[at + 1], corners[at + 2], corners[at + 3]});
    Face whole = faces_[first];
    whole.count = static_cast<uint32_t>(corners_.size() - begin);
    faces_.resize(first);
    faces_.push_back(whole);
}

void PropBuilder::add_plant(Order order, const std::vector<Corner>& corners) {
    if (corners.empty()) return;
    order.kind = Props::kPlants;
    if (order.foot < 0) order.foot = order.row;
    faces_.push_back({order, static_cast<uint32_t>(corners_.size()), static_cast<uint32_t>(corners.size())});
    corners_.insert(corners_.end(), corners.begin(), corners.end());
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
        default: is_leafy(plane, column, row) ? add_hedge(tile) : add_top(tile); break;
    }
}

// --- Whole pieces ----------------------------------------------------------------------------------------------------

// Whether every tile of a piece lies on this plane or over it. Of what has a body of its own most are enough: the level has a wrong tile here
// and there.
bool PropBuilder::find_whole(int plane, int column, int row, int number) const {
    const Piece& piece = kPieceTable[number - 1];
    const int all = piece.width * piece.height;
    int found = 0;
    for (int at = 0; at < all; at++) {
        const auto is_there = [&](int on) {
            const Prop& here = prop(on, column + at % piece.width, row + at / piece.width);
            return here.shape == Prop::kStand && here.piece == number && here.at == at;
        };
        found += is_there(plane) || is_there(Props::kOver);
    }
    return find_village_body(piece.left, piece.top) ? found * 4 >= all * 3 : found == all;
}

void PropBuilder::add_faces(const SolidFaces& faces, const Order& order) {
    for (const SolidFaces::Foot& foot : faces.feet) add_foot(order.row, foot.x, foot.y, foot.z, foot.wide, foot.deep, 200, foot.round);
    for (size_t first = 0; first < faces.corners.size(); first += 4) {
        const Corner* const at = &faces.corners[first];
        add(order, {at[0], at[1], at[2], at[3]});
    }
}

void PropBuilder::add_pieces() {
    const auto starts = [&](const PropCell& cell) { return cell.prop.piece && cell.prop.at == 0 && !cell.whole ? cell.prop.piece : 0; };
    for (int plane = 0; plane < Props::kOver; plane++) {
        for (int row = 0; row < props_.height; row++) {
            for (int column = 0; column < props_.width; column++) {
                for (const int on : {static_cast<int>(Props::kOver), plane}) {
                    const int number = starts(props_.cell(on, column, row));
                    if (number && find_whole(plane, column, row, number)) add_piece(plane, column, row, number);
                }
            }
        }
    }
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
    const bool has_body = find_village_body(piece.left, piece.top) != nullptr;
    for (int half = 0; half <= int{piece.doubled}; half++) {
        for (int at = 0; at < piece.width * piece.height; at++) {
            const int across = column + (half ? 2 * piece.width - 1 - at % piece.width : at % piece.width), down = row + at / piece.width;
            if (across >= props_.width || down >= props_.height) continue;
            for (const int on : {plane, static_cast<int>(Props::kOver)}) {
                PropCell& cell = props_.cells[static_cast<size_t>((on * props_.height + down) * props_.width + across)];
                if (cell.prop.shape != Prop::kStand || !cell.prop.piece) continue;
                const bool is_own = cell.prop.piece == number && cell.prop.at == at;
                if (!is_own && !(has_body && is_torn(on, across, down))) continue;
                cell.whole = true;
                if (!has_body) break;
            }
        }
    }
}

void PropBuilder::add_village_body(const VillageBody& body, const Piece& piece, const Order& order, double x, double y, double z) {
    const double top = y - (piece.height + piece.under) * kTile;
    std::vector<Corner> corners;
    Modeller to(space_on_floor(x, top, z, 0, 0), leaves_, corners);
    body.model(to, static_cast<int>(chance(static_cast<int>(x), static_cast<int>(y), 151) * 4096));
    add_body(order, corners);
    if (body.wide > 0) add_foot(order.row, x + body.x, top + body.y, z, body.wide, body.deep, 200, body.round);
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
    const Order order{!low ? Props::kOnUpper : cover ? Props::kReachingUp : Props::kOnLower, foot, kBodyTurn, y, piece.under ? 1.0 : 0.0};
    const bool at_edge = column < kEdge || column + piece.width > props_.width - kEdge;
    if (const VillageBody* const body = find_village_body(piece.left, piece.top)) {
        add_village_body(*body, piece, order, x, y, z);
        if (!at_edge) return;
        copies_ = true;
        mirror_ = column < kEdge ? props_.x : props_.x + props_.width * kTile;
        add_village_body(*body, piece, order, x, y, z);
        copies_ = false;
        return;
    }
    SolidFaces faces;
    SolidPlace place{x, y, z, x, props_.y + row * kTile, piece.height * kTile, 0};
    if (const Model model = find_piece_model(piece.left, piece.top)) {
        const double wide = piece.width * kTile, deep = piece.height * kTile;
        Modeller to(space_on_floor(x, y - deep, z, place.u, place.v), leaves_, faces.corners);
        model(to);
        faces.feet.push_back({x + wide / 2, y - deep / 2 + 2, z, wide / 2 + 3, deep / 2 + 1, false});
    } else if (piece.shape == ThingShape::kNone) {
        if (find_whole(plane, column - piece.width, row, number)) place.joined[0] = 0;
        if (find_whole(plane, column + piece.width, row, number)) place.joined[1] = piece.width * kTile;
        add_solids(piece.parts, piece.count_parts(), place, faces);
    } else {
        ShapeFaces shape;
        add_shape(piece.shape, place, leaves_ ? kFineShapes : kCoarseShapes, shape);
        faces = {std::move(shape.seen), std::move(shape.feet)};
    }
    add_faces(faces, order);
    if (!at_edge) return;
    copies_ = true;
    mirror_ = column < kEdge ? props_.x : props_.x + props_.width * kTile;
    add_faces(faces, order);
    copies_ = false;
}

// Trees stand so close that one hides a part of the next, and the room's edges cut them off. A few of its tiles are enough to know where one
// is.
void PropBuilder::add_trees() {
    struct Found {
        const Tree* tree;
        const Piece* piece;
        int column, row;  // of its upper left tile, which may lie outside of the room
        int plane;        // the lowest one that has a part of it
        bool has_foot = false;
    };
    std::vector<Found> all;
    for (int plane = 0; plane < Props::kPlanes; plane++) {
        for (int row = 0; row < props_.height; row++) {
            for (int column = 0; column < props_.width; column++) {
                PropCell& cell = props_.cells[static_cast<size_t>((plane * props_.height + row) * props_.width + column)];
                if (cell.prop.shape != Prop::kStand || !cell.prop.piece) continue;
                const Piece& piece = kPieceTable[cell.prop.piece - 1];
                const Tree* const tree = find_tree(piece.left, piece.top);
                if (!tree) continue;
                const int left = column - cell.prop.at % piece.width, top = row - cell.prop.at / piece.width;
                auto one = std::find_if(all.begin(), all.end(), [&](const Found& found) { return found.tree == tree && found.column == left && found.row == top; });
                if (one == all.end()) one = all.insert(one, {tree, &piece, left, top, plane});
                one->has_foot = one->has_foot || cell.prop.at / piece.width >= std::min(piece.height * 0.7, piece.height - 1.0);
                cell.whole = true;
            }
        }
    }
    for (const Found& one : all) {
        const int foot = one.row + one.piece->height, middle = std::clamp(one.column + one.piece->width / 2, 0, props_.width - 1);
        const bool low = props_.is_on_lower(one.plane, middle, std::clamp(foot, 1, props_.height));
        const bool cover = props_.cell(Props::kLower, middle, std::clamp(foot, 1, props_.height) - 1).cover;
        const Order order{!low ? Props::kOnUpper : cover ? Props::kReachingUp : Props::kOnLower, foot, kBodyTurn, props_.y + foot * kTile, 0};
        const double x = props_.x + one.column * kTile, y = props_.y + foot * kTile;
        add_tree(*one.tree, one.has_foot, one.column, order, x, y, low ? kLowerFloor : 0);
        if (one.has_foot && one.tree->trunk > 0) props_.trunks.push_back({x + one.tree->middle, y - one.tree->stands, one.tree->trunk, low});
    }
}

void PropBuilder::add_tree(const Tree& tree, bool has_foot, int column, const Order& order, double x, double y, double z) {
    const int at_x = static_cast<int>(std::floor(x)), at_y = static_cast<int>(std::floor(y)), variant = static_cast<int>(chance(at_x, at_y, 141) * kTreeVariants);
    auto grown = std::find_if(trees_.begin(), trees_.end(), [&](const Grown& one) { return one.tree == &tree && one.variant == variant; });
    if (grown == trees_.end()) grown = trees_.insert(grown, {&tree, variant, leaves_ ? grow_tree(tree, variant) : grow_net(tree, variant)});
    // The light in the pictures comes from one side.
    const bool turned = leaves_ && chance(at_x, at_y, 142) < 0.5;
    const int number = static_cast<int>(chance(at_x, at_y, 143) * PlantCorner::kBoughs);
    const double wide = 2 * tree.middle;
    const auto add = [&](double left, bool mirrored) {
        std::vector<Corner> corners;
        if (has_foot) plant_there(grown->look.foot, mirrored ? left + wide : left, y, z, mirrored, number, corners);
        plant_there(grown->look.crown, mirrored ? left + wide : left, y, z, mirrored, number, corners);
        add_plant(order, corners);
        if (!has_foot) return;
        // What it stands on, or its crown if that lies on the ground
        const double foot = tree.trunk > 0 ? tree.trunk * 2.5 : (tree.tub > 0 ? tree.tub : tree.radius) * 1.45;
        add_foot(order.row, left + tree.middle, y - (tree.stands > 0 ? tree.stands - 2 : tree.radius * 0.7), z, foot, foot * 0.62, 200, true);
        if (tree.behind > 0) add_foot(order.row, left + tree.middle, y - tree.behind - tree.radius * 0.7, z, foot, foot * 0.62, 200, true);
    };
    add(x, turned);
    // Past the room's edge its picture goes on in a mirror.
    const int columns = static_cast<int>(wide) / kTile;
    if (column < kEdge) add(2 * props_.x - x - wide, !turned);
    if (column + columns > props_.width - kEdge) add(2 * (props_.x + props_.width * kTile) - x - wide, !turned);
}

void PropBuilder::add_upons() {
    for (int plane = 0; plane < Props::kOver; plane++) {
        for (int row = 0; row < props_.height; row++) {
            for (int column = 0; column < props_.width; column++) {
                if (props_.cell(plane, column, row).upon) add_upon(plane, column, row);
            }
        }
    }
}

// What stands on the furniture. Its picture lies with the tiles over the player, so that the tops below it are whole.
void PropBuilder::add_upon(int plane, int column, int row) {
    const int tile = props_.cell(plane, column, row).upon;
    for (const Upon& upon : kUponTable) {
        if (tile != upon.top * Sheet::kColumns + upon.left) continue;
        const double x = props_.x + column * kTile, y = props_.y + row * kTile, foot = y + upon.part.foot;
        const bool lower = plane == Props::kLower, cover = props_.cell(plane, column, row + upon.height - 1).cover;
        Spot spot{foot, lower ? kLowerFloor : 0, foot, foot};
        const bool raised = props_.find_spot(x + (upon.part.left + upon.part.right) / 2.0, foot - 1, lower, spot);
        SolidFaces faces;
        add_solids(&upon.part, 1, {x, spot.y + (raised ? 1 : 0), spot.z, x + static_cast<double>(Props::kOverhead), y, upon.part.foot, 0},
                   faces);
        if (raised) faces.feet.clear();
        add_faces(faces, {!lower ? Props::kOnUpper : cover ? Props::kReachingUp : Props::kOnLower, std::max(row_of(spot.order), row + 1),
                          kBodyTurn, spot.order + 0.5, 0});
    }
}

// --- In order --------------------------------------------------------------------------------------------------------

void PropBuilder::finish(const Meadow& meadow) {
    // Faces of one kind do not overlap, except where a copy at the room's edge meets the room. There the place decides.
    std::sort(faces_.begin(), faces_.end(), [](const Face& a, const Face& b) {
        const auto key = [](const Face& face) {
            const Order& at = face.order;
            return std::make_tuple(at.kind, at.group, at.row, at.foot == at.row ? 0 : at.foot, at.turn, at.y, at.x, face.first);
        };
        return key(a) < key(b);
    });
    constexpr int kRows = static_cast<int>(kTile / Props::kRow);  // of one tile
    const int tiles = props_.height + kTallest;
    props_.rows = tiles * kRows;
    props_.corners.reserve(corners_.size() + meadow.corners.size());
    props_.starts.reserve(static_cast<size_t>(int{Props::kKinds} * Props::kGroups * props_.rows + 1));
    auto face = faces_.begin();
    for (int kind = 0; kind < Props::kKinds; kind++) {
        for (int group = 0; group < Props::kGroups; group++) {
            for (int row = 0; row < props_.rows; row++) {
                props_.starts.push_back(count_quads());
                const auto is_here = [&](const Order& at) { return at.kind == kind && at.group == group && std::clamp(at.row, 0, tiles - 1) * kRows == row; };
                for (; face != faces_.end() && is_here(face->order); ++face) put_face(*face);
                if (kind == Props::kPlants) put_meadow(meadow, group, row);
            }
        }
    }
    props_.starts.push_back(count_quads());
}

void PropBuilder::put_face(const Face& face) {
    const Order& at = face.order;
    if (at.foot != at.row) {
        // The walls of houses come one after another.
        const double order = props_.y + at.row * kTile, foot = props_.y + at.foot * kTile;
        std::vector<Props::Wall>& walls = props_.walls;
        if (walls.empty() || walls.back().group != at.group || walls.back().order != order || walls.back().foot != foot) {
            walls.push_back({at.group, order, foot, count_quads(), 0});
        }
        walls.back().count += face.count / 4;
    }
    props_.corners.insert(props_.corners.end(), &corners_[face.first], &corners_[face.first] + face.count);
}

// The rows of a meadow are as wide. Those that stand before somebody come later than other scenery would.
void PropBuilder::put_meadow(const Meadow& meadow, int group, int row) {
    static_assert(Meadow::kRow == Props::kRow);
    constexpr int kLater = static_cast<int>(Meadow::kInFront / Meadow::kRow);
    const Meadow::Layer layer = group == Props::kOnLower ? Meadow::kOnLower : group == Props::kOnUpper ? Meadow::kOnUpper : group == Props::kOnWalls ? Meadow::kOnWalls : Meadow::kLayers;
    if (layer == Meadow::kLayers) return;
    const Props::Range range = meadow.in_row(layer, row - kLater);
    const Corner* const first = meadow.corners.data() + range.first * 4;
    props_.corners.insert(props_.corners.end(), first, first + range.count * 4);
}

}  // namespace beyond
