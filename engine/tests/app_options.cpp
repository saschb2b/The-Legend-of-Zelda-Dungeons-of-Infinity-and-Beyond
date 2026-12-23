// Tries command lines, right and wrong ones.
#include <initializer_list>
#include <vector>

#include "app/options.h"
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

    good = read({"--saves", "s", "--screen", "1280x960", "--seed", "4294967295", "--steps", "600", "--input", "10:0:20,30:15:31", "--shots",
                 "0,5,599", "--shots-to", "pictures", "--set", "oLink.x=-1.5@7", "--set", "oNova.hp=3@0", "--game", "oracle.droid", "--fast",
                 "--hidden", "--mute", "--strict", "--time", "--window", "folder with spaces"}, options, error);
    check(good, "all options: " + error);
    check(options.saves == "s" && options.width == 1280 && options.height == 960 && options.window, "saves and window");
    check(options.seeded && options.seed == 4294967295u && options.steps == 600, "seed and steps");
    check(options.scripted && options.input.size() == 2, "presses");
    if (options.input.size() == 2) check(options.input[1].begin == 30 && options.input[1].button == 15 && options.input[1].end == 31, "the second press");
    check(options.shots == std::vector<int64_t>{0, 5, 599} && options.shots_to == "pictures", "pictures");
    check(options.changes.size() == 2, "changes");
    if (options.changes.size() == 2) {
        const Options::Change& change = options.changes[0];
        check(change.object == "oLink" && change.name == "x" && change.value == -1.5 && change.step == 7, "the first change");
    }
    check(options.game_file == "oracle.droid" && options.folder == "folder with spaces", "game");
    check(options.fast && options.hidden && options.mute && options.strict && options.time, "switches");

    check(read({"--input", "", "game"}, options, error) && options.scripted && options.input.empty(), "a controller that does nothing");
    check(read({"--steps", "0", "game"}, options, error) && options.counted() && options.silent(), "no steps");
    check(read({"--fast", "game"}, options, error) && options.counted(), "fast");
    check(read({"--mute", "game"}, options, error) && options.silent() && !options.counted(), "mute");
    check(read({"--help"}, options, error) && options.help, "help needs no folder");
}

void check_wrong() {
    struct Case {
        std::initializer_list<const char*> arguments;
        const char* named;  // has to be in the error
    };
    const Case cases[] = {
        {{}, "folder"}, {{"one", "two"}, "two"}, {{"--nonsense", "game"}, "--nonsense"}, {{"-h", "game"}, "-h"}, {{"game", "--saves"}, "--saves"},
        {{"--saves", "", "game"}, "--saves"}, {{"--screen", "1280", "game"}, "1280x960"}, {{"--screen", "0x5", "game"}, "0x5"},
        {{"--screen", "10x20x30", "game"}, "10x20x30"}, {{"--screen", "-5x20", "game"}, "-5x20"}, {{"--seed", "-1", "game"}, "--seed"},
        {{"--seed", "4294967296", "game"}, "--seed"}, {{"--steps", "", "game"}, "--steps"}, {{"--steps", "-3", "game"}, "-3"},
        {{"--steps", "10a", "game"}, "10a"}, {{"--input", "1:2", "game"}, "DOWN:BUTTON:UP"}, {{"--input", "1:16:2", "game"}, "15"},
        {{"--input", "1:-1:2", "game"}, "1:-1:2"}, {{"--input", "1:2:3:4", "game"}, "1:2:3:4"}, {{"--shots", "1,,2", "game"}, "1,,2"},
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

}  // namespace

int main() {
    check_right();
    check_wrong();
    return result();
}
