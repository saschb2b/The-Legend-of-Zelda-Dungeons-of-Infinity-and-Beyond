#include "app/play.h"

#if defined(__3DS__)
#include "../../platforms/3ds/panel.h"
#endif

#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <utility>
#include <vector>

#include "app/head_start.h"
#include "app/split.h"
#include "app/version.h"
#include "app/warm_driver.h"
#include "core/log.h"
#include "data/additions.h"
#include "data/media.h"
#include "library/device_report.h"
#include "library/engine.h"
#include "library/library.h"
#include "library/view.h"
#include "net/open_game.h"
#include "script/native_code.h"
#include "system/app_folder.h"
#include "system/device.h"
#include "system/platform.h"
#include "system/side_context.h"
#include "view/first_uses.h"
#include "view/model_files.h"
#include "view/sculptures.h"

namespace beyond {

// A driver can block for seconds both at link time and at the first draw. Hand over the linked
// programs themselves. Reading their binaries back takes seconds again on Mesa and Radeon.
struct Play::BackgroundPrograms {
    bool title = false;
    Quality quality = Quality::kSmallest;
    std::atomic<int> made{0};
    double began = 0;
    FirstUses::Done used;
    ShaderSet::Translated translated;
    struct Text {
        int number;
        std::string name, vertex, fragment;
    };
    SideContext context;
    std::vector<Text> texts;
    Graphics other;
    enum State { kWorking, kReady, kFailed };
    std::atomic<State> state{kWorking};
    std::atomic<bool> stops{false};
    SDL_sem* taken = SDL_CreateSemaphore(0);
    SDL_Thread* thread = nullptr;

    ~BackgroundPrograms() {
        if (thread) finish();
        if (taken) SDL_DestroySemaphore(taken);
    }

    void finish() {
        stops = true;
        SDL_SemPost(taken);
        SDL_WaitThread(thread, nullptr);
        thread = nullptr;
        texts.clear();
    }

    static int run(void* argument) {
        auto& work = *static_cast<BackgroundPrograms*>(argument);
        if (work.context.enter()) {
            Graphics& graphics = work.other;
            std::string error;
            const auto complete = reinterpret_cast<void (*)()>(Window::find_function("glFinish"));
            if (complete && graphics.start(Window::find_function, error)) {
                const double start = Clock::now();
                // Give drivers that link in parallel the same head start as ShaderSet::prepare.
                const size_t at_once = graphics.sends_together() ? work.texts.size() : 6;
                std::vector<int> pending, shaders;
                for (size_t i = 0; i < work.texts.size() && !work.stops; ++i) {
                    while (pending.size() < std::min(work.texts.size(), i + at_once) && !work.stops) {
                        const Text& text = work.texts[pending.size()];
                        const int shader = graphics.add_shader(text.name, text.vertex, text.fragment);
                        pending.push_back(shader);
                        graphics.prepare_shader(shader);  // send both halves
                        graphics.prepare_shader(shader);  // ask for the linked program
                    }
                    if (work.stops) break;
                    if (graphics.shader_works(pending[i])) shaders.push_back(pending[i]);
                    ++work.made;
                }
                if (work.title && !work.stops) {
                    work.translated = {static_cast<int>(shaders.size()), Clock::now() - start};
                    FirstUses draws(graphics);
                    while (!work.stops && draws.work(work.quality, FirstUses::kTitle, shaders, 0.025)) {}
                    work.used = draws.done();
                    draws.stop();
                }
                graphics.suspend();
                complete();
                work.state = kReady;
                while (!work.stops) SDL_SemWait(work.taken);  // Nobody here touches the programs between kReady and finish().
                graphics.stop();
                work.context.leave();
                return 0;
            }
            work.context.leave();
        }
        work.state = kFailed;
        return 0;
    }

    // A caller who has chosen another quality or changed to HDR need not wait for these.
    bool has_any(const std::vector<int>& missing) const {
        for (const Text& text : texts) {
            if (std::find(missing.begin(), missing.end(), text.number) != missing.end()) return true;
        }
        return false;
    }

