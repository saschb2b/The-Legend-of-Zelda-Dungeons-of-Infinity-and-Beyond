#include "view/window_drawing.h"

#include <cmath>
#include <utility>
#include <vector>

#include "view/all_around.h"
#include "view/hour_rooms.h"
#include "view/shader_tools.h"
#include "view/stage.h"

namespace beyond {

// What a frame is made of, before the tone of its area, and the sky at the foot and at the top of a window: where the light comes from, and elsewhere.
struct WindowLook {
    Colour frame;
    Glass glass;
    Colour iron = {};  // of its bars, where nothing but the dark is behind them
};

namespace {

constexpr WindowLook kLooks[] = {
    {},
    {{0.66f, 0.43f, 0.24f}, {{1.42f, 1.00f, 0.52f}, {1.12f, 0.70f, 0.46f}, {0.62f, 0.64f, 0.86f}, {0.36f, 0.42f, 0.68f}}},  // a house in the evening
    {{0.58f, 0.54f, 0.46f}, {{0.62f, 0.80f, 1.02f}, {0.34f, 0.48f, 0.70f}, {0.36f, 0.48f, 0.66f}, {0.20f, 0.28f, 0.44f}}},  // the castle in the storm
    {{0.46f, 0.47f, 0.56f}, {{}, {}, {0.012f, 0.013f, 0.018f}, {0.006f, 0.007f, 0.010f}}, {0.52f, 0.53f, 0.62f}},  // the prison: the dark behind a grating
    {{0.52f, 0.57f, 0.92f}, {{0.98f, 1.10f, 1.06f}, {0.78f, 0.98f, 1.04f}, {0.60f, 0.76f, 0.80f}, {0.42f, 0.58f, 0.66f}}},  // the Water Temple
    {{0.50f, 0.47f, 0.60f}, {{0.78f, 0.64f, 1.18f}, {0.46f, 0.34f, 0.82f}, {0.42f, 0.34f, 0.72f}, {0.26f, 0.19f, 0.50f}}},  // the fortress
    {{0.44f, 0.44f, 0.48f}, {{0.88f, 1.00f, 1.14f}, {0.58f, 0.72f, 0.94f}, {0.54f, 0.64f, 0.78f}, {0.36f, 0.45f, 0.60f}}},  // Moldorm's tower
};

// The same house in winter, and on the evening on which the year ends (snow.h, lanterns.h)
constexpr WindowLook kInWinter{{0.66f, 0.43f, 0.24f}, {{1.00f, 0.86f, 0.64f}, {0.46f, 0.57f, 0.80f}, {0.56f, 0.66f, 0.86f}, {0.36f, 0.46f, 0.70f}}};
constexpr WindowLook kInTheEvening{{0.66f, 0.43f, 0.24f}, {{0.34f, 0.46f, 0.84f}, {0.17f, 0.26f, 0.56f}, {0.30f, 0.41f, 0.78f}, {0.15f, 0.24f, 0.52f}}};

WindowLook look_of(RoomWindow::Style style, const Lighting& lighting) {
    if (style != RoomWindow::kLattice) return kLooks[style];
    if (lighting.is_last_evening()) return kInTheEvening;
    const WindowLook& noon = lighting.snows() ? kInWinter : kLooks[style];
    return {noon.frame, glass_at(noon.glass, lighting.hour())};
}

void put_way(Graphics& graphics, const char* name, const RoomWindow::Way& way) {
    put(graphics, name, {static_cast<float>(way.x), static_cast<float>(way.y), static_cast<float>(way.z)});
}

}  // namespace

void WindowDrawing::close() {
    if (plane_) graphics_.remove_block(plane_);
    plane_ = 0;
}

void WindowDrawing::begin(const Frame& frame) {
    // The wall on which one hangs bends at its ledge when an eye behind the player climbs it (leaning.h). In one piece it would lie below the stones there.
    constexpr int kRows = 16;
    const int rows = AllAround::is_on() ? kRows : 1;
    if (plane_ && rows != rows_) close();
    if (!plane_) {
        std::vector<Corner> corners;
        const auto down = [&](int row) { return 2 * static_cast<float>(row) / static_cast<float>(rows) - 1; };
        for (int row = 0; row < rows; row++) {
            for (const auto& [x, y] : {std::pair{-1.0f, down(row)}, {1.0f, down(row)}, {1.0f, down(row + 1)}, {-1.0f, down(row + 1)}}) corners.push_back({x, y, 0, 0xffffffff, 0, 0});
        }
        plane_ = graphics_.add_mesh(corners.data(), static_cast<uint32_t>(rows));
        rows_ = rows;
    }
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 6, 1, 2);  // alpha keeps the rows of the picture
    graphics_.set_shader(shaders_[ShaderSet::kWindow]);
    const Look look(graphics_, shaders_, frame);
    look.put_lamps();
    look.put_night();
    put(graphics_, "Stir", frame.time * 0.021f);
    put(graphics_, "Snow", frame.lighting.snows() ? static_cast<float>(std::fmod(static_cast<double>(frame.time), 20000)) : -1.0f);
}

