// What the Steam Controller of 2026 says by its cable, its receiver or Bluetooth, and what it can be told. Nothing here asks a device, so all of it can be
// tried without one. The numbers are those of SDL 3's driver, src/joystick/hidapi/SDL_hidapi_steam_triton.c, which has the zlib licence.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace beyond {

struct SteamReport {
    // A receiver has found a controller, or lost it: that sleeps or is too far away.
    enum What { kOther, kState, kFound, kLost } what = kOther;
    uint32_t buttons = 0;              // 1 << SDL_CONTROLLER_BUTTON_A and so on
    std::array<int16_t, 6> axes = {};  // in the order of SDL_GameControllerAxis. Up and left are negative, and a trigger rests at -32768
    bool is_touched = false;           // one of its two pads, which are its mouse
};
SteamReport read_steam_report(const uint8_t* bytes, size_t count);

// A feature report. For some seconds after it the controller types no keys and moves no mouse.
std::vector<uint8_t> steam_silence();
// An output report. The two motors run for some hundredths of a second, so it has to come again and again.
std::vector<uint8_t> steam_rumble(uint16_t low, uint16_t high);

}  // namespace beyond
