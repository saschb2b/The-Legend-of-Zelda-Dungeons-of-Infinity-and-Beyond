#include "view/window_drawing.h"

#include <cmath>

#include "view/shader_tools.h"

namespace beyond {

// What a frame is made of, before the tone of its area, and the sky at the foot and at the top of a window: where the light comes from, and elsewhere.
struct WindowLook {
    Colour frame;
    Colour low, high, low_aside, high_aside;
};

namespace {

constexpr WindowLook kLooks[] = {
    {},
    {{0.66f, 0.43f, 0.24f}, {1.42f, 1.00f, 0.52f}, {1.12f, 0.70f, 0.46f}, {0.62f, 0.64f, 0.86f}, {0.36f, 0.42f, 0.68f}},  // a house in the evening
    {{0.58f, 0.54f, 0.46f}, {0.62f, 0.80f, 1.02f}, {0.34f, 0.48f, 0.70f}, {0.36f, 0.48f, 0.66f}, {0.20f, 0.28f, 0.44f}},  // the castle in the storm
    {{0.46f, 0.50f, 0.55f}, {0.84f, 0.94f, 1.02f}, {0.56f, 0.66f, 0.76f}, {0.56f, 0.64f, 0.72f}, {0.36f, 0.43f, 0.51f}},  // the prison before the morning
    {{0.52f, 0.57f, 0.92f}, {0.98f, 1.10f, 1.06f}, {0.78f, 0.98f, 1.04f}, {0.60f, 0.76f, 0.80f}, {0.42f, 0.58f, 0.66f}},  // the Water Temple
    {{0.50f, 0.47f, 0.60f}, {0.78f, 0.64f, 1.18f}, {0.46f, 0.34f, 0.82f}, {0.42f, 0.34f, 0.72f}, {0.26f, 0.19f, 0.50f}},  // the fortress
    {{0.44f, 0.44f, 0.48f}, {0.88f, 1.00f, 1.14f}, {0.58f, 0.72f, 0.94f}, {0.54f, 0.64f, 0.78f}, {0.36f, 0.45f, 0.60f}},  // Moldorm's tower
};

// The same house in winter, and on the evening on which the year ends (snow.h, lanterns.h)
constexpr WindowLook kInWinter{{0.66f, 0.43f, 0.24f}, {1.00f, 0.86f, 0.64f}, {0.46f, 0.57f, 0.80f}, {0.56f, 0.66f, 0.86f}, {0.36f, 0.46f, 0.70f}};
constexpr WindowLook kInTheEvening{{0.66f, 0.43f, 0.24f}, {0.34f, 0.46f, 0.84f}, {0.17f, 0.26f, 0.56f}, {0.30f, 0.41f, 0.78f}, {0.15f, 0.24f, 0.52f}};

const WindowLook& look_of(RoomWindow::Style style, const Lighting& lighting) {
    if (style != RoomWindow::kLattice || !lighting.snows()) return kLooks[style];
    return lighting.is_last_evening() ? kInTheEvening : kInWinter;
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
    if (!plane_) {
        const Corner corners[4] = {{-1, -1, 0, 0xffffffff, 0, 0}, {1, -1, 0, 0xffffffff, 0, 0}, {1, 1, 0, 0xffffffff, 0, 0}, {-1, 1, 0, 0xffffffff, 0, 0}};
        plane_ = graphics_.add_mesh(corners, 1);
    }
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 6, 1, 2);  // alpha keeps the rows of the picture
    graphics_.set_shader(shaders_[ShaderSet::kWindow]);
    const Look look(graphics_, shaders_, frame);
    look.put_lamps();
    look.put_night();
    put(graphics_, "Snow", frame.lighting.snows() ? static_cast<float>(std::fmod(static_cast<double>(frame.time), 20000)) : -1.0f);
}

void WindowDrawing::draw(const Frame& frame) {
    const Look look(graphics_, shaders_, frame);
    const double top = frame.camera.north() - 48, bottom = frame.camera.south() + 48;
    bool begun = false;
    rooms_.each([&](const RoomModel& room) {
        const Lighting::Room& light = frame.lighting.room(room.index);
        bool is_here = false;
        for (const RoomWindow& window : room.windows.all) {
            // Nobody has built one that lets nothing in.
            const bool is_shown = !window.is_above() && !RoomWindow::is_tall(window.style) && window.side != WallFrame::kSouth && (window.drawn || light.glass > 0);
            if (!is_shown || window.middle.y < top || window.middle.y > bottom) continue;
            if (!begun) begin(frame);
            if (!is_here) look.put_room(light, room.present);
            begun = is_here = true;
            draw_window(window, light, look_of(window.style, frame.lighting));
        }
    });
    if (begun) graphics_.set_shader(-1);
}

void WindowDrawing::draw_window(const RoomWindow& window, const Lighting::Room& light, const WindowLook& look) {
    constexpr float kBeside = 2, kAlong = 0.45f;  // the shade around it, and how much of its depth is left in a wall that one looks along
    const RoomWindow::Shape& shape = body_of(window.style);
    const bool is_aside = window.side == WallFrame::kWest || window.side == WallFrame::kEast;
    put_way(graphics_, "Middle", window.at(0, static_cast<double>(shape.below - shape_of(window.style).below), 0));
    put_way(graphics_, "Along", window.along);
    put_way(graphics_, "Down", window.down);
    put_way(graphics_, "Out", window.out);
    put(graphics_, "Pane", {static_cast<float>(window.style), shape.half, shape.tall, 0});
    put(graphics_, "Reach", {shape.half + shape.frame + kBeside, shape.tall + shape.frame + kBeside});
    put(graphics_, "Body", {shape.frame, is_aside ? shape.deep * kAlong : shape.deep, 0.12f, static_cast<float>(std::fmod(window.middle.x * 0.37 + window.middle.y * 0.11, 6))});
    put(graphics_, "Dark", 1 - light.open);
    put(graphics_, "Frame", look.frame * (0.9f + 0.1f * light.open));  // so that it does not catch the eye in the dark
    put(graphics_, "Low", (window.sunny ? look.low : look.low_aside) * light.glass);
    put(graphics_, "High", (window.sunny ? look.high : look.high_aside) * light.glass);
    graphics_.draw_mesh(plane_, 0, 1, graphics_.plain().texture);
}

}  // namespace beyond
