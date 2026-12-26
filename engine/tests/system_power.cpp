// Whether the device has a cable in it: system/power.h. Reads folders that look like Linux's /sys/class/power_supply, and says what this device has.
#include "system/power.h"

#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <utility>

#include "tests/archives.h"
#include "tests/system_checks.h"

using namespace beyond;
namespace fs = std::filesystem;

namespace {

const char* name_of(Power power) { return power == Power::kCable ? "a cable" : power == Power::kBattery ? "its battery" : "nobody knows"; }

// Each part has a folder of its own, with one line in each of its files.
struct Part {
    const char* name;
    std::initializer_list<std::pair<const char*, const char*>> files;
};

void try_folder(const char* what, std::initializer_list<Part> parts, Power should_be) {
    const fs::path folder = "test_system_power.tmp";
    fs::remove_all(folder);
    fs::create_directories(folder);
    for (const Part& part : parts) {
        fs::create_directories(folder / part.name);
        for (const auto& [file, line] : part.files) write_file((folder / part.name / file).u8string(), bytes_of(std::string(line) + "\n"));
    }
    check_same(std::string(name_of(read_power(folder.u8string()))), std::string(name_of(should_be)), what);
    fs::remove_all(folder);
}

}  // namespace

int main() {
    try_folder("a laptop with its cable", {{"AC", {{"type", "Mains"}, {"online", "1"}}}, {"BAT0", {{"type", "Battery"}, {"status", "Charging"}}}}, Power::kCable);
    try_folder("a laptop without it", {{"AC", {{"type", "Mains"}, {"online", "0"}}}, {"BAT0", {{"type", "Battery"}, {"status", "Discharging"}}}}, Power::kBattery);
    try_folder("one whose cable gives less than it needs", {{"BAT1", {{"type", "Battery"}, {"status", "Discharging"}}}, {"ACAD", {{"type", "Mains"}, {"online", "1"}}}}, Power::kCable);
    try_folder("a handheld in its charger", {{"battery", {{"type", "Battery"}, {"status", "Charging"}}}, {"usb", {{"type", "USB"}, {"online", "1"}}}}, Power::kCable);
    try_folder("one that only says that it is full", {{"battery", {{"type", "Battery"}, {"status", "Full"}}}}, Power::kCable);
    try_folder("a handheld in somebody's hands", {{"battery", {{"type", "Battery"}, {"status", "Discharging"}}}, {"usb", {{"type", "USB"}, {"online", "0"}}}}, Power::kBattery);
    try_folder("one of two batteries", {{"BAT0", {{"type", "Battery"}, {"status", "Full"}}}, {"BAT1", {{"type", "Battery"}, {"status", "Discharging"}}}}, Power::kBattery);
    try_folder("a computer without a battery", {}, Power::kCable);
    try_folder("the same with a controller that has one", {{"ps-controller-battery", {{"type", "Battery"}, {"scope", "Device"}, {"status", "Discharging"}}}}, Power::kCable);
    try_folder("a battery that says nothing", {{"battery", {{"type", "Battery"}, {"status", "Unknown"}}}}, Power::kUnknown);
    check(read_power("test_system_power.tmp/there is no such folder") == Power::kUnknown, "a system without this folder");
    printf("this device has %s\n", name_of(power_of_device()));
    return result();
}
