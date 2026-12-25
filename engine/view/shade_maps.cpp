#include "view/shade_maps.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <utility>

#include "view/lighting.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

// A step takes so long on a PC, in thousandths of a millisecond for every pixel, and so many times as long where light gets below something.
constexpr float kTakes = 0.0012f, kCrowns = 1.3f;
// So far from a room stands what throws a shadow into it, at most. Between the rooms of the village there is no wall.
constexpr int kBeside = 48;

}  // namespace

void ShadeMaps::remove(Map& map) {
    for (Floor& floor : map.floors) {
        if (floor.texture) graphics_.remove_texture(floor.texture);
        floor.texture = 0;
    }
}

void ShadeMaps::close() {
    for (Map& map : maps_) remove(map);
    maps_.clear();
}

// --- How they are made -----------------------------------------------------------------------------------------------

void ShadeMaps::look_at_rooms(const Lighting& lighting, int passed) {
    lighting_ = &lighting;
    // Of a room that is built anew right now the old map stays.
    const auto is_gone = [&](Map& map) {
        if (rooms_.has(map.floor, map.index)) return false;
        remove(map);
        return true;
    };
    maps_.erase(std::remove_if(maps_.begin(), maps_.end(), is_gone), maps_.end());
    std::vector<int> seen;
    rooms_.each([&](const RoomModel& room) {
        Map& map = look_at(room);
        map.rains = rains_in(room);
        map.bare = map.number ? 0 : map.bare + 1;
        const Slant fall = fall_in(room);
        falls_ += !(map.wanted == fall);
        map.wanted = fall;
        seen.push_back(room.index);
    });
    const float pace = static_cast<float>(passed) / 16;
    for (Map& map : maps_) {
        const auto is_turning = [&] { return !map.floors[0].before.empty() || !map.floors[1].before.empty(); };
        if (!is_turning()) continue;
        const bool is_seen = std::find(seen.begin(), seen.end(), map.index) != seen.end();
        for (Floor& floor : map.floors) turn(floor, is_seen ? pace : 1);
        if (map.is_done && !is_turning()) map.number = ++last_;  // the skins of the smallest quality have it only once (structure.h)
    }
}

bool ShadeMaps::rains_in(const RoomModel& room) const { return !room.relief.indoors && (lighting_->rain() || lighting_->rains()); }

Slant ShadeMaps::fall_in(const RoomModel& room) const { return Lighting::fall_in(room, lighting_->is_dark(room.index)); }

ShadeMaps::Beside ShadeMaps::find_beside(const RoomModel& room) const {
    Beside beside;
    if (!room.place.is_outdoors) return beside;
    Level::Room place;
    for (int index = 0; index < rooms_.level().rooms(); index++) {
        if (index == room.index || !rooms_.level().find_room(index, place) || !place.is_outdoors) continue;
        if (place.x > room.right || place.right() < room.left || place.y > room.bottom || place.bottom() < room.top) continue;
        const RoomModel* const other = rooms_.find_ready(index);
        if (other) beside.rooms.push_back(other);
        else beside.all = false, beside.seen = beside.seen && !rooms_.is_in_picture(index);
    }
    return beside;
}

// What stands beside it counts when somebody could soon see their border, or when all of that is known: nobody works on a room again for each of its
// neighbours.
bool ShadeMaps::is_right(const Map& map, const RoomModel& room) const {
    if (map.serial != room.serial || !(map.fall == fall_in(room))) return false;
    const Beside beside = find_beside(room);
    const auto is_near = [&](const RoomModel& one) {
        bool found = false;
        rooms_.each_model([&](const RoomModel& near) { found = found || &near == &one; });
        return found;
    };
    const bool is_near_itself = is_near(room);
    return std::all_of(beside.rooms.begin(), beside.rooms.end(), [&](const RoomModel* other) {
        const bool is_in = std::find(map.beside.begin(), map.beside.end(), other->serial) != map.beside.end();
        return is_in || !(beside.all || (is_near_itself && is_near(*other)));
    });
}

ShadeMaps::Map& ShadeMaps::look_at(const RoomModel& room) {
    const Map* const map = find(room);
    if (map) return maps_[static_cast<size_t>(map - maps_.data())];
    maps_.emplace_back();
    maps_.back().index = room.index;
    maps_.back().floor = room.floor;
    return maps_.back();
}

bool ShadeMaps::needs(const RoomModel& room) const {
    if (!lighting_ || rains_in(room)) return false;
    const Map* const map = find(room);
    if (map && map->is_done && is_right(*map, room)) return false;
    return find_beside(room).seen;  // or it would only be for a moment
}

float ShadeMaps::next_takes(const RoomModel& room) {
    const double pixels = std::min((room.right - room.left) * (room.bottom - room.top), static_cast<double>(RoomShadeBuilder::kPixels));
    return static_cast<float>(pixels) * kTakes * (room.heights.lower.under.empty() && room.heights.upper.under.empty() ? 1 : kCrowns);
}

