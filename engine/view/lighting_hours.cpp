// What the hours of the village (hours.h) make of its light.
#include <algorithm>
#include <cmath>

#include "view/camera.h"
#include "view/fires.h"
#include "view/hour_rooms.h"
#include "view/lighting.h"
#include "view/rooms.h"
#include "view/stage.h"

namespace beyond {

namespace {
constexpr Colour kOnSnow{0.52f, 0.37f, 0.19f};  // Snow gives back so much of a lamp that it needs only this part of one, and is as blue as the night.
}

bool Lighting::has_hours(const RoomModel& model) { return is_outdoors(model) && !model.evening; }

bool Lighting::sees_hours(const RoomModel& model) const {
    constexpr int kVillage = 6;  // The dwarves have their houses in the rock.
    return model.is_house && model.floor == kVillage && !is_last_evening();
}

Colour Lighting::daylight_in(const RoomModel& model, float part) const {
    const Colour noon = Colour{1.5f, 1.42f, 1.22f} * part;
    return sees_hours(model) ? both(noon, daylight_at(hour_)) : noon;
}

bool Lighting::light_turns(const RoomModel& model) { return has_hours(model) || (model.is_house && !model.morning.all.empty()); }

const Hour& Lighting::hour_in(const RoomModel& model) const {
    static const Hour kNoon = hour_at(12);
    return has_hours(model) || sees_hours(model) ? hour_ : kNoon;
}

Sunlight Lighting::sunlight_in(const RoomModel& model, float pool) const { return sunlight_through(windows_in(model), model, pool); }

RoomWindows Lighting::windows_in(const RoomModel& model) const {
    if (!sees_hours(model)) return model.windows;
    const SunInside sun = sun_inside(hour_);
    RoomWindows windows = sun.east ? model.morning : model.windows;
    windows.across *= sun.across;
    windows.down *= sun.down;
    return windows;
}
Sunlight Lighting::sunlight_at_its_best(const RoomModel& model, bool east, float pool) const { return sunlight_through(east ? model.morning : model.windows, model, pool); }

// That of the windows which are next to the middle of the picture
Sunlight Lighting::sunlight_through(const RoomWindows& windows, const RoomModel& model, float pool) const {
    const Rectangle all{static_cast<float>(model.left), static_cast<float>(model.top), static_cast<float>(model.right), static_cast<float>(model.bottom)};
    return sunlight_of(windows, all, pool, static_cast<float>(x_ + TiltedCamera::kWidth / 2), static_cast<float>(y_ + TiltedCamera::kHeight / 2));
}

float Lighting::stands_behind(const RoomModel& model, size_t window) const {
    if (!sees_hours(model)) return model.windows.all[window].sunny ? 1 : 0;
    const SunInside sun = sun_inside(hour_);
    return (sun.east ? model.morning : model.windows).all[window].sunny ? sun.stands : 0;
}

// Where no sun comes in the light falls from above, and a shadow is only the soft dark around a foot. It gets longer while the sun comes to the windows.
Slant Lighting::fall_in_house(const RoomModel& model, const Hour& hour) {
    const SunInside sun = sun_inside(hour);
    const RoomWindows& windows = sun.east ? model.morning : model.windows;
    if (!windows.has_sun() || sun.much <= 0) return kInside.fall;
    const Slant slant = fall_through(windows, sun.across, sun.down);
    if (sun.much >= 1) return slant;
    return {mix(kInside.fall.across, slant.across, sun.much), mix(kInside.fall.down, slant.down, sun.much), mix(kInside.fall.soft, slant.soft, sun.much)};
}

float Lighting::heard_rain() const {
    constexpr float kUnderRoof = 0.4f;
    const RoomModel* const room = rooms_.current();
    if (!room || hour_.winter) return 0;
    return has_hours(*room) ? hour_.rain : sees_hours(*room) ? hour_.rain * kUnderRoof : 0;
}

// The lower it stands the more of the light on what faces us has come back from the ground.
Lighting::Sun Lighting::sun_at(const Sun& noon, const Hour& hour) {
    constexpr float kFurthest = 1.3f, kBack = 0.08f;
    const Slant fall = at_hour(noon.fall, hour);
    if (fall == noon.fall) return noon;
    const float turned = fall.across / noon.fall.across, far = std::sqrt(fall.across * fall.across + fall.down * fall.down + 1);
    const float aside = noon.shine[0] * std::clamp(turned, -kFurthest, kFurthest), away = noon.shine[1];
    return {{-fall.across / far, -fall.down / far, 1 / far}, {aside, away, std::sqrt(1 - aside * aside - away * away)}, fall, noon.back + kBack * std::clamp(std::fabs(turned) - 1, 0.0f, 1.0f)};
}

void Lighting::tell_time(Room& room, const RoomModel& model) const {
    const bool has = has_hours(model);
    room.soaked = has ? hour_.wet : 0;
    room.drops = has && !hour_.winter ? hour_.rain : 0;
    room.dusk = has ? hour_.dark : 0;
    room.awake = has ? hour_.awake : 0;
    room.overcast = room.low = room.golden = room.grey = room.moved = 0;
    room.east = false;
    room.sunny = 1;
    if (has) {
        // At noon all is as it was before there were hours: clouds only pass over the ground, and the edges of a roof throw shadows on it.
        constexpr float kNoon = 12, kAround = 0.25f;
        room.moved = std::min(std::fabs(hour_.clock - kNoon) / kAround, 1.0f);
        room.mood = at_hour(room.mood, hour_);
        room.overcast = room.mood.clouds * room.moved;
        constexpr float kWhite = 1.14f, kMost = 0.9f;  // The redder it is, the more. The light of the moon stays as it is.
        room.low = low_sun(hour_);
        room.grey = grey_of(hour_);
        room.golden = std::clamp(room.mood.key.red / room.mood.key.green - kWhite, 0.0f, kMost) * room.low * (1 - hour_.dark);
    } else if (sees_hours(model) && !room.is_arcade) {
        const SunInside sun = sun_inside(hour_);
        room.mood = mood_inside(room.mood, mood_of_a_house_in_the_evening(), hour_);
        room.east = sun.east;
        room.sunny = sun.much;
    }
}

// By day every window has a little light of its own (light_by_windows).
float Lighting::light_window(const RoomFire& fire, Lamp& lamp) const {
    constexpr Colour kAtNight{1.70f, 0.94f, 0.34f};
    constexpr float kReach = 86, kHalo = 0.32f, kCounts = 2.6f, kLeast = 0.02f;
    const float much = light_behind_window(hour_, static_cast<float>(fire.sleeps)), day = 1 - hour_.dark;
    if (much <= 0 && day >= 1) return fire.weight();
    if (day + much < kLeast) return 0;
    lamp.colour = mix(lamp.colour * day, hour_.winter ? both(kAtNight, kOnSnow) : kAtNight, much);
    lamp.reach = mix(lamp.reach, kReach, much);
    lamp.halo = mix(lamp.halo * day, kHalo, much);
    return mix(fire.weight() * std::max(day, 0.1f), kCounts, much);
}

// Eyes that have got used to the dark see a small fire light half of the room.
void Lighting::light_at_night(Lamp& lamp) const {
    constexpr float kFurther = 0.85f, kBrighter = 0.45f;
    lamp.reach *= 1 + kFurther * hour_.dark;
    lamp.colour = lamp.colour * (1 + kBrighter * hour_.dark);
}

OnThings Lighting::on_things(bool grown) const {
    const RoomModel* const room = rooms_.current();
    return room && (has_hours(*room) || sees_hours(*room)) ? light_on_things(hour_, room->is_house, grown) : OnThings{};
}

Colour Lighting::night_lamp() const {
    constexpr Colour kLantern{1.15f, 0.70f, 0.34f};
    return hour_.winter ? both(kLantern, kOnSnow) : kLantern;
}

}  // namespace beyond
