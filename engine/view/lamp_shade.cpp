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
    return left == other.left && top == other.top && rooms == other.rooms && std::memcmp(lamps, other.lamps, sizeof lamps) == 0 && std::equal(leans, leans + Lamps::kMost, other.leans) &&
        std::equal(around, around + Lamps::kMost, other.around);
}

// The maps of the lamps don't ask how much of the room is seen.
void LampShade::open(Quality quality, const Size& part) {
    if (canvas_) graphics_.remove_texture(canvas_);
    coarse_ = is_full(quality) ? 2 : 4;
    is_wide_ = quality > Quality::kSmallest;
    width_ = part.width + 2 * kGoes;
    height_ = part.height + 2 * kGoes;
    leans_ = is_full(quality) ? 3 : 1;
    canvas_ = graphics_.add_surface(kPictures * width_ / coarse_, leans_ * height_ / coarse_);
}

void LampShade::close() {
    if (canvas_) graphics_.remove_texture(canvas_);
    canvas_ = 0;
    for (const Map& map : maps_) graphics_.remove_texture(map.texture);
    maps_.clear();
    roaming_.close();
}

void LampShade::find_roaming(const Frame& frame) {
    if (coarse_ == 2 && !frame.atlas.is_tall() && !frame.lighting.rain()) roaming_.find(frame.lighting.lamps());
    else roaming_.close();
}

FloorPair::Mapping LampShade::mapping(bool upper) const {
    const float across = 1 / static_cast<float>(kPictures * width_), down = 1 / static_cast<float>(leans_ * height_);
    return {{(upper ? 1.0f : 0.0f) / kPictures - known_.left * across, -known_.top * down, across, down}};
}

void LampShade::show(bool upper, bool second, const Rectangle& seen, const Lamps& lamps) const {
    constexpr float kLeast = 0.1f;  // that a flame leans, or it hangs in a corner
    FloorPair::Mapping on = mapping(upper);
    on.numbers[0] += second ? 0.5f : 0.0f;
    float parts[3][4] = {};
    for (int i = 0; i < 4; i++) {
        const int number = second ? i + 4 : i;
        const float(&lamp)[4] = known_.lamps[number];
        if (lamp[3] <= 0 || roaming_.has(number)) continue;
        parts[0][i] = 1;
        const float strays[2] = {lamps.at(number).x - lamp[0], lamps.at(number).y - lamp[1]};
        for (const Map& map : maps_) {
            if (map.x != lamp[0] || map.y != lamp[1] || map.z != lamp[2] || map.upper != upper) continue;
            for (int way = 0; way < 2; way++) parts[way + 1][i] = map.shade.leans[way] < kLeast ? 0 : std::clamp(strays[way] / map.shade.leans[way], -1.0f, 1.0f);
        }
    }
    graphics_.set_shader(shaders_[ShaderSet::kSwayingShade]);
    graphics_.set_filter(true);
    put(graphics_, "OnShade", on.numbers);
    put(graphics_, "Parts", parts[0]);
    put(graphics_, "Right", parts[1]);
    put(graphics_, "Front", parts[2]);
    put_part(graphics_, canvas_, seen, {0, 0, 1, 1});
    graphics_.set_filter(false);
    graphics_.set_shader(-1);
}

LampShade::Known LampShade::look_around(const Frame& frame) const {
    Known now;
    const auto step = [](float at) { return (std::floor(at / kGoes + 0.5f) - 1) * kGoes; };
    now.left = step(frame.atlas.above.left);
    now.top = step(frame.atlas.above.top);
    rooms_.each([&](const RoomModel& room) { now.rooms = now.rooms * 31 + static_cast<uint32_t>(room.serial); });
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = frame.lighting.lamps().at(i);
        if (!lamp.fixed || lamp.sum() <= 0) continue;
        const Lamps::Place& rests = frame.lighting.lamps().rests(i);
        const float (&before)[4] = known_.lamps[i], reach = is_wide_ ? lamp.wide() : lamp.reach;
        const bool same = before[0] == rests.x && before[1] == rests.y && before[2] == rests.z && before[3] * kMore >= reach;
        const float place[4] = {rests.x, rests.y, rests.z, same ? before[3] : reach};
        std::copy_n(place, 4, now.lamps[i]);
        now.leans[i] = leans_ > 1 && lamp.wanders;
        now.around[i] = lamp.around;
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
    const Map* const map = upper && lamp[2] < 0 ? nullptr : &map_of(room, number, upper);
    const int pictures = map ? map->pictures() : 1;
    for (int i = 0; i < pictures; i++) {
        graphics_.set_view(known_.left, known_.top, static_cast<float>(width_), static_cast<float>(height_),
                           {(number / 4 * 2 + (upper ? 1 : 0)) * width_ / coarse_, i * height_ / coarse_, width_ / coarse_, height_ / coarse_});
        if (map) {
            const float part = 1 / static_cast<float>(pictures), first = static_cast<float>(i) * part;
            put_part(graphics_, map->texture, {map->shade.x, map->shade.y, map->shade.x + map->shade.side(), map->shade.y + map->shade.side()}, {0, first, 1, first + part});
        } else {
            // Nothing of it comes up to here.
            const float u = graphics_.plain().u, v = graphics_.plain().v;
            put_part(graphics_, graphics_.plain().texture, {lamp[0] - lamp[3], lamp[1] - lamp[3], lamp[0] + lamp[3], lamp[1] + lamp[3]}, {u, v, u, v});
        }
    }
}

