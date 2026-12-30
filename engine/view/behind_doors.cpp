#include "view/behind_doors.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

float brightness(const Colour& light) { return 0.30f * light.red + 0.59f * light.green + 0.11f * light.blue; }

// So much of a light gets as far as the door.
float arrives(double across, double down) {
    constexpr double kHalf = 72;  // pixels from there half of it is left
    return static_cast<float>(1 / (1 + (across * across + down * down) / (kHalf * kHalf)));
}

}  // namespace

Colour falls_in(const Colour& behind, const Colour& here) {
    constexpr float kOwn = 0.6f;
    return {std::max(behind.red - kOwn * here.red, 0.0f), std::max(behind.green - kOwn * here.green, 0.0f), std::max(behind.blue - kOwn * here.blue, 0.0f)};
}

Colour threshold_light(const Colour& difference, const Colour& source, const Colour& ambient) {
    // When the lamps on this side are brighter, keep a little of the other room's light. The floor multiplies it by its own colour.
    const Colour shared = source * 0.78f + ambient * 0.96f;
    constexpr float kMost = 0.46f;
    const Colour light = shared * (kMost / std::max({kMost, shared.red, shared.green, shared.blue}));
    return {std::max(difference.red, light.red), std::max(difference.green, light.green), std::max(difference.blue, light.blue)};
}

bool BehindDoors::Light::open_to(const Door& door) const {
    return is_known && !into_dark && here >= 0 && next >= 0 && next != here && next == door.beyond &&
           door.status == Door::kOpen && door.lit && !door.secret && !door.veiled && !door.hole;
}

bool BehindDoors::shows_threshold(const Door& door, const Light& light) const {
    // The sample lasts longer than the door's state. Check both rooms again before using it, even while the old light fades.
    const Level& level = rooms_.level();
    return light.open_to(door) && level.can_show_light(light.here) && level.can_show_light(light.next) &&
           !lighting_.is_lair(light.here) && !lighting_.is_lair(light.next) && !lighting_.is_camp();
}

Colour tint_of(const Colour& light) {
    constexpr float kMost = 0.85f, kHalf = 0.18f;  // of its colour at most, and light that has half of that
    const float bright = brightness(light);
    if (bright <= 0) return {1, 1, 1};
    const float much = kMost * bright / (bright + kHalf);
    return Colour{1, 1, 1} * (1 - much) + light * (much / bright);
}

const BehindDoors::Light& BehindDoors::light(const Door& door) {
    constexpr int kAgain = 120, kSoon = 12;  // Somebody has lit a torch there, or the room is ready by now.
    constexpr size_t kMost = 64;
    const int floor = rooms_.floor();
    auto found = std::find_if(known_.begin(), known_.end(), [&](const Known& one) { return one.door == door.id && one.floor == floor; });
    if (found != known_.end() && ++found->asked % (found->light.is_known ? kAgain : kSoon)) return found->light;
    const Light now = look(door);
    if (found == known_.end()) {
        if (known_.size() >= kMost) known_.erase(known_.begin());
        found = known_.insert(known_.end(), {door.id, floor, 0, now});
    }
    if (now.is_known || !found->light.is_known) found->light = now;  // The room may be thrown away again, but not what is known of it.
    return found->light;
}

// What shines in a room, as far as it gets to a place there. Other lights than fires and windows would say what waits there.
BehindDoors::Shining BehindDoors::shines_in(const RoomModel& room, double x, double y) const {
    constexpr Colour kBlue{0.34f, 0.68f, 1.0f}, kGreen{0.42f, 0.92f, 0.56f};
    Colour all;
    float strongest = 0;
    int own = 0;
    const Lighting::Room source = lighting_.light_in(room, true);
    for (const Lamp& lamp : lighting_.lamps_in(room, source)) {
        if (lamp.broad || lamp.colour.red <= 1.4f * lamp.colour.blue) continue;
        const Colour light = lamp.colour * (0.5f * arrives(lamp.x - x, lamp.y - y));
        if (brightness(light) > strongest) strongest = brightness(light), own = Burning::own_at(lamp.x, lamp.y);
        all = all + light;
    }
    const float fires = brightness(all);
    for (int i = 0; i < source.sunlight.count; i++) {
        const Sunlight::Pane& pane = source.sunlight.panes[i];
        all = all + source.sun * (0.5f * arrives(static_cast<double>(pane.x) - x, static_cast<double>(pane.y) - y));
    }
    for (int row = 0; row < room.place.rows; row++) {
        for (int column = 0; column < room.place.columns; column++) {
            for (const RoomTiles::Map map : {RoomTiles::kWaterLower, RoomTiles::kWater}) {
                const Liquid liquid = Sheet::liquid(rooms_.shown_tile(map, RoomModels::kLiquid, room.place.column + column, room.place.row + row));
                if (liquid != Liquid::kBlue && liquid != Liquid::kGreen) continue;
                all = all + (liquid == Liquid::kBlue ? kBlue : kGreen) * (0.012f * arrives(room.place.x + (column + 0.5) * kTile - x, room.place.y + (row + 0.5) * kTile - y));
            }
        }
    }
    const float most = std::max({all.red, all.green, all.blue});
    if (most <= 0) return {{}, 0, 0, source.mood.ambient};
    return {all * ((1 - std::exp(-most)) / most), fires / brightness(all), own, source.mood.ambient};
}

BehindDoors::Light BehindDoors::look(const Door& door) const {
    constexpr double kStep = 16, kLongest = 256, kInside = 24;  // pixels
    const Level& level = rooms_.level();
    const auto room_at = [&](double x, double y) {
        Level::Room place;
        for (int i = 0; i < level.rooms(); i++) {
            if (level.find_room(i, place) && x >= place.x && y >= place.y && x < place.right() && y < place.bottom()) return i;
        }
        return -1;
    };
    double x = door.x + (door.across ? Door::kDeep : Door::kWide) / 2.0, y = door.y + (door.across ? Door::kWide : Door::kDeep) / 2.0;
    const int here = room_at(x, y);
    const RoomModel* const own = here < 0 ? nullptr : rooms_.find_ready(here);
    const bool into_dark = here >= 0 && lighting_.is_dark(here);
    const Colour is_here = own && !into_dark ? shines_in(*own, x - door.across * kInside, y - door.down * kInside).colour : Colour{};
    int next = -1;
    for (double far = 0; far <= kLongest && (next < 0 || next == here); far += kStep) next = room_at(x += door.across * kStep, y += door.down * kStep);
    const bool tells = door.lit && next >= 0 && next != here && !lighting_.is_dark(next) && !lighting_.is_lair(next);
    const RoomModel* const room = tells ? rooms_.find_ready(next) : nullptr;
    const Shining behind = room ? shines_in(*room, x + door.across * kInside, y + door.down * kInside) : Shining{};
    Light result{falls_in(behind.colour, is_here), behind.fires, behind.own, into_dark, room || !tells};
    if (own && room && !into_dark && !own->is_house && !room->is_house && !own->place.is_outdoors && !room->place.is_outdoors) {
        result.here = here;
        result.next = next;
        result.threshold = threshold_light(result.colour, behind.colour, behind.ambient);
    }
    return result;
}

}  // namespace beyond
