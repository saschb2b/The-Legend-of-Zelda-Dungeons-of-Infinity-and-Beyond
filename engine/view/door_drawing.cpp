#include "view/door_drawing.h"

#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/closed_walls.h"
#include "view/gate_arch.h"
#include "view/gate_vault.h"
#include "view/hangings.h"
#include "view/in_depth.h"
#include "view/pilasters.h"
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

// Only the parts that can move, and the plane in the opening. The vault itself can be in sight long after its mouth has gone.
bool sees_gate(const TiltedCamera& camera, const Door& door) {
    constexpr double kAbove = kGateCornice * kGateSize + 2;
    const double more = 14 + camera.leaning().back(kAbove);
    return camera.sees({static_cast<float>(door.x - more), static_cast<float>(door.y - more),
                        static_cast<float>(door.x + Door::kWide + more), static_cast<float>(door.y + Door::kWide + more)}, door.lower ? kLowerFloor - 1 : -1, kAbove);
}

// The front of a leaf is set back from the middle of the foot of the wall (door_leaves.cpp).
ModelSpace leaf_of_frame(const WallFrame& frame, const Door& door) {
    const ModelSpace space = leaf_space(frame);
    return door.gate ? space.sized({16, DoorLeaf::kHigh, 1.6}, door.scale()) : space;
}

// The door of the next room to the same way.
bool is_other_end(const Door& door, const Door& other) {
    const Door::Middle middle = door.middle(), its = other.middle();
    return other.across == -door.across && other.down == -door.down && std::fabs(middle.x - its.x) + std::fabs(middle.y - its.y) < 1;
}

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

const RoomModel* DoorDrawing::room_of(const Door& door) const { return rooms_.room_at(door.x + Door::kWide / 2 - door.across * Door::kDeep, door.y + Door::kDeep / 2 - door.down * Door::kDeep); }

bool DoorDrawing::is_walked(const Door& door, double x, double y, double before) const {
    const int out = door.across + door.down;
    const double face = (door.across ? door.x : door.y) + (out < 0 ? Door::kDeep : 0), deep = out * ((door.across ? x : y) - face);
    return deep > -before && deep < door.length() && std::fabs((door.across ? y - door.y : x - door.x) - Door::kWide / 2) < Door::kWide / 2;
}

void DoorDrawing::walk(const Follower::Way& way, const TiltedCamera::Way& eye, double x, double y, int passed) {
    constexpr float kComes = 1 / 12.0f, kOpens = 1 / 6.0f, kGoes = 1 / 20.0f;  // the second one: an illusion, right before him
    constexpr double kLeast = 0.02, kOverIt = 30, kTouches = 6;                // no wall lets him so near
    const double eye_x = static_cast<double>(eye.x), eye_y = static_cast<double>(eye.y);
    const Door* found = nullptr;
    for (const Door& door : rooms_.doors()) {
        const Door::Middle middle = door.middle();
        const bool goes = way.much > kLeast && way.out > 0 && std::fabs(middle.x - way.x) + std::fabs(middle.y - way.y) < 1;
        const bool sees = is_walked(door, eye_x, eye_y) && static_cast<double>(eye.z) < (door.lower ? kLowerFloor : 0) + (door.vaulted ? gate_high(kGateSize) : kOverIt);
        if (!found && (goes || sees || is_walked(door, x, y, door.secret ? kTouches : 0))) found = &door;
    }
    if (found) walked_ = *found;
    open_ = std::clamp(open_ + (!found ? -kGoes : found->secret ? kOpens : kComes) * static_cast<float>(passed), 0.0f, 1.0f);
    illusion_.on_wall = false;
    const RoomModel* const room = walked_.secret && open_ > 0 ? room_of(walked_) : nullptr;
    if (!room) return;
    illusion_.door = walked_;
    illusion_.on_wall = find_frame(walked_, room->relief, illusion_.frame);
    for (const Doorway& other : room->doorways) illusion_.kind = other.kind;
}

