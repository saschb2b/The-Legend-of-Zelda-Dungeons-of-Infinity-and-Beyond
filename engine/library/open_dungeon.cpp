// NovaOpenDungeon.gml sends only poses and actions. The isolated fixture has its own transport.
#include "core/log.h"
#include "library/engine.h"
#include "library/library.h"
#include "net/open_trial.h"

namespace beyond {

void Engine::finish_open_dungeon() {
    if (!open_dungeon) return;
    files.seal(open_dungeon->previous_seal);
    open_dungeon.reset();
}

namespace {

int test_socket(const Engine& engine) {
    if (!engine.options.together_test || engine.options.through != "loop" ||
        engine.scripts.find_function("NovaOpen_Fixture") < 0) return -1;
    return dungeon::Trial::socket_from_parent();
}

// A test that lacks its fixture must never fall through to a real service.
bool public_game(const Engine& engine) {
#if defined(BEYOND_XBOX)
    (void)engine;
    return false;
#else
    const auto& options = engine.options;
    return !options.together_test && options.together.empty() && options.through.empty() && options.of_test.empty() &&
           !options.counted() && !options.hidden && !options.scripted && !options.benchmark &&
           engine.scripts.find_function("NovaOpen_Fixture") < 0 && engine.session.can_open_dungeon();
#endif
}

Value enter(Call& call) {
    auto& engine = call.engine();
    if ((engine.open_dungeon && !engine.open_dungeon->stopped) || engine.session.active() || engine.shared_time.on() ||
        engine.files.guest() || engine.world.party.size() > 1 || engine.about.journey.is_on) return 0;
    const auto row = static_cast<unsigned>(call.whole(0));
    const bool willing = call.yes(1);
    std::shared_ptr<dungeon::OpenGame> game;
    if (engine.options.together_test) {
        const int fd = test_socket(engine);
        if (fd < 0) return 0;
        auto trial = std::make_shared<dungeon::Trial>();
        if (!trial->enter(fd, row, willing)) return 0;
        game = std::move(trial);
    } else {
        // Only the separate public confirmation calls enter. Private invitations have their own permission.
        if (row != 0 || !public_game(engine)) return 0;
        game = engine.session.open_dungeon(true, willing);
        if (!game) return 0;
    }
    game->previous_seal = engine.open_dungeon ? engine.open_dungeon->previous_seal : engine.files.is_sealed();
    engine.files.seal(true);
    engine.open_dungeon = std::move(game);
    engine.open_stepped = false;
    return 1;
}

uint32_t number(Call& call, int index) { return static_cast<uint32_t>(call.int64(index)); }

Value step(Call& call) {
    if (auto& game = call.engine().open_dungeon; game && !game->stopped) {
        // Counted runs have a simulated game clock. Time the gap between rendered
        // steps at the same point in the two games, including drawing and waits.
        if (call.engine().options.together_test && call.engine().options.time) log_line("[open-clock] %.9f", Clock::now());
        call.engine().open_stepped = true;
        game->step({number(call, 0), number(call, 1), number(call, 2), number(call, 3), number(call, 4)});
    }
    return {};
}

Value ask(Call& call) {
    const auto& game = call.engine().open_dungeon;
    if (!game || game->stopped || game->leaving || !game->player.ready() || number(call, 0) >= static_cast<uint32_t>(dungeon::Act::kCount)) return 0;
    const auto result = game->player.ask({static_cast<dungeon::Act>(number(call, 0)), 0, number(call, 1), number(call, 2), number(call, 3),
                                           number(call, 4), number(call, 5), number(call, 6), {}});
    return result ? 1 : 0;
}

Value also(Call& call) {
    const auto& game = call.engine().open_dungeon;
    return game && !game->stopped && game->player.also({number(call, 0), number(call, 1), number(call, 2)}) ? 1 : 0;
}

Value answer(Call& call) {
    const auto& game = call.engine().open_dungeon;
    return game ? game->player.answer() : 0;
}

Value why(Call& call) {
    const auto& game = call.engine().open_dungeon;
    return game && game->stopped ? Session::why(game->why) : "";
}

Value info(Call& call) {
    const auto& game = call.engine().open_dungeon;
    const int field = call.whole(0);
    if (field == 0) return game || test_socket(call.engine()) >= 0 || public_game(call.engine()) ? 1 : 0;
    if (field == 13) return test_socket(call.engine()) >= 0 ? 1 : 0;
    if (!game) return 0;
    const auto& peer = game->player;
    const auto& view = peer.view();
    switch (field) {
    case 1: return game->stopped ? -1 : !game->leaving && peer.ready() ? 1 : 0;
    case 2: return peer.roster().run;
    case 3: return peer.roster().term;
    case 4: return peer.serving() ? 1 : 0;
    case 5: return static_cast<int>(view.others.size());
    case 6: return view.room;
    case 7: return view.keys;
    case 8: return view.pack;
    case 9: return view.cleared ? 1 : 0;
    case 10: return view.last;
    case 11: return peer.local();
    case 12: return static_cast<int>(peer.roster().members.size());
    case 14: return view.arena;
    default: return 0;
    }
}

Value other(Call& call) {
    const auto& game = call.engine().open_dungeon;
    if (!game) return 0;
    const auto& group = game->player.view().others;
    const auto index = number(call, 0);
    if (index >= group.size()) return 0;
    const auto where = std::next(group.begin(), static_cast<int>(index));
    const auto& pose = where->second;
    switch (call.whole(1)) {
    case 0: return game->player.picture(where->first).x;
    case 1: return game->player.picture(where->first).y;
    case 2: return pose.facing + 1;
    case 3: return pose.frame;
    case 4: return where->first;
    default: return 0;
    }
}

Value route(Call& call) {
    const auto& game = call.engine().open_dungeon;
    if (!game) return 0;
    const auto& view = game->player.view();
    return view.routes.count(number(call, 0)) || view.flames.count(number(call, 0)) ? 1 : 0;
}

Value damage(Call& call) {
    const auto& game = call.engine().open_dungeon;
    if (!game) return 0;
    const auto& wounds = game->player.view().wounds;
    auto found = wounds.find(number(call, 0));
    return found == wounds.end() ? 0u : found->second;
}

Value mark(Call& call) {
    if (auto& game = call.engine().open_dungeon; game && call.engine().options.together_test) game->mark(number(call, 0));
    return {};
}

Value leave(Call& call) {
    if (auto& game = call.engine().open_dungeon) game->leave();
    return {};
}

Value finish(Call& call) {
    auto& engine = call.engine();
    if (engine.open_dungeon && engine.open_dungeon->stopped) engine.finish_open_dungeon();
    return {};
}

const Function open_functions[] = {
    {"beyond_open_info", 1, 1, info},
    {"beyond_open_why", 0, 0, why},
    {"beyond_open_other", 2, 2, other},
    {"beyond_open_route", 1, 1, route},
    {"beyond_open_damage", 1, 1, damage},
    {"beyond_open_enter", 2, 2, enter},
    {"beyond_open_step", 5, 5, step},
    {"beyond_open_ask", 7, 7, ask},
    {"beyond_open_also", 3, 3, also},
    {"beyond_open_answer", 0, 0, answer},
    {"beyond_open_leave", 0, 0, leave},
    {"beyond_open_mark", 1, 1, mark},
    {"beyond_open_finish", 0, 0, finish},
};

}  // namespace

void add_open_functions(Scripts& scripts) { scripts.add(open_functions); }

}  // namespace beyond
