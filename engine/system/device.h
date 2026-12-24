// What the program runs on, in the words of the system: for the reports of players (library/device_report.h).
#pragma once

#include <string>

namespace beyond {

// Nothing here says who somebody is: no names that a player gave, no numbers of a single device.
struct Device {
    std::string system;  // "Android 14", "ROCKNIX 20250101", "Windows 11", "Chrome 131 on Windows"
    std::string name;    // "Retroid Pocket Flip 2", "Valve Jupiter". Empty if the system does not know
};
Device this_device();
// How many megabytes of memory it has, 0 if nobody knows.
int memory_of_device();

// A maker and a model as one name. Computers that somebody has put together have sentences there that say nothing, then it is empty.
std::string name_of_device(std::string maker, const std::string& model);

}  // namespace beyond
