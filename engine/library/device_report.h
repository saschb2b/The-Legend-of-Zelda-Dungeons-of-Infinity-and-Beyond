// What a player can tell us with a photo or a message: which version runs on which device, and how fast. Options > About shows it, and
// log.txt has it: docs/PLATFORMS.md, "What a device says". Nothing in it says who the player is.
#pragma once

#include <string>
#include <vector>

#include "library/pace.h"
#include "system/device.h"

namespace beyond {

struct Engine;
class Texts;

struct DeviceReport {
    std::string version;
    Device device;
    std::string chip;                       // for the graphics, as its driver calls it
    std::string controller;                 // the one in use
    int width = 0, height = 0;              // of the game's picture,
    int whole_width = 0, whole_height = 0;  // and of the window, which can have room for buttons beside it
    std::string looks;                      // the quality of the view, in the words of the options
    double refreshes = 0;                   // of the display in a second. 0 if nobody knows
    int limit = 0;                          // so many pictures a second the player wants at most, 0 for no limit
    std::string view, start;                // two sentences: what the view does, and how long the program took to begin
    std::string window;                     // a third: whether it keeps the colours that are drawn
    const Pace* pace = nullptr;

    // For a page: two lines, in parts that nobody should break. The first says what it runs on, the second how.
    std::vector<std::vector<std::string>> parts(const Texts* language = nullptr) const;
    // For the log: the same two lines, the sentences, and one line for every place.
    std::vector<std::string> lines() const;
};

DeviceReport report_of(const Engine& engine);

// "Floor 3, Castle Prison: 52 pictures a second in its slowest 10 seconds, …"
std::string describe(const Pace::Place& place);

// "Adreno 650", without what drivers and browsers write around it.
std::string short_name_of_chip(std::string name);

}  // namespace beyond
