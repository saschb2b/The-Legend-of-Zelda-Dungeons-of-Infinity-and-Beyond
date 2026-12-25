#include "library/device_report.h"

#include <cmath>
#include <initializer_list>

#include "library/engine.h"

namespace beyond {

namespace {

std::string whole(double number) { return std::to_string(std::lround(number)); }
// Pictures a second. A very slow device needs the tenths.
std::string speed_of(double number) {
    const long tenths = std::lround(number * 10);
    return tenths >= 100 ? whole(number) : std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
}
std::string milliseconds(double seconds) { return whole(seconds * 1000) + " ms"; }
std::string size_of(int width, int height) { return std::to_string(width) + "x" + std::to_string(height); }

std::string joined(const std::vector<std::string>& parts) {
    std::string line;
    for (const std::string& part : parts) line += (line.empty() ? "" : ", ") + part;
    return line;
}

void replace_all(std::string& text, const std::string& old, const std::string& with) {
    for (size_t at = 0; (at = text.find(old, at)) != text.npos; at += with.size()) text.replace(at, old.size(), with);
}

}  // namespace

std::vector<std::vector<std::string>> DeviceReport::parts() const {
    const bool has_buttons = whole_width != width || whole_height != height;
    const Pace::Place* const place = pace ? pace->latest() : nullptr;
    const std::string speed = place && place->speed() > 0 ? speed_of(place->speed()) + " a second, slowest " + milliseconds(place->slowest_now()) : "";
    std::vector<std::vector<std::string>> lines = {
        {version, device.system, device.name, short_name_of_chip(chip), controller},
        {size_of(width, height) + (has_buttons ? " of " + size_of(whole_width, whole_height) : ""), looks, speed,
         refreshes > 0 ? whole(refreshes) + " Hz display" : ""},
    };
    for (std::vector<std::string>& line : lines) {
        for (size_t i = line.size(); i-- > 0;) {
            if (line[i].empty()) line.erase(line.begin() + static_cast<std::ptrdiff_t>(i));
        }
    }
    return lines;
}

std::vector<std::string> DeviceReport::lines() const {
    std::vector<std::string> lines;
    for (const std::vector<std::string>& line : parts()) lines.push_back(joined(line));
    for (const std::string& sentence : {view, start}) {
        if (!sentence.empty()) lines.push_back(sentence);
    }
    if (!pace) return lines;
    for (const Pace::Place& place : pace->places()) lines.push_back(describe(place));
    return lines;
}

DeviceReport report_of(const Engine& engine) {
    const Window& window = engine.window;
    const AboutProgram& about = engine.about;
    DeviceReport report;
    report.version = about.version;
    report.device = about.device;
    report.chip = about.chip;
    report.controller = engine.input.controllers.about(engine.input.controller_in_hand());
    report.width = window.width();
    report.height = window.height();
    report.whole_width = window.whole_width();
    report.whole_height = window.whole_height();
    report.looks = engine.hd_view.looks();
    if (!engine.options.counted()) report.refreshes = engine.clock.refresh_rate();  // a test does not live by the clock
    report.view = engine.hd_view.report();
    report.start = about.start;
    report.pace = &about.pace;
    return report;
}

std::string describe(const Pace::Place& place) {
    const std::string when = place.seconds < Pace::kStretch ? "" : " in its slowest " + std::to_string(Pace::kStretch) + " seconds";
    const auto because = [](const std::string& why) { return why.empty() ? why : " (" + why + ")"; };
    const std::string first = place.begin > 0 ? ", the first " + milliseconds(place.begin) + because(place.why_begin) : "";
    const bool is_long = place.seconds >= 90;
    const std::string time = whole(is_long ? place.seconds / 60 : place.seconds);
    return place.name + ": " + speed_of(place.lowest()) + " pictures a second" + when + ", the slowest took " + milliseconds(place.slowest) + because(place.why_slowest) + first +
           ", seen for " + time + (is_long ? " minute" : " second") + (time == "1" ? "" : "s");
}

std::string short_name_of_chip(std::string name) {
    // Firefox, "chip, or similar"
    name = name.substr(0, name.find(", or similar"));
    // Browsers, "ANGLE (maker, chip, version)"
    if (name.compare(0, 7, "ANGLE (") == 0) {
        name.erase(0, 7);
        const size_t comma = name.find(", ");
        if (comma != name.npos) name.erase(0, comma + 2);
    }
    // What lies between the two: "Vulkan 1.3 (chip)", "Metal Renderer: chip"
    const size_t vulkan = name.find("Vulkan "), bracket = vulkan == name.npos ? vulkan : name.find('(', vulkan);
    if (bracket != name.npos) name.erase(0, bracket + 1);
    const std::string renderer = "Renderer: ";
    if (const size_t at = name.find(renderer); at != name.npos) name.erase(0, at + renderer.size());

    for (const char* sign : {"(TM)", "(tm)", "(R)", "(r)"}) replace_all(name, sign, "");
    for (const char* rest : {" (", ")", ", ", "/PCI", " Direct3D"}) name = name.substr(0, name.find(rest));
    replace_all(name, "  ", " ");
    if (name.compare(0, 5, "Mesa ") == 0) name.erase(0, 5);
    return name;
}

std::string without_home(std::string text, const std::string& home) {
    if (home.size() < 2) return text;
    replace_all(text, home, "~");
    const std::string name = home.substr(home.find_last_of("/\\") + 1);
    for (const char* sign : {"/", "\\"}) {
        if (!name.empty()) replace_all(text, sign + name + sign, std::string(sign) + "~" + sign);
    }
    return text;
}

}  // namespace beyond
