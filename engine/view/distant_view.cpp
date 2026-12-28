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
    cover_serial_ = -1;
    has_cover_ = false;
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

void DistantView::find_cover(const RoomModel& room) {
    cover_serial_ = room.serial;
    has_cover_ = false;
    cover_ = {};
    cover_z_ = 0;
    if (!room.relief.walls || room.relief.meadow || !room.relief.indoors) return;
    const Walls& walls = *room.relief.walls;
    const Walls* const below = room.relief.below.get();
    const bool tall = room.relief.tall;
    const int width = walls.width(), height = walls.height();
    if (width <= 2 * kRim || height <= 2 * kRim) return;
    const int inner_w = width - 2 * kRim;
    std::vector<int> run(static_cast<size_t>(inner_w), 0);
    std::vector<int> stack;
    stack.reserve(static_cast<size_t>(inner_w + 1));
    int best_area = 0, best_left = 0, best_top = 0, best_right = 0, best_bottom = 0;
    double best_z = 0;
    const auto search = [&](const Walls& layer, bool lower) {
        std::fill(run.begin(), run.end(), 0);
        for (int row = kRim; row < height - kRim; row++) {
            for (int col = kRim; col < width - kRim; col++) {
                const Walls::Tile& tile = layer.tile(col, row);
                const uint16_t cell = room.grid.cell(col, row);
                bool solid = tile.kind == Walls::kOpen && !tile.door && !tile.deep_door && !tile.steps && !tile.ragged &&
                             !tile.pit && !tile.shaft && !tile.hole && (cell & kCellInner) != 0 &&
                             (lower ? (cell & kCellBed) != 0 : (cell & kCellCover) != 0 && (!below || below->kind(col, row) != Walls::kLow));
                if (solid && !room.relief.stairs.empty()) {
                    const double sx = (col - kRim + 0.5) * kTile, sy = (row - kRim + 0.5) * kTile;
                    for (const Stairs& stairs : room.relief.stairs) {
                        if (stairs.has(sx, sy)) {
                            solid = false;
                            break;
                        }
                    }
                }
                const size_t idx = static_cast<size_t>(col - kRim);
                run[idx] = solid ? run[idx] + 1 : 0;
            }
            stack.clear();
            for (int i = 0; i <= inner_w; i++) {
                const int h = i < inner_w ? run[static_cast<size_t>(i)] : 0;
                while (!stack.empty() && run[static_cast<size_t>(stack.back())] > h) {
                    const int tall_h = run[static_cast<size_t>(stack.back())];
                    stack.pop_back();
                    const int left = stack.empty() ? 0 : stack.back() + 1;
                    const int area = tall_h * (i - left);
                    if (area > best_area) {
                        best_area = area;
                        best_left = left + kRim;
                        best_right = i + kRim;
                        best_bottom = row + 1;
                        best_top = row + 1 - tall_h;
                        best_z = lower ? kLowerFloor : 0;
                    }
                }
                stack.push_back(i);
            }
        }
    };
    search(walls, tall);
    if (below) search(*below, true);
    if (best_right - best_left < 4 || best_bottom - best_top < 4) return;
    cover_ = {static_cast<float>(walls.x() + best_left * kTile), static_cast<float>(walls.y() + best_top * kTile),
              static_cast<float>(walls.x() + best_right * kTile), static_cast<float>(walls.y() + best_bottom * kTile)};
    cover_z_ = best_z;
    has_cover_ = true;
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
    bool clipped = false;
    const Area port = graphics_.port();
    if (among_stars <= 0 && !frame.camera.is_low() && !frame.camera.is_around() && port.width > 0 && port.height > 0) {
        const RoomModel* main = nullptr;
        rooms_.each([&](const RoomModel& room) {
            if (room.present >= 0.999f && !room.is_old && room.dark <= 0 && room.relief.walls && !room.relief.meadow && room.relief.indoors && !room.hall) {
                if (!main || (room.right - room.left) * (room.bottom - room.top) > (main->right - main->left) * (main->bottom - main->top)) main = &room;
            }
        });
        if (main) {
            if (main->serial != cover_serial_) find_cover(*main);
            if (has_cover_) {
                const TiltedCamera& cam = frame.camera;
                const TiltedCamera::Point nw = cam.project(cover_.left, cover_.top, cover_z_), ne = cam.project(cover_.right, cover_.top, cover_z_);
                const TiltedCamera::Point sw = cam.project(cover_.left, cover_.bottom, cover_z_), se = cam.project(cover_.right, cover_.bottom, cover_z_);
                if (nw.size > 0 && ne.size > 0 && sw.size > 0 && se.size > 0) {
                    const double c_left = std::max(nw.x, sw.x), c_right = std::min(ne.x, se.x);
                    const double c_top = std::max(nw.y, ne.y), c_bottom = std::min(sw.y, se.y);
                    const double sx = static_cast<double>(port.width) / cam.width(), sy = static_cast<double>(port.height) / cam.height();
                    constexpr double kPad = 4;
                    const int pad_x = std::max(4, static_cast<int>(std::ceil(kPad * sx)));
                    const int pad_y = std::max(4, static_cast<int>(std::ceil(kPad * sy)));
                    const int x0 = std::clamp(port.x + static_cast<int>(std::ceil(c_left * sx)) + pad_x, port.x, port.x + port.width);
                    const int x1 = std::clamp(port.x + static_cast<int>(std::floor(c_right * sx)) - pad_x, port.x, port.x + port.width);
                    const int y0 = std::clamp(port.y + static_cast<int>(std::ceil(c_top * sy)) + pad_y, port.y, port.y + port.height);
                    const int y1 = std::clamp(port.y + static_cast<int>(std::floor(c_bottom * sy)) - pad_y, port.y, port.y + port.height);
                    if (x1 > x0 && y1 > y0) {
                        Area strips[4];
                        int count = 0;
                        if (y0 > port.y) strips[count++] = {port.x, port.y, port.width, y0 - port.y};
                        if (y1 < port.y + port.height) strips[count++] = {port.x, y1, port.width, port.y + port.height - y1};
                        if (x0 > port.x) strips[count++] = {port.x, y0, x0 - port.x, y1 - y0};
                        if (x1 < port.x + port.width) strips[count++] = {x1, y0, port.x + port.width - x1, y1 - y0};
                        const int64_t saved = static_cast<int64_t>(x1 - x0) * (y1 - y0);
                        const int64_t total = static_cast<int64_t>(port.width) * port.height;
                        const bool worth = count == 0 || (count <= 2 && saved * 4 >= total) || (place == Distance::kClouds && saved * 5 >= total) || saved * 2 >= total;
                        if (worth) {
                            clipped = true;
                            for (int s = 0; s < count; s++) {
                                graphics_.set_clip(strips[s]);
                                graphics_.draw_mesh(mesh_, 0, patches_, graphics_.plain().texture);
                            }
                            graphics_.set_clip({});
                        }
                    }
                }
            }
        }
    }
    if (!clipped) graphics_.draw_mesh(mesh_, 0, patches_, graphics_.plain().texture);
    graphics_.set_blend_factors(5, 6, 2, 6);
    graphics_.set_shader(-1);
    return true;
}

}  // namespace beyond
