#include "system/steam_reports.h"

#include <SDL.h>

#include <algorithm>

namespace beyond {

namespace {

// Numbers of reports. The three states are the same up to the pads.
constexpr uint8_t kState = 0x42, kStateByRadio = 0x45, kStateWithTime = 0x47, kLink = 0x79, kOtherLink = 0x46;
constexpr size_t kStateSize = 18;  // of what is read of it

// Its buttons in the order of SDL's.
constexpr uint32_t kBits[] = {
    0x1, 0x2, 0x4, 0x8,              // A, B, X, Y
    0x4000, 0x10000, 0x40,           // the one with two windows, the one with Steam's sign, and the one with three lines
    0x8000, 0x20,                    // the sticks
    0x80000, 0x200,                  // L1, R1
    0x2000, 0x400, 0x1000, 0x800,    // up, down, left, right
    0x10,                            // the one with three dots
    0x80, 0x20000, 0x100, 0x40000,   // R4, L4, R5, L5
    0x400000 | 0x4000000,            // the pads
};
static_assert(SDL_arraysize(kBits) == SDL_CONTROLLER_BUTTON_MAX);
constexpr uint32_t kTouches = 0x200000 | 0x2000000;

int16_t number_at(const uint8_t* bytes) { return static_cast<int16_t>(static_cast<uint16_t>(bytes[0] | bytes[1] << 8)); }
int16_t turned(int16_t value) { return static_cast<int16_t>(std::min(-value, 32767)); }
int16_t trigger(int16_t value) { return static_cast<int16_t>(std::max<int>(value, 0) * 2 - 32768); }

SteamReport read_state(const uint8_t* bytes) {
    SteamReport report;
    report.what = SteamReport::kState;
    uint32_t pressed = 0;
    for (int i = 0; i < 4; i++) pressed |= static_cast<uint32_t>(bytes[2 + i]) << 8 * i;
    for (size_t i = 0; i < SDL_arraysize(kBits); i++) {
        if (pressed & kBits[i]) report.buttons |= 1u << i;
    }
    report.is_touched = pressed & kTouches;
    report.axes = {number_at(bytes + 10), turned(number_at(bytes + 12)), number_at(bytes + 14), turned(number_at(bytes + 16)),
                   trigger(number_at(bytes + 6)), trigger(number_at(bytes + 8))};
    return report;
}

}  // namespace

SteamReport read_steam_report(const uint8_t* bytes, size_t count) {
    SteamReport report;
    if (count < 2) return report;
    const uint8_t number = bytes[0];
    if ((number == kState || number == kStateByRadio || number == kStateWithTime) && count >= kStateSize) return read_state(bytes);
    if (number == kLink || number == kOtherLink) {
        if (bytes[1] == 1) report.what = SteamReport::kLost;
        if (bytes[1] == 2) report.what = SteamReport::kFound;
    }
    return report;
}

// Report 1 sets values: how many bytes follow, the number of the value, and the value itself.
std::vector<uint8_t> steam_silence() {
    std::vector<uint8_t> report = {1, 0x87, 3, 9, 0, 0};
    report.resize(64);
    return report;
}

std::vector<uint8_t> steam_rumble(uint16_t low, uint16_t high) {
    const auto lower = [](uint16_t value) { return static_cast<uint8_t>(value & 0xff); };
    const auto upper = [](uint16_t value) { return static_cast<uint8_t>(value >> 8); };
    return {0x80, 0, 0, 0, lower(low), upper(low), 0, lower(high), upper(high), 0};
}

}  // namespace beyond
