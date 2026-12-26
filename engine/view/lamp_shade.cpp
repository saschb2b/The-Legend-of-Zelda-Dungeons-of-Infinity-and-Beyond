#include "view/lamp_shade.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr float kMore = 1.05f;  // so much further one may reach until its map is made anew. Many lamps get brighter and weaker all the time

}  // namespace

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
}

void LampShade::close() {
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
    for (const Map& map : maps_) graphics_.remove_texture(map.texture);
    maps_.clear();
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
        const Lamps::Place& rests = frame.lighting.lamps().rests(i);
        const float (&before)[4] = known_.lamps[i];
        const bool same = before[0] == rests.x && before[1] == rests.y && before[2] == rests.z && before[3] * kMore >= lamp.reach;
        const float place[4] = {rests.x, rests.y, rests.z, same ? before[3] : lamp.reach};
        std::copy_n(place, 4, now.lamps[i]);
    }
    return now;
}

void LampShade::draw(const Frame& frame) {
    const Known now = look_around(frame);
    if (now == known_ && !graphics_.is_blank(canvas_)) return;
    known_ = now;
    for (Map& map : maps_) map.wanted = false;
    graphics_.set_target(canvas_);
    graphics_.clear(0);
    graphics_.set_blending(false);
    graphics_.set_filter(true);
    for (int i = 0; i < Lamps::kMost; i++) {
        const float(&lamp)[4] = known_.lamps[i];
        const RoomModel* const room = lamp[3] > 0 ? rooms_.room_at(lamp[0], lamp[1]) : nullptr;
        if (!room || !room->relief.walls) continue;
        graphics_.set_colour_writes(i % 4 == 0, i % 4 == 1, i % 4 == 2, i % 4 == 3);
        for (const bool upper : {false, true}) {
            if (upper ? !room->relief.tall : room->relief.tall || room->relief.below != nullptr) draw_lamp(*room, i, upper);
        }
    }
    graphics_.set_colour_writes(true, true, true, true);
    graphics_.set_filter(false);
    graphics_.set_blending(true);
    graphics_.reset_target();
    const auto is_gone = [&](const Map& map) {
        if (!map.wanted) graphics_.remove_texture(map.texture);
        return !map.wanted;
    };
    maps_.erase(std::remove_if(maps_.begin(), maps_.end(), is_gone), maps_.end());
}

void LampShade::draw_lamp(const RoomModel& room, int number, bool upper) {
    const float(&lamp)[4] = known_.lamps[number];
    graphics_.set_view(known_.left, known_.top, kWidth, kHeight, {(number / 4 * 2 + (upper ? 1 : 0)) * kWidth / coarse_, 0, kWidth / coarse_, kHeight / coarse_});
    if (upper && lamp[2] < 0) {
        // Nothing of it comes up to here.
        const float u = graphics_.plain().u, v = graphics_.plain().v;
        put_part(graphics_, graphics_.plain().texture, {lamp[0] - lamp[3], lamp[1] - lamp[3], lamp[0] + lamp[3], lamp[1] + lamp[3]}, {u, v, u, v});
        return;
    }
    const Map& map = map_of(room, lamp, upper);
    put_part(graphics_, map.texture, {map.shade.x, map.shade.y, map.shade.x + map.shade.side(), map.shade.y + map.shade.side()}, {0, 0, 1, 1});
}

const LampShade::Map& LampShade::map_of(const RoomModel& room, const float (&lamp)[4], bool upper) {
    for (Map& map : maps_) {
        if (map.x != lamp[0] || map.y != lamp[1] || map.z != lamp[2] || map.serial != room.serial || map.upper != upper || map.reach * kMore < lamp[3]) continue;
        map.wanted = true;
        return map;
    }
    const float stands = upper || room.relief.tall || lamp[2] < 0 ? 0 : -kLowerFloor;  // on the upper floor, over the heights of the lower one
    maps_.push_back({lamp[0], lamp[1], lamp[2], lamp[3], room.serial, upper, true, 0,
                     rays_.shine(upper ? room.heights.upper : room.heights.lower, lamp[0], lamp[1], lamp[2] - (upper ? 0 : kLowerFloor), lamp[3], coarse_, stands)});
    Map& map = maps_.back();
    std::vector<uint8_t> pixels(map.shade.dark.size() * 4);
    for (size_t i = 0; i < map.shade.dark.size(); i++) std::fill_n(&pixels[4 * i], 4, map.shade.dark[i]);
    map.texture = graphics_.add_empty_texture(map.shade.size, map.shade.size, false);
    graphics_.fill_texture(map.texture, 0, map.shade.size, pixels.data());
    return map;
}

ShadeOfLamps LampShade::at(double x, double y, bool lower) const {
    ShadeOfLamps all;
    const RoomModel* const room = rooms_.room_at(x, y);
    if (!room || !room->relief.walls) return all;
    for (int i = 0; i < Lamps::kMost; i++) {
        const float(&lamp)[4] = known_.lamps[i];
        if (lamp[3] <= 0) continue;
        if (!lower && lamp[2] < 0) all.until[i] = 1;
        for (const Map& map : maps_) {
            if (map.x == lamp[0] && map.y == lamp[1] && map.z == lamp[2] && map.upper != lower) all.until[i] = map.shade.until(x, y) / FireShade::kHighest;
        }
    }
    return all;
}

void LampShade::put(double x, double y, bool lower) const {
    const ShadeOfLamps all = at(x, y, lower);
    const float (&until)[Lamps::kMost] = all.until;
    beyond::put(graphics_, "UntilFirst", {until[0], until[1], until[2], until[3]});
    beyond::put(graphics_, "UntilSecond", {until[4], until[5], until[6], until[7]});
}

void LampShade::put_none() const {
    beyond::put(graphics_, "UntilFirst", {0, 0, 0, 0});
    beyond::put(graphics_, "UntilSecond", {0, 0, 0, 0});
}

}  // namespace beyond
