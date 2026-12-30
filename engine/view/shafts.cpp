#include "view/shafts.h"

#include <algorithm>

#include "view/in_depth.h"
#include "view/openings.h"
#include "view/shader_tools.h"
#include "view/water.h"
#include "view/shaft_sides.h"
#include "view/window_light.h"

namespace beyond {

void Shafts::close() {
    if (sides_) graphics_.remove_block(sides_);
    if (around_) graphics_.remove_block(around_);
    sides_ = around_ = 0;
}

void Shafts::begin(const Frame& frame) {
    if (!sides_) {
        // Across the window and down it, and on the way of its light from the glass to the floor
        constexpr uint32_t kWhite = 0xffffffff;
        const Corner corners[12] = {{-1, -1, 0, kWhite, 0, 0}, {1, -1, 0, kWhite, 0, 0}, {1, -1, 1, kWhite, 0, 0}, {-1, -1, 1, kWhite, 0, 0},
                                    {-1, -1, 0, kWhite, 0, 0}, {-1, 1, 0, kWhite, 0, 0}, {-1, 1, 1, kWhite, 0, 0}, {-1, -1, 1, kWhite, 0, 0},
                                    {1, -1, 0, kWhite, 0, 0},  {1, 1, 0, kWhite, 0, 0},  {1, 1, 1, kWhite, 0, 0},  {1, -1, 1, kWhite, 0, 0}};
        sides_ = graphics_.add_mesh(corners, 3);
    }
    if (!around_ && frame.camera.is_around()) {
        const std::array<Corner, 24> corners = shaft_sides();
        around_ = graphics_.add_mesh(corners.data(), corners.size() / 4, true);
    }
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 4, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kShaft]);
    const TiltedCamera::Way eye = frame.camera.eye();
    put(graphics_, "EyeAt", {eye.x, eye.y, eye.z});
}

void Shafts::draw(const Frame& frame, const Water& water) {
    if (!shaders_.has(ShaderSet::kShaft)) return;
    const double eye = frame.camera.leaning().between(static_cast<double>(frame.camera.eye().x));
    // Where a wall leans back before an eye behind the player its windows go with it, and a shaft would be left standing in the air.
    constexpr double kGone = 0.4;
    bool begun = false;
    rooms_.each([&](const RoomModel& room) {
        const Lighting::Room& light = frame.lighting.room(room.index);
        const float strength = light_through(light.sunlight.style).air * light.mood.beam_strength * room.present * room.above;  // It comes with its window.
        if (strength <= 0 || !light.sunlight.has_sun()) return;
        if (!begun) {
            begin(frame);
            put_texture(graphics_, "Water", water.canvas(), Graphics::kFiltered);
            put(graphics_, "OnWater", water.mapping(Water::kOnUpper).numbers);
            begun = true;
        }
        const Look look(graphics_, shaders_, frame);
        look.put_sunlight(light);
        const Opening* const opening = opening_of(light.sunlight.style);
        put(graphics_, "AtFloor", opening ? opening->at_floor : 0.25f);
        for (int i = 0; i < light.sunlight.count; i++) {
            const Sunlight::Pane& pane = light.sunlight.panes[i];
            const RoomWindow& window = pane.window;
            if (pane.daylight <= 0 || !UpperStorey::is_seen(window.side, window.middle.x, eye, room.passes)) continue;
            const double leans = std::min(frame.camera.leaning().of(window.side) / kGone, 1.0), stays = 1 - leans * leans * (3 - 2 * leans);
            if (stays <= 0) continue;
            // On the way to a room beside this one the eye goes over the wall of its window. It comes little by little.
            constexpr double kSoon = 40;
            const bool comes = room.passes && window.side != WallFrame::kNorth;
            const float over = comes ? static_cast<float>(std::min((std::fabs(eye - window.middle.x) - UpperStorey::kOver) / kSoon, 1.0)) : 1;
            const float much = over * pane.daylight * static_cast<float>(stays);
            if (much <= 0) continue;
            put(graphics_, "Tint", light.mood.beams * (strength * much));
            look.put_watcher(room.index, window);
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
    // It ends on the floor where its patch lies. In a hall with a deep floor that is this one, although the window itself is in an upper wall.
    const bool is_deep = window.lower || window.middle.z - window.fallen < static_cast<double>(kLowerFloor) / 2;
    put(graphics_, "Floor", is_deep ? kLowerFloor : 0.0f);
    if (frame.camera.is_around()) {
        const float (&reach)[4] = window.in_air.reach;
        put(graphics_, "Floor", window.in_air.floor);
        put(graphics_, "OverFoot", {window.in_air.over_foot, window.in_air.begins});
        put(graphics_, "Goes", {reach[0], reach[1], reach[2], reach[3]});
        const InDepth lies(graphics_, kLyingOn | Graphics::kOneSided);  // One of its sides is the patch on the floor.
        graphics_.draw_mesh(around_, 0, 6, graphics_.plain().texture);
        return;
    }
    graphics_.draw_mesh(sides_, 0, 1, graphics_.plain().texture);
    // Of the other two the eye sees one at most: that behind which it stands
    const TiltedCamera::Way eye = frame.camera.eye();
    const float way_x = eye.x + light.across * eye.z - pane.x, way_y = eye.y + light.down * eye.z - pane.y;
    const float aside = way_x * pane.turn[0] + way_y * pane.turn[1], fallen = pane.z + (way_x * pane.turn[2] + way_y * pane.turn[3]) * pane.rise - eye.z;
    const float half = shape_of(window.style).half * (1 + light.near * fallen);
    if (aside < -half) graphics_.draw_mesh(sides_, 1, 1, graphics_.plain().texture);
    if (aside > half) graphics_.draw_mesh(sides_, 2, 1, graphics_.plain().texture);
}

}  // namespace beyond