void WindowDrawing::draw(const Frame& frame) {
    const Look look(graphics_, shaders_, frame);
    const double top = frame.camera.north() - 48, bottom = frame.camera.south() + 48;
    bool begun = false;
    rooms_.each([&](const RoomModel& room) {
        const Lighting::Room& light = frame.lighting.room(room.index);
        bool is_here = false;
        for (size_t i = 0; i < room.windows.all.size(); i++) {
            const RoomWindow& window = room.windows.all[i];
            // Nobody has built one that lets nothing in.
            const bool is_shown = !window.is_above() && !RoomWindow::is_tall(window.style) && (window.side != WallFrame::kSouth || AllAround::is_on()) && (window.drawn || light.glass > 0);
            if (!is_shown || window.middle.y < top || window.middle.y > bottom) continue;
            if (!begun) begin(frame);
            if (!is_here) look.put_room(light, room.present);
            begun = is_here = true;
            if (window.style == RoomWindow::kStained) put(graphics_, "ThroughGlass", frame.lighting.through_glass(room, window));
            draw_window(window, light, look_of(window.style, frame.lighting), frame.lighting.stands_behind(room, i));
        }
    });
    if (begun) graphics_.set_shader(-1);
}

void WindowDrawing::draw_window(const RoomWindow& window, const Lighting::Room& light, const WindowLook& look, float sun) {
    constexpr float kAlong = 0.45f;  // how much of its depth is left in a wall that one looks along
    const float beside = window.style == RoomWindow::kLattice ? 7 : 2;  // the shade around it. Before that of a house there are a frame and a sill (house_windows.h).
    const RoomWindow::Shape& shape = body_of(window.style);
    const bool is_aside = (window.side == WallFrame::kWest || window.side == WallFrame::kEast) && !AllAround::is_on();
    put_way(graphics_, "Middle", window.at(0, static_cast<double>(shape.below - shape_of(window.style).below), 0));
    put_way(graphics_, "Along", window.along);
    put_way(graphics_, "Down", window.down);
    put_way(graphics_, "Out", window.out);
    put(graphics_, "Pane", {static_cast<float>(window.style), shape.half, shape.tall, 0});
    put(graphics_, "Reach", {shape.half + shape.frame + beside, shape.tall + shape.frame + beside});
    put(graphics_, "Body", {shape.frame, is_aside ? shape.deep * kAlong : shape.deep, 0.12f, static_cast<float>(std::fmod(window.middle.x * 0.37 + window.middle.y * 0.11, 6))});
    put(graphics_, "Dark", 1 - light.open);
    put(graphics_, "Frame", look.frame * (0.9f + 0.1f * light.open));  // so that it does not catch the eye in the dark
    put(graphics_, "Iron", {look.iron.red, look.iron.green, look.iron.blue, look.iron.red > 0 ? 1.0f : 0.0f});
    const auto sky = [&](const Colour& before_it, const Colour& aside) { return sun >= 1 ? before_it : mix(aside, before_it, sun); };
    put(graphics_, "Low", sky(look.glass.low, look.glass.low_aside) * light.glass);
    put(graphics_, "High", sky(look.glass.high, look.glass.high_aside) * light.glass);
    graphics_.draw_mesh(plane_, 0, static_cast<uint32_t>(rows_), graphics_.plain().texture);
}

}  // namespace beyond
