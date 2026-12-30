// What the scripts know of the program around the engine, and what they want of it: docs/PLATFORMS.md, "Updates", "What a device says",
// "Statistics" and "The list of apps".
//
// The two only meet here. beyond_update() leaves its wishes in `asked`, and app/updates.h takes them out after the step, works on them
// and keeps `update` as it is. beyond_place() says what a picture shows, and the program when it was shown. What the statistics are to say
// waits in `statistics` for app/statistics.h.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "language/texts.h"
#include "library/frame_rate.h"
#include "library/journey.h"
#include "library/pace.h"
#include "system/device.h"

namespace beyond {

struct UpdateState {
    std::string state = "idle";  // idle, checking, current, available, downloading, ready, error, elsewhere
    Sentence message;            // for the player
    int percent = 0;             // while it is downloading
    std::string available;       // the number of the new version, or empty
    bool preview = false;        // it is a pre-release
    std::string notes;           // what has changed since the installed one, the newest first
    std::string trouble;         // one word for what went wrong, for the statistics (word_of in app/statistics_words.h)
};

// The anonymous statistics (../../docs/STATISTICS.md).
struct StatisticsTalk {
    struct Event {
        std::string place;  // "/floor/03-prison"
        std::string name;   // of what has happened there. Empty if the player has only come there
        std::string data;   // about it: an object in JSON, or nothing
    };
    bool can = false;            // whether this program would send any, so that it has to ask
    std::optional<bool> answer;  // of the player, once there is one
    std::vector<Event> told;
};

// The game in the list of apps of a Linux desktop (app/app_list.h).
struct AppListTalk {
    bool can = false;            // whether the player's choice changes anything here
    std::optional<bool> wanted;  // by the player, after a new choice
};

struct AboutProgram {
    std::string version = "dev";  // or "3.0.0", or "3.0.0-beta.2"
    UpdateState update;
    bool can_replace = false;  // belongs to the installation, even when an update is cancelled
    std::vector<std::string> asked;
    Device device;
    std::string chip;   // that draws, as its driver calls it
    std::string start;  // how long the program took to begin, in a sentence. Empty until that is known
    double opened = 0;  // the same in seconds, until the first picture of the game
    int64_t waited = 0;  // so many steps, with this one, the player has already seen the small light with which the title begins (app/opening.h)
    double room_loaded = -1;  // progress of first drawings on the stairs, or -1 outside of them
    int room_done = 0, room_total = 0;  // completed and total first drawings on the stairs
    bool title_stood = false;  // they have seen the finished title instead, and no script has asked for that yet
    Pace pace;
    StatisticsTalk statistics;
    AppListTalk app_list;
    FrameRate frame_rate;
    Journey journey;    // the benchmark
};

}  // namespace beyond
