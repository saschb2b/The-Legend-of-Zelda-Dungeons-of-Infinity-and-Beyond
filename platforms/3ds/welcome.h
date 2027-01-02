// The lower LCD during setup, before the game's map takes its place.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "panel.h"

namespace beyond::ctr {

// Only the launcher starts this cover. The game clock, music and controller stay in charge of the title.
enum class Cover { None, Reading, Waiting };
inline Cover cover = Cover::None;
inline bool behind_cover(std::string_view room, double time, double lit) {
    return room == "Room_Init" || (room == "Room_Title" && time < lit);
}


enum class Page {
    Opening, Reading, Connecting, Mirror, Downloading, Checking, Offline, WrongZip, NoSpace, Card, Clock,
    Model, Memory, MissingPack, Legend, Companion, CannotStart
};

constexpr size_t kUpperBytes = kTop * kHeight * sizeof(uint32_t);
constexpr int kSigns = 96;  // 32 to 127
constexpr int kBody = 26, kHeading = 34;
constexpr size_t kWelcomeBytes = kUpperBytes + kSigns * (1 + kBody * kBody + kHeading * kHeading);

// Read-only artwork linked by devkitARM, available to the launcher and the map key.
const uint8_t* welcome_data();

// The first kUpperBytes go straight to the top LCD. The rest are the game's Clear letters at two sizes.
void welcome(Panel& lcd, const uint8_t* art, Page page, int percent);

}  // namespace beyond::ctr
