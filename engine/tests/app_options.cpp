// Tries command lines, right and wrong ones.
#include <initializer_list>
#include <vector>

#include "app/options.h"
#include "system/platform.h"
#include "system/real_files.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

bool read(std::initializer_list<const char*> arguments, Options& options, std::string& error) {
    std::vector<const char*> all = {"beyond"};
    all.insert(all.end(), arguments);
    options = {};
    error.clear();
    return read_options(static_cast<int>(all.size()), all.data(), options, error);
}

void check_right() {
    Options options;
    std::string error;
    bool good = read({"game"}, options, error);
    check(good, "only a folder: " + error);
    check(options.folder == "game" && options.game_file == "game.droid" && options.steps == -1 && options.shots_to == ".", "defaults");
    check(!options.counted() && !options.silent() && !options.scripted && !options.seeded, "nothing special without options");
    check(read({}, options, error) && options.folder.empty() && options.data.empty() && options.from.empty(), "nothing at all: " + error);
    check(read({"--data", "d", "--from", "https://example.org/a.zip"}, options, error), "the app's own folder: " + error);
    check(options.data == "d" && options.from == "https://example.org/a.zip" && options.folder.empty(), "its name and an address");
    check(read({"--from", "http://localhost:8080/a.zip"}, options, error), "an address of this computer: " + error);

    good = read({"--saves", "s", "--screen", "1280x960", "--seed", "4294967295", "--steps", "600", "--input", "10:0:20,30:15:31", "--shots",
                 "0,5,599", "--shots-to", "pictures", "--kinds", "--set", "oLink.x=-1.5@7", "--set", "oNova.hp=3@0", "--game", "oracle.droid", "--fast",
                 "--additions", "our.pack", "--install", "zeldadoi.zip", "--hidden", "--mute", "--strict", "--time", "--count", "--window", "folder with spaces"}, options, error);
    check(good, "all options: " + error);
    check(options.saves == "s" && options.width == 1280 && options.height == 960 && options.window, "saves and window");
    check(options.seeded && options.seed == 4294967295u && options.steps == 600, "seed and steps");
    check(options.scripted && options.input.size() == 2, "presses");
    if (options.input.size() == 2) check(options.input[1].begin == 30 && options.input[1].button == 15 && options.input[1].end == 31, "the second press");
    check(options.second.empty() && options.keys.empty(), "no other controller and no keys");
    check(options.shots == std::vector<int64_t>{0, 5, 599} && options.shots_to == "pictures" && options.kinds, "pictures");
    check(options.changes.size() == 2, "changes");
    if (options.changes.size() == 2) {
        const Options::Change& change = options.changes[0];
        check(change.object == "oLink" && change.name == "x" && change.value == -1.5 && change.step == 7, "the first change");
    }
    check(options.game_file == "oracle.droid" && options.folder == "folder with spaces", "game");
    check(options.additions == "our.pack" && options.install == "zeldadoi.zip", "additions and package");
    check(options.fast && options.hidden && options.mute && options.strict && options.time && options.count, "switches");
    check(options.language.empty() && !options.texts, "the language of the player, and no words in the log");
    check(read({"--language", "pt-BR", "--texts", "game"}, options, error) && options.language == "pt-BR" && options.texts && options.folder == "game", "a language: " + error);

    check(options.film.file.empty() && options.film.sound.empty(), "no film");
    check(read({"--film", "3:3", "one.rgba", "game"}, options, error) && options.film.first == 3 && options.film.last == 3, "a film: " + error);
    check(options.film.every == 1 && options.film.file == "one.rgba" && options.folder == "game", "of one picture");
    check(read({"--film", "10:600:4", "-", "game"}, options, error) && options.film.last == 600 && options.film.every == 4, "with gaps: " + error);
    check(options.film.file == "-" && options.folder == "game", "on the standard output");
    check(read({"--film-sound", "one.pcm", "game"}, options, error) && options.film.sound == "one.pcm", "its sound: " + error);
    check(read({"--through", "home:42301", "--together", "join:3-7-0-11", "--online", "settings", "game"}, options, error) &&
              options.through == "home:42301" && options.together == "join:3-7-0-11" && options.online == "settings", "join a friend: " + error);
    check(read({"--through", "loop", "--together", "invite", "game"}, options, error) && options.together == "invite", "invite a friend: " + error);
    check(!read({"--through", "home:65536", "game"}, options, error), "too high a port");
    check(!read({"--through", "home:0", "game"}, options, error), "no port");
    check(!read({"--together", "join:0-0-12-0", "game"}, options, error), "unknown thing");
    check(read({"--input", "", "game"}, options, error) && options.scripted && options.input.empty(), "a controller that does nothing");
    check(read({"--sticks", "10:0:0.5:20,30:3:-1:31", "game"}, options, error) && options.scripted && options.input.empty(), "the sticks of a controller: " + error);
    check(options.sticks.size() == 2 && options.sticks[0].value == 0.5 && options.sticks[1].begin == 30 && options.sticks[1].axis == 3 && options.sticks[1].value == -1 &&
              options.sticks[1].end == 31, "where they are");
    check(read({"--second", "3:1:4", "--second-sticks", "10:2:1:20", "--keys", "5:27:6,7:162:9", "game"}, options, error) && !options.scripted, "another controller and keys: " + error);
    check(options.third.empty() && options.fourth.empty(), "and no further ones");
    check(options.second.size() == 1 && options.second[0].button == 1 && options.second_sticks.size() == 1 && options.second_sticks[0].axis == 2 && options.keys.size() == 2 && options.keys[1].button == 162 && options.keys[1].end == 9,
          "what they press");
    check(!options.touched && options.fingers.empty() && options.mouse.empty(), "no touch screen, and no mouse");
    check(read({"--third", "3:1:4", "--fourth", "5:2:6,7:3:9", "game"}, options, error) && options.third.size() == 1 && options.fourth.size() == 2 && options.fourth[1].button == 3 && options.second.empty(),
          "a third and a fourth controller: " + error);
    check(read({"--mouse", "240:6:-2:300,310:left:314,320:right:350", "game"}, options, error) && options.mouse.size() == 3, "a mouse: " + error);
    if (options.mouse.size() == 3) {
        const ScriptedMouse &goes = options.mouse[0], &strikes = options.mouse[1];
        check(goes.begin == 240 && goes.x == 6 && goes.y == -2 && goes.button == 0 && goes.end == 300, "how far it goes");
        check(strikes.begin == 310 && strikes.button == 1 && strikes.end == 314 && options.mouse[2].button == 2, "its buttons");
    }
    for (const char* wrong : {"240:6:300", "240:other:300", "-1:6:2:300", "240:6:2"}) check(!read({"--mouse", wrong, "game"}, options, error), std::string("no mouse goes like ") + wrong);
    check(read({"--touch", "2.625:90:0:80:63", "--turn", "30,90", "--fingers", "5:10:20:6,7:-3:4:9", "game"}, options, error) && options.touched, "a phone: " + error);
    check(options.turns == std::vector<int64_t>{30, 90}, "when it is turned");
    const TouchScreen& touch = options.touch;
    check(touch.density == 2.625f && touch.left == 90 && touch.top == 0 && touch.right == 80 && touch.bottom == 63, "its density and its edges");
    check(options.fingers.size() == 2, "two fingers");
    if (options.fingers.size() == 2) {
        const ScriptedFinger& first = options.fingers[0];
        check(first.begin == 5 && first.x == 10 && first.y == 20 && first.end == 6 && options.fingers[1].x == -3, "where and when they are");
        check(first.end_x == 10 && first.end_y == 20, "they stay there");
    }
    check(read({"--fingers", "5:10:20:9:30:-40", "game"}, options, error) && options.fingers.size() == 1 && options.fingers[0].end == 9 && options.fingers[0].end_x == 30 &&
          options.fingers[0].end_y == -40, "one that slides: " + error);
    check(read({"--fingers", "5:10:20:9:30:-40:12:50:60:20:70:80", "game"}, options, error) && options.fingers.size() == 1 && options.fingers[0].more.size() == 2 &&
          options.fingers[0].more[1].step == 20 && options.fingers[0].more[1].y == 80 && options.fingers[0].control == -1, "one that goes on from there: " + error);
    check(read({"--fingers", "5:PAD:20:30:-40", "game"}, options, error) && options.fingers.size() == 1 && options.fingers[0].control == TouchControls::kPad &&
          options.fingers[0].end_x == 30 && options.fingers[0].end_y == -40 && options.fingers[0].right == 0, "one that slides from a button: " + error);
    check(!read({"--fingers", "5:A:20:30", "game"}, options, error), "and only with both");
    check(read({"--fingers", "5:B:9,6:START:7,8:left:20", "game"}, options, error) && options.fingers.size() == 3 && options.fingers[0].control == TouchControls::kB &&
          options.fingers[0].end == 9 && options.fingers[1].control == TouchControls::kStart && options.fingers[2].control == TouchControls::kPad &&
          options.fingers[2].right == -1 && options.fingers[2].down == 0, "fingers on buttons: " + error);
    check(read({"--lose", "200", "game"}, options, error) && options.losses == std::vector<int64_t>{200}, "a lost context: " + error);
    check(read({"--close", "90,120", "game"}, options, error) && options.closings == std::vector<int64_t>{90, 120}, "a window that is closed: " + error);
    check(read({"--pull", "30:1280x1440,90:640x480", "game"}, options, error) && options.pulls.size() == 2 && options.pulls[1].step == 90 && options.pulls[1].width == 640 &&
          options.pulls[1].height == 480, "a window that is pulled: " + error);
    check(read({"--touch", "3", "game"}, options, error) && options.touch.density == 3 && options.touch.left == 0, "without edges");
    check(read({"--steps", "0", "game"}, options, error) && options.counted() && options.silent() && options.every == 1, "no steps");
    check(read({"--every", "3", "--fast", "game"}, options, error) && options.every == 3, "a slow device: " + error);
    check(read({"--pixels", "1", "game"}, options, error) && options.pixels == 1 && !options.counted(), "a scene with few pixels: " + error);
    check(read({"--fast", "game"}, options, error) && options.counted() && options.pixels == 0 && options.hdr_white == 0 && !options.impatient, "fast");
    check(read({"--hdr", "203:1000", "game"}, options, error) && options.hdr_white == 203 && options.hdr_brightest == 1000, "a display with HDR: " + error);
    check(read({"--impatient", "game"}, options, error) && options.impatient && !options.counted(), "impatient: " + error);
    check(read({"--head-start", "aside"}, options, error) && options.head_start == "aside" && !options.counted(), "in a thread: " + error);
    check(!read({"--head-start", "soon"}, options, error), "a way that nobody knows");
    check(!options.every_picture && read({"--every-picture", "game"}, options, error) && options.every_picture, "also those that nobody sees: " + error);
    check(options.one_picture_in == 0 && read({"--one-picture-in", "10", "game"}, options, error) && options.one_picture_in == 10, "or some of them: " + error);
    check(read({"--mute", "game"}, options, error) && options.silent() && !options.counted() && !options.benchmark, "mute");
    check(read({"--benchmark", "game"}, options, error) && options.benchmark && !options.counted(), "the benchmark, by the clock: " + error);
    check(read({"--help"}, options, error) && options.help, "help needs no folder");
}

