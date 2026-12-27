#include "view/sunbeams.h"

#include <algorithm>
#include <cmath>

#include "view/shader_tools.h"
#include "view/window_light.h"

namespace beyond {

namespace {

constexpr int kPieces = 4;  // one below the other, because what is higher is nearer to the camera

uint32_t packed(const Colour& colour, float much) {
    const auto part = [](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
    return part(colour.red) | part(colour.green) << 8 | part(colour.blue) << 16 | part(much) << 24;
}

}  // namespace

void Sunbeams::draw(const Frame& frame) const {
    if (!shaders_.has(ShaderSet::kSunbeam)) return;
    constexpr float kCanvas = 0.8f, kTogether = 3;  // how much of a colour that holds, and how strong all sheets are together
    rooms_.each([&](const RoomModel& room) {
        const Lighting::Room& light = frame.lighting.room(room.index);
        const float strength = light.mood.beam_strength * room.present;
        if (strength <= 0 || !light.sunlight.has_sun() || light_through(light.sunlight.style).air > 0) return;
        graphics_.set_matrix(Graphics::kWorld, {});
        graphics_.set_view(0, 0, static_cast<float>(frame.camera.width()), static_cast<float>(frame.camera.height()), graphics_.port());
        graphics_.set_blend_factors(2, 4, 1, 2);
        graphics_.set_shader(shaders_[ShaderSet::kSunbeam]);
        const float tall = shape_of(light.sunlight.style).tall, step = 2 * tall / static_cast<float>(sheets());
        Look(graphics_, shaders_, frame).put_sunlight(light);
        put(graphics_, "Sheets", {step / 2 - tall, step});
        for (int i = 0; i < light.sunlight.count; i++) {
            const RoomWindow& window = light.sunlight.panes[i].window;
            // Roots and curtains behind it keep their colours.
            const float thin = 1 - 0.75f * window.veils;
            add(frame, window, light.sunlight, packed(light.mood.beams * kCanvas, strength * thin * kTogether / static_cast<float>(sheets())));
        }
        graphics_.set_shader(-1);
    });
}

void Sunbeams::add(const Frame& frame, const RoomWindow& window, const Sunlight& light, uint32_t colour) const {
    constexpr float kSoft = 2, kWhole = 0.98f;
    const float kWider = RoomWindow::has_leaves(window.style) ? 1.35f : 1.15f;
    const RoomWindow::Shape& shape = shape_of(window.style);
    const float half = shape.half * kWider + kSoft, fallen = static_cast<float>(window.fallen);
    for (int i = 0; i < sheets(); i++) {
        const float down = ((static_cast<float>(i) + 0.5f) / static_cast<float>(sheets()) * 2 - 1) * shape.tall;
        const auto place = [&](float side, float along) -> Vertex {
            const RoomWindow::Way from = window.at(side * half, down, 0);
            // Every sheet ends at the floor.
            const double way = along * (fallen + from.z - window.middle.z);
            const TiltedCamera::Point at = frame.camera.project(from.x + light.across * way, from.y + light.down * way, from.z - way);
            return {static_cast<float>(at.x), static_cast<float>(at.y), colour, side * half, static_cast<float>(i) + along * kWhole};
        };
        Vertex* const corner = graphics_.quads(kPieces, graphics_.plain().texture);
        for (int piece = 0; piece < kPieces; piece++) {
            const float from = static_cast<float>(piece) / kPieces, to = static_cast<float>(piece + 1) / kPieces;
            Vertex* const four = corner + 4 * piece;
            four[0] = place(-1, from);
            four[1] = place(1, from);
            four[2] = place(1, to);
            four[3] = place(-1, to);
        }
    }
}

}  // namespace beyond
