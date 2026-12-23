// The command line. docs/SYSTEM.md describes the options.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "system/controllers.h"

namespace beyond {

struct Options {
    // At the end of a step, a variable of every instance of an object gets a value.
    struct Change {
        std::string object, name;
        double value = 0;
        int64_t step = 0;
    };

    std::string folder;
    std::string game_file = "game.droid";
    std::string saves;                 // empty for the platform's own place
    int width = 0, height = 0;         // of the window. 0 without --screen
    bool window = false;
    bool seeded = false;
    uint32_t seed = 0;                 // only if seeded
    int64_t steps = -1;                // -1 to go on until the player ends the program
    bool scripted = false;             // whether there is --input
    std::vector<ScriptedPress> input;
    std::vector<int64_t> shots;
    std::string shots_to = ".";
    std::vector<Change> changes;
    bool fast = false, hidden = false, mute = false, strict = false, time = false;
    bool help = false;                 // only wants to know the options

    // Whether every run has to give the same result: then the time is the number of steps, and every step draws its picture.
    bool counted() const { return fast || steps >= 0; }
    // Whether no sound device is used. The voices' time runs with the steps then.
    bool silent() const { return mute || hidden || counted(); }
};

// False with a line that says what is wrong. `arguments` begins with the name of the program.
bool read_options(int count, const char* const* arguments, Options& options, std::string& error);

// What --help prints.
extern const char* const kHelp;

}  // namespace beyond
