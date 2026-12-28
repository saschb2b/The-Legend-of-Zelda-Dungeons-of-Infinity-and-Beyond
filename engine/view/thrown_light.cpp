#include "view/thrown_light.h"

#include <cmath>

#include "view/shade_maps.h"
#include "view/shader_tools.h"

namespace beyond {

void ThrownLight::open(Quality quality, const Size& part) {
    close();
    coarse_ = is_full(quality) ? 4 : 8;
    width_ = part.width / coarse_ + 1;
    height_ = part.height / coarse_ + 1;
    for (int& canvas : canvases_) {
        canvas = graphics_.add_surface(2 * width_, height_);
        graphics_.set_fleeting(canvas, true);
    }
}

void ThrownLight::close() {
    for (int& canvas : canvases_) {
        if (canvas) graphics_.remove_texture(canvas);
        canvas = 0;
    }
}

FloorPair::Mapping ThrownLight::mapping(bool upper) const {
    const float across = 1 / static_cast<float>(2 * width_ * coarse_), down = 1 / static_cast<float>(height_ * coarse_);
    return {{(upper ? 0.5f : 0.0f) - left_ * across, -top_ * down, across, down}};
}

void ThrownLight::show(bool upper, const Rectangle& seen, const Rectangle& to) const {
    const FloorPair::Mapping on = mapping(upper);
    const float left = on.numbers[0], top = on.numbers[1], across = on.numbers[2], down = on.numbers[3];
    put_part(graphics_, canvas(), to, {left + seen.left * across, top + seen.top * down, left + seen.right * across, top + seen.bottom * down});
}

void ThrownLight::draw(const Frame& frame, const WallMaps& maps, const LampShade& lamps, int shadows, const FloorPair::Mapping (&on_shadows)[2]) {
    const float step = static_cast<float>(coarse_);
    left_ = std::floor(frame.atlas.above.left / step) * step;
    top_ = std::floor(frame.atlas.above.top / step) * step;
    const Look look(graphics_, shaders_, frame);
    graphics_.set_blending(false);
    graphics_.set_filter(true);
    graphics_.set_target(canvases_[0]);
    graphics_.clear(0);
    graphics_.set_shader(shaders_[ShaderSet::kThrown]);
    look.put_lamps();
    put_texture(graphics_, "Shade", shadows, Graphics::kFiltered);
    put_texture(graphics_, "Kept", lamps.canvas(), Graphics::kFiltered);
    const bool is_around = frame.camera.is_around();
    for (const bool upper : {false, true}) {
        if (is_around && !rooms_.has_floor(upper)) continue;
        if (is_around) clip(frame, upper, 0);
        graphics_.set_view(left_, top_, step * static_cast<float>(width_), step * static_cast<float>(height_), {upper ? width_ : 0, 0, width_, height_});
        look.put_flat(upper ? Atlas::kUpper : Atlas::kLower, {});
        // Today's view takes no more of that picture than the game's own window needs, also in a wider one.
        if (!is_around) put(graphics_, "FlatSize", {Atlas::kWidth - 0.5f, Atlas::kHeight - 0.5f});
        put(graphics_, "OnFloor", on_shadows[upper].numbers);
        put(graphics_, "OnKept", lamps.mapping(upper).numbers);
        put(graphics_, "Floor", {upper ? 0 : kLowerFloor, upper ? 0.0f : 1.0f, 0.5f});
        rooms_.each([&](const RoomModel& room) { draw_room(frame, room, maps.of(room), upper); });
    }
    graphics_.set_clip({});
    graphics_.reset_target();
    spread(frame);
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
    graphics_.set_blending(true);
}

void ThrownLight::draw_room(const Frame& frame, const RoomModel& room, const WallMaps::Map& map, bool upper) {
    if (upper ? room.relief.tall : !room.relief.tall && !room.relief.below) return;
    Look(graphics_, shaders_, frame).put_room(frame.lighting.room(room.index), room.present);
    frame.shades.put(room, upper);
    put_texture(graphics_, "Walls", map.texture ? map.texture : graphics_.plain().texture, Graphics::kFiltered);
    if (map.texture) put(graphics_, "OnMap", {map.walls.x, map.walls.y, 1 / map.walls.width(), 1 / map.walls.height()});
    else put(graphics_, "OnMap", {0, 0, 0, 0});
    const Rectangle all{static_cast<float>(room.left), static_cast<float>(room.top), static_cast<float>(room.right), static_cast<float>(room.bottom)};
    put_part(graphics_, frame.flat, all, all);
}

// Of what an eye sees that goes around the player, and so much more of the room as all that comes after this pass still takes from around that.
void ThrownLight::clip(const Frame& frame, bool upper, int pass) {
    constexpr float kMore = 24, kReaches = 4;  // `kReaches`: kWideBlur, times its step
    const float first = coarse_ > 4 ? 0.6f : 1.0f, points = kReaches * first * (pass < 2 ? 1 + 2.2f : pass < 4 ? 2.2f : 0);
    const float step = static_cast<float>(coarse_);
    const Rectangle all{left_, top_, left_ + step * static_cast<float>(width_), top_ + step * static_cast<float>(height_)};
    graphics_.set_clip(FloorPair::seen(frame.camera, all, {upper ? width_ : 0, 0, width_, height_}, kMore + step * points));
}

// Twice across and down, the second time wider: some 20 pixels of the room.
void ThrownLight::spread(const Frame& frame) {
    graphics_.set_shader(shaders_[ShaderSet::kSpread]);
    const float width = static_cast<float>(2 * width_), height = static_cast<float>(height_), first = coarse_ > 4 ? 0.6f : 1.0f;
    for (int i = 0; i < kPasses; i++) {
        const bool across = i % 2 == 0;
        const float step = i < 2 ? first : first * 2.2f;
        graphics_.set_target(canvases_[i + 1]);
        put(graphics_, "Step", {across ? step / width : 0, across ? 0 : step / height});
        const auto draw = [&] { put_picture(graphics_, canvases_[i], {0, 0, width, height}); };
        if (frame.camera.is_around()) {
            graphics_.clear(0);
            for (const bool upper : {false, true}) {
                if (!rooms_.has_floor(upper)) continue;
                clip(frame, upper, i + 1);
                draw();
            }
            graphics_.set_clip({});
        } else {
            draw();
        }
        graphics_.reset_target();
    }
}

}  // namespace beyond
