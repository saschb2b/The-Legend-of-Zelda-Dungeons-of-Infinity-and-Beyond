#include "app/play.h"

#include <utility>
#include <vector>

#include "app/version.h"
#include "core/log.h"
#include "data/additions.h"
#include "library/device_report.h"
#include "library/engine.h"
#include "library/library.h"
#include "library/view.h"
#include "script/native_code.h"
#include "system/platform.h"

namespace beyond {

Play::Play() = default;
Play::~Play() = default;

bool Play::start(const Program& program, const std::string& chip, std::string& error) {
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
    program.meanwhile();
    if (!has_additions(game) && !add_pack(program, game, error)) return false;
    const NativeCode* const scripts = options.interpret ? nullptr : program.scripts;
    if (scripts && !join(*scripts, game, error)) {
        error = options.game_file + " cannot be used: " + error;
        return false;
    }
    engine_ = std::make_unique<Engine>(std::move(game), drawing_, mixer_, program.files, program.input, program.window, program.clock, options);
    Engine& engine = *engine_;
    engine.about.version = version();
    engine.about.chip = chip;
    program.meanwhile();

    // Pictures that are compared with GameMaker's need the texture pages as they are in the file, and exact colours.
    const bool compared = options.counted() && !options.time;
    if (program.window.can_lose_context()) drawing_.graphics.keep_copies();
    if (!drawing_.start(engine.game, Window::find_function, error, !compared, program.meanwhile)) return false;
    program.meanwhile();
    if (!options.counted()) recall_shaders();
    engine.picture.start(program.window.width(), program.window.height());

    engine.sound_files.load(0, engine.game, engine.files, mixer_);
    if (!options.film.sound.empty() && !track_.start(options.film.sound, mixer_, error)) return false;
    if (!options.silent() && !track_.is_on()) program.sound.open(mixer_);
    program.meanwhile();

    add_library(engine.scripts);
    if (scripts) engine.scripts.set_native(*scripts);
    engine.scripts.load(engine.game);
    engine.scripts.set_instances(engine.world);
    program.meanwhile();
    if (!engine.scripts.missing().empty()) {
        std::string names;
        for (const std::string_view name : engine.scripts.missing()) (names += ' ') += name;
        log_line("the game names functions that are not there:%s", names.c_str());
    }
    if (options.count) engine.scripts.count(true);
    engine.world.strict = options.strict;
    if (!options.counted()) recall_quality(engine);
    begun_ = true;
    engine.world.start(program.meanwhile);
    engine.world.script_time.on = engine.world.collision_time.on = program.timings.on();
    return true;
}

// Puts what our version adds into the original game (docs/ADDITIONS.md). The test copies of the game file already have it.
bool Play::add_pack(const Program& program, Game& game, std::string& error) {
    if (program.pack.bytes().size == 0) {
        error = program.pack.missing();
        return false;
    }
    if (add_additions(program.pack.bytes(), game, error, program.meanwhile)) return program.files.set_added(program.pack.bytes(), game.added_files, error);
    error = program.pack.name() + " cannot be used: " + error;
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
    track_.stop();
    engine_->picture.stop();
    std::string error;
    program_->files.set_added({}, {}, error);
    engine_.reset();
    drawing_.stop();
}

// There may be nothing to suspend yet.
void Play::suspend() {
    if (drawing_.graphics.largest_texture() > 0) drawing_.graphics.suspend();
}
void Play::resume() {
    if (drawing_.graphics.largest_texture() > 0) drawing_.graphics.resume();
}

// It may come at any time while start() runs, so afterwards everybody can go on.
bool Play::renew(std::string& error) {
    if (drawing_.graphics.largest_texture() == 0) return true;
    const bool is_there = drawing_.renew(Window::find_function, error);
    if (is_there) suspend();
    resume();
    return is_there;
}

bool Play::prepare_again() {
    resume();
    const bool goes_on = drawing_.graphics.prepare_again();
    suspend();
    return goes_on;
}

void Play::save_pictures() {
    if (!drawing_.graphics.keeps_copies()) return;
    resume();
    drawing_.graphics.save_pictures(SIZE_MAX);
    suspend();
    resume();
}

AboutProgram& Play::about() { return engine_->about; }

void Play::log_report(const char* when) const {
    log_line("%s:", when);
    for (const std::string& line : report_of(*engine_).lines()) log_line("  %s", line.c_str());
}

bool Play::ended() const { return !engine_ || engine_->world.ended(); }

bool Play::prepare() {
    // Seconds of each picture's time. Those of the shaders are measured, so they get no slower company. Later 30 pictures a second are enough
    // for a page on which so little moves.
    constexpr double kWithShaders = 0.012, kAlone = 0.022;
    const double begin = Clock::now();
    drawing_.graphics.resume();
    const bool shaders = work_on_shaders();
    drawing_.graphics.suspend();
    const double left = (shaders ? kWithShaders : kAlone) - (Clock::now() - begin);
    return left <= 0 || engine_->json_files.work(left) || shaders;
}

namespace {
// Beside the saves. Half of it does no harm, so nobody waits until it is on the disk.
std::string shader_file(const Files& files) { return files.save_folder() + "/shaders.bin"; }
}  // namespace

// Those that the last start has translated (Graphics::keep_programs). The file is gone as soon as it is read, and comes back when all that the
// title needs are in use: a driver that falls over its own programs does so only once. BEYOND_KEEP_SHADERS=0 switches all that off, 1 does it
// with every driver that gives programs out.
void Play::recall_shaders() {
    const std::string wish = environment("BEYOND_KEEP_SHADERS"), path = shader_file(program_->files);
    if (wish == "0" || program_->files.save_folder().empty()) return;
    std::vector<uint8_t> file;
    if (read_file(path, file)) remove_file(path);
    keeping_ = drawing_.graphics.keep_programs(std::move(file), version(), wish == "1");
}

// A part of them. False if there is nothing left to do now. They are written when all are there that the game is drawn with, and once more when those
// of a better quality are.
bool Play::work_on_shaders() {
    ShaderSet& shaders = engine_->hd_view.shaders();
    const bool goes_on = shaders.work();
    if (!shaders.are_enough() || (goes_on && has_shaders_)) return goes_on;
    if (!has_shaders_) tell_shaders();
    has_shaders_ = true;
    const std::vector<uint8_t>* const programs = drawing_.graphics.programs_to_keep();
    std::string error;
    if (programs && !write_quickly(shader_file(program_->files), {programs->data(), programs->size()}, error)) log_line("the shaders cannot be kept: %s", error.c_str());
    return goes_on;
}

void Play::tell_shaders() const {
    const Graphics::Prepared count = drawing_.graphics.count_prepared();
    const char* const who = keeping_ == Graphics::Keeping::kHere ? "" : keeping_ == Graphics::Keeping::kBySystem ? " (the system keeps them itself)" : " (nobody keeps any here)";
    log_line("Shaders: %d of %d were kept from the last start%s, %.1f seconds of waiting", count.kept, count.all, who, engine_->hd_view.shaders().waited());
}

void Play::step(int64_t number) {
    Engine& engine = *engine_;
    drawing_.graphics.resume();  // scripts may draw at any time
    engine.passage.step();
    whole_ = engine.passage.game() == Passage::kStandsStill || engine.world.step();
    if (program_->timings.on()) {
        program_->timings.add(Timings::kScripts, engine.world.script_time.take());
        program_->timings.add(Timings::kCollisions, engine.world.collision_time.take());
    }
    change_variables(number);
    tidy_memory();
    const double passed = 1 / program_->clock.speed();
    if (track_.is_on()) track_.add(mixer_, passed);
    else if (!program_->sound.update()) mixer_.advance(passed);
}

bool Play::draw() {
    if (!whole_) return false;
    drawing_.graphics.resume();
    const Window& window = program_->window;
    drawing_.graphics.set_window_place(window.game().x, window.whole_height() - window.game().y - window.height());
    engine_->picture.set_window(window.width(), window.height());
    engine_->passage.before();
    if (engine_->passage.game() == Passage::kGoesOn) engine_->picture.draw(program_->clock.microseconds());
    engine_->passage.over(window.width(), window.height());
    keep_quality(*engine_);
    if (program_->timings.on()) program_->timings.add(Timings::kDrawingScripts, engine_->world.script_time.take());
    if (!program_->options.counted()) work_on_shaders();
    // One of them from time to time, if there is a new one: a context can also be lost in front of the player.
    constexpr int kEvery = 30;
    if (++pictures_ % kEvery == 0) drawing_.graphics.save_pictures(1);
    drawing_.graphics.suspend();
    return true;
}

// The game must not notice that it draws a second time.
void Play::draw_kinds() {
    const Random random = engine_->random;
    engine_->hd_view.show_kinds(true);
    draw();
    engine_->hd_view.show_kinds(false);
    engine_->random = random;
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
// happens while the room changes, where nobody sees a picture that comes a little later, or when very many have come together. A step that
// leaves so many new things behind has read data, like all that is on a floor. That stays, and looking at it takes a handheld longer than a
// picture may.
void Play::tidy_memory() {
    constexpr size_t kSome = 2000, kMany = 100000, kData = 20000;
    Memory& memory = engine_->memory;
    const bool other_room = engine_->world.room.number != room_;
    room_ = engine_->world.room.number;
    if (memory.unsettled() > unsettled_ + kData) memory.settle();
    else if (memory.made_since_collection() > (other_room ? kSome : kMany)) memory.collect();
    unsettled_ = memory.unsettled();
}

}  // namespace beyond