bool DoorDrawing::has_hole(Hole& hole) const {
    constexpr double kBefore = 4;
    if (!illusion_.on_wall) return false;
    const Door& door = illusion_.door;
    const WallFrame::Place foot = illusion_.frame.at(Door::kWide / 2, Door::kDeep, 0), top = illusion_.frame.at(Door::kWide / 2, illusion_.frame.is_low() ? kOverLow : kOver, 0);
    const auto reach = [&](double face, int out, double middle, float& from, float& to) {
        const double near = face - out * kBefore;
        from = static_cast<float>(std::min(near, middle)), to = static_cast<float>(std::max(near, middle));
    };
    hole.place = {static_cast<float>(door.x + kLeft), static_cast<float>(door.y + kLeft), static_cast<float>(door.x + kRight), static_cast<float>(door.y + kRight)};
    if (door.across) reach(foot.x, door.across, door.middle().x, hole.place.left, hole.place.right);
    else reach(foot.y, door.down, door.middle().y, hole.place.top, hole.place.bottom);
    hole.across = door.across != 0;
    hole.low = foot.z;
    // As with all others below an upper floor the wall is open up to that (closed_walls.h).
    hole.high = std::max(top.z - foot.z, door.lower ? -static_cast<double>(kLowerFloor) : 0.0);
    hole.much = open_;
    return true;
}

void DoorDrawing::draw_ways(const Frame& frame, const Structure& structure, bool upper) {
    bool begun = false;
    const Look look(graphics_, shaders_, frame);
    const auto draw = [&](const RoomModel& room, const Doorway& doorway) {
        if (doorway.door.vaulted && open_ <= 0 && !sees_gate(frame.camera, doorway.door)) return;
        if (!begun) {
            graphics_.set_matrix(Graphics::kView, frame.camera.ground());
            graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
            graphics_.set_matrix(Graphics::kWorld, {});
            graphics_.set_filter(true);
            graphics_.set_blend_factors(2, 6, 1, 2);
            graphics_.set_shader(shaders_[ShaderSet::kWay]);
            look.put_lamps();
            if (AllAround::is_on()) look.put_patterns();
            look.put_flat(upper ? Atlas::kUpper : Atlas::kLower, frame.density);
            structure.put(frame.atlas, upper ? Atlas::kUpper : Atlas::kLower);
            const Area area = frame.atlas.area(Atlas::kOverhead);
            put(graphics_, "Frames", {static_cast<float>(area.x), static_cast<float>(area.y)});
            put(graphics_, "Around", AllAround::is_on() ? 1.0f : 0.0f);
        }
        begun = true;
        look.put_room(frame.lighting.room(room.index), room.present);
        draw_way(frame, room, doorway);
    };
    each(upper, draw);
    if (const RoomModel* const room = illusion_.on_wall && walked_.lower != upper ? room_of(walked_) : nullptr) draw(*room, illusion_);
    if (!begun) return;
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
}

