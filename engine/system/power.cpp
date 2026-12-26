#include "system/power.h"

#include <SDL_power.h>

#include <cstdio>
#include <filesystem>

namespace beyond {

namespace {

// Each of these files is one short line. Empty if there is none.
std::string line_of(const std::filesystem::path& file) {
    char text[32] = {};
    FILE* const open = std::fopen(file.u8string().c_str(), "rb");
    if (!open) return {};
    const size_t length = std::fread(text, 1, sizeof text, open);
    std::fclose(open);
    const std::string line(text, length);
    return line.substr(0, line.find('\n'));
}

}  // namespace

Power read_power(const std::string& folder) {
    std::error_code error;
    std::filesystem::directory_iterator part(std::filesystem::u8path(folder), error);
    if (error) return Power::kUnknown;
    bool has_battery = false, is_emptied = false, is_known = false;
    for (; part != std::filesystem::directory_iterator(); part.increment(error)) {
        const std::filesystem::path& place = part->path();
        if (line_of(place / "scope") == "Device") continue;  // that of a mouse or a controller
        if (line_of(place / "type") != "Battery") {
            const std::string online = line_of(place / "online");
            if (!online.empty() && online != "0") return Power::kCable;
            continue;
        }
        has_battery = true;
        const std::string status = line_of(place / "status");
        is_emptied = is_emptied || status == "Discharging";
        is_known = is_known || status == "Discharging" || status == "Charging" || status == "Not charging" || status == "Full";
    }
    if (!has_battery) return Power::kCable;
    return !is_known ? Power::kUnknown : is_emptied ? Power::kBattery : Power::kCable;
}

Power power_of_device() {
#if defined(__linux__) && !defined(__ANDROID__)
    const Power read = read_power("/sys/class/power_supply");
    if (read != Power::kUnknown) return read;
#endif
    switch (SDL_GetPowerInfo(nullptr, nullptr)) {
        case SDL_POWERSTATE_ON_BATTERY: return Power::kBattery;
        case SDL_POWERSTATE_NO_BATTERY:
        case SDL_POWERSTATE_CHARGING:
        case SDL_POWERSTATE_CHARGED: return Power::kCable;
        default: return Power::kUnknown;
    }
}

}  // namespace beyond
