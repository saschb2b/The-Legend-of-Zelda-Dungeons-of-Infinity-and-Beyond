#include "view/door_drawing.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"

namespace beyond {

namespace {

// Of the drawing of a door: from one side of the opening to the other, and down to the floor.
constexpr double kLeft = 5.5, kRight = 26.5, kOver = 7, kBelow = 24.2, kBeamTall = kBeamRows * Carving::kCell;
constexpr double kInside = -3, kShaded = 5;  // so far behind the wall a leaf hangs, and so much of it lies in the shade of the beam
constexpr float kPace = 1 / 14.0f, kHalfWay = 0.55f;

float eased(float part) { return part * part * (3 - 2 * part); }

// Turns around an axis through a place. `axis` is one long.
Matrix turned(const WallFrame::Place& place, const WallFrame::Place& axis, double angle) {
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
Matrix narrowed(const WallFrame::Place& place, double size) {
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

void DoorDrawing::update() {
    leaves_.erase(std::remove_if(leaves_.begin(), leaves_.end(), [](const Leaf& leaf) { return !leaf.seen; }), leaves_.end());
    for (Leaf& leaf : leaves_) leaf.seen = false;
    for (const bool upper : {false, true}) {
        each(upper, [&](const RoomModel&, const Doorway& doorway) { move(doorway.door); });
    }
}

void DoorDrawing::move(const Door& door) {
    const bool locked = door.status == Door::kLocked || door.status == Door::kHalfLocked, half = door.status == Door::kHalfClosed ||
        door.status == Door::kHalfLocked, shut = door.status == Door::kClosed || door.status == Door::kLocked;
    const float wanted = shut ? 0 : half ? kHalfWay : 1;
    const auto found = std::find_if(leaves_.begin(), leaves_.end(), [&](const Leaf& leaf) { return leaf.door == door.id; });
    if (found == leaves_.end()) {
        leaves_.push_back({door.id, locked, wanted, true});
        return;
    }
    found->seen = true;
    if (shut || half) found->locked = locked;
    found->open = std::clamp(wanted, found->open - kPace, found->open + kPace);
}

const DoorDrawing::Leaf* DoorDrawing::leaf_of(const Doorway& doorway) const {
    const auto found = std::find_if(leaves_.begin(), leaves_.end(), [&](const Leaf& leaf) { return leaf.door == doorway.door.id; });
    return found != leaves_.end() && found->open < 1 && doorway.look == DoorLook::kFramed ? &*found : nullptr;
}

void DoorDrawing::lay(const Atlas& atlas) {
    const TileSet* const set = rooms_.tile_set();
    bool begun = false;
    const auto draw = [&](const RoomModel&, const Doorway& doorway) {
        const Leaf* const leaf = leaf_of(doorway);
        if (!leaf || !leaf->is_moving() || !set) return;
        if (!begun) atlas.use(graphics_, Atlas::kOverhead);
        begun = true;
        const WallFrame::Side side = doorway.frame.side();
        const Tiles& first = (leaf->locked ? kLocks : kShutters)[side];
        // All of its drawing but the beam
        const int columns = doorway.is_turned() ? 2 : 4, rows = 6 - columns;
        const double left = doorway.door.x + (side == WallFrame::kWest ? kTile : 0), top = doorway.door.y + (side == WallFrame::kNorth ? kTile : 0);
        for (int at = 0; at < columns * rows; at++) {
            const int column = at % columns, row = at / columns;
            const int number = (kKindsTop + doorway.kind * kKindRows + first.line + row) * Sheet::kColumns + first.column + column;
            float u[4], v[4];
            if (!set->find(static_cast<uint32_t>(number), 0, u, v)) continue;
            const float x = static_cast<float>(left + column * kTile), y = static_cast<float>(top + row * kTile), tile = static_cast<float>(kTile);
            Vertex* const corner = graphics_.quads(1, set->texture);
            for (int i = 0; i < 4; i++) corner[i] = {x + (i == 1 || i == 2 ? tile : 0), y + (i > 1 ? tile : 0), 0xffffffff, u[i], v[i]};
        }
    };
    each(false, draw);
    each(true, draw);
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
            const Area area = Atlas::area(Atlas::kOverhead);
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
    const Colour next = (mood.ambient + mood.key * 0.55f) * mood.exposure;
    put(graphics_, "Stands", {static_cast<float>(door.x), static_cast<float>(door.y), 0});
    put(graphics_, "Side", {static_cast<float>(start + kLeft), static_cast<float>(start + kRight), static_cast<float>(out), static_cast<float>(foot.z)});
    put(graphics_, "Out", {static_cast<float>(door.across), static_cast<float>(door.down), door.lit ? 1.0f : 0.0f, doorway.look == DoorLook::kExit ? 1.0f : 0.0f});
    put(graphics_, "Post", {static_cast<float>(start), static_cast<float>(Door::kDeep / (top.z - foot.z))});
    put(graphics_, "Next", next);
    const WallMeshes::Mesh& mesh = meshes_.opening(doorway.frame, {static_cast<float>(kLeft), static_cast<float>(kOver), static_cast<float>(kRight), static_cast<float>(kBelow)});
    graphics_.draw_mesh(mesh.number, 0, mesh.faces(), frame.flat);
}

// --- What closes it --------------------------------------------------------------------------------------------------

bool DoorDrawing::has_leaves(bool upper) const {
    bool found = false;
    each(upper, [&](const RoomModel&, const Doorway& doorway) { found = found || leaf_of(doorway); });
    return found;
}

void DoorDrawing::draw_leaves(const Frame& frame, bool upper) {
    const Look look(graphics_, shaders_, frame);
    each(upper, [&](const RoomModel& room, const Doorway& doorway) {
        const Leaf* const leaf = leaf_of(doorway);
        if (!leaf) return;
        look.put_room(frame.lighting.room(room.index), room.present);
        meshes_.put_place(doorway.frame, frame.atlas);
        if (leaf->locked) draw_halves(frame, doorway, *leaf);
        else draw_shutter(frame, doorway, *leaf);
    });
    look.put_scenery();
}

// It goes up into the wall. What is behind the beam cannot be seen.
void DoorDrawing::draw_shutter(const Frame& frame, const Doorway& doorway, const Leaf& leaf) {
    const WallMeshes::Mesh& mesh = meshes_.carving(door_shutter(doorway.kind), doorway.frame, {0, kBeamTall, kInside, 1, 0, 255, kShaded});
    const double up = eased(leaf.open) * kPostRows * Carving::kCell;
    const int hidden = static_cast<int>(up / Carving::kCell);
    if (hidden >= kPostRows) return;
    if (up > 0) {
        const WallFrame::Place here = doorway.frame.at(0, 0, 0), there = doorway.frame.at(0, -up, 0);
        put(graphics_, "Stands", {static_cast<float>(doorway.door.x + there.x - here.x), static_cast<float>(doorway.door.y + there.y - here.y),
                                  static_cast<float>(there.z - here.z)});
    }
    graphics_.draw_mesh(mesh.number, 0, mesh.ends[static_cast<size_t>(kPostRows - 1 - hidden)], frame.flat);
}

void DoorDrawing::draw_halves(const Frame& frame, const Doorway& doorway, const Leaf& leaf) {
    constexpr double kHinge = 4, kWidest = 1.45;
    constexpr int kMiddle = 8;
    const double angle = eased(leaf.open) * kWidest;
    for (const bool right : {false, true}) {
        const CarvingSpot spot{0, kBeamTall, kInside, 1, right ? kMiddle : 0, right ? 2 * kMiddle : kMiddle - 1, kShaded};
        const WallMeshes::Mesh& mesh = meshes_.carving(door_lock(doorway.kind), doorway.frame, spot);
        const WallFrame::Place hinge = doorway.frame.at(right ? Door::kWide - kHinge : kHinge, kBeamTall, kInside), axis = doorway.frame.way(0, 1, 0);
        // In a wall at the side the half that is closer goes behind it, and nothing would hide it there. From here it looks narrower.
        const bool goes_behind = doorway.frame.side() == (right ? WallFrame::kEast : WallFrame::kWest);
        const Matrix moved = goes_behind ? narrowed(hinge, std::cos(angle)) : turned(hinge, axis, right ? -angle : angle);
        if (angle > 0) graphics_.set_matrix(Graphics::kWorld, moved);
        graphics_.draw_mesh(mesh.number, 0, mesh.faces(), frame.flat);
    }
    if (angle > 0) graphics_.set_matrix(Graphics::kWorld, {});
}

}  // namespace beyond
