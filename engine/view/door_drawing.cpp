#include "view/door_drawing.h"

#include <algorithm>
#include <cmath>

#include "view/hangings.h"
#include "view/shader_tools.h"
#include "view/shadows.h"
#include "view/stage.h"
#include "view/wall_styles.h"

namespace beyond {

namespace {

// Of the drawing of a door: from one side of the opening to the other, and down to the floor.
constexpr double kLeft = 5.5, kRight = 26.5, kOver = 7, kOverAside = 5, kOverLow = 4, kBelow = 24.2;

// Turns around an axis through a place. `axis` is one long.
Matrix turned(const Vector& place, const Vector& axis, double angle) {
    const double cosine = std::cos(angle), sine = std::sin(angle), rest = 1 - cosine;
    const double a[3] = {axis.x, axis.y, axis.z}, from[3] = {place.x, place.y, place.z};
    const double cross[3][3] = {{0, a[2], -a[1]}, {-a[2], 0, a[0]}, {a[1], -a[0], 0}};  // of the axis with x, y and z
    Matrix matrix;
    double moved[3] = {from[0], from[1], from[2]};
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            const double part = (row == column ? cosine : 0) + a[row] * a[column] * rest + cross[row][column] * sine;
            matrix.at[row * 4 + column] = static_cast<float>(part);
            moved[column] -= from[row] * part;
        }
    }
    for (int i = 0; i < 3; i++) matrix.at[12 + i] = static_cast<float>(moved[i]);
    return matrix;
}

// Everything gets narrower from north to south, towards a place.
Matrix narrowed(const Vector& place, double size) {
    Matrix matrix;
    matrix.at[5] = static_cast<float>(size);
    matrix.at[13] = static_cast<float>(place.y * (1 - size));
    return matrix;
}

// The tiles of a leaf in the sheet: the first of them for each wall.
struct Tiles {
    int column, line;
};
constexpr Tiles kShutters[] = {{70, 4}, {78, 4}, {78, 0}, {82, 0}}, kLocks[] = {{86, 0}, {86, 4}, {90, 0}, {94, 0}};
constexpr int kKindsTop = 4, kKindRows = 6;
constexpr char kLeaves = 0;  // its address stands for them among the models on walls

}  // namespace

void DoorDrawing::close() {
    meshes_.close();
    leaves_.clear();
}

template <typename Visit>
void DoorDrawing::each(bool upper, Visit&& visit) const {
    rooms_.each([&](const RoomModel& room) {
        for (const Doorway& doorway : room.doorways) {
            if (doorway.on_wall && doorway.door.lower != upper) visit(room, doorway);
        }
    });
}

// --- How far they are open -------------------------------------------------------------------------------------------

void DoorDrawing::update(int passed) {
    if (floor_ != rooms_.floor()) meshes_.close();
    floor_ = rooms_.floor();
    leaves_.erase(std::remove_if(leaves_.begin(), leaves_.end(), [](const Leaf& leaf) { return !leaf.seen; }), leaves_.end());
    for (Leaf& leaf : leaves_) leaf.seen = false;
    for (const bool upper : {false, true}) {
        each(upper, [&](const RoomModel&, const Doorway& doorway) { move(doorway.door, passed); });
    }
}

void DoorDrawing::move(const Door& door, int passed) {
    const auto found = std::find_if(leaves_.begin(), leaves_.end(), [&](const Leaf& leaf) { return leaf.door == door.id; });
    if (found == leaves_.end()) {
        leaves_.push_back({door.id, DoorMotion(door.status), true});
        return;
    }
    found->seen = true;
    found->motion.go(door.status, passed);
}

const DoorDrawing::Leaf* DoorDrawing::leaf_of(const Doorway& doorway) const {
    const auto found = std::find_if(leaves_.begin(), leaves_.end(), [&](const Leaf& leaf) { return leaf.door == doorway.door.id; });
    return found != leaves_.end() && !found->motion.is_open() && doorway.look == DoorLook::kFramed ? &*found : nullptr;
}

void DoorDrawing::lay(const Atlas& atlas, Structure& structure, bool upper) {
    const TileSet* const set = rooms_.tile_set();
    bool begun = false;
    each(upper, [&](const RoomModel&, const Doorway& doorway) {
        const Leaf* const leaf = leaf_of(doorway);
        if (!leaf || !leaf->motion.is_moving() || !set) return;
        if (!begun) atlas.use(graphics_, Atlas::kOverhead);
        begun = true;
        const WallFrame::Side side = doorway.frame.side();
        const Tiles& first = (leaf->motion.is_locked() ? kLocks : kShutters)[side];
        // All of its drawing but the beam
        const bool turned = doorway.is_turned();
        const int columns = turned ? 2 : 4, rows = 6 - columns;
        const double left = doorway.door.x + (side == WallFrame::kWest ? kTile : 0), top = doorway.door.y + (side == WallFrame::kNorth ? kTile : 0);
        structure.leave(Atlas::kOverhead, {static_cast<float>(left), static_cast<float>(top), static_cast<float>(left + columns * kTile), static_cast<float>(top + rows * kTile)});
        for (int at = 0; at < columns * rows; at++) {
            const int column = at % columns, row = at / columns;
            const int number = (kKindsTop + doorway.kind * kKindRows + first.line + row) * Sheet::kColumns + first.column + column;
            float u[4], v[4];
            if (!set->find(static_cast<uint32_t>(number), 0, u, v)) continue;
            const float x = static_cast<float>(left + column * kTile), y = static_cast<float>(top + row * kTile), tile = static_cast<float>(kTile);
            Vertex* const corner = graphics_.quads(1, set->texture);
            for (int i = 0; i < 4; i++) corner[i] = {x + (i == 1 || i == 2 ? tile : 0), y + (i > 1 ? tile : 0), 0xffffffff, u[i], v[i]};
        }
    });
}

