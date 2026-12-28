#include "view/tall_windows.h"

#include <algorithm>
#include <cmath>

#include "view/openings.h"
#include "view/in_depth.h"
#include "view/shader_tools.h"
#include "view/upper_storey.h"
#include "view/window_light.h"

namespace beyond {

namespace {

constexpr float kBeside = 14;  // so far around it lies the light of its panes
// The stone of its frame, and the sky at its foot and at its top: where the light comes from, and elsewhere. The rain on the glass takes a third of that.
constexpr Colour kFrame{0.60f, 0.56f, 0.49f};
constexpr Colour kLow{1.45f, 1.80f, 2.40f}, kHigh{0.50f, 0.78f, 1.30f}, kLowAside{0.60f, 0.78f, 1.05f}, kHighAside{0.32f, 0.44f, 0.70f};

void put_way(Graphics& graphics, const char* name, const RoomWindow::Way& way) {
    put(graphics, name, {static_cast<float>(way.x), static_cast<float>(way.y), static_cast<float>(way.z)});
}

// Its wall ends on the crown of the one below. One of the castle has its sill there (upper_storey.h), and nothing below that.
float foot_of(RoomWindow::Style style) {
    const RoomWindow::Shape& shape = shape_of(style);
    return std::min(-shape.below, opening_of(style) ? shape.tall + shape.frame + kBeside : shape.tall);
}

}  // namespace

void TallWindows::close() {
    for (int& plane : planes_) {
        if (plane) graphics_.remove_block(plane);
        plane = 0;
    }
}

int TallWindows::plane_of(RoomWindow::Style style) {
    int& plane = planes_[style - RoomWindow::kTall];
    if (!plane) {
        const RoomWindow::Shape& shape = shape_of(style);
        const float top = -shape.tall - shape.frame - kBeside, foot = foot_of(style);
        const Corner corners[] = {{-1, top, 0, 0xffffffff, 0, 0}, {1, top, 0, 0xffffffff, 0, 0}, {1, foot, 0, 0xffffffff, 0, 0}, {-1, foot, 0, 0xffffffff, 0, 0}};
        if (style == RoomWindow::kNarrow) {
            // The first strip crosses the sill, the second descends and the third unrolls over the floor.
            std::vector<Corner> mesh(corners,corners+4);
            for (float row=0; row<3; row++) {
                mesh.push_back({-1,row,1,0xffffffff,0,0});
                mesh.push_back({1,row,1,0xffffffff,0,0});
                mesh.push_back({1,row+1,1,0xffffffff,0,0});
                mesh.push_back({-1,row+1,1,0xffffffff,0,0});
            }
            plane = graphics_.add_mesh(mesh.data(),4);
        } else plane = graphics_.add_mesh(corners, 1);
    }
    return plane;
}

void TallWindows::begin(const Frame& frame) {
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 6, 1, 2);  // alpha keeps the rows of the picture
    graphics_.set_shader(shaders_[ShaderSet::kTallWindow]);
    const Look look(graphics_, shaders_, frame);
    look.put_lamps();
    look.put_night();
    put(graphics_, "Sheet", frame.lighting.far_flash());
}

void TallWindows::draw(const Frame& frame) {
    const Look look(graphics_, shaders_, frame);
    const double eye = frame.camera.leaning().between(static_cast<double>(frame.camera.eye().x));
    bool begun = false;
    rooms_.each([&](const RoomModel& room) {
        const Lighting::Room& light = frame.lighting.room(room.index);
        bool is_here = false;
        if (room.rises <= 0) return;
        for (const RoomWindow& window : room.windows.all) {
            const Opening* const opening = opening_of(window.style);
            if (!RoomWindow::is_tall(window.style) || (opening && opening->by_storey)) continue;
            if (!UpperStorey::is_seen(window.side, window.middle.x, eye, room.passes)) continue;
            if (!begun) begin(frame);
            if (!is_here) look.put_room(light, room.present * room.above);
            if (!is_here) look.put_falling(window.style), look.put_opening(window.style);  // also where the storm does not come in
            begun = is_here = true;
            look.put_watcher(room.index, window);
            draw_window(room, window, light);
        }
    });
    if (begun) graphics_.set_shader(-1);
}

void TallWindows::draw_window(const RoomModel& room, const RoomWindow& window, const Lighting::Room& light) {
    const RoomWindow::Shape& shape = shape_of(window.style);
    const Walls& walls = *room.relief.walls;
    const bool is_aside = window.side == WallFrame::kWest || window.side == WallFrame::kEast;
    const double leans = (is_aside ? walls.lean_aside() : walls.lean()) * kTile / walls.high();
    put_way(graphics_, "Middle", window.middle);
    put_way(graphics_, "Along", window.along);
    put_way(graphics_, "Down", window.down);
    put_way(graphics_, "Out", window.out);
    put(graphics_, "Pane", {static_cast<float>(window.style), shape.half, shape.tall, 0});
    // The sill goes on over the crown of the wall below, which leans back.
    put(graphics_, "Depths", {shape.deep, shape.deep + static_cast<float>(UpperStorey::kBehind + leans * static_cast<double>(shape.tall + shape.below)), foot_of(window.style)});
    put(graphics_, "Reach", shape.half + shape.frame + kBeside);
    put(graphics_, "Body", {shape.frame, 0.12f, window.sunny ? 1.0f : 0.0f, static_cast<float>(std::fmod(window.middle.x * 0.37 + window.middle.y * 0.11, 6))});
    put(graphics_, "Dark", 1 - light.open);
    put(graphics_, "There", room.rises);
    put(graphics_, "Shed", light_through(window.style).around_it);
    const Opening* const opening = opening_of(window.style);
    put(graphics_, "Frame", (opening ? opening->stone : kFrame) * (0.9f + 0.1f * light.open));
    const float glass = light.glass * room.above;
    put(graphics_, "Low", (opening ? opening->low : window.sunny ? kLow : kLowAside) * glass);
    put(graphics_, "High", (opening ? opening->high : window.sunny ? kHigh : kHighAside) * glass);
    const int plane = plane_of(window.style);
    graphics_.draw_mesh(plane, 0, 1, graphics_.plain().texture);
    if (window.style == RoomWindow::kNarrow) {
        const InDepth mist(graphics_, kSeenThrough);
        graphics_.draw_mesh(plane, 1, 3, graphics_.plain().texture);
    }
}

}  // namespace beyond