float ShadeMaps::work_on(const RoomModel& room, float time) {
    const float takes = next_takes(room);
    Map& map = look_at(room);
    if (!is_right(map, room)) begin(map, room);
    float took = 0;
    while (!map.is_done && (took == 0 || took + takes <= time)) {
        took += takes;
        const bool is_bare = map.number == 0 && map.bare > 1;
        if (step(map.floors[0], is_bare) || step(map.floors[1], is_bare)) continue;
        map.is_done = true;
        if (map.floors[0].before.empty() && map.floors[1].before.empty()) map.number = ++last_;
    }
    return std::max(took, takes);
}

// A room that only looks different now throws the same shadows.
void ShadeMaps::begin(Map& map, const RoomModel& room) {
    const Slant fall = fall_in(room);
    const std::vector<const RoomModel*> beside = find_beside(room).rooms;
    std::unique_ptr<HeightMap> joined[2];
    uint64_t sum = 0;
    for (const bool upper : {false, true}) {
        const auto heights_of = [upper](const RoomModel& of) -> const HeightMap& { return upper ? of.heights.upper : of.heights.lower; };
        const HeightMap& own = heights_of(room);
        if (room.place.is_outdoors && !own.rises.empty()) {
            constexpr float kFar = kBeside;
            joined[upper] = std::make_unique<HeightMap>(Rectangle{own.x - kFar, own.y - kFar, own.x + static_cast<float>(own.width) + kFar, own.y + static_cast<float>(own.height) + kFar}, own.floor);
            joined[upper]->take_in(own);
            for (const RoomModel* const other : beside) joined[upper]->take_in(heights_of(*other));
        }
        sum = sum * 3 + (joined[upper] ? *joined[upper] : own).sum();
    }
    map.beside.clear();
    for (const RoomModel* const other : beside) map.beside.push_back(other->serial);
    map.is_done = map.is_done && map.fall == fall && map.sum == sum;
    map.serial = room.serial;
    map.fall = fall;
    map.sum = sum;
    if (map.is_done) return;
    for (const bool upper : {false, true}) {
        Floor& floor = map.floors[upper];
        floor.builder.reset();
        floor.heights = std::move(joined[upper]);
        const HeightMap& heights = floor.heights ? *floor.heights : upper ? room.heights.upper : room.heights.lower;
        if (!heights.rises.empty()) floor.builder = std::make_unique<RoomShadeBuilder>(heights, fall, floor.heights ? kBeside : 0);
    }
}

bool ShadeMaps::prepare(const Lighting& lighting) {
    look_at_rooms(lighting);
    constexpr float kPortion = 1000;
    bool found = false;
    rooms_.each_model([&](const RoomModel& room) {
        if (found || !needs(room)) return;
        found = true;
        work_on(room, kPortion);
    });
    return found;
}

size_t ShadeMaps::bytes_of(const RoomModel& room) const {
    const Map* const map = find(room);
    return map ? 2 * (map->floors[0].shade.points.size() + map->floors[1].shade.points.size()) : 0;
}

// False if nothing was left to do.
bool ShadeMaps::step(Floor& floor, bool is_bare) {
    if (!floor.builder) return false;
    if (floor.builder->step()) return true;
    RoomShade shade = floor.builder->take();
    floor.builder.reset();
    floor.heights.reset();
    turn(floor, 1);
    if (floor.texture && (floor.width != shade.width || floor.height != shade.height)) {
        graphics_.remove_texture(floor.texture);
        floor.texture = 0;
    }
    const bool is_first = !floor.texture;
    floor.width = shade.width;
    floor.height = shade.height;
    std::swap(floor.shade, shade);
    if (is_first) floor.texture = graphics_.add_empty_texture(floor.width, floor.height, false);
    if (!is_first) {
        show_new(floor, std::move(shade.points));
    } else if (is_bare) {
        const uint32_t kAllLight = 0xffff00ff;
        std::vector<uint8_t> before(floor.shade.points.size());
        for (size_t i = 0; i < before.size(); i += sizeof kAllLight) std::memcpy(&before[i], &kAllLight, sizeof kAllLight);
        show_new(floor, std::move(before));
    } else {
        graphics_.fill_texture(floor.texture, 0, floor.height, floor.shade.points.data());
    }
    return true;
}

// Only the rows in which something is different have to change.
void ShadeMaps::show_new(Floor& floor, std::vector<uint8_t> before) {
    const size_t line = static_cast<size_t>(floor.width) * 4, rows = static_cast<size_t>(floor.height);
    const auto is_same = [&](size_t row) { return std::memcmp(&before[row * line], &floor.shade.points[row * line], line) == 0; };
    size_t first = 0, last = rows;
    while (first < rows && is_same(first)) first++;
    while (last > first && is_same(last - 1)) last--;
    if (first == last) return;
    floor.before.assign(before.begin() + static_cast<std::ptrdiff_t>(first * line), before.begin() + static_cast<std::ptrdiff_t>(last * line));
    floor.first = static_cast<int>(first);
    floor.turned = 0;
    turn(floor, 0);
}