// --- The way ---------------------------------------------------------------------------------------------------------

void DoorDrawing::draw_ways(const Frame& frame, bool upper) {
    bool begun = false;
    const Look look(graphics_, shaders_, frame);
    each(upper, [&](const RoomModel& room, const Doorway& doorway) {
        if (!begun) {
            graphics_.set_matrix(Graphics::kView, frame.camera.ground());
            graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
            graphics_.set_matrix(Graphics::kWorld, {});
            graphics_.set_filter(true);
            graphics_.set_blend_factors(2, 6, 1, 2);
            graphics_.set_shader(shaders_[ShaderSet::kWay]);
            look.put_lamps();
            look.put_flat(upper ? Atlas::kUpper : Atlas::kLower, frame.density);
            const Area area = frame.atlas.area(Atlas::kOverhead);
            put(graphics_, "Frames", {static_cast<float>(area.x), static_cast<float>(area.y)});
        }
        begun = true;
        look.put_room(frame.lighting.room(room.index), room.present);
        draw_way(frame, doorway);
    });
    if (!begun) return;
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
}

void DoorDrawing::draw_way(const Frame& frame, const Doorway& doorway) {
    const Door& door = doorway.door;
    const WallFrame::Place foot = doorway.frame.at(Door::kWide / 2, Door::kDeep, 0), top = doorway.frame.at(Door::kWide / 2, 0, 0);
    const double start = door.across ? door.y : door.x, out = foot.x * door.across + foot.y * door.down;
    const Mood& mood = frame.lighting.room_at(foot.x, foot.y - 4 * door.down).mood;
    Colour next = door.lit ? (mood.ambient + mood.key * 0.55f) * mood.exposure : Colour{};
    float comes = next.red > 0 ? 1.0f : 0.0f;
    for (const Stage::Way& way : frame.stage.ways) {
        if (way.door != door.id) continue;
        next = next + way.light;
        comes = 1 + std::min(way.light.green * 1.2f, 1.0f);
    }
    put(graphics_, "Side", {static_cast<float>(start + kLeft), static_cast<float>(start + kRight), static_cast<float>(out), static_cast<float>(foot.z)});
    const float stairs = doorway.look == DoorLook::kExit ? 1.0f : door.status == Door::kEntrance ? 2.0f : 0.0f;
    put(graphics_, "Out", {static_cast<float>(door.across), static_cast<float>(door.down), comes, stairs});
    put(graphics_, "Post", {static_cast<float>(start), static_cast<float>(Door::kDeep / (top.z - foot.z))});
    put(graphics_, "Next", next);
    // The game's pictures are dark in a dark room, and stairs have none.
    const float shown = frame.lighting.shown_at(foot.x - 4 * door.across, foot.y - 4 * door.down);
    const uint32_t stone = wall_colour(doorway.kind, 2);
    put(graphics_, "Stair", {static_cast<float>(stone >> 16) / 255, static_cast<float>(stone >> 8 & 255) / 255, static_cast<float>(stone & 255) / 255, shown});
    draw_opening(frame, doorway);
}

void DoorDrawing::draw_opening(const Frame& frame, const Doorway& doorway) {
    put(graphics_, "Stands", {static_cast<float>(doorway.door.x), static_cast<float>(doorway.door.y), 0});
    const double over = doorway.is_turned() ? kOverAside : doorway.frame.is_near() ? kOverLow : kOver;
    const WallMeshes::Mesh& mesh = meshes_.opening(doorway.frame, {static_cast<float>(kLeft), static_cast<float>(over), static_cast<float>(kRight), static_cast<float>(kBelow)});
    graphics_.draw_mesh(mesh.number, 0, mesh.faces(), frame.flat);
}

void DoorDrawing::draw_openings(const Frame& frame) {
    for (const bool upper : {false, true}) {
        each(upper, [&](const RoomModel&, const Doorway& doorway) { draw_opening(frame, doorway); });
    }
}

// --- What closes it --------------------------------------------------------------------------------------------------

