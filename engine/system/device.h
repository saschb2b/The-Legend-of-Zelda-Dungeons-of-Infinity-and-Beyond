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
// How many megabytes of memory it has, 0 if nobody knows. On the Switch it is what the program got.
int memory_of_device();
// Whether that is less than the game needs. Only the Switch gives a program so little, when it is opened from the album.
bool has_little_memory();
// How many of them the program has taken until now: on the Switch with all that the graphics chip works on, on Android and Linux without it. Elsewhere it is 0.
int memory_in_use();
// What the system itself knows about the end of the start before: a line for the log, and one word if that was "crash", "memory", of which there was too
// little, or "hung", because the program did not answer any more. Only Android tells it, since version 11. Elsewhere both are empty.
struct KnownEnd {
    std::string word, text;
};
KnownEnd known_end();
// How the program was opened, where that makes a difference: a line for the log. Empty elsewhere.
std::string start_of_program();

// A maker and a model as one name. Computers that somebody has put together have sentences there that say nothing, then it is empty.
std::string name_of_device(std::string maker, const std::string& model);

}  // namespace beyond