    void take(Graphics& graphics) {
        if (state == kReady) {
            const double start = Clock::now();
            graphics.take_over(other);
            if (title) {
                // The ordinary queue picks them up in order, and fills in any that failed.
                log_line("Title shaders: %zu in %.3f seconds beside the picture, including %d first drawings in %.3f seconds",
                         texts.size(), start - began, used.count, used.seconds);
            } else {
                for (const Text& text : texts) graphics.prepare_shader(text.number);
                graphics.forget_programs();
                log_line("Taking over %zu shaders for the rooms took %.3f seconds", texts.size(), Clock::now() - start);
            }
        }
        finish();
    }
};

void Play::begin_programs(bool title) {
    ShaderSet& shaders = engine_->hd_view.shaders();
    if (title) title_quality_ = static_cast<int>(shaders.requested());
#if !defined(BEYOND_XBOX)  // The Xbox wrapper owns the only context.
    if (!begun_ || program_->options.crashed || keeping_ != Graphics::Keeping::kBySystem) return;
    const std::string& chip = engine_->about.chip;
    if (memory_of_device() < 4096) return;
    const std::string trial = environment("BEYOND_TITLE_SHADERS");
#if defined(_WIN64)
    const bool independent = chip.find("Radeon") != std::string::npos && trial != "0";
#else
    const bool independent = trial == "independent";
#endif
    if (independent) {
        if (!title || warm_ || SDL_GetCPUCount() < 2) return;
        warm_ = std::make_unique<WarmDriver>();
        warm_->start(drawing_.graphics, shaders, program_->window.hdr.may_come);
        return;
    }
    if (chip.find("Mesa") == std::string::npos || (title && trial == "0")) return;
    const std::vector<int> missing = title ? shaders.for_first_picture() : shaders.for_rooms();
    if (missing.empty()) return;
    BackgroundPrograms& work = *(programs_ = std::make_unique<BackgroundPrograms>());
    work.title = title;
    work.quality = shaders.requested();
    work.began = Clock::now();
    if (!work.taken || !work.context.open_for_programs()) {
        if (title) log_line("Title shaders: no shared context, the window prepares them");
        return;
    }
    if (program_->window.hdr.may_come) work.other.expect_bright();
    const Graphics& graphics = drawing_.graphics;
    for (const int shader : missing) {
        work.texts.push_back({shader, std::string(graphics.shader_name(shader)), std::string(graphics.vertex_text(shader)), std::string(graphics.fragment_text(shader))});
    }
    constexpr size_t kStack = 4 * 1024 * 1024;
    work.thread = SDL_CreateThreadWithStackSize(BackgroundPrograms::run, title ? "title shaders" : "room shaders", kStack, &work);
#endif
}

Play::Play() = default;
Play::~Play() = default;

bool Play::start(const Program& program, const std::string& chip, std::string& error) {
    program_ = &program;
    const Options& options = program.options;
    // The library of the game that reads controllers knows the button numbers of many devices as Windows counts them. SDL counts
    // others, so it would take one button for another. Without its list it uses GameMaker's own numbers, which are right here.
    program.files.set_stand_in("data/controller_db/sdl2.txt", "# Controllers: the program knows them by itself.\n");

    Game game;
    const NativeCode* const scripts = options.interpret ? nullptr : program.scripts;
    if (scripts && options.game_file == "game.droid") {
        size_t size = 0;
        program.files.find_size(options.game_file, size);
        const bool loaded = program.pack.read()
            ? load_tables(program.pack.size(), program.pack.read(), program.files.find_parts(options.game_file), size, game, error)
            : load_tables(program.pack.bytes(), program.files.find_parts(options.game_file), size, game, error);
        if (!loaded) return false;
        for (const char* name : {"data/controller_db/controllerblacklist.csv", "data/controller_db/controllertypes.csv"}) {
            std::vector<uint8_t> data;
            if (!program.files.read(name, data)) {
                error = std::string(name) + " is missing";
                return false;
            }
            if (!check_media(name, {data.data(), data.size()}, error)) return false;
            program.files.set_stand_in(name, std::string(data.begin(), data.end()));
        }
        program.files.only_sound_groups();
    } else {
        std::vector<uint8_t> file;
        if (!program.files.read(options.game_file, file)) {
            const bool damaged = program.files.exists(options.game_file);
            error = (damaged ? "" : "there is no ") + options.game_file + " in " + program.files.game_folder() + (damaged ? " cannot be read" : "");
            return false;
        }
        if (!load_game(std::move(file), game, error)) {
            error = options.game_file + " cannot be used: " + error;
            return false;
        }
    }
    program.meanwhile();
    if (!has_additions(game) && !add_pack(program, game, error)) return false;
    if (!options.workshop.empty() && !workshop_.open(options, program.files, game, error)) return false;
    if (scripts && !join(*scripts, game, error)) {
        error = options.game_file + " cannot be used: " + error;
        return false;
    }
    engine_ = std::make_unique<Engine>(std::move(game), drawing_, mixer_, program.files, program.input, program.window, program.clock, program.languages, options);
    split_ = std::make_unique<Split>(*engine_);
    Engine& engine = *engine_;
    start_online(scripts ? scripts->rules : 0);
    engine.about.version = version();
    engine.about.can_replace = program.can_replace;
    engine.about.chip = chip;
    program.meanwhile();

    // Pictures that are compared with GameMaker's need the texture pages as they are in the file, and exact colours.
    const bool compared = options.counted() && !options.time;
    if (program.window.can_lose_context()) drawing_.graphics.keep_copies();
    if (program.window.hdr.may_come) drawing_.graphics.expect_bright();
    if (!drawing_.start(engine.game, Window::find_function, error, !compared, program.meanwhile)) return false;
    program.meanwhile();
#if defined(BEYOND_SDL_FLAT)
    engine.menu_pack = program.pack.bytes();
    engine.menu_pack_size = program.pack.size();
    engine.menu_pack_read = program.pack.read();
#else
    if (!options.counted()) recall_shaders();
#endif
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
    if (!options.counted()) knows_computer_ = recall_quality(engine);
    engine.hd_view.choice.keep_scale(options.pixels);
    if (options.room_memory > 0) engine.hd_view.workshop().keep(static_cast<size_t>(options.room_memory) << 20);
    if (options.impatient) engine.hd_view.linger().switch_off();
    begun_ = true;
    drawing_.graphics.note_first_drawings(options.reports());
    engine.world.start(program.meanwhile);
    engine.world.collision_time.on = program.timings.on();
    engine.world.script_time.on = drawing_.graphics.driver_time.on = drawing_.graphics.late_time.on = program.timings.on() || !program.options.counted();
    return true;
}

// Puts what our version adds into the original game (docs/ADDITIONS.md). The test copies of the game file already have it.
bool Play::add_pack(const Program& program, Game& game, std::string& error) {
    if (!program.pack.has()) {
        error = program.pack.missing();
        return false;
    }
    const bool added = program.pack.read()
        ? add_additions(program.pack.size(), program.pack.read(), game, error, program.meanwhile)
        : add_additions(program.pack.bytes(), game, error, program.meanwhile);
    if (added) {
        const bool ok = program.pack.read()
            ? program.files.set_added(program.pack.size(), program.pack.read(), game.added_files, error)
            : program.files.set_added(program.pack.bytes(), game.added_files, error);
        if (!ok) return false;
        ModelFiles::start([&program](const std::string& path, std::vector<uint8_t>& to) { return program.files.read(path, to); });
        Sculpture::load([&](const std::string& path, std::vector<uint8_t>& to) { return program.files.read(path, to); });
        return true;
    }
    error = program.pack.name() + " cannot be used: " + error;
    return false;
}

void Play::stop() {
    if (!engine_) return;
    // The window can go away at once. Its context must stay until Mesa has returned from the current link.
    if ((warm_ || (programs_ && programs_->thread)) && program_->window.handle()) SDL_HideWindow(program_->window.handle());
    programs_.reset();
    if (warm_) warm_->stop();  // no shared resources: let the last saves reach the disk before waiting for this driver
    drawing_.graphics.resume();
    room_drawings_.stop();
    // A window close can skip the departure page. Give the next host a short chance to take over.
    if (const auto& game = engine_->open_dungeon; game && !game->stopped) {
        game->leave();
        const double until = Clock::now() + 0.5;
        while (!game->stopped && !engine_->options.together_test && Clock::now() < until) {
            engine_->session.step(Clock::now());
            if (!game->stopped) game->step({});
            if (!game->stopped) Clock::sleep(0.01);
        }
    }
    engine_->session.leave();
    if (begun_) keep_quality(*engine_);
    if (begun_) engine_->world.stop();
    engine_->finish_open_dungeon();  // shutdown scripts must still see sealed saves
    if (begun_ && program_->options.time) {
        log_line("%s", engine_->hd_view.report().c_str());
        for (const std::string& line : split_->reports()) log_line("%s", line.c_str());
    }
    if (begun_ && program_->options.count) log_line("%s", engine_->scripts.counts().c_str());
    begun_ = false;
    exit_code_ = engine_->world.exit_code();
    program_->sound.close();  // before the mixer and the bytes of the sounds go
    track_.stop();
    engine_->picture.stop();
    std::string error;
    program_->files.set_added({}, {}, error);
    ModelFiles::stop();
    Sculpture::stop();
    split_.reset();
    own_packs_.clear();
    own_game_.clear();
#if defined(__3DS__)
    ctr::hide_panel();
#endif
    engine_.reset();
    drawing_.stop();
}

// Nothing else in the helper can touch a program in the window. Wait for the driver to release its own context before SDL closes.
bool Play::finish_helper() {
#if defined(_WIN64) && !defined(BEYOND_XBOX)
    constexpr double kLimit = 10;
    const double begun = Clock::now();
    while (warm_ && !warm_->has_left()) {
        if (Clock::now() - begun >= kLimit) return false;
        SDL_Delay(10);
    }
#endif
    warm_.reset();
    return true;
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
    drawn_rooms_ = drawn_around_ = title_quality_ = -1;
    shared_title_ = false;
    rooms_since_ = -1;
    if (engine_) {
        engine_->hd_view.shaders().leave_forest(false);
        engine_->vista.helper(1);
        engine_->hd_view.driver_busy(false);
    }
    programs_.reset();
    warm_.reset();
    changes_light_ = false;
    aside_ = 0;
    if (drawing_.graphics.largest_texture() == 0) return true;
    if (program_->window.hdr.may_come) drawing_.graphics.expect_bright();
    const bool is_there = drawing_.renew(Window::find_function, error);
    if (is_there) room_drawings_.stop();
    if (is_there && engine_) {
        engine_->surfaces.clear();  // script surfaces went with the context
        engine_->outfits.clear(drawing_);  // the visit still has the sheets, even if a page was not saved yet
    }
    if (is_there) suspend();
    resume();
    return is_there;
}

void Play::leave() {
    if (begun_) {
        keep_quality(*engine_, true);
        engine_->hd_view.shaders().pause();
    }
    if (!drawing_.graphics.keeps_copies()) return;
    resume();
    drawing_.graphics.save_pictures(SIZE_MAX);
    suspend();
    resume();
}

AboutProgram& Play::about() { return engine_->about; }

int Play::visible_room() const {
    const Level& level = engine_->hd_view.rooms().level();
    return level.floor() > 0 && level.next() < 0 && engine_->hd_view.shows_rooms() ? level.here() : -1;
}

std::string Play::looks() const { return engine_->hd_view.looks(); }

void Play::log_report(const char* when) const {
    log_line("%s:", when);
    for (const std::string& line : report_of(*engine_).lines()) log_line("  %s", line.c_str());
    log_line("  %s", memory().c_str());
}

std::string Play::memory() const {
    const int taken = memory_in_use(), pictures = static_cast<int>(drawing_.graphics.memory() >> 20), corners = static_cast<int>(drawing_.graphics.corners_memory() >> 20);
    const std::string all = taken > 0 ? std::to_string(taken) + " of " + std::to_string(memory_of_device()) + " MB of memory taken, " : std::string();
    return all + std::to_string(pictures) + " MB of pictures, " + std::to_string(corners) + " MB of corners";
}

bool Play::ended() const { return !engine_ || engine_->world.ended(); }

void Play::take(HeadStart& head) {
    const std::string said = head.give(drawing_.graphics, engine_->hd_view.shaders(), engine_->hd_view.choice);
    has_head_start_ = !said.empty();
    if (has_head_start_) log_line("%s", said.c_str());
}

bool Play::prepare() {
    constexpr double kPart = 0.025;  // seconds of each picture's time. So little moves on the first page that 30 in one are enough
    const double begin = Clock::now();
    drawing_.graphics.resume();
    const bool shaders = work_on_shaders();
    drawing_.graphics.suspend();
    const double now = Clock::now(), left = kPart - (now - begin);
    const bool goes_on = left <= 0 || engine_->json_files.work(left) || shaders;
    program_->spent.add(TimeSpent::kDrawing, "files", Clock::now() - now);
    return goes_on;
}

// Both pictures at the change of floors are black (Staging::go_down). Hold the second one until
// the driver has also seen the ways in which the rooms use the programs that the title already has.
bool Play::at_stairs() const {
    const HdView& view = engine_->hd_view;
    const ShaderSet& shaders = engine_->hd_view.shaders();
    if (!whole_ || !shaders.is_asked()) return false;
    const int key = static_cast<int>(shaders.requested()) + kQualities * shaders.wants_bright();
    const bool needs_rooms = drawn_rooms_ != key;
    const bool needs_around = shaders.is_seeing_around() && drawn_around_ != key;
    if (!needs_rooms && !needs_around) return false;
    // After taking a friend's game, exchange the first buttons before a long shader link can keep us from answering.
    if (!online_ && !own_game_.empty()) return false;
    if (view.rooms().level().floor() <= 0) return false;
    // A saved adventure and a guest can begin on a floor without passing through the forest or taking a stair.
    // Let the flight finish. Then hold the dark before the very first picture, while the view is still off.
    return view.on() ? view.is_black() && !shaders.for_title() : engine_->passage.is_drawn() && view.wants_rooms();
}

// Without another context, let the opening light cover the five indoor programs too. Wait until the window knows which
// quality it will keep. Even sending a single link, without asking for the result, can take five seconds on NVIDIA.
void Play::rooms_before_title() {
    Vista& vista = engine_->vista;
    const ShaderSet& shaders = engine_->hd_view.shaders();
    if (!vista.waits() || !shaders.for_title() || !shaders.is_asked() || program_->options.counted()) return;
#if defined(BEYOND_XBOX)
    // Mesa on D3D12 can have separate room programs even at the lowest quality.
    const bool warm_rooms = true;
#else
    const bool warm_rooms = is_full(shaders.requested());
#endif
    if (shared_title_ || !warm_rooms || drawn_rooms_ == static_cast<int>(shaders.requested()) + kQualities * shaders.wants_bright()) {
        vista.helper(1);
        return;
    }
    vista.helper(WarmDriver::drawing_share(rooms_since_));  // the title may measure now
    if (!vista.measured() || vista.expired()) return;
    constexpr double kPortion = 0.025;
    const double begun = Clock::now();
    if (rooms_since_ < 0) rooms_since_ = begun;
    for (const int shader : shaders.for_rooms()) {
        while (!drawing_.graphics.is_prepared(shader)) {
            if (!drawing_.graphics.prepare_shader(shader) || Clock::now() - begun >= kPortion) return;
        }
    }
    draw_for_rooms(true);
}

void Play::draw_for_rooms(bool before_title) {
    const ShaderSet& shaders = engine_->hd_view.shaders();
    const int key = static_cast<int>(shaders.requested()) + kQualities * shaders.wants_bright();
    constexpr double kPortion = 0.025;
    const double began = Clock::now();
    const auto asked = shaders.all_asked_for(before_title);
    const bool wants_rooms = drawn_rooms_ != key;
    const bool wants_around = !before_title && shaders.is_seeing_around() && drawn_around_ != key;
    if (wants_rooms) {
        const bool more = room_drawings_.work(shaders.requested(), FirstUses::kRooms, asked, kPortion, shaders.wants_bright());
        program_->spent.add(TimeSpent::kDrawing, "first drawings", Clock::now() - began);
        if (!before_title) {
            const double part = wants_around ? 0.5 * room_drawings_.share() : room_drawings_.share();
            engine_->about.room_loaded = std::max(engine_->about.room_loaded, part);
            engine_->about.room_done = static_cast<int>(room_drawings_.done_count());
            engine_->about.room_total = static_cast<int>(room_drawings_.count());
        }
        if (more) return;
        drawn_rooms_ = key;
    }
    if (wants_around) {
        const bool more = room_drawings_.work(shaders.requested(), FirstUses::kAround, asked, kPortion, shaders.wants_bright());
        program_->spent.add(TimeSpent::kDrawing, "first drawings", Clock::now() - began);
        const double part = engine_->about.room_loaded >= 0.49 ? 0.5 + 0.5 * room_drawings_.share() : room_drawings_.share();
        engine_->about.room_loaded = std::max(engine_->about.room_loaded, part);
        engine_->about.room_done = static_cast<int>(room_drawings_.done_count());
        engine_->about.room_total = static_cast<int>(room_drawings_.count());
        if (more) return;
        drawn_around_ = key;
    }
    const FirstUses::Done& done = room_drawings_.done();
    if (before_title) {
        log_line("First drawings before the title: %d in %.3f seconds, the longest %.3f. With links %.3f seconds",
                 done.count, done.seconds, done.longest, Clock::now() - rooms_since_);
        if (keeping_ == Graphics::Keeping::kHere) keep_shaders();
        engine_->vista.helper(1);
        rooms_since_ = -1;
    } else {
        engine_->about.room_loaded = 1;
        log_line("First drawings on the stairs: %d in %.3f seconds, the longest %.3f. On the stairs altogether %.3f seconds",
                 done.count, done.seconds, done.longest, Clock::now() - stairs_since_);
    }
    room_drawings_.stop();
}

bool Play::holds() const {
    constexpr double kSettles = 0.4;  // seconds. On the way to one quality through the options others come by
    if (!begun_ || program_->options.counted() || engine_->vista.waits()) return false;
    const ShaderSet& shaders = engine_->hd_view.shaders();
    return at_stairs() || (shaders.are_missing() && shaders.asked_for() > kSettles);
}

namespace {
// The launcher leaves the cache folder out of backups. Other starts keep their usual file beside the saves.
std::string shader_file(const Play::Program& program) {
    return (by_launcher() && !program.options.keep.empty() ? program.options.keep : program.files.save_folder()) + "/shaders.bin";
}
}  // namespace

// Those that the last start has translated (Graphics::keep_programs). The file is gone as soon as it is read, and comes back when all that the
// title needs are in use: a driver that falls over its own programs does so only once. BEYOND_KEEP_SHADERS=0 switches all that off, 1 does it
// with every driver that gives programs out.
void Play::recall_shaders() {
    const std::string wish = environment("BEYOND_KEEP_SHADERS"), path = shader_file(*program_);
    if (wish == "0" || program_->files.save_folder().empty()) return;
    std::vector<uint8_t> file;
    if (read_file(path, file)) remove_file(path);
    if (program_->options.crashed) file.clear();  // they may have been the reason
    // Individual entries are keyed by the hash of their GLSL sources, so unchanged programs survive game updates.
    keeping_ = drawing_.graphics.keep_programs(std::move(file), "2", wish == "1");
}

// A part of them. False if nothing is missing.
bool Play::work_on_shaders() {
#if defined(BEYOND_SDL_FLAT)
    return false;
#endif
    ShaderSet& shaders = engine_->hd_view.shaders();
    const double begin = Clock::now();
    if (!programs_ && shaders.for_title() && shaders.is_asked() && !program_->options.counted() && !has_head_start_ &&
        title_quality_ != static_cast<int>(shaders.requested()) && shaders.are_missing()) {
        if (engine_->about.opened == 0) return true;  // the app has not yet shown the first non-black picture
        begin_programs(true);
    }
    if (programs_ && programs_->thread) {
        if (programs_->title) return shaders.work(static_cast<double>(programs_->made.load()) / static_cast<double>(programs_->texts.size()));
        if (!shaders.for_title() && programs_->has_any(shaders.for_rooms())) return true;
    }
    const bool were_missing = shaders.are_missing(), goes_on = shaders.work();
    if (const double seconds = Clock::now() - begin; seconds > TimeSpent::kShort) {
        program_->spent.add(TimeSpent::kDrawing, "shader " + std::string(shaders.longest_part().shader), seconds);
    }
    if (were_missing && !goes_on && shaders.is_asked()) keep_shaders();
    return goes_on;
}

// All are there that somebody has asked for.
void Play::keep_shaders() {
    const double waited = engine_->hd_view.shaders().waited(), before = std::exchange(waited_, waited);
    const Graphics::Prepared count = drawing_.graphics.count_prepared();
    if (keeping_ == Graphics::Keeping::kHere && !drawing_.graphics.keeps_programs()) keeping_ = Graphics::Keeping::kBySystem;
    const char* const who = keeping_ == Graphics::Keeping::kHere ? "" : keeping_ == Graphics::Keeping::kBySystem ? " (the system keeps them itself)" : " (nobody keeps any here)";
    const char* const from = has_head_start_ ? "made while the original came" :
                             keeping_ == Graphics::Keeping::kBySystem ? "made beside the picture" : "kept from the last start";
    log_line("Shaders: %d of %d were %s%s, %.1f seconds of waiting", count.kept, count.all, from, who, waited - before);
    const std::vector<uint8_t>* const programs = keeping_ == Graphics::Keeping::kHere ? drawing_.graphics.programs_to_keep() : nullptr;
    std::string error;
    if (programs && !write_quickly(shader_file(*program_), {programs->data(), programs->size()}, error)) log_line("the shaders cannot be kept: %s", error.c_str());
}

void Play::step(int64_t number) {
    const double begin = Clock::now();
    Engine& engine = *engine_;
    waits_ = false;
    drawing_.graphics.resume();  // scripts may draw at any time
    drawing_.graphics.forget_rest();
    if (!program_->options.workshop.empty()) workshop_.step(engine, program_->input.keyboard, begin, number);
    engine.passage.step();
    // A mistake in its scripts has ended the benchmark. Nobody may go on playing there, because nothing is written.
    if (engine.about.journey.is_on && !engine.passage.is_on() && !ended()) {
        log_line("beyond: the benchmark cannot go on, so the program ends");
        engine.world.end(3);
    }
    engine.open_stepped = false;
    whole_ = !engine.passage.takes_steps() || engine.world.step();
    // A title or a passage can have no hero to report a pose. Keep matching and handoff moving.
    if (const auto& game = engine.open_dungeon; game && !game->stopped && !engine.open_stepped && !engine.options.together_test) game->step({});
    if (program_->timings.on()) {
        program_->timings.add(Timings::kScripts, engine.world.script_time.take());
        program_->timings.add(Timings::kCollisions, engine.world.collision_time.take());
    }
    change_variables(number);
    if (online_) after_input();
    if (engine.bookmarks.action != Bookmarks::Action::kNone) bookmark();
    tidy_memory();
    const double passed = 1 / program_->clock.speed();
    if (track_.is_on()) track_.add(mixer_, passed);
    else if (!program_->sound.update()) mixer_.advance(passed);
    note_works(TimeSpent::kSteps);
    busy_ += Clock::now() - begin;
}

// The shaders for it may take a while. Until they are there the view draws as before.
void Play::set_canvas(uint32_t framebuffer, bool is_bright) {
    canvas_ = framebuffer;
    engine_->hd_view.shaders().want_bright(is_bright);
}

bool Play::draw(const ShownPart& part) {
    if (!whole_) return false;
    const double begin = Clock::now();
    const Random random = engine_->random;
    Workshop& workshop = engine_->hd_view.workshop();
    engine_->world.bodies.look(engine_->input.plays_apart());  // the other device draws something else, or nothing at all
    drawing_.graphics.resume();
    drawing_.graphics.forget_rest();
    engine_->outfits.prepare(*engine_, online_ ? engine_->session.packets() : nullptr);
    if (seen_) drawing_.graphics.begin_picture(*seen_);
    drawing_.graphics.set_window_framebuffer(canvas_);
    drawn_on_ = canvas_;
    // Only our own views draw light that is brighter than white. The flat picture has none.
    HdView& view = engine_->hd_view;
    engine_->picture.set_bright(view.shaders().are_bright() && (view.on() || engine_->vista.is_open()));
    const Window& window = program_->window;
    drawing_.graphics.set_window_place(window.game().x - workshop_.offset(window.width()), window.whole_height() - window.game().y - window.height());
    engine_->picture.set_window(window.width(), window.height());
    engine_->picture.set_whole({window.whole_width(), window.whole_height(), window.game().x, window.game().y});
    const bool holds = this->holds(), waits = engine_->vista.waits();
    part_ = holds ? ShownPart{false, 1, false, part.waits} : part;
    engine_->hd_view.show_part(part_);
    engine_->vista.show_part(view.on() || split_->is_on() ? ShownPart{} : part_);
    const bool is_still = program_->window.touch_screen().still;
    engine_->hd_view.keep_still(is_still);
    engine_->vista.keep_still(is_still);
    workshop.start(busy_);
    const bool entering = holds && !view.on() && at_stairs();
    if (entering) {
        view.shaders().ask_for(view.shaders().requested());
        drawing_.graphics.clear(0xff000000);
    } else {
        engine_->passage.before();
        if (engine_->passage.is_drawn()) draw_rooms();
        engine_->passage.over(window.width(), window.height());
    }
    const bool stairs = entering || (holds && at_stairs());
    if (stairs) {
        if (stairs_since_ < 0) {
            stairs_since_ = begin;
            engine_->about.room_loaded = 0;
            engine_->about.room_done = engine_->about.room_total = 0;
        }
        draw_sign(begin - stairs_since_ > 1 ? "NovaLoading_LongStairs" : "NovaLoading_Stairs");
    } else {
        stairs_since_ = -1;
        engine_->about.room_loaded = -1;
        engine_->about.room_done = engine_->about.room_total = 0;
        if (holds || window.hdr.needs_context) draw_sign(holds ? "NovaLoading_Over" : "NovaHDR_Over");
    }
    engine_->overlay.draw(window.width(), window.height());
    engine_->outfits.finish();
    if (workshop_.active()) {
        drawing_.graphics.set_window_place(window.game().x, window.whole_height() - window.game().y - window.height());
        workshop_.draw(*engine_, window.width(), window.height());
    }
    tell_quality(*engine_);
    if (waits || engine_->hd_view.is_black()) {
        const double now = Clock::now();
        keep_quality(*engine_);
        program_->spent.add(TimeSpent::kDrawing, "settings", Clock::now() - now);
    }
    if (program_->timings.on()) program_->timings.add(Timings::kDrawingScripts, engine_->world.script_time.take());
    if (programs_ && programs_->thread && programs_->state != BackgroundPrograms::kWorking) {
        programs_->take(drawing_.graphics);
        if (programs_->title) {
            shared_title_ = programs_->state == BackgroundPrograms::kReady;
            if (programs_->translated.count > 0) view.shaders().know(programs_->translated);
            if (programs_->state == BackgroundPrograms::kFailed) log_line("Title shaders: the second context failed, the window prepares them");
            programs_.reset();
        }
    }
    if (warm_) {
        Vista& vista = engine_->vista;
        ShaderSet& shaders = view.shaders();
        const bool another = vista.waits() && !vista.expired() && shaders.for_title() && shaders.is_asked() && !warm_->matches(shaders);
        warm_->follow(drawing_.graphics, shaders, vista.measured(), vista.expired());
        if (another && warm_->has_left()) {
            // Automatic may try more than one quality. Only the last set should be drawn.
            warm_.reset();
            begin_programs(true);
        }
        vista.helper(!warm_ ? 1 : another ? 0 : warm_->share());
        view.driver_busy(warm_ && !warm_->has_left());
        if (warm_ && warm_->failed() && warm_->has_left()) warm_.reset();
    }
    if (!warm_) rooms_before_title();
    if (stairs) {
        if (!work_on_shaders()) draw_for_rooms();
    } else if (holds || engine_->vista.waits()) work_on_shaders();
    else if (!warm_ && !programs_ && !waits && view.shaders().for_title() && !view.shaders().are_missing()) begin_programs(false);
    else if (waits && keeping_ != Graphics::Keeping::kHere) drawing_.graphics.forget_programs();  // The quality is found, and nobody wants another one now.
    // One of them from time to time, if there is a new one: a context can also be lost in front of the player.
    constexpr int kEvery = 30;
    if (++pictures_ % kEvery == 0 && !aside_) drawing_.graphics.save_pictures(1);
    drawing_.graphics.end_rest();
#if defined(__3DS__)
    if (split_->is_on() || stairs || waits) ctr::hide_panel();
    else ctr::update_panel(*engine_);
#endif
    if (split_->is_on()) split_->get_ready();
    drawing_.graphics.suspend();
    if (drawing_.graphics.has_missed() && program_->options.saves_pictures() && !ended()) {
        log_line("beyond: a picture needs an earlier one that was left out. It takes --every-picture");
        engine_->world.end(kNeedsEveryPicture);
    }
    engine_->world.bodies.look(false);
    // The game must not notice. In the benchmark it has to be the same on every device, however many pictures that shows.
    if (waits_ || !engine_->passage.takes_steps() || engine_->about.journey.is_on) engine_->random = random;
    program_->spent.add(TimeSpent::kDrawing, "rooms", workshop.last_portion());
    program_->spent.add(TimeSpent::kDrawing, "measuring", engine_->hd_view.take_measuring());
    note_works(TimeSpent::kDrawing);
    workshop.pass(std::exchange(busy_, 0) + Clock::now() - begin);
    return true;
}

void Play::draw_last() {
    drawing_.graphics.resume();
    drawing_.graphics.draw_last();
    drawing_.graphics.suspend();
}

bool Play::draw_again(double much) {
    const Window& window = program_->window;
    const Picture& picture = engine_->picture;
    if (!drawing_.graphics.has_rest() || window.width() != picture.window_width() || window.height() != picture.window_height() || canvas_ != drawn_on_) return false;
    bool drawn = false;
    drawing_.graphics.resume();
    if (split_->is_on()) {
        drawn = split_->draw_again(much);
    } else {
        engine_->picture.begin_again();
        drawn = engine_->vista.can_glide() ? engine_->vista.draw_again(much) : engine_->hd_view.draw_again(much);
    }
    drawing_.graphics.suspend();
    return drawn;
}

void Play::work_ahead(double seconds) {
    if (shows_title()) return;
    drawing_.graphics.resume();
    split_->is_on() ? split_->work_ahead(seconds) : engine_->hd_view.work_ahead(seconds);
    drawing_.graphics.suspend();
}

bool Play::has_rooms() const { return begun_ && engine_->hd_view.on(); }
bool Play::shows_title() const { return begun_ && !has_rooms() && engine_->vista.moving(); }
bool Play::fills_window() const { return begun_ && engine_->hd_view.fills_window(); }
bool Play::glides() const { return begun_ && (split_->is_on() ? split_->glides() : engine_->hd_view.can_glide() || engine_->vista.can_glide()); }
bool Play::draw_less() { return begun_ && engine_->hd_view.draw_less(); }

double Play::picture_takes() const {
    if (shows_title()) return engine_->vista.picture_takes();
    const HdView& view = engine_->hd_view;
    return split_->choice().takes(view.quality(), view.scale());
}

size_t Play::between_memory() const {
    if (shows_title()) return engine_->vista.between_memory() + drawing_.graphics.rest_memory();
    return (split_->is_on() ? split_->between_memory() : engine_->hd_view.between_memory()) + drawing_.graphics.rest_memory();
}

// The picture of the room. For the benchmark, which lies over it in black, that of the flat view is drawn again and again to see how long one takes: reading a
// pixel waits until the graphics chip is through with everything that was drawn before.
void Play::draw_rooms() {
    constexpr double kAtOnce = 0.05;  // seconds
    Picture& picture = engine_->picture;
    Journey& journey = engine_->about.journey;
    const int64_t time = program_->clock.microseconds();
    if (split_->is_on()) return split_->draw(time, part_);
    split_->rest();
    if (!std::exchange(journey.times_flat, false)) return picture.draw(time);
    const auto wait = [&] {
        uint8_t pixel[4];
        drawing_.graphics.read(picture.application_surface(), {0, 0, 1, 1}, pixel);
    };
    for (double spent = 0; !journey.time.is_known() && spent < kAtOnce;) {
        wait();
        const double begun = Clock::now();
        picture.draw(time);
        wait();
        const double seconds = Clock::now() - begun;
        journey.time.add(seconds);
        spent += seconds;
    }
}

bool Play::lingers() const { return whole_ && engine_->hd_view.linger().goes_on(); }
void Play::stop_lingering() { engine_->hd_view.linger().stop(); }

// Where nothing plays the voices' time is that of the steps, so there it stands still.
void Play::linger(int steps, double seconds, bool sample) {
    waits_ = true;
    auto& moment = engine_->hd_view.linger();
    const int sixtieths = moment.advance(steps, seconds, sample);
    moment.pass(sixtieths);
    if (track_.is_on()) track_.add(mixer_, sixtieths / program_->clock.speed());
    else program_->sound.update();
}

// Over the picture of a game that stands still
void Play::draw_sign(const char* name) {
    const int script = engine_->scripts.find_function(name);
    if (script >= 0) engine_->passage.cover(Value::reference(Thing::kScript, script), program_->window.width(), program_->window.height());
}

bool Play::asks_before_end() {
    const int script = engine_->scripts.find_function("NovaClose_Ask");
    if (script < 0 || !engine_->passage.ask(Value::reference(Thing::kScript, script))) return false;
    stop_lingering();
    return true;
}

void Play::settle() {
    if (engine_) engine_->quiet_files.send();
}

// For the log, if this picture comes late
void Play::note_works(TimeSpent::Part part) {
    TimeSpent& spent = program_->spent;
    World& world = engine_->world;
    if (const World::LongEvent longest = world.take_longest_event(); longest.seconds > TimeSpent::kShort) spent.add(part, world.describe(longest.event), longest.seconds);
    spent.add(part, "driver", drawing_.graphics.driver_time.take());
    if (const double late = drawing_.graphics.late_time.take(); late > TimeSpent::kShort) spent.add(part, "late shader " + std::string(late_shaders().back()), late);
}

// The game must not notice that it draws a second time.
void Play::tell_texts(int64_t step) {
    drawing_.seen_lines = nullptr;
    for (const Drawing::SeenLine& line : std::exchange(seen_lines_, {})) {
        log_line("[text] %lld %d %d %d %.1f %.1f %.1f %.1f %s", static_cast<long long>(step), line.target, drawing_.graphics.width(line.target),
                 drawing_.graphics.height(line.target), static_cast<double>(line.box.left), static_cast<double>(line.box.top),
                 static_cast<double>(line.box.right), static_cast<double>(line.box.bottom), line.text.c_str());
    }
}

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
    const double begin = Clock::now();
    if (memory.unsettled() > unsettled_ + kData) memory.settle();
    else if (memory.made_since_collection() > (other_room ? kSome : kMany)) memory.collect();
    unsettled_ = memory.unsettled();
    program_->spent.add(TimeSpent::kSteps, "memory", Clock::now() - begin);
}

}  // namespace beyond
