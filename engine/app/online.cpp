// The game can wait for the other player's buttons. The window and the network go on.
#include "app/play.h"

#include <cstdlib>
#include <string_view>

#include "app/split.h"
#include "app/version.h"
#include "core/log.h"
#include "core/zip.h"
#include "library/engine.h"
#include "library/whole_state.h"
#include "net/epic.h"
#include "net/home.h"
#include "net/invitation.h"
#include "net/nearby.h"
#include "net/open_game.h"

namespace beyond {

void Play::start_online(uint32_t rules) {
    Engine& engine = *engine_;
    const Options& options = engine.options;
    // A rule in C++ can change without changing any of the scripts.
    const std::string_view release = version();
    rules = crc32({reinterpret_cast<const uint8_t*>(release.data()), release.size()}, rules);
    engine.bookmarks.rules = rules;
    if (options.together_test) return;
    if (options.through.empty()) {
        auto internet = epic_compiled() ? epic_meeting(options.online, rules) : nullptr;
        engine.session.use(invitation(home_meeting(home::kPort, rules), std::move(internet)));
    }
    if (options.through == "epic" && epic_compiled()) engine.session.use(epic_meeting(options.online, rules));
    if (options.through == "loop") engine.session.use(loop_meeting(rules));
    if (options.through.compare(0, 5, "home:") == 0) {
        const auto port = static_cast<uint16_t>(std::atoi(options.through.c_str() + 5));
        engine.session.use(invitation(home_meeting(port, rules), nullptr));
    }
    if (options.together.compare(0, 5, "join:") == 0) engine.files.set_guest(true);
}

// No handles of the machine that made a copy belong to this one. Let the scripts make their surfaces again as after a lost graphics context.
bool Play::take_game(const std::vector<uint8_t>& game, bool away, std::string& error) {
    Engine& engine = *engine_;
    split_->rest();
    engine.outfits.clear(drawing_);
    engine.sight = {};
    engine.hd_view.leave_game();
    if (engine.vista.is_open()) engine.vista.close();
    for (int surface : engine.surfaces) drawing_.graphics.remove_texture(surface);
    engine.surfaces.clear();
    engine.mixer.stop_all();
    if (!WholeState::unpack(engine, game, error, own_packs_)) return false;
    const int script = engine.scripts.find_function("NovaPartyWire_Restore");
    if (script < 0) return true;
    auto* globals = &engine.scripts.globals();
    const auto random = engine.random;
    engine.scripts.call(Value::reference(Thing::kScript, script), globals, globals, {Value(away)});
    engine.random = random;
    if (!engine.scripts.failed()) return true;
    error = engine.scripts.error().message;
    engine.scripts.clear_error();
    return false;
}

// A pulse of a controller ends with a step of the game, and while the friend is not heard none comes
static void stop_shaking(Controllers& controllers) {
    for (int slot = 0; slot < Controllers::kSlots; slot++) controllers.rumble(slot, 0, 0);
}

bool Play::behind() const {
    const auto* packets = engine_->session.packets();
    return packets && packets->behind();
}

bool Play::catching_up() const {
    const auto* packets = engine_->session.packets();
    return packets && packets->catching_up();
}

bool Play::meeting() const {
    const auto& game = engine_->open_dungeon;
    return engine_->session.active() || (game && !game->stopped && !engine_->options.together_test);
}

void Play::flush_online() {
    if (meeting()) engine_->session.flush(Clock::now());
}

// The first room after a new version can need all its shaders, and that takes longer than a line may be silent.
void Play::keep_line() {
    if (meeting()) {
        engine_->session.step(Clock::now());
        engine_->outfits.connect(engine_->session.packets());
    }
}

bool Play::before_input(int64_t number) {
    Engine& engine = *engine_;
    Session& session = engine.session;
    const auto& options = engine.options;
    // Only the service pump is shared. No private snapshots, outfits or device names here.
    if (engine.open_dungeon) {
        session.step(Clock::now(), true);
        return true;
    }
    const auto& wish = options.together;
    if (!wish.empty() && !invited_ && number >= 240) {
        invited_ = true;
        Meeting::Code code{};
        if (wish == "invite") session.invite("Host", engine.world.party.most_apart);
        else if (Session::read_code(wish, code)) session.join(code, "Guest", engine.world.party.most_apart);
    }
    session.step(Clock::now(), true);
    if (wish == "invite") for (int i = 1; i < engine.world.party.most_apart; ++i) {
        if (std::string_view(session.state(i)) == "knocking") session.answer(i, true);
    }

    auto* packets = session.packets();
    engine.outfits.connect(packets);
    if (packets && packets->differs() && !last_sum_.empty()) {
        log_line("Together: %s", last_sum_.c_str());
        last_sum_.clear();
    }
    // A game that has come while a page waited for shaders is taken, although nothing has come since.
    if (packets && packets->silent() && !packets->has_game()) {
        if (!silent_) {
            log_line("Together: silent");
            stop_shaking(engine.input.controllers);
            tell_silence_ = online_ && !options.hidden;
        }
        silent_ = true;
        return false;
    }
    if (silent_ && packets) log_line("Together: back");
    silent_ = tell_silence_ = false;
    if (!packets) {
        // --fast has no clock to give the other program time to start.
        const std::string_view state = session.state();
        if (options.fast && !options.together_test && !session.played() && (wish != "invite" || number >= 360) &&
            (state == "asking" || state == "open" || state == "joining" || state == "looking" || (state == "knocking" && !session.host()))) return false;
        engine.shared_time = {};
        stands_ = false;
        if (online_) {
            if (own_game_.empty()) log_line("Together: playing on");
            for (int i = 0; i < 4; i++) engine.input.play_here(i);
            split_->show_only(-1);
            online_ = false;
        }
        if (!own_game_.empty()) {
            drawing_.graphics.resume();
            drawing_.graphics.forget_rest();
            std::string error;
            const bool restored = take_game(own_game_, false, error);
            drawing_.graphics.suspend();
            own_game_.clear();
            own_packs_.clear();
            if (!restored) {
                log_line("Together: cannot go back, %s", error.c_str());
                engine.world.end(3);
                return false;
            }
            log_line("Together: back home");
            room_ = engine.world.room.number;
            unsettled_ = engine.memory.unsettled();
        }
        if (wish.empty()) engine.files.set_guest(false);
        return true;
    }
    if (!session.host()) engine.files.set_guest(true);
    // How long a film takes hangs on the pictures that this device still lacks, so the friend waits until it is over. The game goes on meanwhile.
    if (packets->wants_game() && engine.passage.is_on() && !online_) return true;
    if (packets->wants_game() && !engine.passage.is_on()) {
        if (!engine.shared_time.on()) engine.shared_time.begin(engine.clock.microseconds());
        drawing_.graphics.resume();
        drawing_.graphics.forget_rest();
        // Local pictures and file names stay on this device, also when the invitation came from the command line.
        const int script = engine.scripts.find_function("NovaCustom_Invite");
        if (script >= 0) {
            auto* globals = &engine.scripts.globals();
            const auto random = engine.random;
            engine.scripts.call(Value::reference(Thing::kScript, script), globals, globals, {});
            engine.random = random;
            if (engine.scripts.failed()) {
                engine.scripts.clear_error();
                drawing_.graphics.suspend();
                log_line("Together: cannot prepare the game for sharing");
                session.lost();
                return false;
            }
        }
        std::string error;
        auto game = WholeState::pack(engine, error);
        drawing_.graphics.suspend();
        if (game.empty()) {
            log_line("Together: cannot pack the game, %s", error.c_str());
            session.lost();
            return false;
        }
        log_line("Together: sending %zu bytes at step %lld", game.size(), static_cast<long long>(engine.world.steps_taken));
        packets->give_game(std::move(game));
        session.flush(Clock::now());
    }
    if (packets->has_game()) {
        std::string error;
        drawing_.graphics.resume();
        drawing_.graphics.forget_rest();
        if (own_game_.empty()) own_game_ = WholeState::pack(engine, error, &own_packs_);
        const bool good = !own_game_.empty() && take_game(packets->take_game(), true, error);
        if (good) split_->show_only(session.place());
        drawing_.graphics.suspend();
        if (!good) {
            log_line("Together: cannot take the game, %s", error.c_str());
            session.lost();
            return false;
        }
        room_ = engine.world.room.number;
        unsettled_ = engine.memory.unsettled();
        log_line("Together: received step %lld as place %d", static_cast<long long>(engine.world.steps_taken), session.place());
        session.flush(Clock::now());
    }
    const double now = Clock::now();
    if (!packets->ready()) {
        // His program is there, but it stands still, because it makes shaders. For whoever waits that is the same as a silent line, and it has an end, too.
        constexpr double kShows = 0.5, kEnds = 120;
        if (!online_ || now - shared_at_ < kShows) return false;
        if (!stands_) {
            log_line("Together: standing still");
            stop_shaking(engine.input.controllers);
            tell_silence_ = !options.hidden;
        }
        stands_ = true;
        if (now - shared_at_ >= kEnds) session.lost();
        return false;
    }
    if (stands_) log_line("Together: going on after %.1f seconds", now - shared_at_);
    stands_ = false;
    shared_at_ = now;
    if (!online_) split_->show_only(session.place());
    online_ = true;
    engine.shared_time.steps++;
    for (int hero = 0; hero < 4; hero++) {
        if (!packets->plays(hero)) {
            engine.input.play_here(hero);
            continue;
        }
        auto held = packets->held(hero);
        if (packets->away(hero)) held = {Input::kAway};
        engine.input.play(hero, {held.down, held.x, held.y, held.right_x, held.right_y});
    }
    return true;
}

void Play::tell_silence(uint32_t canvas) {
    tell_silence_ = false;
    const int script = engine_->scripts.find_function("NovaTogether_Wait");
    if (script < 0) return;
    auto& graphics = drawing_.graphics;
    graphics.resume();
    graphics.forget_rest();
    graphics.set_window_framebuffer(canvas);
    const auto random = engine_->random;
    engine_->passage.cover(Value::reference(Thing::kScript, script), program_->window.width(), program_->window.height());
    engine_->random = random;
    graphics.suspend();
}

void Play::after_input() {
    Engine& engine = *engine_;
    auto* packets = engine.session.packets();
    if (!packets || !packets->ready()) return;
    const auto here = engine.input.held_here();
    packets->finish({here.down, here.x, here.y, here.right_x, here.right_y});
    // A whole floor can be one room of the engine. Either hero can open a door inside it.
    const int floor = engine.hd_view.rooms().level().floor();
    if (room_ != engine.world.room.number || (packets->frame() > 1 && floor_ != floor)) packets->new_room();
    floor_ = floor;
    const auto& party = engine.world.party;
    for (int hero = 0; hero < 4; hero++) {
        const int room = party.on() && packets->plays(hero) ? party.room_for(hero) : -1;
        if (rooms_[hero] >= 0 && room != rooms_[hero]) packets->new_room();
        rooms_[hero] = room;
    }
    if (packets->frame() % 60 == 0) {
        const bool tell = engine.options.steps >= 0 || !engine.options.together.empty();
        const uint32_t sum = WholeState::sum(engine, tell ? &last_sum_ : nullptr);
        packets->compare(sum);
        if (tell) {
            const auto frame = static_cast<unsigned>(packets->frame());
            log_line("Together: step %u sum %08x heroes %d delay %d", frame, static_cast<unsigned>(sum), engine.world.party.size(), packets->delay());
            log_line("[order] %u %08x", frame, static_cast<unsigned>(WholeState::order(engine)));  // friends.py compares it with everything else that both logs say
        }
    }
}

}  // namespace beyond
