// What the scripts know of the program around the engine, and what they want of it: docs/PLATFORMS.md, "Updates".
//
// The two only meet here. beyond_update() leaves its wishes in `asked`, and app/updates.h takes them out after the step, works on them
// and keeps `update` as it is.
#pragma once

#include <string>
#include <vector>

namespace beyond {

struct UpdateState {
    std::string state = "idle";  // idle, checking, current, available, downloading, ready, error
    std::string message;         // a sentence for the player
    int percent = 0;             // while it is downloading
    std::string available;       // the number of the new version, or empty
    std::string notes;           // what has changed since the installed one, the newest first
};

struct AboutProgram {
    std::string version = "dev";  // or "2.3.0"
    UpdateState update;
    std::vector<std::string> asked;
};

}  // namespace beyond
