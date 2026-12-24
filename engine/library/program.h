// What the scripts know of the program around the engine, and what they want of it: docs/PLATFORMS.md, "Updates" and "What a device says".
//
// The two only meet here. beyond_update() leaves its wishes in `asked`, and app/updates.h takes them out after the step, works on them
// and keeps `update` as it is. beyond_place() says what a picture shows, and the program when it was shown.
#pragma once

#include <string>
#include <vector>

#include "library/pace.h"
#include "system/device.h"

namespace beyond {

struct UpdateState {
    std::string state = "idle";  // idle, checking, current, available, downloading, ready, error, elsewhere
    std::string message;         // a sentence for the player
    int percent = 0;             // while it is downloading
    std::string available;       // the number of the new version, or empty
    bool preview = false;        // it is a pre-release
    std::string notes;           // what has changed since the installed one, the newest first
};

struct AboutProgram {
    std::string version = "dev";  // or "3.0.0", or "3.0.0-beta.2"
    UpdateState update;
    std::vector<std::string> asked;
    Device device;
    std::string chip;   // that draws, as its driver calls it
    std::string start;  // how long the program took to begin, in a sentence. Empty until that is known
    Pace pace;
};

}  // namespace beyond
