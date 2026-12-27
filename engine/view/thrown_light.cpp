#include "view/thrown_light.h"

#include <cmath>

#include "view/shade_maps.h"
#include "view/shader_tools.h"

namespace beyond {

void ThrownLight::open(Quality quality, const Size& part) {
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

void ThrownLight::draw(const Frame& frame, const WallMaps& maps, const LampShade& lamps, int shadows) {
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
    for (const bool upper : {false, true}) {
        graphics_.set_view(left_, top_, step * static_cast<float>(width_), step * static_cast<float>(height_), {upper ? width_ : 0, 0, width_, height_});
        look.put_flat(upper ? Atlas::kUpper : Atlas::kLower, {});
        put(graphics_, "OnFloor", FloorPair::mapping(frame.atlas, upper).numbers);
        put(graphics_, "OnKept", lamps.mapping(upper).numbers);
        put(graphics_, "Floor", {upper ? 0 : kLowerFloor, upper ? 0.0f : 1.0f, 0.5f});
        rooms_.each([&](const RoomModel& room) { draw_room(frame, room, maps.of(room), upper); });
    }
    graphics_.reset_target();
    spread();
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

// Twice across and down, the second time wider: some 20 pixels of the room.
void ThrownLight::spread() {
    graphics_.set_shader(shaders_[ShaderSet::kSpread]);
    const float width = static_cast<float>(2 * width_), height = static_cast<float>(height_), first = coarse_ > 4 ? 0.6f : 1.0f;
    for (int i = 0; i < kPasses; i++) {
        const bool across = i % 2 == 0;
        const float step = i < 2 ? first : first * 2.2f;
        graphics_.set_target(canvases_[i + 1]);
        put(graphics_, "Step", {across ? step / width : 0, across ? 0 : step / height});
        put_picture(graphics_, canvases_[i], {0, 0, width, height});
        graphics_.reset_target();
    }
}

}  // namespace beyond