void DoorDrawing::draw_way(const Frame& frame, const RoomModel& room, const Doorway& doorway) {
    const Door& door = doorway.door;
    const WallFrame::Place foot = doorway.frame.at(Door::kWide / 2, Door::kDeep, 0), top = doorway.frame.at(Door::kWide / 2, 0, 0);
    const double start = door.across ? door.y : door.x, out = foot.x * door.across + foot.y * door.down;
    const auto& here = frame.lighting.room_at(foot.x, foot.y - 4 * door.down);
    const auto& there = door.gate && door.beyond >= 0 ? frame.lighting.room(door.beyond) : here;
    const Mood& mood = there.index == door.beyond && door.gate ? there.mood : here.mood;
    const double across = (door.across ? Door::kDeep : Door::kWide) / 2.0, down = (door.across ? Door::kWide : Door::kDeep) / 2.0;
    Colour next = door.lit ? both((mood.ambient + mood.key * 0.55f) * mood.exposure, frame.stage.tint_at(door.x + across, door.y + down)) : Colour{};
    Colour threshold;
    bool is_lit = next.red > 0;
    float falls = 0;  // how much of that light falls through into this room, for an eye that sees all of the way
    for (const Stage::Way& way : frame.stage.ways) {
        if (way.door != door.id) continue;
        threshold = way.threshold;
        next = next + way.light;
        is_lit = true;
        falls = std::min(way.light.green * 1.2f, 1.0f);
    }
    const Colour outside = AllAround::is_on() ? daylight_behind(frame, room, door) : Colour{};
    if (outside.green > 0) next = outside, is_lit = true, falls = 1;
    // The end of the way is as light as a floor in the light, and no lamp. It comes and goes with the room of the door.
    if (!AllAround::is_on()) next = next * (room.present / std::max({next.red, next.green, next.blue, 1.0f})), falls = 0;
    put(graphics_, "Shine", outside);
    put(graphics_, "Boards", AllAround::is_on() && room.is_house ? 1.0f : 0.0f);
    const bool is_broken = AllAround::is_on() && (doorway.look == DoorLook::kBreach || doorway.look == DoorLook::kBlown);
    put(graphics_, "Broken", is_broken ? 1.0f : 0.0f);
    const double half = gate_cut(door.scale()), left = door.gate ? 16 - half : kLeft, right = door.gate ? 16 + half : kRight;
    if (door.gate) {
        // Only the light of a known ordinary room can describe the far wall. No furniture or people are drawn there.
        const bool tells = door.lit && door.status == Door::kOpen && !door.secret && rooms_.level().can_show_light(door.beyond) &&
            !frame.lighting.is_lair(door.beyond);
        if (!tells) next = {}, is_lit = false, falls = 0;
        put(graphics_, "Gate", {static_cast<float>(gate_mouth(door.scale())), static_cast<float>(gate_high(door.scale())), static_cast<float>(door.length())});
    }
    put(graphics_, "Side", {static_cast<float>(start + left), static_cast<float>(start + right), static_cast<float>(out), static_cast<float>(foot.z)});
    // Through the hole in the castle's wall he came in on the level.
    const float stairs = doorway.look == DoorLook::kExit ? 1.0f : door.status == Door::kEntrance && !is_broken ? 2.0f : 0.0f;
    put(graphics_, "Out", {static_cast<float>(door.across), static_cast<float>(door.down), is_lit ? 1.0f + falls : 0.0f, stairs});
    put(graphics_, "Lintel", {static_cast<float>(doorway.lintel.out), static_cast<float>(doorway.lintel.up)});
    put(graphics_, "Post", {static_cast<float>(start), static_cast<float>(Door::kDeep / (top.z - foot.z))});
    put(graphics_, "Next", next);
    if (!AllAround::is_on()) put(graphics_, "Threshold", doorway.look == DoorLook::kFramed ? threshold * room.present : Colour{});
    // The game's pictures are dark in a dark room, and stairs have none.
    const float shown = frame.lighting.shown_at(foot.x - 4 * door.across, foot.y - 4 * door.down);
    const uint32_t stone = wall_colour(doorway.kind, 2);
    put(graphics_, "Stair", {static_cast<float>(stone >> 16) / 255, static_cast<float>(stone >> 8 & 255) / 255, static_cast<float>(stone & 255) / 255, shown});
    // One sees all of it from both of its ends.
    const Door::Middle middle = door.middle(), walked = walked_.middle();
    const bool is_open = AllAround::is_on() && open_ > 0 && std::fabs(middle.x - walked.x) + std::fabs(middle.y - walked.y) < 1;
    if (is_open) {
        // What is around him stays as light as it is while one of the rooms goes and the other one comes.
        const Look look(graphics_, shaders_, frame);
        look.put_room(frame.lighting.room(room.index), 1);
        draw_model(frame, room, doorway);
        look.put_room(frame.lighting.room(room.index), room.present);
    }
    put(graphics_, "Shut", is_open ? 1 - open_ : 1.0f);
    if (door.secret || (is_open && open_ >= 1)) return;
    if (door.gate && door.vaulted) put(graphics_, "Around", 4.0f);
    draw_opening(frame, doorway);
    if (door.gate && door.vaulted) put(graphics_, "Around", 1.0f);
}

// The door of a house: from above one only sees its back.
Colour DoorDrawing::daylight_behind(const Frame& frame, const RoomModel& room, const Door& door) const {
    if (!room.is_house || !room.has_door || door.down <= 0 || has_other(door)) return {};
    return std::fabs(room.door_x - door.middle().x) < Door::kWide / 2 ? frame.lighting.daylight_in(room, 1) : Colour{};
}