const LampShade::Map& LampShade::map_of(const RoomModel& room, int number, bool upper) {
    const float(&lamp)[4] = known_.lamps[number];
    const bool leans = known_.leans[number];
    for (Map& map : maps_) {
        if (map.x != lamp[0] || map.y != lamp[1] || map.z != lamp[2] || map.serial != room.serial || map.upper != upper || map.reach * kMore < lamp[3]) continue;
        if (leans && map.pictures() == 1) continue;
        map.wanted = true;
        return map;
    }
    const float stands = upper || room.relief.tall || lamp[2] < 0 ? 0 : -kLowerFloor;  // on the upper floor, over the heights of the lower one
    maps_.push_back({lamp[0], lamp[1], lamp[2], lamp[3], room.serial, upper, true, 0,
                     rays_.shine(upper ? room.heights.upper : room.heights.lower, lamp[0], lamp[1], lamp[2] - (upper ? 0 : kLowerFloor), lamp[3], coarse_, stands, leans, known_.around[number])});
    Map& map = maps_.back();
    find_kept(room, map);
    std::vector<uint8_t> pixels(map.shade.dark.size() * 4);
    map.texture = graphics_.add_empty_texture(map.shade.size, map.pictures() * map.shade.size, false);
    for (int i = 0; i < map.pictures(); i++) {
        const std::vector<uint8_t>& from = i > 0 ? map.shade.leaning[i - 1] : map.shade.dark;
        for (size_t at = 0; at < from.size(); at++) std::fill_n(&pixels[4 * at], 4, from[at]);
        graphics_.fill_texture(map.texture, i * map.shade.size, map.shade.size, pixels.data());
    }
    return map;
}

// Four places of each tile are enough for that. Nobody sees what an abyss has of it.
void LampShade::find_kept(const RoomModel& room, Map& map) const {
    constexpr int kHalf = kTile / 2;
    constexpr float kOnFloor = 2;
    const HeightMap& heights = map.upper ? room.heights.upper : room.heights.lower;
    // The smallest quality only looks for shadows as far as a flame gets by itself.
    const float wide = is_wide_ ? map.reach : Lamp::wide_of(map.reach);
    for (int i = 0; i < 4 * room.grid.width * room.grid.height; i++) {
        const int column = i % (2 * room.grid.width), row = i / (2 * room.grid.width);
        const uint16_t cell = room.grid.cell(column / 2, row / 2);
        if (!(cell & kCellInner) || cell & (kCellWall | kCellRoof) || ((cell & kCellCover) != 0) != map.upper || !(cell & (kCellCover | kCellBed))) continue;
        const double x = room.grid.x + (column + 0.5) * kHalf, y = room.grid.y + (row + 0.5) * kHalf;
        const float across = (static_cast<float>(x) - map.x) / wide, down = (static_cast<float>(y) - map.y) / wide, near = 1 - across * across - down * down;
        if (near <= 0 || heights.at(x, y) > kOnFloor) continue;
        map.falls += near * near;
        map.kept += near * near * std::min(map.shade.until(x, y) / FireShade::kSoft, 1.0f);
    }
}

LampShade::Fallen LampShade::fallen(int lamp, Lamps::Floors floors) const {
    constexpr float kPlace = kTile * kTile / 4.0f;
    constexpr float kOfRoaming = 0.1f, kFloor = 0.5f;  // One that goes about has no map. So much is kept of its light, and so much of all around it is a floor.
    const float(&here)[4] = known_.lamps[lamp];
    float falls = 0, kept = 0;
    if (here[3] > 0) {
        for (const Map& map : maps_) {
            if (map.x == here[0] && map.y == here[1] && map.z == here[2] && (floors == Lamps::kBoth || map.upper == (floors == Lamps::kUpper))) falls += map.falls, kept += map.kept;
        }
        if (falls <= 0 && floors != Lamps::kBoth) return fallen(lamp, Lamps::kBoth);
    } else if (const float reach = roaming_.reach_of(lamp); reach > 0) {
        falls = kFloor * 1.05f * reach * reach / kPlace;  // of a circle, where Lamp::thrown_back has a third of it all
        kept = kOfRoaming * falls;
    }
    return {falls * kPlace, falls > 0 ? kept / falls : 0};
}
float LampShade::Fallen::beside(float taken) const {
    constexpr float kMost = 0.95f;
    return pixels > 0 ? std::min(still + (1 - still) * std::min(taken / pixels, 1.0f), kMost) : 0;
}

ShadeOfLamps LampShade::at(double x, double y, bool lower) const {
    ShadeOfLamps all;
    roaming_.add(all, x, y, lower);
    const RoomModel* const room = rooms_.room_at(x, y);
    if (!room || !room->relief.walls) return all;
    for (int i = 0; i < Lamps::kMost; i++) {
        const float(&lamp)[4] = known_.lamps[i];
        if (lamp[3] <= 0 || roaming_.has(i)) continue;  // or it goes about, or swings
        if (!lower && lamp[2] < 0) all.until[i] = 1;
        for (const Map& map : maps_) {
            if (map.x == lamp[0] && map.y == lamp[1] && map.z == lamp[2] && map.upper != lower) all.until[i] = map.shade.until(x, y) / FireShade::kHighest;
        }
    }
    return all;
}

}  // namespace beyond
