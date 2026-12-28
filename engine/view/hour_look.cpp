#include "view/hour_look.h"

#include <algorithm>

#include "view/shader_tools.h"
#include "view/stage.h"

namespace beyond {

void put_sky(Graphics& graphics, const Lighting& lighting, const RoomModel& room) {
    constexpr float kInClouds = 0.6f;                 // so much of the sky lies on open water before a shower,
    constexpr float kByDay = 0.24f, kLowSun = 0.66f;  // and so much of it in puddles, which are only dark stones when the sun stands high
    const bool has = Lighting::has_hours(room);
    const Hour& hour = lighting.hour();
    const float low = low_sun(hour), grey = kInClouds * grey_of(hour);
    put(graphics, "Zenith", {hour.zenith.red, hour.zenith.green, hour.zenith.blue, has ? hour.stars : 0});
    put(graphics, "Horizon", {hour.horizon.red, hour.horizon.green, hour.horizon.blue, has ? std::max(low, grey) : 0});
    put(graphics, "InPools", mix(kByDay, kLowSun, low));
    put(graphics, "Moon", {hour.moon.way[0], hour.moon.way[1], hour.moon.way[2], has ? hour.moon.much : 0});
}

Colour water_at_hour(const Lighting& lighting, const RoomModel& room) {
    constexpr Colour kByDay{1, 1, 1}, kAtNight{0.46f, 0.42f, 0.30f};
    return Lighting::has_hours(room) ? mix(kByDay, kAtNight, lighting.hour().dark) : kByDay;
}

}  // namespace beyond
