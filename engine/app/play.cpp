#include "app/play.h"

#include <utility>
#include <vector>

#include "core/log.h"
#include "data/additions.h"
#include "library/engine.h"
#include "library/library.h"
#include "library/view.h"
#include "script/native_code.h"

namespace beyond {

Play::Play() = default;
Play::~Play() = default;

bool Play::start(const Program& program, std::string& error) {
    program_ = &program;
    const Options& options = program.options;
    // The library of the game that reads controllers knows the button numbers of many devices as Windows counts them. SDL counts
    // others, so it would take one button for another. Without its list it uses GameMaker's own numbers, which are right here.
    program.files.set_stand_in("data/controller_db/sdl2.txt", "# Controllers: the program knows them by itself.\n");

    std::vector<uint8_t> file;
    if (!program.files.read(options.game_file, file)) {
        const bool damaged = program.files.exists(options.game_file);
        error = (damaged ? "" : "there is no ") + options.game_file + " in " + program.files.game_folder() + (damaged ? " cannot be read" : "");
        return false;
    }
    Game game;
    if (!load_game(std::move(file), game, error)) {
        error = options.game_file + " cannot be used: " + error;
        return false;
    }
    if (!has_additions(game) && !add_pack(program, game, error)) return false;
    const NativeCode* const scripts = options.interpret ? nullptr : program.scripts;
    if (scripts && !join(*scripts, game, error)) {
        error = options.game_file + " cannot be used: " + error;
        return false;
    }
    engine_ = std::make_unique<Engine>(std::move(game), drawing_, mixer_, program.files, program.input, program.window, program.clock, options);
    Engine& engine = *engine_;

    // Pictures that are compared with GameMaker's need the texture pages as they are in the file, and exact colours.
    const bool compared = options.counted() && !options.time;
    if (!drawing_.start(engine.game, Window::find_function, error, !compared)) return false;
    engine.picture.start(program.window.width(), program.window.height());

    engine.sound_files.load(0, engine.game, engine.files, mixer_);
    if (!options.silent()) program.sound.open(mixer_);

    add_library(engine.scripts);
    if (scripts) engine.scripts.set_native(*scripts);
    engine.scripts.load(engine.game);
    engine.scripts.set_instances(engine.world);
    if (!engine.scripts.missing().empty()) {
        std::string names;
        for (const std::string_view name : engine.scripts.missing()) (names += ' ') += name;
        log_line("the game names functions that are not there:%s", names.c_str());
    }
    if (options.count) engine.scripts.count(true);
    engine.world.strict = options.strict;
    if (!options.counted()) recall_quality(engine);
    begun_ = true;
    engine.world.start();
    engine.world.script_time.on = engine.world.collision_time.on = program.timings.on();
    return true;
}

// Puts what our version adds into the original game (docs/ADDITIONS.md). The test copies of the game file already have it.
bool Play::add_pack(const Program& program, Game& game, std::string& error) {
    std::string path = program.options.additions;
    std::vector<uint8_t> pack;
    if (!path.empty()) {
        if (!read_file(path, pack)) {
            error = "there is no file " + path;
            return false;
        }
    } else {
        path = "beyond.pack";
        if (!program.files.read(path, pack) && !read_file(program_folder() + path, pack)) {
            error = "there is no " + path + " in " + program.files.game_folder() + " or beside the program, and no --additions";
            return false;
        }
    }
    if (add_additions(std::move(pack), game, error)) return true;
    error = path + " cannot be used: " + error;
    return false;
}

void Play::stop() {
    if (!engine_) return;
    drawing_.graphics.resume();
    if (begun_) engine_->world.stop();
    if (begun_ && program_->options.time) log_line("%s", engine_->hd_view.report().c_str());
    if (begun_ && program_->options.count) log_line("%s", engine_->scripts.counts().c_str());
    begun_ = false;
    exit_code_ = engine_->world.exit_code();
    program_->sound.close();  // before the mixer and the bytes of the sounds go
    engine_->picture.stop();
    engine_.reset();
    drawing_.stop();
}

bool Play::ended() const { return !engine_ || engine_->world.ended(); }

void Play::step(int64_t number) {
    Engine& engine = *engine_;
    drawing_.graphics.resume();  // scripts may draw at any time
    whole_ = engine.world.step();
    if (program_->timings.on()) {
        program_->timings.add(Timings::kScripts, engine.world.script_time.take());
        program_->timings.add(Timings::kCollisions, engine.world.collision_time.take());
    }
    change_variables(number);
    tidy_memory();
    if (!program_->sound.update()) mixer_.advance(1 / program_->clock.speed());
}

bool Play::draw() {
    if (!whole_) return false;
    drawing_.graphics.resume();
    const Window& window = program_->window;
    drawing_.graphics.set_window_place(window.game().x, window.whole_height() - window.game().y - window.height());
    engine_->picture.set_window(window.width(), window.height());
    engine_->picture.draw(program_->clock.microseconds());
    keep_quality(*engine_);
    if (program_->timings.on()) program_->timings.add(Timings::kDrawingScripts, engine_->world.script_time.take());
    drawing_.graphics.suspend();
    return true;
}

// A game file that already has the additions comes without their pack. Then such a file may lie beside it.
bool Play::read_added(std::string_view name, std::vector<uint8_t>& contents) const {
    std::string error;
    const std::vector<uint8_t>& pack = engine_->game.pack;
    return (!pack.empty() && read_added_file({pack.data(), pack.size()}, name, contents, error)) || program_->files.read(name, contents);
}

// --set
void Play::change_variables(int64_t step) {
    for (const Options::Change& change : program_->options.changes) {
        if (change.step != step) continue;
        const Reference* object = engine_->assets.find(change.object);
        std::vector<Instance*> instances;
        if (object && object->thing == Thing::kObject) engine_->world.list(object->number, instances);
        if (instances.empty()) log_line("--set: there is no %s in step %lld", change.object.c_str(), static_cast<long long>(step));
        const Name name = engine_->memory.names.number(change.name);
        for (Instance* instance : instances) engine_->scripts.write(*instance, name, change.value);
    }
}

// Most things go away by themselves. Those that refer to each other in a circle have to be looked for, which takes a while. So it
// happens while the room changes, where nobody sees a picture that comes a little later, or when very many have come together.
void Play::tidy_memory() {
    constexpr size_t kSome = 2000, kMany = 100000;
    Memory& memory = engine_->memory;
    const bool other_room = engine_->world.room.number != room_;
    room_ = engine_->world.room.number;
    if (memory.made_since_collection() > (other_room ? kSome : kMany)) memory.collect();
}

}  // namespace beyond
