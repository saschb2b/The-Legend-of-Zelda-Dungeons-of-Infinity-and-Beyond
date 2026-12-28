// What time it is at table. People lay it for whoever comes in, and nothing on it changes as long as Link is there (RoomModels::is_still).
#pragma once

#include <cstdint>

#include "view/season.h"

namespace beyond {

struct Mealtime {
    enum Part : uint8_t { kNight = 1, kMorning = 2, kNoon = 4, kAfternoon = 8, kEvening = 16, kAlways = 31 };
    Part part = kNoon;
    Season::Kind season = Season::kNone;
    bool snows = false;                   // It is December, or the first days of the year.

    static constexpr Part part_at(double hour) { return hour < 6 || hour >= 22 ? kNight : hour < 11 ? kMorning : hour < 14 ? kNoon : hour < 18 ? kAfternoon : kEvening; }
    bool is(int parts) const { return (part & parts) != 0; }
    bool operator==(const Mealtime& other) const { return part == other.part && season == other.season && snows == other.snows; }
    bool operator!=(const Mealtime& other) const { return !(*this == other); }
};

}  // namespace beyond
