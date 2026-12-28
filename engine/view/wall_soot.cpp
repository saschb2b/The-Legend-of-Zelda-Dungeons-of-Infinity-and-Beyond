#include "view/wall_soot.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/shader_tools.h"
#include "view/wall_faces.h"

namespace beyond {

namespace {

constexpr float kTakes = 0.77f;   // of the light at most: a wall with soot on it is still that wall
constexpr float kRises = 1.7f, kLicks = 2.2f;  // so many times as far it gets on a wall, from a blast and from flames that burn before it
constexpr float kWide = 1.2f;     // and flames are wider there than on the floor
constexpr float kReach = 1.6f;    // in parts of the mark's size, where its longest ray ends
constexpr float kBetween = 0.22f;  // The floor between them counts only so much: what stands in the way of a blast gets most of it.
constexpr double kPlinth = 1.8;   // pixels that the lowest course of a wall stands out from where that has its foot (wall_styles.cpp)
constexpr double kStones = 3.5;   // and any stone of it. An eye that goes around the player sees only what is before them (in_depth.h)

}  // namespace

void WallSoot::close() {
    clear();
    if (mesh_) graphics_.remove_block(mesh_);
    mesh_ = 0;
}

void WallSoot::clear() {
    spots_.clear();
    parts_.clear();
    missing_.clear();
    has_changed_ = false;
}

// Where another fire was as well it hardly gets any blacker.
void WallSoot::add(int room, bool is_upper, const GroundMark& mark) {
    constexpr float kOnTop = 0.75f;
    Spot spot{room, is_upper, mark};
    for (const Spot& other : spots_) {
        if (other.room != room || other.is_upper != is_upper) continue;
        const float beside = std::hypot(other.mark.x - mark.x, other.mark.y - mark.y) / std::max(other.mark.size, mark.size);
        spot.mark.much = std::min(spot.mark.much, mark.much * (1 - kOnTop * other.mark.much * std::max(1 - beside, 0.0f)));
    }
    spots_.push_back(spot);
    has_changed_ = true;
}

// A room may be let go and built again, and then its walls are the same ones.
bool WallSoot::is_old() const {
    return has_changed_ || std::any_of(missing_.begin(), missing_.end(), [&](int room) { return rooms_.find_ready(room) != nullptr; });
}

void WallSoot::build() {
    has_changed_ = false;
    corners_.clear();
    parts_.clear();
    missing_.clear();
    std::vector<int> rooms;
    for (const Spot& spot : spots_) {
        if (std::find(rooms.begin(), rooms.end(), spot.room) == rooms.end()) rooms.push_back(spot.room);
    }
    for (const int index : rooms) {
        const RoomModel* const room = rooms_.find_ready(index);
        if (!room) missing_.push_back(index);
        for (int i = 0; i < 2 && room; i++) add(*room, i > 0);
    }
    if (!mesh_ && !corners_.empty()) mesh_ = graphics_.add_mesh(nullptr, 0);
    if (mesh_) graphics_.fill_mesh(mesh_, corners_.data(), corners_.size() / 4);
}

// What is drawn after the walls that rise from its lower floor, or after the others. A tall wall is drawn in two halves.
void WallSoot::add(const RoomModel& room, bool is_upper) {
    const auto first = static_cast<uint32_t>(corners_.size() / 4);
    for (const Spot& spot : spots_) {
        const Walls* const walls = room.relief.walls_of(!spot.is_upper);
        if (spot.room != room.index || !walls || (spot.is_upper || !room.relief.tall ? spot.is_upper != is_upper : false)) continue;
        const int from = is_upper && !spot.is_upper ? Walls::kDeep : 0, to = is_upper ? walls->depth() : Walls::kDeep;
        add_faces(*walls, spot.mark, static_cast<float>(room.left) + spot.mark.x, static_cast<float>(room.top) + spot.mark.y, from, to, corners_);
    }
    const auto count = static_cast<uint32_t>(corners_.size() / 4) - first;
    if (count > 0) parts_.push_back({room.index, is_upper, first, count});
}

void WallSoot::add_faces(const Walls& walls, const GroundMark& mark, float x, float y, int from, int to, std::vector<Corner>& corners) {
    std::vector<Corner> none;
    const WallFaces faces(walls, nullptr, nullptr, -1, none, none, none);
    const double before_stones = walls.is_around() ? kStones : 0;
    const float size = mark.is_thrown ? mark.size : mark.size * kWide, reach = size * kReach, rises = mark.is_thrown ? kRises : kLicks;
    const auto tile_of = [](double at, double start) { return static_cast<int>(std::floor((at - start) / kTile)); };
    const auto byte = [](float part) { return static_cast<uint32_t>(std::lround(std::clamp(part, 0.0f, 1.0f) * 255)); };
    const uint32_t kind = 0xff000000u | static_cast<uint32_t>(mark.seed * 97 & 255) << 16 | (mark.is_thrown ? 0xff00u : 0);
    const int first_column = std::max(tile_of(x - reach, walls.x()) - 1, 0), last_column = std::min(tile_of(x + reach, walls.x()) + 1, walls.width() - 1);
    const int first_row = std::max(tile_of(y - reach, walls.y()) - 1, 0), last_row = std::min(tile_of(y + reach, walls.y()) + 1, walls.height() - 1);
    for (int row = first_row; row <= last_row; row++) {
        for (int column = first_column; column <= last_column; column++) {
            const Walls::Tile& tile = walls.tile(column, row);
            if (tile.kind != Walls::kHigh) continue;
            const WallFaces::Faces found = faces.find_faces(column, row);
            for (int i = 0; i < found.count; i++) {
                const WallFaces::Face& face = found.each[i];
                const bool is_south = face.way == WallFaces::kSouth;
                const double left = walls.x() + column * kTile, top = walls.y() + row * kTile;
                // Its foot, and which way it leans back from there
                const double foot = is_south ? top + kTile : face.way == WallFaces::kEast ? left + kTile : left, back = face.way == WallFaces::kWest ? 1 : -1;
                const double before = (is_south ? y - foot : x - foot) * -back;
                if (before < 0 || before > static_cast<double>(reach)) continue;
                const float far = static_cast<float>(before) / reach;
                const uint32_t colour = kind | byte(mark.much * (1 - far * far));
                const bool is_upright = walls.is_storey() && !tile.ledge;  // the side of the floor above
                const double lean = is_upright ? 0 : is_south ? walls.lean() : walls.lean_aside(), other = is_upright ? 0 : is_south ? walls.lean_aside() : walls.lean();
                const double high = tile.height > 0 ? tile.height : walls.high();
                for (int deep = from; deep < to; deep++) {
                    Corner quad[4];
                    bool is_near = false;
                    for (int at = 0; at < 4; at++) {
                        const WallFaces::Stop& end = at % 2 ? face.to : face.from;
                        const double up = walls.part_of(deep + (at < 2)), moved = end.foot + end.way * up * other;
                        const double along = (is_south ? left : top) + kTile * (end.outer || end.way == 0 ? std::clamp(moved, 0.0, 1.0) : moved);
                        const double across = foot + back * (up > 0 || is_upright ? up * lean * kTile - before_stones : -std::max(kPlinth, before_stones));
                        const auto beside = static_cast<float>(along - static_cast<double>(is_south ? x : y)) / size, away = (static_cast<float>(before) * kBetween + static_cast<float>(high * up) / rises) / size;
                        quad[at] = {static_cast<float>(is_south ? along : across), static_cast<float>(is_south ? across : along), static_cast<float>(walls.base() + high * up), colour, beside, away};
                        is_near = is_near || std::hypot(beside, away) < kReach;
                    }
                    if (!is_near) continue;
                    // Seen from before it each goes around its corners the same way (WallFaces).
                    if (face.way == WallFaces::kEast && walls.is_around()) std::swap(quad[0], quad[1]), std::swap(quad[2], quad[3]);
                    corners.insert(corners.end(), {quad[1], quad[0], quad[2], quad[3]});
                }
            }
        }
    }
}

void WallSoot::draw(const Frame& frame, bool upper) {
    if (spots_.empty()) return;
    if (is_old()) build();
    bool begun = false;
    for (const Part& part : parts_) {
        const RoomModel* const room = part.is_upper == upper ? rooms_.find_ready(part.room) : nullptr;
        if (!room || room->present <= 0) continue;
        if (!begun) {
            graphics_.set_matrix(Graphics::kView, frame.camera.ground());
            graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
            graphics_.set_matrix(Graphics::kWorld, {});
            graphics_.set_blend_factors(9, 1, 1, 2);  // times what is there. Alpha keeps the rows of the picture
            graphics_.set_shader(shaders_[ShaderSet::kSoot]);
            put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
        }
        begun = true;
        put(graphics_, "Takes", kTakes * room->present);
        graphics_.draw_mesh(mesh_, part.first, part.count, graphics_.plain().texture);
    }
    if (!begun) return;
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(-1);
}

}  // namespace beyond
