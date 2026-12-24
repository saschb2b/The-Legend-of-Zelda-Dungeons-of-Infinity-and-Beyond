#include "view/lamp_shade.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "view/shader_tools.h"

namespace beyond {

// --- The maps --------------------------------------------------------------------------------------------------------

void WallMaps::update() {
    const auto is_gone = [&](const Map& map) {
        bool there = false;
        rooms_.each([&](const RoomModel& room) { there = there || room.serial == map.serial; });
        if (!there && map.texture) graphics_.remove_texture(map.texture);
        return !there;
    };
    maps_.erase(std::remove_if(maps_.begin(), maps_.end(), is_gone), maps_.end());
    rooms_.each([&](const RoomModel& room) {
        if (of(room).serial == room.serial && room.serial) return;
        Map map{room.serial, 0, map_walls(room.relief)};
        if (!map.walls.empty) map.texture = graphics_.add_texture(map.walls.picture);
        maps_.push_back(std::move(map));
    });
}

void WallMaps::close() {
    for (const Map& map : maps_) {
        if (map.texture) graphics_.remove_texture(map.texture);
    }
    maps_.clear();
}

const WallMaps::Map& WallMaps::of(const RoomModel& room) const {
    const auto found = std::find_if(maps_.begin(), maps_.end(), [&](const Map& map) { return map.serial == room.serial; });
    return found == maps_.end() ? none_ : *found;
}

// --- The shade -------------------------------------------------------------------------------------------------------

bool LampShade::Known::operator==(const Known& other) const {
    return left == other.left && top == other.top && rooms == other.rooms && std::memcmp(lamps, other.lamps, sizeof lamps) == 0;
}

void LampShade::open(Quality quality) {
    coarse_ = is_full(quality) ? 2 : 4;
    canvas_ = graphics_.add_surface(kPictures * kWidth / coarse_, kHeight / coarse_);
    is_new_ = true;
}

void LampShade::close() {
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
}

FloorPair::Mapping LampShade::mapping(bool upper) const {
    constexpr float kAcross = 1.0f / (kPictures * kWidth), kDown = 1.0f / kHeight;
    return {{(upper ? 1.0f : 0.0f) / kPictures - known_.left * kAcross, -known_.top * kDown, kAcross, kDown}};
}

void LampShade::show(bool upper, bool second, const Rectangle& seen, const Rectangle& to) const {
    const FloorPair::Mapping on = mapping(upper);
    const float left = on.numbers[0] + (second ? 0.5f : 0.0f), top = on.numbers[1], across = on.numbers[2], down = on.numbers[3];
    put_part(graphics_, canvas_, to, {left + seen.left * across, top + seen.top * down, left + seen.right * across, top + seen.bottom * down});
}

LampShade::Known LampShade::look_around(const Frame& frame) const {
    Known now;
    const auto step = [](float at) { return (std::floor(at / kGoes + 0.5f) - 1) * kGoes; };
    now.left = step(frame.atlas.above.left);
    now.top = step(frame.atlas.above.top);
    rooms_.each([&](const RoomModel& room) { now.rooms = now.rooms * 31 + room.serial; });
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = frame.lighting.lamps().at(i);
        if (!lamp.fixed || lamp.sum() <= 0) continue;
        const float place[4] = {lamp.x, lamp.y, lamp.z, lamp.reach};
        std::copy_n(place, 4, now.lamps[i]);
    }
    return now;
}

void LampShade::draw(const Frame& frame, const WallMaps& maps) {
    const Known now = look_around(frame);
    if (!is_new_ && now == known_) return;
    known_ = now;
    is_new_ = false;
    graphics_.set_target(canvas_);
    graphics_.clear(0);
    graphics_.set_blending(false);
    graphics_.set_filter(true);
    graphics_.set_shader(shaders_[ShaderSet::kLampShade]);
    for (int i = 0; i < Lamps::kMost; i++) {
        const float(&lamp)[4] = known_.lamps[i];
        const RoomModel* const room = lamp[3] > 0 ? rooms_.room_at(lamp[0], lamp[1]) : nullptr;
        if (!room || !maps.of(*room).texture) continue;  // no wall is in its way
        graphics_.set_colour_writes(i % 4 == 0, i % 4 == 1, i % 4 == 2, i % 4 == 3);
        for (const bool upper : {false, true}) {
            if (upper ? !room->relief.tall : room->relief.tall || room->relief.below != nullptr) draw_lamp(*room, maps.of(*room), i, upper);
        }
    }
    graphics_.set_colour_writes(true, true, true, true);
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
    graphics_.set_blending(true);
    graphics_.reset_target();
}

void LampShade::draw_lamp(const RoomModel& room, const WallMaps::Map& map, int number, bool upper) {
    constexpr float kFlame = 7;  // half the width of what gives light
    const float(&lamp)[4] = known_.lamps[number];
    const float floor = upper ? 0 : kLowerFloor, high = std::max(lamp[2] - floor, 4.0f);
    // So much of the way from the lower floor to the lamp lies below the upper one.
    const float below = upper || room.relief.tall ? 0 : std::min(-kLowerFloor / high, 1.0f);
    graphics_.set_view(known_.left, known_.top, kWidth, kHeight, {(number / 4 * 2 + (upper ? 1 : 0)) * kWidth / coarse_, 0, kWidth / coarse_, kHeight / coarse_});
    put(graphics_, "Lamp", {lamp[0] - map.walls.x, lamp[1] - map.walls.y, lamp[2] < floor ? 1.0f : 0.0f, kFlame});
    put(graphics_, "Size", {map.walls.width(), map.walls.height(), below});
    const Rectangle reached{lamp[0] - lamp[3], lamp[1] - lamp[3], lamp[0] + lamp[3], lamp[1] + lamp[3]};
    const auto across = [&](float x) { return (x - map.walls.x) / map.walls.width(); };
    const auto down = [&](float y) { return (y - map.walls.y) / map.walls.height(); };
    put_part(graphics_, map.texture, reached, {across(reached.left), down(reached.top), across(reached.right), down(reached.bottom)});
}

}  // namespace beyond