// Whoever tests has to say where the program may write.
void check_folder() {
    Options options;
    std::string error;
    const std::initializer_list<const char*> free[] = {
        {}, {"--window", "--mute"}, {"--benchmark"}, {"--install", "a.zip"}, {"--touch", "2"}, {"--head-start", "none"}, {"--saves", "s"}, {"game", "--hidden"},
        {"--data", "d", "--hidden"}, {"--controllers", "report.txt", "--hidden"},
    };
    for (const auto& words : free) {
        check(read(words, options, error) && !options.lacks_folder(), std::string("a player's start, or one that says where it may write: ") + (words.size() ? *words.begin() : ""));
    }
    const std::initializer_list<const char*> lost[] = {
        {"--steps", "5"}, {"--hidden"}, {"--fast"}, {"--seed", "1"}, {"--screen", "640x480"}, {"--input", "1:2:3"}, {"--second", "1:2:3"}, {"--third", "1:2:3"}, {"--fourth", "1:2:3"}, {"--keys", "1:2:3"}, {"--fingers", "1:A:3"},
        {"--turn", "3"}, {"--pull", "3:640x480"}, {"--close", "3"}, {"--lose", "3"}, {"--shots", "3"}, {"--film", "1:2", "f"}, {"--film-sound", "f"}, {"--set", "oLink.x=1@2"},
        {"--game", "other.droid"},
    };
    for (const auto& words : lost) {
        check(read(words, options, error) && options.lacks_folder() && options.of_test == *words.begin(), std::string("a test that does not: ") + *words.begin());
    }
    check(read({"--mute", "--fast", "--hidden", "--saves", "s"}, options, error) && options.lacks_folder() && options.of_test == "--fast", "the log does not lie with the saves");
}

