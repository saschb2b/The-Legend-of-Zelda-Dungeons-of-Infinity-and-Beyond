// Public play as a script sees it. A local meeting records the calls. No sockets or SDK.
#include "net/open_game.h"
#include "script/text.h"
#include "tests/net_room.h"

using namespace beyond;

namespace {

struct GameLine final : dungeon::OpenGame {
    int marks = 0;
    void mark(uint32_t) override { ++marks; }
    void leave() override { leaving = true; }
    void step(dungeon::Pose pose) override {
        if (leaving) stopped = true;
        else player.step(pose);
    }
};

struct LocalMeeting final : Meeting {
    State current = State::kOff;
    int opened = 0, private_calls = 0;
    bool accepted = false, hosts = false;
    std::shared_ptr<GameLine> line;

    bool can_open_dungeon() const override { return true; }
    std::shared_ptr<dungeon::OpenGame> open_dungeon(bool consent, bool willing) override {
        ++opened;
        accepted = consent;
        hosts = willing;
        line = std::make_shared<GameLine>();
        return line;
    }
    void step(double) override {}
    void invite(const std::string&, int, const Code*) override { ++private_calls; }
    void join(const Code&, const std::string&) override { ++private_calls; }
    void answer(bool) override { ++private_calls; }
    void leave() override { ++private_calls; }
    State state() const override { return current; }
    Why why() const override { return Why::kNothing; }
    Code code() const override { return {}; }
    std::string friend_name() const override { return {}; }
    std::unique_ptr<Wire> take_wire() override { return {}; }
};

// Drive the script-facing coordinates on each side of the same 20 Hz exchange.
void motion(TestEngine& test, dungeon::Peer& shown, bool host) {
    dungeon::Lobby lobby;
    lobby.join(1, true);
    lobby.join(2, false);
    shown = dungeon::Peer{};
    dungeon::Peer remote;
    shown.notice(lobby, host ? 1u : 2u);
    remote.notice(lobby, host ? 2u : 1u);
    const auto other = [&](int field) { return test.call("beyond_open_other", {0, field}).real(); };
    const auto play = [&](unsigned x, unsigned room = 257, bool drop = false) {
        remote.step({room, x, x - 20, 1, 4});
        if (!drop) for (const auto& mail : remote.outgoing) shown.receive(remote.local(), mail.second);
        remote.outgoing.clear();
        test.call("beyond_open_step", {257, 23, 24, 2, 1});
        for (const auto& mail : shown.outgoing) remote.receive(shown.local(), mail.second);
        shown.outgoing.clear();
    };
    for (int i = 0; i < 12; ++i) play(100);
    check(other(0) == 100 && other(1) == 80, "first sight has no glide from the origin");
    for (int i = 0; i < 3; ++i) play(109);
    const double first = other(0);
    check(first > 100 && first < 109 && other(1) > 80 && other(1) < 89 && other(0) == first &&
          other(2) == 2 && other(3) == 4 && other(4) == remote.local(), host ? "host draws between guest samples" : "guest draws between host samples");
    const auto& raw = shown.view().others;
    check(raw.count(remote.local()) && raw.at(remote.local()).x == 109 &&
          (!host || (shown.copy().heroes.at(2).pose.x == 109 && shown.copy().heroes.at(1).pose.x == 23)),
          "drawing cannot move either hero in the simulation");
    play(109);
    check(other(0) > first && other(0) < 109, "the middle step advances even without a packet");
    play(109);
    check(other(0) == 109 && other(1) == 89, "the picture catches up within one send interval");
    for (int i = 0; i < 3; ++i) play(118, 257, true);
    check(other(0) == 109, "a missing update cannot extrapolate past the last pose");
    play(118);
    check(other(0) > 109 && other(0) < 118, "a late sample recovers without a jump");
    play(118);
    play(118);
    check(other(0) == 118, "a late sample has a bounded catch-up");
    play(400);
    check(other(0) == 400, "teleport without sliding across the room");
    for (int i = 0; i < 3; ++i) play(403, 258);
    check(other(0) == 0, "leaving the room removes the picture");
    for (int i = 0; i < 3; ++i) play(406);
    check(other(0) == 406, "returning to the room resets interpolation");
    if (host) {
        play(406);
        play(406);
        lobby.depart(2, lobby.members.at(2).visit);
        lobby.join(2, false);
        shown.notice(lobby, 1);
        remote.notice(lobby, 2);
        play(411);
        check(other(0) == 411, "a new visit cannot inherit the returning alias's motion");
    }
}

}  // namespace

