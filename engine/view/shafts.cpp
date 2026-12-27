#include "view/shafts.h"

#include <algorithm>

#include "view/shader_tools.h"
#include "view/window_light.h"

namespace beyond {

void Shafts::close() {
    if (sides_) graphics_.remove_block(sides_);
    sides_ = 0;
}

void Shafts::begin(const Frame& frame) {
    if (!sides_) {
        // Across the window and down it, and on the way of its light from the glass to the floor
        constexpr uint32_t kWhite = 0xffffffff;
        const Corner corners[12] = {{-1, -1, 0, kWhite, 0, 0}, {1, -1, 0, kWhite, 0, 0},  {1, -1, 1, kWhite, 0, 0},  {-1, -1, 1, kWhite, 0, 0},
                                    {-1, -1, 0, kWhite, 0, 0}, {-1, 1, 0, kWhite, 0, 0}, {-1, 1, 1, kWhite, 0, 0},  {-1, -1, 1, kWhite, 0, 0},
                                    {1, -1, 0, kWhite, 0, 0},  {1, 1, 0, kWhite, 0, 0},  {1, 1, 1, kWhite, 0, 0},   {1, -1, 1, kWhite, 0, 0}};
        sides_ = graphics_.add_mesh(corners, 3);
    }
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 4, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kShaft]);
    const TiltedCamera::Way eye = frame.camera.eye();
    put(graphics_, "EyeAt", {eye.x, eye.y, eye.z});
}

void Shafts::draw(const Frame& frame) {
    if (!shaders_.has(ShaderSet::kShaft)) return;
    const double eye = static_cast<double>(frame.camera.eye().x);
    bool begun = false;
    rooms_.each([&](const RoomModel& room) {
        const Lighting::Room& light = frame.lighting.room(room.index);
        const float strength = light_through(light.sunlight.style).air * light.mood.beam_strength * room.present * room.above;  // It comes with its window.
        if (strength <= 0 || !light.sunlight.has_sun()) return;
        if (!begun) begin(frame);
        begun = true;
        Look(graphics_, shaders_, frame).put_sunlight(light);
        for (int i = 0; i < light.sunlight.count; i++) {
            const Sunlight::Pane& pane = light.sunlight.panes[i];
            const RoomWindow& window = pane.window;
            if (!UpperStorey::is_seen(window.side, window.middle.x, eye, room.passes)) continue;
            // On the way to a room beside this one the eye goes over the wall of its window. It comes little by little.
            constexpr double kSoon = 40;
            const bool comes = room.passes && window.side != WallFrame::kNorth;
            const double much = comes ? std::min((std::fabs(eye - window.middle.x) - UpperStorey::kOver) / kSoon, 1.0) : 1;
            put(graphics_, "Tint", light.mood.beams * (strength * static_cast<float>(much)));
            draw_shaft(frame, light.sunlight, pane);
        }
    });
    if (begun) graphics_.set_shader(-1);
}

void Shafts::draw_shaft(const Frame& frame, const Sunlight& light, const Sunlight::Pane& pane) {
    const RoomWindow& window = pane.window;
    const auto put_way = [&](const char* name, const RoomWindow::Way& way) { put(graphics_, name, {static_cast<float>(way.x), static_cast<float>(way.y), static_cast<float>(way.z)}); };
    put_way("Middle", window.middle);
    put_way("Along", window.along);
    put_way("Down", window.down);
    put(graphics_, "PaneAt", {pane.x, pane.y, pane.z, pane.rise});
    put(graphics_, "PaneTurn", pane.turn);
    put(graphics_, "Floor", window.lower ? static_cast<float>(kLowerFloor) : 0.0f);
    graphics_.draw_mesh(sides_, 0, 1, graphics_.plain().texture);
    // Of the other two the eye sees one at most: that behind which it stands
    const TiltedCamera::Way eye = frame.camera.eye();
    const float aside = (eye.x + light.across * eye.z - pane.x) * pane.turn[0] + (eye.y + light.down * eye.z - pane.y) * pane.turn[1];
    const float half = shape_of(window.style).half;
    if (aside < -half) graphics_.draw_mesh(sides_, 1, 1, graphics_.plain().texture);
    if (aside > half) graphics_.draw_mesh(sides_, 2, 1, graphics_.plain().texture);
}

}  // namespace beyond
