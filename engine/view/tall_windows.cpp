#include "view/tall_windows.h"

#include <algorithm>
#include <cmath>
#include <vector>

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

}  // namespace

void TallWindows::close() {
    for (int& planes : planes_) {
        if (planes) graphics_.remove_block(planes);
        planes = 0;
    }
}

// One that stands on the ledge has its sill there (upper_storey.h), and nothing below that.
int TallWindows::planes_of(RoomWindow::Style style) {
    int& planes = planes_[style - RoomWindow::kTall];
    if (!planes) {
        const RoomWindow::Shape& shape = shape_of(style);
        const float top = -shape.tall - shape.frame - kBeside, crown = -shape.below, foot = shape.tall + shape.frame + kBeside;
        std::vector<Corner> corners;
        const auto add = [&](float from, float from_back, float to, float to_back) {
            corners.push_back({-1, from, from_back, 0xffffffff, 0, 0});
            corners.push_back({1, from, from_back, 0xffffffff, 0, 0});
            corners.push_back({1, to, to_back, 0xffffffff, 0, 0});
            corners.push_back({-1, to, to_back, 0xffffffff, 0, 0});
        };
        add(top, 1, std::min(crown, shape.tall), 1);
        if (crown < shape.tall) add(crown, 1, crown, 0);
        if (crown < shape.tall) add(crown, 0, foot, 0);
        planes = graphics_.add_mesh(corners.data(), corners.size() / 4);
    }
    return planes;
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
}

void TallWindows::draw(const Frame& frame, bool upper) {
    const Look look(graphics_, shaders_, frame);
    const double eye = static_cast<double>(frame.camera.eye().x);
    bool begun = false;
    rooms_.each([&](const RoomModel& room) {
        const Lighting::Room& light = frame.lighting.room(room.index);
        bool is_here = false;
        if (upper && room.rises <= 0) return;
        for (const RoomWindow& window : room.windows.all) {
            if (!RoomWindow::is_tall(window.style) || (!upper && shape_of(window.style).tall < -shape_of(window.style).below)) continue;
            if (!UpperStorey::is_seen(window.side, window.middle.x, eye, room.passes)) continue;
            if (!begun) begin(frame);
            if (!is_here) look.put_room(light, room.present * (upper ? room.above : 1));
            if (!is_here) look.put_falling(window.style);  // also where the storm does not come in
            begun = is_here = true;
            draw_window(room, window, light, upper);
        }
    });
    if (begun) graphics_.set_shader(-1);
}

void TallWindows::draw_window(const RoomModel& room, const RoomWindow& window, const Lighting::Room& light, bool upper) {
    const RoomWindow::Shape& shape = shape_of(window.style);
    const Walls& walls = *room.relief.walls;
    const bool is_aside = window.side == WallFrame::kWest || window.side == WallFrame::kEast;
    const double leans = (is_aside ? walls.lean_aside() : walls.lean()) * kTile / walls.high();
    put_way(graphics_, "Middle", window.middle);
    put_way(graphics_, "Along", window.along);
    put_way(graphics_, "Down", window.down);
    put_way(graphics_, "Out", window.out);
    put(graphics_, "Pane", {static_cast<float>(window.style), shape.half, shape.tall, 0});
    put(graphics_, "Depths", {shape.deep, shape.deep + static_cast<float>(UpperStorey::kBehind), -shape.below, static_cast<float>(leans)});
    put(graphics_, "Reach", shape.half + shape.frame + kBeside);
    put(graphics_, "Body", {shape.frame, 0.12f, window.sunny ? 1.0f : 0.0f, static_cast<float>(std::fmod(window.middle.x * 0.37 + window.middle.y * 0.11, 6))});
    put(graphics_, "Dark", 1 - light.open);
    put(graphics_, "There", upper ? room.rises : 1);
    put(graphics_, "Shed", light_through(window.style).around_it);
    put(graphics_, "Frame", kFrame * (0.9f + 0.1f * light.open));
    const float glass = light.glass * (upper ? room.above : 1);
    put(graphics_, "Low", (window.sunny ? kLow : kLowAside) * glass);
    put(graphics_, "High", (window.sunny ? kHigh : kHighAside) * glass);
    const bool goes_down = shape.tall > -shape.below;
    graphics_.draw_mesh(planes_of(window.style), upper ? 0 : 2, upper && goes_down ? 2 : 1, graphics_.plain().texture);
}

}  // namespace beyond