// Whether the way through a door leads to another one.
bool DoorDrawing::has_other(const Door& door) const {
    const std::vector<Door>& all = rooms_.doors();
    return std::any_of(all.begin(), all.end(), [&](const Door& other) { return is_other_end(door, other); });
}

// Its floor, both sides and the ceiling, up to the middle between the rooms. As long as nobody sees the other one it goes on as far as that, and ends in the
// dark. Around it the wall is solid: from over it one sees stone, and as much where the wall is cut away before an eye that is still in it. Beside that the
// walls of the room go on.
void DoorDrawing::draw_model(const Frame& frame, const RoomModel& room, const Doorway& doorway) {
    static constexpr char kModel = 0;
    constexpr double kLongest = 8, kUp = 0.2, kStone = 40, kUnder = 1, kLeast = 24;
    constexpr int kStones = 5;
    enum Part { kInside, kAround, kEnd, kFirstSide, kOtherSide, kParts };
    const Door& door = doorway.door;
    bool has_next = false;  // whether that one has a model of the other half
    float its_light = 0;
    each(!door.lower, [&](const RoomModel& behind, const Doorway& other) {
        if (is_other_end(door, other.door)) has_next = true, its_light = frame.lighting.room(behind.index).open * behind.present;
    });
    const bool leads_on = has_next || has_other(door);  // also while that room falls asleep behind him
    const WallFrame::Place begins = doorway.frame.at(Door::kWide / 2, Door::kDeep, 0);
    const double half = door.across * (door.middle().x - begins.x) + door.down * (door.middle().y - begins.y), whole = has_next ? half : 2 * half;
    const bool gate = door.gate && door.vaulted;
    const bool fine = is_full(shaders_.quality());
    const int pieces = gate ? (fine ? 5 : 1) : std::max(static_cast<int>(std::ceil(whole / kLongest)), 1);
    const bool broken = doorway.look == DoorLook::kBlown;
    const int shape = gate ? 100 + 512 * broken + (door.gate * 2 + door.lower) * 4 + (fine ? 2 : 0) + has_next : pieces;
    const auto model = [&](Part part) -> const WallMeshes::Mesh& { return meshes_.model(&kModel, shape * kParts + part, doorway.frame, [&](const WallFrame& own, std::vector<Corner>& corners) {
        const WallFrame::Place foot = own.at(Door::kWide / 2, Door::kDeep, 0), top = own.at(Door::kWide / 2, doorway.frame.is_low() ? kOverLow : kOver, 0);
        // Some doors to the lower floor are lower than he is tall.
        const double ceiling = gate ? foot.z + gate_high(door.scale()) : std::max(top.z, foot.z + kLeast);
        if (gate && part == kInside) return build_gate_vault(own, half, !has_next, fine, corners, door.scale(), broken);
        const auto add = [&](double from, double from_z, double to, double to_z, int looks_across, int looks_up) {
            const uint32_t colour = static_cast<uint32_t>(128 + 127 * looks_across) | static_cast<uint32_t>(128 + 127 * looks_up) << 8 | (part == kInside ? 0xffff0000u : 0xff000000u);
            for (int piece = 0; piece < pieces; piece++) {
                for (int i = 0; i < 4; i++) {
                    const double deep = (piece + i / 2) * whole / pieces, along = i % 2 ? to : from, high = i % 2 ? to_z : from_z;
                    corners.push_back({static_cast<float>(door.across ? foot.x + door.across * deep : along), static_cast<float>(door.across ? along : foot.y + door.down * deep), static_cast<float>(high), colour, 0, 0});
                }
            }
        };
        if (part == kInside) {
            add(kLeft, foot.z + kUp, kRight, foot.z + kUp, 0, 1);
            add(kLeft, foot.z, kLeft, ceiling, 1, 0);
            add(kRight, foot.z, kRight, ceiling, -1, 0);
            add(kLeft, ceiling - kUp, kRight, ceiling - kUp, 0, -1);  // The edge of the wall over it lies in that plane, and leans back.
        } else if (part == kEnd) {
            for (int i = 0; i < 4; i++) {
                const double along = gate ? 16 + (i % 2 ? 1 : -1) * gate_cut(door.scale()) : i % 2 ? kRight : kLeft;
                corners.push_back({static_cast<float>(door.across ? foot.x + door.across * whole : along), static_cast<float>(door.across ? along : foot.y + door.down * whole),
                                   static_cast<float>(i / 2 ? ceiling : foot.z), 0xffff8080u, 0, 0});
            }
        } else if (part >= kFirstSide) {
            const int looks = part == kFirstSide ? 1 : -1;
            add(0, foot.z, 0, kWallHeight, looks, 0);
            add(0, kWallHeight, 0, kWallHeight + ClosedWalls::kMore, looks, 0);
        }
        for (int stone = 0; part == kAround && stone < (gate ? 1 : kStones); stone++) {
            for (const double high : {ceiling, foot.z - kUnder}) {
                const double size = gate ? kStones * kStone : kStone;
                const double gap = gate && high == ceiling ? 11 : 0;
                add(kLeft - (stone + 1) * size, high, kLeft - stone * size - gap, high, 0, 1);
                add(kRight + stone * size + gap, high, kRight + (stone + 1) * size, high, 0, 1);
            }
        }
    }); };
    const Leaning& walls = frame.camera.leaning();
    put(graphics_, "Around", gate ? 3.0f : 2.0f);
    put(graphics_, "Meets", {its_light, static_cast<float>(whole)});
    const InDepth solid(graphics_, Graphics::kTested | Graphics::kHiding);
    for (const Part part : {kInside, kAround, kEnd, kFirstSide, kOtherSide}) {
        const bool is_side = part >= kFirstSide, is_first = part == kFirstSide;
        if ((part == kEnd && leads_on) || (is_side && !room.relief.closed)) continue;
        put(graphics_, "Stands", {static_cast<float>(is_side && door.down ? (is_first ? walls.west : walls.east) : door.x),
                                 static_cast<float>(is_side && door.across ? (is_first ? walls.north : walls.south) : door.y), 0});
        const WallMeshes::Mesh& mesh = model(part);
        graphics_.draw_mesh(mesh.number, 0, mesh.faces(), frame.flat);
        if (gate && part == kInside) put(graphics_, "Around", 2.0f);
    }
    put(graphics_, "Around", 1.0f);
}