template <typename Visit>
void DoorDrawing::each_leaf(Props::Group group, Visit&& visit) const {
    for (const bool upper : {false, true}) {
        each(upper, [&](const RoomModel& room, const Doorway& doorway) {
            const Leaf* const leaf = leaf_of(doorway);
            if (leaf && group_on_wall(doorway.frame, room.relief, !upper) == group) visit(room, doorway, *leaf);
        });
    }
}

bool DoorDrawing::has_leaves(Props::Group group) const {
    bool found = false;
    each_leaf(group, [&](const RoomModel&, const Doorway&, const Leaf&) { found = true; });
    return found;
}

void DoorDrawing::draw_leaves(const Frame& frame, Props::Group group, RoomModels::Which which) {
    const Look look(graphics_, shaders_, frame);
    each_leaf(group, [&](const RoomModel& room, const Doorway& doorway, const Leaf& leaf) {
        if (!RoomModels::counts(room, group, which)) return;
        look.put_room(frame.lighting.room(room.index), room.present);
        frame.shadows.put_there(frame, room, !doorway.door.lower, Shadows::kFromBodies);
        meshes_.put_place(doorway.frame, frame.atlas);
        if (leaf.motion.is_locked()) draw_halves(frame, doorway, leaf);
        else draw_shutter(frame, doorway, leaf);
    });
    look.put_scenery();
}

const WallMeshes::Mesh& DoorDrawing::mesh_of(const Doorway& doorway, DoorLeaf::Part part, int line) {
    const bool fine = is_full(shaders_.quality());
    const int shape = ((line * DoorLeaf::kParts + part) * kFloorKinds + doorway.kind) * 2 + fine;
    return meshes_.model(&kLeaves, shape, doorway.frame, [&](const WallFrame& own, std::vector<Corner>& corners) {
        ModelSpace space = leaf_space(own);
        space.u += static_cast<double>(Props::kOverhead);
        Modeller model(space, fine, corners);
        build_door_leaf(model, {doorway.kind, part, own.side()});
        if (line > 0) cut_leaf(corners, space, line);
    });
}

// It goes up into the wall behind the lintel, and what would come out over that is cut off, a little more with every step.
void DoorDrawing::draw_shutter(const Frame& frame, const Doorway& doorway, const Leaf& leaf) {
    constexpr int kHidden = 9, kStep = 2;
    const double up = leaf.motion.raised(early_) * DoorLeaf::kHigh;
    const int steps = std::max(static_cast<int>(std::ceil((up - kHidden) / kStep)), 0);
    const WallMeshes::Mesh& mesh = mesh_of(doorway, DoorLeaf::kShutter, steps * kStep);
    if (up > 0) {
        const Vector moved = leaf_space(doorway.frame).down * -up;
        put(graphics_, "Stands", {static_cast<float>(doorway.door.x + moved.x), static_cast<float>(doorway.door.y + moved.y), static_cast<float>(moved.z)});
    }
    graphics_.draw_mesh(mesh.number, 0, mesh.faces(), frame.flat);
}

void DoorDrawing::draw_halves(const Frame& frame, const Doorway& doorway, const Leaf& leaf) {
    constexpr double kWidest = 1.45;
    const double angle = leaf.motion.swung(early_) * kWidest;
    if (!leaf.motion.is_moving()) {
        const WallMeshes::Mesh& mesh = mesh_of(doorway, DoorLeaf::kLocked);
        graphics_.draw_mesh(mesh.number, 0, mesh.faces(), frame.flat);
        return;
    }
    const ModelSpace space = leaf_space(doorway.frame);
    for (const bool right : {false, true}) {
        const WallMeshes::Mesh& mesh = mesh_of(doorway, right ? DoorLeaf::kRightHalf : DoorLeaf::kLeftHalf);
        const Vector hinge = space.place({right ? Door::kWide - DoorLeaf::kHinge : DoorLeaf::kHinge, DoorLeaf::kHigh, 0});
        // In a wall at a side they would go behind it, and nothing would hide them there. From here they look narrower.
        graphics_.set_matrix(Graphics::kWorld, doorway.is_turned() ? narrowed(hinge, std::cos(angle)) : turned(hinge, unit(space.down), right ? -angle : angle));
        graphics_.draw_mesh(mesh.number, 0, mesh.faces(), frame.flat);
    }
    if (leaf.motion.drops_lock()) {
        const DoorMotion::Lock lock = leaf.motion.lock(early_);
        const WallMeshes::Mesh& mesh = mesh_of(doorway, DoorLeaf::kLock);
        Matrix matrix = turned(space.place({DoorLeaf::kCornerX, DoorLeaf::kCornerY, 0}), unit(space.out), lock.turn);
        const Vector moved = space.down * lock.down;
        matrix.at[12] += static_cast<float>(moved.x);
        matrix.at[13] += static_cast<float>(moved.y);
        matrix.at[14] += static_cast<float>(moved.z);
        graphics_.set_matrix(Graphics::kWorld, matrix);
        graphics_.draw_mesh(mesh.number, 0, mesh.faces(), frame.flat);
    }
    graphics_.set_matrix(Graphics::kWorld, {});
}

}  // namespace beyond
