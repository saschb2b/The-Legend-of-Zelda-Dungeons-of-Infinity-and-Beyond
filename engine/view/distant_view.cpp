#include "view/distant_view.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"

namespace beyond {

void DistantView::close() {
    if (mesh_) graphics_.remove_block(mesh_);
    mesh_ = 0;
    part_ = {};
    cells_.clear();
}

// Those of a tilted view: what is deep lies further north in the same pixel.
DistantView::Part DistantView::part_of(const TiltedCamera& camera) {
    constexpr double kAside = 72, kNorth = 340, kSouth = 24;
    const auto cell = [](double at, int size) { return static_cast<int>(std::floor(at / size)); };
    Part part{cell(camera.x - kAside, kDistantWide), cell(camera.x + camera.width() + kAside, kDistantWide), cell(camera.y - kNorth, kDistantDeep),
              cell(camera.y + camera.height() + kSouth, kDistantDeep)};
    if (camera.sides() == TiltedCamera::Sides()) return part;
    // In a larger picture as far as one sees the deepest ground in its corners
    constexpr double kGround = -190, kHalf = 24;
    const TiltedCamera::Place west = camera.place_at(0, 0, kGround), east = camera.place_at(camera.width(), 0, kGround);
    part.left = std::min(part.left, cell(west.x - kHalf, kDistantWide));
    part.right = std::max(part.right, cell(east.x + kHalf, kDistantWide));
    part.top = std::min(part.top, cell(west.y - kHalf, kDistantDeep));
    part.bottom = std::min(part.bottom, cell(camera.place_at(0, camera.height(), static_cast<double>(kDistantTop)).y + kHalf, kDistantDeep));
    return part;
}

Distance DistantView::place_around() const {
    Distance place = Distance::kNone;
    float most = 0;
    rooms_.each([&](const RoomModel& room) {
        if (!room.relief.walls || room.present <= most) return;
        most = room.present;
        place = room.hall ? Distance::kNone : distance_of(rooms_.floor(), room.is_house);
    });
    return place;
}

const DistantView::Cell* DistantView::find(int column, int row) const {
    const auto found = std::find_if(cells_.begin(), cells_.end(), [&](const Cell& cell) { return cell.column == column && cell.row == row; });
    return found == cells_.end() ? nullptr : &*found;
}

const DistantView::Cell& DistantView::cell_at(int column, int row) {
    if (const Cell* const known = find(column, row)) return *known;
    Cell& cell = cells_.emplace_back(Cell{column, row, {}});
    add_distant(cell.patches, place_, column, row);
    return cell;
}

void DistantView::build(const Part& part) {
    const Part around = {part.left - 1, part.right + 1, part.top - 1, part.bottom + 1};
    cells_.erase(std::remove_if(cells_.begin(), cells_.end(), [&](const Cell& cell) { return !around.has(cell.column, cell.row); }), cells_.end());
    std::vector<Corner> corners;
    for (int row = part.top; row <= part.bottom; row++) {
        // From both ends to the middle
        for (int i = 0; i <= part.right - part.left; i++) {
            const std::vector<Corner>& patches = cell_at(i % 2 ? part.right - i / 2 : part.left + i / 2, row).patches;
            corners.insert(corners.end(), patches.begin(), patches.end());
        }
    }
    if (mesh_) graphics_.remove_block(mesh_);
    patches_ = static_cast<uint32_t>(corners.size() / 4);
    mesh_ = corners.empty() ? 0 : graphics_.add_mesh(corners.data(), patches_);
    part_ = part;
}

// Each cell takes half a millisecond on a PC, so those that come next are made before, one with a picture.
void DistantView::look_ahead() {
    for (int row = part_.top - 1; row <= part_.bottom + 1; row++) {
        for (int column = part_.left - 1; column <= part_.right + 1; column++) {
            if (!find(column, row)) return static_cast<void>(cell_at(column, row));
        }
    }
}

bool DistantView::draw(const Frame& frame, float among_stars) {
    const float walls = among_stars > 0 ? among_stars : frame.lighting.between_walls();
    const Distance place = among_stars > 0 ? Distance::kStars : place_around();
    if (walls <= 0 || place == Distance::kNone || !shaders_.has(ShaderSet::kDistant)) return false;
    if (place != place_) close();
    place_ = place;
    const Part part = part_of(frame.camera);
    if (part == part_) look_ahead();
    else build(part);
    if (!mesh_) return false;

    constexpr float kDeep = 110, kLeast = 0.22f;  // so far down two thirds of it are lost in the air, and what is left around a dark room
    const float open = kLeast + (1 - kLeast) * frame.lighting.open(), flash = place == Distance::kCastle ? 1 + 1.5f * frame.lighting.far_flash() : 1;
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_shader(shaders_[ShaderSet::kDistant]);
    Look(graphics_, shaders_, frame).put_back();
    put(graphics_, "Moves", {frame.time, place == Distance::kClouds ? 16.0f : place == Distance::kStars ? 10.0f : 0.0f, flash});
    put(graphics_, "Seen", {1 / kDeep, walls * open});
    graphics_.set_blend_factors(2, 6, 1, 6);
    graphics_.draw_mesh(mesh_, 0, patches_, graphics_.plain().texture);
    graphics_.set_blend_factors(5, 6, 2, 6);
    graphics_.set_shader(-1);
    return true;
}

}  // namespace beyond