void DoorDrawing::draw_opening(const Frame& frame, const Doorway& doorway) {
    put(graphics_, "Stands", {static_cast<float>(doorway.door.x), static_cast<float>(doorway.door.y), 0});
    // Along the wall the eye behind the player looks in over its upper edge as soon as the lintel has gone, so there it reaches behind the stones as well.
    const Door& door = doorway.door;
    const double high = door.gate ? doorway.frame.at(16, 0, 0).z - doorway.frame.at(16, Door::kDeep, 0).z : kWallHeight;
    const double over = door.gate ? Door::kDeep * (1 - (gate_high(door.scale()) + 1) / high) : doorway.frame.is_aside() ? kOverAside : doorway.frame.is_low() ? kOverLow : AllAround::is_on() ? kOverAside : kOver;
    const double half = gate_cut(door.scale()), left = door.gate ? 16 - half : kLeft, right = door.gate ? 16 + half : kRight;
    const WallMeshes::Mesh& mesh = meshes_.opening(doorway.frame, {static_cast<float>(left), static_cast<float>(over), static_cast<float>(right), static_cast<float>(kBelow)});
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

void DoorDrawing::draw_leaf(const Frame& frame, const Look& look, const RoomModel& room, const Doorway& doorway, const Leaf& leaf) {
    if (doorway.door.vaulted && !sees_gate(frame.camera, doorway.door)) return;
    look.put_room(frame.lighting.room(room.index), room.present);
    frame.shadows.put_there(frame, room, !doorway.door.lower, Shadows::kFromBodies);
    meshes_.put_place(doorway.frame, frame.atlas);
    if (leaf.motion.is_locked()) draw_halves(frame, doorway, leaf);
    else draw_shutter(frame, doorway, leaf);
}

void DoorDrawing::draw_leaves(const Frame& frame, Props::Group group, RoomModels::Which which, const Thinning* thinning) {
    const Look look(graphics_, shaders_, frame);
    each_leaf(group, [&](const RoomModel& room, const Doorway& doorway, const Leaf& leaf) {
        if (!RoomModels::counts(room, group, which) || (thinning && thinning->of(thing_of(doorway)) > 0)) return;
        draw_leaf(frame, look, room, doorway, leaf);
    });
    look.put_scenery();
}

void DoorDrawing::draw_only(const Frame& frame, int number) {
    const Look look(graphics_, shaders_, frame);
    for (const bool upper : {false, true}) {
        each(upper, [&](const RoomModel& room, const Doorway& doorway) {
            const Leaf* const leaf = leaf_of(doorway);
            if (leaf && thing_of(doorway).number == number) draw_leaf(frame, look, room, doorway, *leaf);
        });
    }
    look.put_scenery();
}

Thinning::Thing DoorDrawing::thing_of(const Doorway& doorway) {
    constexpr double kDeep = 3;
    const double size = doorway.door.scale(), half = gate_cut(size);
    const WallFrame::Place first = doorway.frame.at(16 - half, kBelow, -kDeep * size);
    WallFrame::Place last = doorway.frame.at(16 + half, kOver, kDeep * size);
    if (doorway.door.gate) last.z = first.z + DoorLeaf::kHigh * size;
    return {Thinning::kInDoor, Thinning::number_of(doorway.door.x, doorway.door.y),
            {std::min(first.x, last.x), std::min(first.y, last.y), std::max(first.x, last.x), std::max(first.y, last.y), std::min(first.z, last.z), std::max(first.z, last.z)}};
}

void DoorDrawing::gather(std::vector<Thinning::Thing>& to) const {
    for (const bool upper : {false, true}) {
        each(upper, [&](const RoomModel&, const Doorway& doorway) { if (leaf_of(doorway)) to.push_back(thing_of(doorway)); });
    }
}

const WallMeshes::Mesh& DoorDrawing::mesh_of(const Doorway& doorway, DoorLeaf::Part part, int line) {
    const bool fine = is_full(shaders_.quality());
    const int shape = ((line * DoorLeaf::kParts + part) * kFloorKinds + doorway.kind) * 128 + 2 * doorway.door.gate + fine;
    return meshes_.model(&kLeaves, shape, doorway.frame, [&](const WallFrame& own, std::vector<Corner>& corners) {
        ModelSpace space = leaf_space(own);
        space.u += static_cast<double>(Props::kOverhead);
        Modeller model(space, fine, corners);
        build_door_leaf(model, {doorway.kind, part, own.looks()});
        if (line > 0) cut_leaf(corners, space, line);
        if (doorway.door.gate) enlarge_gate(space.place({16, DoorLeaf::kHigh, 1.6}), corners, doorway.door.scale());
    });
}

// It goes up into the wall behind the lintel, and what would come out over that is cut off, a little more with every step.
void DoorDrawing::draw_shutter(const Frame& frame, const Doorway& doorway, const Leaf& leaf) {
    constexpr int kHidden = 9, kStep = 2;
    const double up = leaf.motion.raised(early_) * DoorLeaf::kHigh;
    const int steps = std::max(static_cast<int>(std::ceil((up - kHidden) / kStep)), 0);
    const WallMeshes::Mesh& mesh = mesh_of(doorway, DoorLeaf::kShutter, steps * kStep);
    if (up > 0) {
        const Vector moved = leaf_of_frame(doorway.frame, doorway.door).down * -up;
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
    const ModelSpace space = leaf_of_frame(doorway.frame, doorway.door);
    for (const bool right : {false, true}) {
        const WallMeshes::Mesh& mesh = mesh_of(doorway, right ? DoorLeaf::kRightHalf : DoorLeaf::kLeftHalf);
        const Vector hinge = space.place({right ? Door::kWide - DoorLeaf::kHinge : DoorLeaf::kHinge, DoorLeaf::kHigh, 0});
        // In a wall at a side they would go behind it, and nothing would hide them there. From here they look narrower.
        graphics_.set_matrix(Graphics::kWorld, doorway.frame.is_aside() ? narrowed(hinge, std::cos(angle)) : turned(hinge, unit(space.down), right ? -angle : angle));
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