int main() {
    TestEngine test;
    auto& engine = net_room(test);
    engine.shared_time = {};
    add_open_functions(engine.scripts);
    add_net_functions(engine.scripts);
    const auto info = [&](int field) { return test.call("beyond_open_info", {field}).real(); };
    const auto reason = [&](std::string_view expected) {
        const auto value = test.call("beyond_open_why");
        return value.text() && value.text()->view() == expected;
    };
    const auto enter = [&] { return test.call("beyond_open_enter", {0, true}).real() == 1; };
    const auto step = [&] { test.call("beyond_open_step", {257, 23, 24, 2, 1}); };

    check(info(0) == 0 && reason("") && !enter(), "no service in a plain engine");
    auto meeting = std::make_unique<LocalMeeting>();
    auto& local = *meeting;
    engine.session.use(std::move(meeting));
    test.options.together_test = true;
    test.options.through = "loop";
    check(info(13) == 0 && info(0) == 0 && !enter(), "a missing fixture cannot call the public service");
    test.options.together_test = false;
    test.options.through.clear();
    test.options.steps = 10;
    check(info(0) == 0 && reason("") && !enter(), "a counted run cannot start a real meeting");
    test.options.steps = -1;
    local.current = Meeting::State::kJoining;
    check(!enter(), "a private invitation excludes public play");
    local.current = Meeting::State::kOff;
    check(info(0) == 1 && info(13) == 0 && !engine.session.allowed(), "public play has its own consent");
    check(test.call("beyond_open_enter", {1, true}).real() == 0, "a fixture row cannot choose a live lobby");
    check(!local.opened && !test.files.is_sealed(), "no service call or save change before confirmation");

    check(enter() && !enter() && local.opened == 1 && local.accepted && local.hosts, "one explicit public request");
    if (!local.line) return result();
    check(info(1) == 0 && test.files.is_sealed() && !engine.session.allowed(), "saves protected while finding a game");
    test.call("beyond_net_invite", {"Local name"});
    test.call("beyond_net_join", {0, 0, 0, 0, "Local name"});
    test.call("beyond_open_mark", {1});
    check(!local.private_calls && !local.line->marks && !engine.session.packets(), "no private or fixture traffic in public play");

    dungeon::Lobby lobby;
    const auto who = lobby.join(1, true);
    check(local.line->player.notice(lobby, who), "service assigned the host");
    for (int i = 0; i < 3; ++i) step();
    check(info(1) == 1 && info(4) == 1 && info(6) == 257 && info(12) == 1, "ready in the requested room");
    motion(test, local.line->player, true);
    motion(test, local.line->player, false);
    test.call("beyond_open_leave");
    test.call("beyond_open_finish");
    check(info(1) == 0 && test.files.is_sealed(), "the host is waiting for handoff");
    step();
    check(info(1) == -1 && reason("") && test.files.is_sealed(), "scripts put players back before saving resumes");
    test.call("beyond_open_finish");
    check(!engine.open_dungeon && !test.files.is_sealed(), "local saves restored after departure");

    check(enter(), "start a new search");
    test.call("beyond_open_leave");
    step();
    check(info(1) == -1 && reason(""), "cancel before the first membership");
    check(enter() && test.files.is_sealed(), "rejoin without exposing the temporary player");
    test.call("beyond_open_leave");
    step();
    test.call("beyond_open_finish");
    check(!test.files.is_sealed(), "rejoining preserves the seal from before the first search");

    test.files.seal(true);
    check(test.call("beyond_open_enter", {0, false}).real() == 1 && !local.hosts, "a guest need not offer to host");
    local.line->why = Meeting::Why::kNoGame;
    check(reason(""), "a retry is not a failure yet");
    local.line->stopped = true;
    check(info(1) == -1 && reason("no_game"), "a guest can tell when there is nobody to join");
    test.call("beyond_open_finish");
    check(!engine.open_dungeon && reason("") && test.files.is_sealed(), "failure preserves an existing seal and clears the reason");
    return result();
}
