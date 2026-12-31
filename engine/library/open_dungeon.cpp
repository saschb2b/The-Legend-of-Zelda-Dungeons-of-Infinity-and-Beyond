// Bridge for NovaOpenDungeon.gml. Deliberately unavailable in a release or an ordinary test.
#include "core/log.h"
#include "library/engine.h"
#include "library/library.h"
#include "net/open_trial.h"

namespace beyond {
namespace {

int test_socket(const Engine& engine) {
    if (!engine.options.together_test || engine.options.through != "loop" ||
        engine.scripts.find_function("NovaOpen_Fixture") < 0) return -1;
    return dungeon::Trial::socket_from_parent();
}

Value enter(Call& call) {
    auto& engine = call.engine();
    const auto fd = test_socket(engine);
    if (fd < 0 || (engine.open_dungeon && !engine.open_dungeon->stopped) || engine.session.active() || engine.world.party.size() > 1) return 0;
    auto trial = std::make_shared<dungeon::Trial>();
    if (!trial->enter(fd, static_cast<unsigned>(call.whole(0)), call.yes(1))) return 0;
    trial->previous_seal = engine.open_dungeon ? engine.open_dungeon->previous_seal : engine.files.is_sealed();
    engine.files.seal(true);
    engine.open_dungeon = std::move(trial);
    return 1;
}

uint32_t number(Call& call, int index) { return static_cast<uint32_t>(call.int64(index)); }

Value step(Call& call) {
    if (auto& trial = call.engine().open_dungeon) {
        // Counted runs have a simulated game clock. Time the gap between rendered
        // steps at the same point in the two games, including drawing and waits.
        if (call.engine().options.time) log_line("[open-clock] %.9f", Clock::now());
        trial->step({number(call, 0), number(call, 1), number(call, 2), number(call, 3), number(call, 4)});
    }
    return {};
}

Value ask(Call& call) {
    const auto& trial = call.engine().open_dungeon;
    if (!trial || !trial->player.ready() || number(call, 0) >= static_cast<uint32_t>(dungeon::Act::kCount)) return 0;
    const auto result = trial->player.ask({static_cast<dungeon::Act>(number(call, 0)), 0, trial->player.view().room,
                                           number(call, 1), number(call, 2), number(call, 3), number(call, 4)});
    return result ? 1 : 0;
}

Value answer(Call& call) {
    const auto& trial = call.engine().open_dungeon;
    return trial ? trial->player.answer() : 0;
}

Value info(Call& call) {
    const auto& trial = call.engine().open_dungeon;
    if (call.whole(0) == 0) return test_socket(call.engine()) >= 0 ? 1 : 0;
    if (!trial) return 0;
    const auto& peer = trial->player;
    const auto& view = peer.view();
    switch (call.whole(0)) {
    case 1: return trial->stopped ? -1 : peer.ready() ? 1 : 0;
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
    default: return 0;
    }
}

Value other(Call& call) {
    const auto& trial = call.engine().open_dungeon;
    if (!trial) return 0;
    const auto& group = trial->player.view().others;
    const auto index = number(call, 0);
    if (index >= group.size()) return 0;
    const auto where = std::next(group.begin(), static_cast<int>(index));
    const auto& pose = where->second;
    switch (call.whole(1)) {
    case 0: return pose.x;
    case 1: return pose.y;
    case 2: return pose.facing + 1;
    case 3: return pose.frame;
    default: return 0;
    }
}

Value route(Call& call) {
    const auto& trial = call.engine().open_dungeon;
    if (!trial) return 0;
    const auto& view = trial->player.view();
    return view.routes.count(number(call, 0)) || view.flames.count(number(call, 0)) ? 1 : 0;
}

Value damage(Call& call) {
    const auto& trial = call.engine().open_dungeon;
    if (!trial) return 0;
    const auto& wounds = trial->player.view().wounds;
    auto found = wounds.find(number(call, 0));
    return found == wounds.end() ? 0u : found->second;
}

Value mark(Call& call) {
    if (auto& trial = call.engine().open_dungeon) trial->mark(number(call, 0));
    return {};
}

Value leave(Call& call) {
    if (auto& trial = call.engine().open_dungeon) trial->leave();
    return {};
}

Value finish(Call& call) {
    auto& engine = call.engine();
    if (engine.open_dungeon && engine.open_dungeon->stopped) {
        engine.files.seal(engine.open_dungeon->previous_seal);
        engine.open_dungeon.reset();
    }
    return {};
}

const Function open_functions[] = {
    {"beyond_open_info", 1, 1, info},
    {"beyond_open_other", 2, 2, other},
    {"beyond_open_route", 1, 1, route},
    {"beyond_open_damage", 1, 1, damage},
    {"beyond_open_enter", 2, 2, enter},
    {"beyond_open_step", 5, 5, step},
    {"beyond_open_ask", 5, 5, ask},
    {"beyond_open_answer", 0, 0, answer},
    {"beyond_open_leave", 0, 0, leave},
    {"beyond_open_mark", 1, 1, mark},
    {"beyond_open_finish", 0, 0, finish},
};

}  // namespace

void add_open_functions(Scripts& scripts) { scripts.add(open_functions); }

}  // namespace beyond
