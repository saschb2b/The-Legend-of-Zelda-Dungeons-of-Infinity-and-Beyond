// One end of the small two-process test in online.py. Each player walks in a different direction.
#include <chrono>
#include <string_view>
#include <thread>

#include "core/log.h"
#include "library/whole_state.h"
#include "net/home.h"
#include "tests/net_room.h"

using namespace beyond;

int main(int argc, char** argv) {
    if (argc != 3) return 1;
    const bool host = std::string_view(argv[2]) == "invite";
    TestEngine test;
    Engine& engine = net_room(test);
    World& world = engine.world;
    Session& session = engine.session;
    session.use(std::string_view(argv[1]) == "loop" ? loop_meeting() : home_meeting(43877));
    if (!session.can()) return 1;
    Meeting::Code code{};
    if (host) session.invite("Host", world.party.most);
    else if (Session::read_code(argv[2], code)) session.join(code, "Guest", world.party.most);
    else return 1;
    world.steps_taken = host ? 300 : 25;
    const auto home = WholeState::sum(engine);
    WholeState::Block own;
    std::string error;
    const auto start = std::chrono::steady_clock::now();
    for (;;) {
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        if (seconds > 15) return 1;
        session.step(seconds);
        if (std::string_view(session.state()) == "knocking") session.answer(true);
        auto* packets = session.packets();
        if (!packets && std::string_view(session.state()) == "failed") {
            if (!host || world.steps_taken < 900 || world.party.size() != 2 || std::string_view(session.why()) != "gone") return 1;
            world.party.leave(1);
            return world.party.size() == 1 ? 0 : 1;
        }
        if (packets && packets->wants_game()) packets->give_game(WholeState::pack(engine, error));
        if (packets && packets->has_game()) {
            own = WholeState::pack(engine, error);
            if (own.empty() || !WholeState::unpack(engine, packets->take_game(), error) || world.steps_taken != 300) return 1;
        }
        if (!packets || !packets->ready()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        if (world.party.size() == 1) {
            world.party.set_hero(0, *world.lists.everybody().front());
            world.party.join();
            world.party.set_hero(1, world.create(0, 100, 50, 0));
        }
        auto heroes = world.lists.everybody();
        if (heroes.size() != 2) return 1;
        if (packets->held(0).down == 1) heroes[0]->x--;
        if (packets->held(1).down == 2) heroes[1]->x++;
        world.steps_taken++;
        packets->finish({host ? 1u : 2u});
        const auto step = packets->frame();
        if (step % 60 == 0) {
            const auto sum = WholeState::sum(engine);
            packets->compare(sum);
            log_line("Together: step %u sum %08x heroes %d delay %d", step, sum, world.party.size(), packets->delay());
        }
        if (step == 600 && (heroes[0]->x >= 0 || heroes[1]->x <= 200)) return 1;
        if (!host && step == 610) {
            session.leave();
            return WholeState::unpack(engine, own, error) && WholeState::sum(engine) == home ? 0 : 1;
        }
    }
}