void check_wrong() {
    struct Case {
        std::initializer_list<const char*> arguments;
        const char* named;  // has to be in the error
    };
    const Case cases[] = {
        {{"--data", "d", "game"}, "game"}, {{"--from", "http://example.org/a", "game"}, "https"}, {{"--data", ""}, "--data"}, {{"one", "two"}, "two"}, {{"--nonsense", "game"}, "--nonsense"}, {{"-h", "game"}, "-h"}, {{"game", "--saves"}, "--saves"},
        {{"--saves", "", "game"}, "--saves"}, {{"--screen", "1280", "game"}, "1280x960"}, {{"--screen", "0x5", "game"}, "0x5"},
        {{"--screen", "10x20x30", "game"}, "10x20x30"}, {{"--screen", "-5x20", "game"}, "-5x20"}, {{"--seed", "-1", "game"}, "--seed"},
        {{"--seed", "4294967296", "game"}, "--seed"}, {{"--steps", "", "game"}, "--steps"}, {{"--steps", "-3", "game"}, "-3"}, {{"--every", "0", "game"}, "--every"}, {{"--pixels", "5", "game"}, "--pixels"},
        {{"--hdr", "203", "game"}, "WHITE:BRIGHTEST"}, {{"--hdr", "0:1000", "game"}, "0:1000"}, {{"--hdr", "400:300", "game"}, "400:300"}, {{"--hdr", "2:3:4", "game"}, "2:3:4"},
        {{"--one-picture-in", "0", "game"}, "--one-picture-in"}, {{"--touch", "", "game"}, "DENSITY"}, {{"--touch", "0", "game"}, "DENSITY"}, {{"--touch", "x", "game"}, "DENSITY"},
        {{"--touch", "3:1:2:3", "game"}, "3:1:2:3"}, {{"--touch", "3:1:2:3:4:5", "game"}, "3:1:2:3:4:5"}, {{"--touch", "3:-1:0:0:0", "game"}, "-1"},
        {{"--fingers", "1:2:3", "game"}, "DOWN:X:Y:UP"}, {{"--fingers", "1:2:3:4:5", "game"}, "1:2:3:4:5"}, {{"--fingers", "1:2:3:4:5:6:7", "game"}, "1:2:3:4:5:6:7"}, {{"--fingers", "-1:2:3:4", "game"}, "-1"},
        {{"--fingers", "1:C:3", "game"}, "1:C:3"}, {{"--fingers", "1:A", "game"}, "1:A"}, {{"--fingers", "1:up:3:4", "game"}, "1:up:3:4"}, {{"--fingers", "1:2:3:4:5:6:7:8", "game"}, "1:2:3:4:5:6:7:8"},
        {{"--steps", "10a", "game"}, "10a"}, {{"--input", "1:2", "game"}, "DOWN:BUTTON:UP"}, {{"--input", "1:17:2", "game"}, "16"},
        {{"--input", "1:-1:2", "game"}, "1:-1:2"}, {{"--input", "1:2:3:4", "game"}, "1:2:3:4"}, {{"--sticks", "1:0:2", "game"}, "DOWN:AXIS:PLACE:UP"}, {{"--sticks", "1:4:1:2", "game"}, "axes from 0 to 3"},
        {{"--sticks", "1:0:1.5:2", "game"}, "from -1 to 1"}, {{"--second", "1:17:2", "game"}, "--second"},
        {{"--pull", "5", "game"}, "STEP:WIDTHxHEIGHT"}, {{"--pull", "5:640", "game"}, "5:640"}, {{"--pull", "5:0x480", "game"}, "5:0x480"}, {{"--pull", "-1:640x480", "game"}, "-1"},
        {{"--keys", "1:256:2", "game"}, "255"}, {{"--shots", "1,,2", "game"}, "1,,2"},
        {{"--film", "5", "a", "game"}, "FIRST:LAST"}, {{"--film", "5:4", "a", "game"}, "5:4"}, {{"--film", "5:6:0", "a", "game"}, "5:6:0"},
        {{"--film", "-1:6", "a", "game"}, "-1:6"}, {{"--film", "1:6:2:3", "a", "game"}, "1:6:2:3"}, {{"--film", "1:6"}, "a file after the steps"},
        {{"--shots", "-1", "game"}, "-1"}, {{"--set", "a.b=c@1", "game"}, "a.b=c@1"}, {{"--set", "a=1@1", "game"}, "OBJECT.NAME"},
        {{"--set", "a.b=1", "game"}, "a.b=1"}, {{"--set", "a.b=nan@1", "game"}, "nan"}, {{"--set", ".b=1@1", "game"}, ".b=1@1"},
    };
    for (const Case& one : cases) {
        Options options;
        std::string error, line;
        for (const char* argument : one.arguments) line += std::string(" ") + argument;
        check(!read(one.arguments, options, error), "this must not be taken:" + line);
        check(error.find(one.named) != std::string::npos, "the error for" + line + " names it: " + error);
        check(error.find('\n') == std::string::npos, "the error for" + line + " is one line");
    }
}

// Where a program gets no arguments.
void check_file() {
    const std::string path = "app_options.tmp", text = "BEYOND_TEST=a=b\r\nBEYOND_NOTHING=\n  --seed 7\n--steps\t60\r\n\n--set oLink.x=5@2 --input 1:0:2,5:1:6";
    std::string error;
    Options options;
    check(read_options_file("app_options_nowhere.tmp", options, error) && !options.seeded, "no file");
    check(write_file(path, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error), "write one");
    check(read_options_file(path, options, error) && options.seed == 7 && options.steps == 60 && options.input.size() == 2, "its words: " + error);
    check(environment("BEYOND_TEST") == "a=b" && environment("BEYOND_NOTHING").empty() && options.changes.size() == 1 && options.folder.empty(),
          "variables stand before them, as in a shell");
    check(write_file(path, {reinterpret_cast<const uint8_t*>("--nonsense"), 10}, error), "write another one");
    check(!read_options_file(path, options, error) && error.find("--nonsense") != std::string::npos, "it is as strict as the command line: " + error);
    remove_file(path);
}

}  // namespace

int main() {
    check_right();
    check_folder();
    check_wrong();
    check_file();
    return result();
}
