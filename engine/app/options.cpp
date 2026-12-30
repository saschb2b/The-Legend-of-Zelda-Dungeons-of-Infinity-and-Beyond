#include "app/options.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <string_view>

#include "net/session.h"
#include "system/download.h"
#include "system/platform.h"
#include "system/real_files.h"

namespace beyond {

const char* const kHelp =
    "beyond [options] [FOLDER]\n"
    "Without FOLDER it uses the folder of the app and loads the original game there if that is missing. With FOLDER it plays the\n"
    "game in it: zeldadoi.port, or game.droid and what belongs to it.\n"
    "\n"
    "  --data DIR              the folder of the app, otherwise the one of the program or the one that the system has for it\n"
    "  --install PACKAGE       make zeldadoi.port out of PortMaster's zeldadoi.zip, and end\n"
    "  --additions FILE        what this version adds to the game, otherwise what is in the program, or beyond.pack in FOLDER or\n"
    "                          beside the program\n"
    "  --workshop DIR THING    edit a GLB in a separate workshop room (workshop build)\n"
    "  --saves DIR             folder for saves and settings\n"
    "  --language CODE         the language, like fr or pt-BR, whatever the player has chosen before\n"
    "  --window                a window instead of the full screen\n"
    "  --mute                  no sound\n"
    "  --benchmark             only the journey of a minute that shows how fast the game runs here, as in the options. The result goes\n"
    "                          to the standard output\n"
    "  --version               say which version this is, and end\n"
    "  --controllers FILE      no game, but questions about the controller in your hands. The file gets what it says, for a report about one\n"
    "                          that does not work\n"
    "\n"
    "For tests, steps count from 0 and 60 of them are a second. A test has to say where it may write, with FOLDER or --data, or it ends with\n"
    "exit code 5: otherwise that would be the folder of whoever plays on this computer. With BEYOND_AS_PLAYER=1 in the environment it is meant.\n"
    "  --screen WxH            a window of this size\n"
    "  --seed N                random numbers begin with N\n"
    "  --steps N               end after N steps\n"
    "  --every N               with that or --fast: only draw after every N steps, as a slow device does\n"
    "  --between N             draw N more pictures between every two steps, as for a display that is faster than the game. A film has them, too\n"
    "  --display HZ            by the clock: as in front of a display that shows so many pictures a second\n"
    "  --input DOWN:BUTTON:UP,...\n"
    "                          hold a controller's button from step DOWN until before step UP. Buttons: 0 to 3 south, east,\n"
    "                          west, north, 4 L, 5 R, 6 ZL, 7 ZR, 8 select, 9 start, 10 and 11 the sticks, 12 to 15 up, down,\n"
    "                          left, right. With 16 the controller is switched off\n"
    "  --sticks DOWN:AXIS:PLACE:UP,...\n"
    "                          push that controller's sticks. Axes: 0 and 1 the left one across and down, 2 and 3 the right one. Places\n"
    "                          go from -1, which is left and up, to 1\n"
    "  --controller KIND       what stands on that controller: nintendo, xbox, xbox360, playstation3, playstation4, playstation5,\n"
    "                          steamcontroller2015, steamcontroller2026, steamdeck, handheld, joy-cons, switch, or snes for one that\n"
    "                          has no more than that of the SNES\n"
    "  --together WHAT         invite or join:3-7-0-11, without the page\n"
    "  --through WAY           epic, home:PORT or loop on this computer\n"
    "  --online FILE           the settings for Epic Online Services\n"
    "  --together-test         a friend who knocks or answers the code 3-7-0-11 without a network\n"
    "  --second DOWN:BUTTON:UP,...\n"
    "                          the same on a second controller, one for the PlayStation 5\n"
    "  --second-sticks DOWN:AXIS:PLACE:UP,...\n"
    "                          push that second controller's sticks\n"
    "  --third DOWN:BUTTON:UP,...\n"
    "                          the same on a third one, for the Switch, and\n"
    "  --fourth DOWN:BUTTON:UP,...\n"
    "                          on a fourth one, for the Xbox\n"
    "  --keys DOWN:KEY:UP,...  keys of a keyboard, by GameMaker's numbers: 13 Enter, 27 Escape, 65 A, 162 the left control key\n"
    "  --mouse FROM:X:Y:UNTIL,...\n"
    "                          the mouse goes so far to the right and down in each of these steps, while it turns the eye behind Link\n"
    "  --mouse DOWN:BUTTON:UP,...\n"
    "                          or one of its buttons is down: left, right or middle\n"
    "  --touch DENSITY[:LEFT:TOP:RIGHT:BOTTOM]\n"
    "                          as on a phone, with buttons on the screen: pixels for each unit of a web page, 3 on many phones,\n"
    "                          and pixels at the edges that a notch covers\n"
    "  --turn N,N,...          turn that phone before these steps\n"
    "  --fingers DOWN:X:Y:UP[:X:Y][:UP:X:Y]...,...\n"
    "                          a finger lies on this pixel from step DOWN until before step UP, or slides from there to the second one,\n"
    "                          and on from there until the next UP\n"
    "  --fingers DOWN:BUTTON:UP[:X:Y],...\n"
    "                          or on this button, wherever it is then: A, B, X, Y, L, R, SELECT, START, STATUS, up, down, left, right, or\n"
    "                          PAD for the middle of the D-pad. It can slide so many pixels from there\n"
    "  --pull N:WxH,...        pull the window to these sizes before these steps\n"
    "  --lose N,N,...          lose the OpenGL context before these steps, with all that is in it, and get a new one\n"
    "  --close N,N,...         close the window before these steps, as with its cross\n"
    "  --shots N,N,...         save the picture after these steps as shot_N.png\n"
    "  --shots-to DIR          where, otherwise in the current folder\n"
    "  --kinds                 also save as kinds_N.png what everything on these pictures is, each kind in a colour of its own\n"
    "  --texts                 also write every line of text on these pictures into the log: [text] STEP TARGET WIDTH HEIGHT, the box around it\n"
    "                          in pixels of its target, LEFT TOP RIGHT BOTTOM, and the line\n"
    "  --hdr WHITE:BRIGHTEST   draw as for a display with HDR, on which white has so many candelas for a square metre and the\n"
    "                          brightest light so many. Beside each of these pictures hdr_N.png is what that display would get\n"
    "  --pixels N              so many pixels in a row for one of the game in the smallest quality of the HD-2D view, 1 to 4, and\n"
    "                          not as many as there is time for\n"
    "  --room-memory MB        so much may the rooms take that nobody sees, 32 if it is left out. A real game asks the device\n"
    "  --film FIRST:LAST[:EVERY] FILE\n"
    "                          write the pictures after these steps, or after every few of them, into one file as they are, 4 bytes\n"
    "                          for each pixel: red, green, blue, alpha. FILE - is the standard output\n"
    "  --film-sound FILE       write what is heard from the first step on: 48000 times a second a number of 16 bits for the left\n"
    "                          and one for the right\n"
    "  --set OBJECT.NAME=NUMBER@STEP\n"
    "                          set a variable of every instance of an object at the end of a step\n"
    "  --game FILE             another game file than game.droid\n"
    "  --from ADDRESS          load the original game from there: https, or this computer\n"
    "  --title-stood           the player has just looked at the finished title, so the game's title begins with its name. The page in the\n"
    "                          browser says so after it has loaded the original\n"
    "  --head-start WAY        make shaders while the original comes in that way and not in that of the system: here, aside or none\n"
    "  --impatient             the HD-2D view shows no moment for longer than the game has time for, as if somebody pressed a button each\n"
    "                          time\n"
    "  --fast                  as fast as possible\n"
    "  --hidden                no visible window and no sound\n"
    "  --every-picture         with these two: draw all pictures. Otherwise the graphics chip leaves out what nobody sees, which is all but those of\n"
    "                          --shots and --film and what these need\n"
    "  --one-picture-in N      with these two: draw one of N pictures, too, although nobody sees it. For the scripts nothing changes\n"
    "  --strict                stop with exit code 3 at the first script error\n"
    "  --time                  say at the end how long the start, steps and pictures took\n"
    "  --count                 say at the end how often each instruction and function of the scripts ran, as far as they are\n"
    "                          interpreted\n"
    "  --interpret             run the scripts in the game file, not those that were compiled into the program";

namespace {

// They press, draw or count something, or begin in a window that nothing changes. A start with one of them has to name its folder (Options::lacks_folder).
constexpr std::string_view kOfTests[] = {"--steps", "--hidden", "--fast", "--seed", "--screen", "--input", "--second", "--second-sticks", "--third", "--fourth", "--together-test", "--together", "--through", "--online", "--keys", "--fingers", "--turn", "--pull",
                                         "--close", "--lose", "--shots", "--film", "--film-sound", "--set", "--game"};

template <typename Number>
bool read_whole(std::string_view text, Number& number) {
    const auto [end, problem] = std::from_chars(text.data(), text.data() + text.size(), number);
    return problem == std::errc() && end == text.data() + text.size();
}

// Cuts off what comes before the next `mark`, or everything if there is none.
std::string_view cut(std::string_view& text, char mark) {
    const size_t end = text.find(mark);
    const std::string_view part = text.substr(0, end);
    text = end == text.npos ? std::string_view() : text.substr(end + 1);
    return part;
}

bool read_text(std::string_view text, std::string& to) {
    to = text;
    return !text.empty();
}

bool read_size(std::string_view text, Options& options) {
    const std::string_view width = cut(text, 'x');
    return read_whole(width, options.width) && read_whole(text, options.height) && options.width > 0 && options.height > 0;
}

bool read_hdr(std::string_view text, Options& options) {
    const std::string_view white = cut(text, ':');
    return read_whole(white, options.hdr_white) && read_whole(text, options.hdr_brightest) && options.hdr_white > 0 && options.hdr_brightest >= options.hdr_white;
}

bool read_touch(std::string_view text, Options& options) {
    options.touched = true;
    TouchScreen& touch = options.touch;
    const std::string density(cut(text, ':'));
    char* end = nullptr;
    touch.density = std::strtof(density.c_str(), &end);
    if (density.empty() || *end != 0 || !std::isfinite(touch.density) || touch.density <= 0) return false;
    if (text.empty()) return true;
    for (int* edge : {&touch.left, &touch.top, &touch.right, &touch.bottom}) {
        if (!read_whole(cut(text, ':'), *edge) || *edge < 0) return false;
    }
    return text.empty();
}

// The name of a button on the touch screen.
bool read_control(std::string_view name, ScriptedFinger& finger) {
    constexpr std::string_view kNames[] = {"A", "B", "X", "Y", "L", "R", "SELECT", "START", "STATUS", "PAD", "up", "down", "left", "right"};
    const auto found = std::find(std::begin(kNames), std::end(kNames), name);
    if (found == std::end(kNames)) return false;
    finger.control = std::min(static_cast<int>(found - std::begin(kNames)), static_cast<int>(TouchControls::kPad));
    finger.right = name == "left" ? -1 : name == "right" ? 1 : 0;
    finger.down = name == "up" ? -1 : name == "down" ? 1 : 0;
    return true;
}

bool read_finger(std::string_view text, ScriptedFinger& finger) {
    const std::string_view begin = cut(text, ':'), place = cut(text, ':');
    if (!read_whole(begin, finger.begin) || finger.begin < 0) return false;
    if (read_control(place, finger)) {
        if (!read_whole(cut(text, ':'), finger.end)) return false;
        const std::string_view x = cut(text, ':');
        return x.empty() || (read_whole(x, finger.end_x) && read_whole(text, finger.end_y));
    }
    const std::string_view y = cut(text, ':'), end = cut(text, ':');
    if (!read_whole(place, finger.x) || !read_whole(y, finger.y) || !read_whole(end, finger.end)) return false;
    finger.end_x = finger.x, finger.end_y = finger.y;
    if (text.empty()) return true;
    const std::string_view end_x = cut(text, ':'), end_y = cut(text, ':');
    if (!read_whole(end_x, finger.end_x) || !read_whole(end_y, finger.end_y)) return false;
    while (!text.empty()) {
        const std::string_view step = cut(text, ':'), next_x = cut(text, ':'), next_y = cut(text, ':');
        ScriptedFinger::Stop stop;
        if (!read_whole(step, stop.step) || !read_whole(next_x, stop.x) || !read_whole(next_y, stop.y)) return false;
        finger.more.push_back(stop);
    }
    return true;
}

bool read_fingers(std::string_view text, Options& options) {
    while (!text.empty()) {
        if (!read_finger(cut(text, ','), options.fingers.emplace_back())) return false;
    }
    return true;
}

bool read_presses(std::string_view text, std::vector<ScriptedPress>& presses, int last) {
    while (!text.empty()) {
        std::string_view press = cut(text, ',');
        const std::string_view begin = cut(press, ':'), button = cut(press, ':');
        ScriptedPress one;
        if (!read_whole(begin, one.begin) || !read_whole(button, one.button) || !read_whole(press, one.end)) return false;
        if (one.begin < 0 || one.button < 0 || one.button > last) return false;
        presses.push_back(one);
    }
    return true;
}

bool read_mouse(std::string_view text, Options& options) {
    constexpr std::string_view kButtons[] = {"", "left", "right", "middle"};  // as Pointers::Button counts them
    while (!text.empty()) {
        std::string_view part = cut(text, ',');
        ScriptedMouse one;
        if (!read_whole(cut(part, ':'), one.begin) || one.begin < 0) return false;
        const std::string_view what = cut(part, ':');
        const auto button = std::find(std::begin(kButtons) + 1, std::end(kButtons), what);
        if (button != std::end(kButtons)) one.button = static_cast<int>(button - std::begin(kButtons));
        else if (!read_whole(what, one.x) || !read_whole(cut(part, ':'), one.y)) return false;
        if (!read_whole(part, one.end)) return false;
        options.mouse.push_back(one);
    }
    return true;
}

bool read_pushes(std::string_view text, std::vector<ScriptedPush>& pushes) {
    while (!text.empty()) {
        std::string_view push = cut(text, ',');
        const std::string_view begin = cut(push, ':'), axis = cut(push, ':');
        const std::string value(cut(push, ':'));
        ScriptedPush one;
        char* end = nullptr;
        one.value = std::strtod(value.c_str(), &end);
        if (!read_whole(begin, one.begin) || !read_whole(axis, one.axis) || !read_whole(push, one.end) || value.empty() || *end != 0) return false;
        if (one.begin < 0 || one.axis < 0 || one.axis > 3 || !(std::fabs(one.value) <= 1)) return false;
        pushes.push_back(one);
    }
    return true;
}

bool read_steps(std::string_view text, std::vector<int64_t>& steps) {
    while (!text.empty()) {
        int64_t step = 0;
        if (!read_whole(cut(text, ','), step) || step < 0) return false;
        steps.push_back(step);
    }
    return true;
}

bool read_pulls(std::string_view text, Options& options) {
    while (!text.empty()) {
        std::string_view one = cut(text, ',');
        Options::Pull pull;
        if (!read_whole(cut(one, ':'), pull.step) || !read_whole(cut(one, 'x'), pull.width) || !read_whole(one, pull.height)) return false;
        if (pull.step < 0 || pull.width <= 0 || pull.height <= 0) return false;
        options.pulls.push_back(pull);
    }
    return true;
}

bool read_film(std::string_view text, Options& options) {
    Options::Film& film = options.film;
    if (!read_whole(cut(text, ':'), film.first) || !read_whole(cut(text, ':'), film.last)) return false;
    return (text.empty() || read_whole(text, film.every)) && film.first >= 0 && film.last >= film.first && film.every > 0;
}

bool read_change(std::string_view text, Options& options) {
    Options::Change change;
    change.object = cut(text, '.');
    change.name = cut(text, '=');
    const std::string value(cut(text, '@'));
    char* end = nullptr;
    change.value = std::strtod(value.c_str(), &end);
    const bool good = !value.empty() && *end == 0 && std::isfinite(change.value) && read_whole(text, change.step) && change.step >= 0;
    options.changes.push_back(change);
    return good && !change.object.empty() && !change.name.empty();
}

}  // namespace

bool read_options(int count, const char* const* arguments, Options& options, std::string& error) {
    struct Switch {
        const char* name;
        bool Options::*on;
    };
    constexpr Switch kSwitches[] = {
        {"--window", &Options::window}, {"--fast", &Options::fast},     {"--hidden", &Options::hidden}, {"--mute", &Options::mute},
        {"--strict", &Options::strict}, {"--time", &Options::time},     {"--count", &Options::count}, {"--kinds", &Options::kinds},
        {"--texts", &Options::texts},
        {"--together-test", &Options::together_test},
        {"--interpret", &Options::interpret}, {"--impatient", &Options::impatient}, {"--help", &Options::help}, {"--version", &Options::version},
        {"--benchmark", &Options::benchmark}, {"--title-stood", &Options::title_stood}, {"--every-picture", &Options::every_picture},
    };
    struct Setting {
        const char* name;
        const char* form;  // of the value, for the error
        bool (*read)(std::string_view text, Options& options);
    };
    // One that stands here twice needs two values.
    const Setting settings[] = {
        {"--through", "epic, home:PORT or loop", [](std::string_view text, Options& to) {
             uint16_t port = 0;
             return read_text(text, to.through) && (text == "loop" || text == "epic" ||
                    (cut(text, ':') == "home" && read_whole(text, port) && port > 0));
         }},
        {"--together", "invite or join:3-7-0-11", [](std::string_view text, Options& to) {
             Meeting::Code code{};
             return read_text(text, to.together) && (text == "invite" || Session::read_code(text, code));
         }},
        {"--online", "a file", [](std::string_view text, Options& to) { return read_text(text, to.online); }},
        {"--data", "a folder", [](std::string_view text, Options& to) { return read_text(text, to.data); }},
        {"--from", "an address with https", [](std::string_view text, Options& to) { return read_text(text, to.from) && can_be_loaded(to.from); }},
        {"--workshop", "a folder", [](std::string_view text, Options& to) { return read_text(text, to.workshop); }},
        {"--workshop", "a model name", [](std::string_view text, Options& to) { return read_text(text, to.model); }},
        {"--saves", "a folder", [](std::string_view text, Options& to) { return read_text(text, to.saves); }},
        {"--language", "a language like fr", [](std::string_view text, Options& to) { return read_text(text, to.language); }},
        {"--screen", "a size like 1280x960", read_size},
        {"--seed", "a whole number from 0 on",
         [](std::string_view text, Options& to) { return to.seeded = read_whole(text, to.seed); }},
        {"--steps", "a number of steps", [](std::string_view text, Options& to) { return read_whole(text, to.steps) && to.steps >= 0; }},
        {"--every", "a number of steps from 1 on", [](std::string_view text, Options& to) { return read_whole(text, to.every) && to.every > 0; }},
        {"--one-picture-in", "a number of pictures from 1 on", [](std::string_view text, Options& to) { return read_whole(text, to.one_picture_in) && to.one_picture_in > 0; }},
        {"--between", "a number of pictures from 0 to 9", [](std::string_view text, Options& to) { return read_whole(text, to.between) && to.between >= 0 && to.between < 10; }},
        {"--display", "a number from 30 to 500", [](std::string_view text, Options& to) { return read_whole(text, to.display) && to.display >= 30 && to.display <= 500; }},
        {"--input", "DOWN:BUTTON:UP with commas in between, and buttons from 0 to 16", [](std::string_view text, Options& to) {
             to.scripted = true;
             return read_presses(text, to.input, ScriptedPress::kOff);
         }},
        {"--sticks", "DOWN:AXIS:PLACE:UP with commas in between, axes from 0 to 3 and places from -1 to 1", [](std::string_view text, Options& to) {
             to.scripted = true;
             return read_pushes(text, to.sticks);
         }},
        {"--second", "the same as --input", [](std::string_view text, Options& to) { return read_presses(text, to.second, ScriptedPress::kOff); }},
        {"--second-sticks", "the same as --sticks", [](std::string_view text, Options& to) { return read_pushes(text, to.second_sticks); }},
        {"--third", "the same as --input", [](std::string_view text, Options& to) { return read_presses(text, to.third, ScriptedPress::kOff); }},
        {"--fourth", "the same as --input", [](std::string_view text, Options& to) { return read_presses(text, to.fourth, ScriptedPress::kOff); }},
        {"--keys", "DOWN:KEY:UP with commas in between, and keys from 0 to 255",
         [](std::string_view text, Options& to) { return read_presses(text, to.keys, 255); }},
        {"--mouse", "FROM:X:Y:UNTIL or DOWN:BUTTON:UP with commas in between, and left, right or middle for a button", read_mouse},
        {"--controller", "a kind of controller like xbox", [](std::string_view text, Options& to) {
             to.is_small_controller = text == "snes";
             return to.is_small_controller || find_kind(std::string(text), to.controller);
         }},
        {"--touch", "DENSITY or DENSITY:LEFT:TOP:RIGHT:BOTTOM", read_touch},
        {"--fingers", "DOWN:X:Y:UP, DOWN:X:Y:UP:X:Y or DOWN:BUTTON:UP with commas in between", read_fingers},
        {"--turn", "numbers of steps with commas in between", [](std::string_view text, Options& to) { return read_steps(text, to.turns); }},
        {"--pull", "STEP:WIDTHxHEIGHT with commas in between", read_pulls},
        {"--lose", "numbers of steps with commas in between", [](std::string_view text, Options& to) { return read_steps(text, to.losses); }},
        {"--close", "numbers of steps with commas in between", [](std::string_view text, Options& to) { return read_steps(text, to.closings); }},
        {"--shots", "numbers of steps with commas in between", [](std::string_view text, Options& to) { return read_steps(text, to.shots); }},
        {"--shots-to", "a folder", [](std::string_view text, Options& to) { return read_text(text, to.shots_to); }},
        {"--hdr", "WHITE:BRIGHTEST, candelas for a square metre like 203:1000", read_hdr},
        {"--room-memory", "megabytes from 1 to 512", [](std::string_view text, Options& to) { return read_whole(text, to.room_memory) && to.room_memory >= 1 && to.room_memory <= 512; }},
        {"--pixels", "a number from 1 to 4", [](std::string_view text, Options& to) { return read_whole(text, to.pixels) && to.pixels >= 1 && to.pixels <= 4; }},
        {"--film", "FIRST:LAST or FIRST:LAST:EVERY and a file", read_film},
        {"--film", "a file after the steps", [](std::string_view text, Options& to) { return read_text(text, to.film.file); }},
        {"--film-sound", "a file", [](std::string_view text, Options& to) { return read_text(text, to.film.sound); }},
        {"--set", "OBJECT.NAME=NUMBER@STEP", read_change},
        {"--game", "a file", [](std::string_view text, Options& to) { return read_text(text, to.game_file); }},
        {"--additions", "a file", [](std::string_view text, Options& to) { return read_text(text, to.additions); }},
        {"--head-start", "here, aside or none", [](std::string_view text, Options& to) {
             to.head_start = text;
             return text == "here" || text == "aside" || text == "none";
         }},
        {"--install", "a file", [](std::string_view text, Options& to) { return read_text(text, to.install); }},
        {"--controllers", "a file", [](std::string_view text, Options& to) { return read_text(text, to.controllers); }},
    };

    if (count > 1) options.plain = false;
    for (int i = 1; i < count; i++) {
        const std::string argument = arguments[i];
        if (argument.empty() || argument[0] != '-') {
            if (!options.folder.empty()) {
                error = "there can only be one game folder, not \"" + options.folder + "\" and \"" + argument + "\"";
                return false;
            }
            options.folder = argument;
            continue;
        }
        bool known = false;
        for (const Switch& one : kSwitches) {
            if (argument == one.name) options.*one.on = known = true;
        }
        for (const Setting& one : settings) {
            if (argument != one.name) continue;
            known = true;
            const char* value = i + 1 < count ? arguments[++i] : nullptr;
            if (value && one.read(value, options)) continue;
            error = argument + " needs " + one.form + (value ? ", not \"" + std::string(value) + "\"" : "");
            return false;
        }
        if (!known) {
            error = "there is no option " + argument + ". --help lists all of them";
            return false;
        }
        if (options.of_test.empty() && std::find(std::begin(kOfTests), std::end(kOfTests), argument) != std::end(kOfTests)) options.of_test = argument;
    }
    if (!options.workshop.empty()) {
        if (options.saves.empty()) options.saves = options.workshop + "/preview";
        options.window = true;
        if (!options.seeded) options.seed = 6, options.seeded = true;
    }
    if (!options.folder.empty() && !options.data.empty()) {
        error = "the game is either in the folder of the app, --data, or in " + options.folder;
        return false;
    }
    return true;
}

bool read_options_file(const std::string& path, Options& options, std::string& error) {
    std::vector<uint8_t> file;
    read_file(path, file);
    std::vector<std::string> words = {path};
    bool inside = false;  // of a word
    for (const uint8_t letter : file) {
        if (letter > ' ' && !inside) words.emplace_back();
        inside = letter > ' ';
        if (inside) words.back() += static_cast<char>(letter);
    }
    std::vector<const char*> arguments;
    for (const std::string& word : words) {
        const size_t is = arguments.size() == 1 && word[0] != '-' ? word.find('=') : word.npos;
        if (is != word.npos) set_environment(word.substr(0, is), word.substr(is + 1));
        else arguments.push_back(word.c_str());
    }
    return read_options(static_cast<int>(arguments.size()), arguments.data(), options, error);
}

}  // namespace beyond
