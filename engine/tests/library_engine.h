// An Engine for the tests of library/: the game of the reference folder, or the one that players have, without a window, without OpenGL
// and without a sound device. Files are written to a folder that the test names. The world is there, but no room is open.
#pragma once

#include <initializer_list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "data/additions.h"
#include "library/engine.h"
#include "library/library.h"
#include "script/native_code.h"
#include "tests/system_checks.h"
#include "view/hero_body.h"
#include "view/sculptures.h"

namespace beyond {

class TestEngine {
public:
    // False, with a line that says why, if the game cannot be read.
    bool open(const std::string& reference, const std::string& saves, const char* game_file = "game.droid") {
        std::string error;
        std::vector<uint8_t> file;
        Game game;
        if (!files.open(reference + "/game", saves, error) || !files.read(game_file, file) || !load_game(std::move(file), game, error)) {
            printf("no game in %s: %s\n", reference.c_str(), error.c_str());
            return false;
        }
        begin(std::move(game), nullptr);
        return true;
    }

    // The game as players have it: the original in `folder`, the additions of `pack`, and scripts that are part of the test's program.
    // `game_file` is a path, if the original's game.droid lies somewhere else.
    bool open(const std::string& folder, const std::string& saves, const std::string& pack, const NativeCode& scripts, const std::string& game_file = {}) {
        std::string error;
        std::vector<uint8_t> file, added;
        Game game;
        if (!files.open(folder, saves, error) || !(game_file.empty() ? files.read("game.droid", file) : read_file(game_file, file)) ||
            !load_game(std::move(file), game, error) || !read_file(pack, added) || !add_additions(std::move(added), game, error) || !join(scripts, game, error)) {
            printf("no game in %s with %s: %s\n", folder.c_str(), pack.c_str(), error.c_str());
            return false;
        }
        begin(std::move(game), &scripts);
        if (!files.set_added({engine->game.pack.data(), engine->game.pack.size()}, engine->game.added_files, error)) return false;
        Sculpture::load([&](const std::string& path, std::vector<uint8_t>& to) { return files.read(path, to); });
        HeroBody::set_files([this](const std::string& path, std::vector<uint8_t>& to) { return files.read(path, to); });
        return true;
    }

    // Calls a function by its name, for the global struct. An error is counted as a failure, unless `fails` is true, then it has
    // to fail.
    Value call(const char* name, std::initializer_list<Value> arguments = {}, bool fails = false) {
        Scripts& scripts = engine->scripts;
        const int number = scripts.find_function(name);
        check(number >= 0, std::string("there is no function ") + name);
        if (number < 0) return {};
        Struct& globals = scripts.globals();
        const Value answer = scripts.call(Value::reference(Thing::kScript, number), &globals, &globals, arguments);
        check(scripts.failed() == fails, std::string(name) + (fails ? " does not fail" : " fails: " + scripts.error().message));
        scripts.clear_error();
        return answer;
    }

    // Reads one of GameMaker's own variables that belong to no instance.
    Value read(const char* name) {
        Scripts& scripts = engine->scripts;
        Value value;
        check(scripts.read(scripts.globals(), engine->memory.names.number(name), value), std::string("there is no variable ") + name);
        return value;
    }

    Options options;
    Files files;
    Window window;
    Input input;
    Clock clock;
    Languages languages;
    Mixer mixer;
    Drawing drawing;
    std::unique_ptr<Engine> engine;

private:
    void begin(Game&& game, const NativeCode* native) {
        options.seeded = true;
        options.steps = 1;
        clock.count_steps();
        clock.start(0);
        engine = std::make_unique<Engine>(std::move(game), drawing, mixer, files, input, window, clock, languages, options);
        engine->sound_files.load(0, engine->game, files, mixer);
        add_library(engine->scripts);
        if (native) engine->scripts.set_native(*native);
        engine->scripts.load(engine->game);
        engine->scripts.set_instances(engine->world);
    }
};

}  // namespace beyond
