#include "view/hour_rooms.h"

#include <algorithm>
#include <cstddef>
#include <iterator>

#include "view/stage.h"

namespace beyond {

namespace {

constexpr float kNoon = 12, kDay = 24;
constexpr Colour kWhite{1, 1, 1};

struct GlassRow {
    float clock;
    Glass glass;
};
constexpr GlassRow kGlass[] = {
    {0, {{0.13f, 0.19f, 0.38f}, {0.07f, 0.11f, 0.25f}, {0.12f, 0.18f, 0.36f}, {0.06f, 0.10f, 0.23f}}},
    {4, {{0.15f, 0.21f, 0.41f}, {0.08f, 0.12f, 0.27f}, {0.13f, 0.19f, 0.38f}, {0.07f, 0.11f, 0.25f}}},
    {5.1f, {{0.62f, 0.52f, 0.62f}, {0.26f, 0.32f, 0.54f}, {0.42f, 0.44f, 0.60f}, {0.22f, 0.29f, 0.50f}}},
    {6.2f, {{1.35f, 0.86f, 0.56f}, {0.86f, 0.66f, 0.66f}, {0.74f, 0.66f, 0.74f}, {0.38f, 0.46f, 0.70f}}},
    {7.5f, {{1.45f, 1.10f, 0.70f}, {1.10f, 0.88f, 0.70f}, {0.78f, 0.80f, 0.92f}, {0.42f, 0.52f, 0.78f}}},
    {9.5f, {{1.40f, 1.14f, 0.78f}, {1.06f, 0.90f, 0.76f}, {0.72f, 0.80f, 0.96f}, {0.42f, 0.54f, 0.80f}}},
    {kNoon, {}},  // which is given
    {16, {{1.44f, 0.98f, 0.50f}, {1.14f, 0.70f, 0.45f}, {0.66f, 0.64f, 0.84f}, {0.38f, 0.42f, 0.67f}}},
    {18.5f, {{1.50f, 0.80f, 0.34f}, {1.20f, 0.52f, 0.30f}, {0.78f, 0.54f, 0.62f}, {0.42f, 0.34f, 0.54f}}},
    {19.5f, {{1.05f, 0.50f, 0.36f}, {0.56f, 0.32f, 0.42f}, {0.55f, 0.42f, 0.60f}, {0.26f, 0.26f, 0.48f}}},
    {20.25f, {{0.34f, 0.46f, 0.84f}, {0.17f, 0.26f, 0.56f}, {0.30f, 0.41f, 0.78f}, {0.15f, 0.24f, 0.52f}}},  // as on the last evening of the year
    {21.3f, {{0.15f, 0.21f, 0.42f}, {0.08f, 0.12f, 0.27f}, {0.13f, 0.19f, 0.39f}, {0.07f, 0.11f, 0.25f}}},
};

// The colour of the sun beside that of noon. While it is low the ground outside gets its light aslant, and so it is brighter there (hours.cpp). In a window it is not.
Colour sun_beside_noon(const LightThere& outside) {
    constexpr float kPure = 0.62f;
    const float most = std::max({outside.key.red, outside.key.green, outside.key.blue});
    return mix(kWhite, outside.key * (1 / most), kPure) * std::min(most, 1.0f);
}

}  // namespace

SunInside sun_inside(const Hour& hour) {
    constexpr float kTurns = 10.2f, kGoes = 1.2f, kLong = 7.5f;  // when it is behind the south, how long it takes from there to its windows, and from noon to its end
    constexpr float kFirst = 0.6f, kFar = 1.18f, kDeep = 1.12f, kFlat = 0.9f;
    constexpr float kLast = 0.3f;  // At night all windows are alike.
    SunInside sun;
    sun.east = hour.clock < kTurns;
    sun.stands = softly(part_of(std::fabs(hour.clock - kTurns), 0, kGoes)) * part_of(1 - hour.dark, 0, kLast);
    sun.much = sun.stands * hour.sun.much;
    // In the morning everything is as it will be as long after that.
    const float after_noon = (sun.east ? 2 * kTurns - hour.clock : hour.clock) - kNoon, before = part_of(-after_noon, 0, kNoon - kTurns), after = part_of(after_noon, 0, kLong);
    sun.across = 1 - (1 - kFirst) * before + (kFar - 1) * after;
    sun.down = 1 + (kDeep - 1) * before - (1 - kFlat) * after;
    return sun;
}

Mood mood_inside(const Mood& noon, const Mood& evening, const Hour& hour) {
    constexpr float kLeast = 0.001f, kLess = 0.45f, kInMorning = 0.5f;
    constexpr Colour kLampLight{0.50f, 0.34f, 0.16f};  // that somebody has lit in the middle of the room
    constexpr Colour kAtNight{0.60f, 0.55f, 0.58f}, kFromAbove{0.72f, 0.60f, 0.46f};  // so much is left of the light from everywhere, and of that from above
    const LightThere outside = light_beside_noon(hour);
    const Colour sun = sun_beside_noon(outside);
    const float dark = hour.dark, through = sun_inside(hour).much;
    Mood mood = mix(noon, evening, dark);
    mood.sun = both(noon.sun, sun);
    mood.panes = std::max(noon.panes * through, kLeast);
    mood.beams = both(noon.beams, sun);
    mood.key = both(mood.key, mix(kWhite, kFromAbove, dark));
    // While the sun is low its light is seen in the air of the room.
    mood.beam_strength = noon.beam_strength * through * (1 + kInMorning * (1 - part_of(hour.sun.way[2], 0.2f, 0.7f)));
    mood.ambient = both(both(mood.ambient, mix(kWhite, outside.around, kLess * (1 - dark))), mix(kWhite, kAtNight, dark));
    mood.room = mix(noon.room, kLampLight, dark);
    return mood;
}

Colour daylight_at(const Hour& hour) {
    constexpr float kNight = 0.72f;
    const LightThere outside = light_beside_noon(hour);
    return mix(outside.around, sun_beside_noon(outside), 0.5f) * (1 - kNight * hour.dark);
}

Glass glass_at(const Glass& noon, const Hour& hour) {
    size_t next = 1;
    while (next < std::size(kGlass) && kGlass[next].clock <= hour.clock) next++;
    const GlassRow &before = kGlass[next - 1], &after = kGlass[next % std::size(kGlass)];
    const float end = next < std::size(kGlass) ? after.clock : kDay, part = (hour.clock - before.clock) / (end - before.clock), grey = 0.92f * grey_of(hour);
    const Glass& from = before.clock == kNoon ? noon : before.glass;
    const Glass& to = after.clock == kNoon ? noon : after.glass;
    const auto between = [&](Colour Glass::*member, float bright) {
        const Colour seen = mix(from.*member, to.*member, part), day = daylight_at(hour);
        return grey > 0 ? mix(seen, both(Colour{0.84f, 0.98f, 1.14f} * bright, day), grey) : seen;
    };
    return {between(&Glass::low, 0.92f), between(&Glass::high, 0.80f), between(&Glass::low_aside, 0.74f), between(&Glass::high_aside, 0.62f)};
}

}  // namespace beyond
