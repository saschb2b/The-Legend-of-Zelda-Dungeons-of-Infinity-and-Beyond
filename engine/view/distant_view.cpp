#include "view/distant_view.h"

#include <algorithm>
#include <cmath>

#include "view/night.h"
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
    return {cell(camera.x - kAside, kDistantWide), cell(camera.x + camera.width() + kAside, kDistantWide), cell(camera.y - kNorth, kDistantDeep),
            cell(camera.y + camera.height() + kSouth, kDistantDeep)};
}

Distance DistantView::place_around() const {
    Distance place = Distance::kNone;
    float most = 0;
    rooms_.each([&](const RoomModel& room) {
        if (!room.relief.walls || room.present <= most) return;
        most = room.present;
        place = distance_of(rooms_.floor(), room.is_house);
    });
    return place;
}

void DistantView::build(const Part& part) {
    std::vector<Cell> cells;
    std::vector<Corner> corners, glowing;
    for (int row = part.top; row <= part.bottom; row++) {
        // From both ends to the middle
        for (int i = 0; i <= part.right - part.left; i++) {
            const int column = i % 2 ? part.right - i / 2 : part.left + i / 2;
            const auto known = std::find_if(cells_.begin(), cells_.end(), [&](const Cell& cell) { return cell.column == column && cell.row == row; });
            Cell cell{column, row, {}};
            if (known != cells_.end()) cell = std::move(*known);
            else add_distant(cell.mesh, place_, column, row, fine_);
            corners.insert(corners.end(), cell.mesh.solid.begin(), cell.mesh.solid.end());
            glowing.insert(glowing.end(), cell.mesh.glow.begin(), cell.mesh.glow.end());
            cells.push_back(std::move(cell));
        }
    }
    if (mesh_) graphics_.remove_block(mesh_);
    solid_ = static_cast<uint32_t>(corners.size() / 4);
    glowing_ = static_cast<uint32_t>(glowing.size() / 4);
    corners.insert(corners.end(), glowing.begin(), glowing.end());
    mesh_ = corners.empty() ? 0 : graphics_.add_mesh(corners.data(), corners.size() / 4);
    cells_ = std::move(cells);
    part_ = part;
}

bool DistantView::draw(const Frame& frame) {
    const float walls = frame.lighting.between_walls();
    const Distance place = place_around();
    if (walls <= 0 || place == Distance::kNone || !shaders_.has(ShaderSet::kDistant)) return false;
    if (place != place_ || fine_ != shaders_.have_all()) close();
    place_ = place;
    fine_ = shaders_.have_all();
    const Part part = part_of(frame.camera);
    if (!(part == part_)) build(part);
    if (!mesh_) return false;

    constexpr float kDeep = 110, kLeast = 0.22f;  // so far down two thirds of it are lost in the air, and what is left around a dark room
    const float open = kLeast + (1 - kLeast) * frame.lighting.open(), flash = place == Distance::kCastle ? 1 + 1.5f * Night::far(frame.time) : 1;
    const DistantLight& light = light_of(place);
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_shader(shaders_[ShaderSet::kDistant]);
    const TiltedCamera::Way eye = frame.camera.eye();
    Look(graphics_, shaders_, frame).put_back();
    put(graphics_, "EyeAt", {eye.x, eye.y, eye.z});
    put(graphics_, "Above", light.sky * flash);
    put(graphics_, "Aside", light.sun * flash);
    put(graphics_, "Moves", {frame.time, place == Distance::kClouds ? 16.0f : 0.0f});
    put(graphics_, "Seen", {1 / kDeep, walls * open, 0});
    graphics_.set_blending(false);
    graphics_.draw_mesh(mesh_, 0, solid_, graphics_.plain().texture);
    graphics_.set_blending(true);
    if (glowing_ && !frame.kinds) {
        graphics_.set_blend_factors(2, 2, 1, 2);
        put(graphics_, "Seen", {1 / kDeep, walls * open, 1});
        graphics_.draw_mesh(mesh_, solid_, glowing_, graphics_.plain().texture);
    }
    graphics_.set_shader(-1);
    return true;
}

}  // namespace beyond
