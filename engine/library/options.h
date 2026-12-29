// What the program was asked for when it was started: the options of docs/SYSTEM.md. app/options.h reads them from the command line.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "system/controllers.h"
#include "system/hdr_display.h"
#include "system/mouse_look.h"
#include "system/touch_controls.h"
#ifdef __APPLE__
#include "view/driver_trial.h"
#endif

namespace beyond {

struct Options {
#ifdef __APPLE__
    DriverTrial driver;
#endif
    // At the end of a step, a variable of every instance of an object gets a value.
    struct Change {
        std::string object, name;
        double value = 0;
        int64_t step = 0;
    };
    // The pictures of some steps, one after the other in one file.
    struct Film {
        int64_t first = 0, last = 0, every = 1;  // steps
        std::string file;                        // "-" for the standard output, empty for no film
        std::string sound;                       // the file for what is heard from the first step on. Empty for none
    };

    std::string workshop, model;      // working folder and model for the live preview
    std::string folder;                // with the game. Empty for the app's own folder, into which it loads the game by itself
    std::string data;                  // the app's own folder. Empty to find it
    std::string from;                  // the address of the original game. Empty for PortMaster's
    std::string game_file = "game.droid";
    std::string additions;             // the pack with what our version adds. Empty to look for beyond.pack
    std::string install;               // only make zeldadoi.port in the folder out of this file, and end
    std::string saves;                 // empty for the platform's own place
    std::string keep;                  // the folder for what makes the next start quicker (library/json_files.h). Empty to keep nothing
    std::string language;              // like "fr". Empty for the one that the player has chosen, or that of the device (library/languages.h)
    std::string log;                   // the file with what the program says. Empty without one
    std::string log_before;            // that of the start before, if it did not end by itself. Otherwise empty
    bool crashed = false;              // whether that says that it has crashed
    std::string last_end;              // how it ended, in a word for the statistics (app/home.cpp). Empty where nobody knows
    bool plain = true;                 // nothing stood on the command line, as when a player opens the program
    std::string of_test;               // the first option there with which nobody plays. Empty without one
    bool at_home = false;              // the app's own folder is in the place that the system has for apps
    bool app_list = true;              // the player wants the game in the list of apps (app/app_list.h)
    std::string controllers;           // no game, only questions about the controller. The file for what comes of them
    int width = 0, height = 0;         // of the window. 0 without --screen
    bool window = false;
    bool tries_hdr = false;            // HDR that comes by itself is on trial (app/hdr_trial.h)
    HdrChoice hdr;                     // what the player has chosen before,
    int limit = 0;                     // and how many pictures a second at most (Window::limit)
    bool seeded = false;
    uint32_t seed = 0;                 // only if seeded
    int64_t steps = -1;                // -1 to go on until the player ends the program
    int every = 1;                     // steps for each picture when they are counted
    int between = 0;                   // and so many pictures more for each step (view/between.h)
    int display = 0;                   // refreshes a second of one that is not there (app/pretended_display.h)
    bool scripted = false;             // whether there is --input or --sticks
    std::vector<ScriptedPush> sticks;  // and where those are
    std::string through, online;  // how to find a friend, and where this program has the settings for Epic
    std::string together;              // invite or join with a code, for tests
    bool together_test = false;        // a friend who needs no network
    std::vector<ScriptedPress> input;
    ControllerKind controller = ControllerKind::kNintendo;  // what stands on the buttons of --input
    bool is_small_controller = false;  // with neither sticks nor lower shoulders
    std::vector<ScriptedPress> second, third, fourth;  // on other controllers. Empty without one
    std::vector<ScriptedPush> second_sticks;           // sticks on the second controller
    std::vector<ScriptedPress> keys;
    std::vector<ScriptedMouse> mouse;
    bool touched = false;              // whether there is --touch
    TouchScreen touch;                 // its density and covered edges
    std::vector<ScriptedFinger> fingers;
    std::vector<int64_t> turns;        // the phone of --touch is turned before each of these steps
    struct Pull {
        int64_t step = 0;
        int width = 0, height = 0;
    };
    std::vector<Pull> pulls;           // somebody pulls the window to another size before these
    std::vector<int64_t> losses;       // and the OpenGL context is lost before these
    std::vector<int64_t> closings;     // and closes it before these
    std::vector<int64_t> shots;
    std::string shots_to = ".";
    bool kinds = false;                // of every one of these another picture, which says what everything on it is
    bool texts = false;                // the log says which lines of text are on every one of these, and where
    int hdr_white = 0, hdr_brightest = 0;  // candelas of a display with HDR for which the pictures are drawn, whatever is there. 0 for the one that is there
    int pixels = 0;                    // that the smallest quality of the HD-2D view has in a row for one of the game. 0 to leave that to the view
    int room_memory = 0;               // megabytes for the rooms of that view that nobody sees. 0 to leave that to it
    Film film;
    std::vector<Change> changes;
    bool fast = false, hidden = false, mute = false, strict = false, time = false, count = false;
    bool impatient = false;            // the HD-2D view shows nothing for longer than the game does (view/linger.h)
    std::string head_start;            // `here`, `aside` or `none`: how shaders are made while the original comes (app/head_start.h). Empty for the system's way
    bool interpret = false;            // the scripts in the game file and not those in the program (docs/COMPILER.md)
    bool benchmark = false;            // only the journey that shows how fast the game runs here (library/journey.h)
    bool title_stood = false;          // the page around the program has shown the finished title until now
    bool every_picture = false;        // draw also those that nobody sees (app/seen_pictures.h)
    int one_picture_in = 0;            // or one of so many. 0 for none
    bool help = false, version = false;  // only wants to know the options, or the number

    // A test that does not say where it may write would do so in the folder of whoever plays on this computer: log.txt lies there, whatever --saves says.
    bool lacks_folder() const { return !of_test.empty() && folder.empty() && data.empty() && controllers.empty(); }
    // Whether every run has to give the same result: then the time is the number of steps, and pictures come after as many as asked for.
    bool counted() const { return fast || steps >= 0; }
    bool saves_pictures() const { return !shots.empty() || !film.file.empty(); }
    // Whether to say at once what draws here, and each time the HD-2D view finds that another quality suits it.
    bool reports() const { return time || !log.empty(); }
    // Whether no sound device is used. The voices' time runs with the steps then.
    bool silent() const { return mute || hidden || counted(); }
};

}  // namespace beyond