// So nothing jumps when a door closes.
void ShadeMaps::turn(Floor& floor, float much) {
    if (floor.before.empty()) return;
    floor.turned = std::min(floor.turned + much, 1.0f);
    const int line = floor.width * 4, part = static_cast<int>(std::lround(floor.turned * 256));
    const uint8_t *const from = floor.before.data(), *const to = &floor.shade.points[static_cast<size_t>(floor.first) * static_cast<size_t>(line)];
    mixed_.resize(floor.before.size());
    for (size_t i = 0; i < mixed_.size(); i++) mixed_[i] = static_cast<uint8_t>((from[i] * (256 - part) + to[i] * part) >> 8);
    graphics_.fill_texture(floor.texture, floor.first, static_cast<int>(mixed_.size()) / line, mixed_.data());
    if (part == 256) floor.before = {};
}

// --- What they say ---------------------------------------------------------------------------------------------------

const ShadeMaps::Map* ShadeMaps::find(const RoomModel& room) const {
    const auto found = std::find_if(maps_.begin(), maps_.end(), [&](const Map& map) { return map.index == room.index && map.floor == room.floor; });
    return found == maps_.end() ? nullptr : &*found;
}

int ShadeMaps::texture(const RoomModel& room, bool upper) const {
    const Map* const map = find(room);
    return map && !map->rains ? map->floors[upper].texture : 0;
}

void ShadeMaps::show(const RoomModel& room, bool upper, const Rectangle& place) const {
    const int texture = this->texture(room, upper);
    if (!texture) return;
    const Floor& floor = find(room)->floors[upper];
    const RoomShade& shade = floor.shade;
    const float across = 1 / static_cast<float>(shade.width), down = 1 / static_cast<float>(shade.height);
    const auto show_part = [&](const RoomShade::Part& part) {
        const Rectangle there{std::max(static_cast<float>(part.left), place.left - shade.x), std::max(static_cast<float>(part.top), place.top - shade.y),
                              std::min(static_cast<float>(part.right), place.right - shade.x), std::min(static_cast<float>(part.bottom), place.bottom - shade.y)};
        if (there.left >= there.right || there.top >= there.bottom) return;
        put_part(graphics_, texture, {shade.x + there.left, shade.y + there.top, shade.x + there.right, shade.y + there.bottom}, {there.left * across, there.top * down, there.right * across, there.bottom * down});
    };
    if (!floor.before.empty()) return show_part({0, 0, shade.width, shade.height});
    for (const RoomShade::Part& part : shade.parts) show_part(part);
}

int ShadeMaps::number_of(const RoomModel& room) const {
    const Map* const map = find(room);
    return map && !map->rains ? map->number : 0;
}

void ShadeMaps::put(const RoomModel& room, bool upper) const {
    const int texture = this->texture(room, upper);
    if (!texture) return put_none();
    const float across = 1 / static_cast<float>(room.right - room.left), down = 1 / static_cast<float>(room.bottom - room.top);
    put_texture(graphics_, "Still", texture, Graphics::kFiltered);
    beyond::put(graphics_, "OnStill", {-static_cast<float>(room.left) * across, -static_cast<float>(room.top) * down, across, down});
    const Props::Beam beam = room.props.beams.empty() ? Props::Beam{} : room.props.beams.front();  // no room has two gates
    beyond::put(graphics_, "Beam", {beam.left, beam.back, beam.right, beam.front});
}

void ShadeMaps::put_at(double x, double y, bool lower) const {
    const RoomModel* const room = are_hidden_ ? nullptr : rooms_.room_at(x, y);
    if (room) put(*room, !lower);
    else put_none();
}

// White: all light is there.
void ShadeMaps::put_none() const {
    put_texture(graphics_, "Still", graphics_.plain().texture, 0);
    beyond::put(graphics_, "OnStill", {graphics_.plain().u, graphics_.plain().v, 0, 0});
}

const ShadeMaps::Floor* ShadeMaps::floor_at(double x, double y, bool lower) const {
    const RoomModel* const room = are_hidden_ ? nullptr : rooms_.room_at(x, y);
    const Map* const map = room ? find(*room) : nullptr;
    return map && !map->rains ? &map->floors[!lower] : nullptr;
}

float ShadeMaps::light_at(double x, double y, bool lower, float high) const {
    const Floor* const floor = floor_at(x, y, lower);
    return floor ? floor->shade.light_at(x, y, high) : 1;
}

float ShadeMaps::kept_from(double x, double y, bool lower) const {
    constexpr double kAside = 4;
    float all = 0;
    for (const double aside : {-kAside, kAside}) {
        for (const float high : {4.0f, 14.0f, 26.0f}) all += light_at(x + aside, y, lower, high);
    }
    return 1 - all / 6;
}

}  // namespace beyond
