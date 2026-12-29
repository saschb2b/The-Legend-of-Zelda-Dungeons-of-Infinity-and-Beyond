#include <SDL_stdinc.h>

#include "net/home.h"
#include "net/session.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

void return_visit() {
    Session host, guest;
    constexpr uint16_t kPort = 43883;
    host.use(home_meeting(kPort));
    guest.use(home_meeting(kPort));
    if (!host.can()) return;
    host.invite("Host", 4);
    Meeting::Code code{};
    for (int i = 0; i < 4; ++i) code.things[static_cast<size_t>(i)] = static_cast<uint8_t>(host.code(i));
    host.step(0);
    check(!host.waiting_for_knock(9.99) && host.waiting_for_knock(10), "ten seconds after the code");
    int previous = 0;
    for (int visit = 1; visit <= 3; ++visit) {
        guest.join(code, "Robin", 4);
        guest.step(visit);
        host.step(visit);
        check_same(host.state(1), "knocking", "every visit needs an answer");
        check(host.visit(1) != previous, "a new knock even with the same code and name");
        check(!host.waiting_for_knock(12), "a knock ends the wait");
        previous = host.visit(1);
        host.answer(1, true);
        host.step(visit);
        guest.step(visit);
        check(host.packets() && guest.packets(), "one line for this visit");
        if (visit == 2) host.part(1);
        guest.leave();
        host.step(visit);
        check(host.host() && host.played() && !host.packets(), "the host plays on alone");
        check_same(host.state(), "open", "the invitation stays open");
        check_same(host.state(1), "off", "the first place is free again");
    }
    host.leave();
    check(!host.active() && !host.played(), "the host closes the invitation");
}

}  // namespace

int main() {
    return_visit();
    Meeting::Code code{};
    check(Session::read_code("join:3-7-0-11", code) && code.things == Meeting::Code{{3, 7, 0, 11}}.things, "read the code");
    for (const char* bad : {"3-7-0-11", "join:1-1-1", "join:12-0-0-0", "join:0-0-0-0-", "join:--1-1", "join:0-1-2-3-4"})
        check(!Session::read_code(bad, code), bad);
    Session alone;
    check(!alone.can() && !alone.host() && !alone.active(), "no library");
    alone.invite("Me", 2);
    check_same(alone.state(), "failed", "no meeting");
    check_same(alone.why(), "not_here", "says what is missing");
    alone.leave();
    check_same(alone.state(), "off", "back");

    SDL_setenv("BEYOND_TEST_FOUR", "0", 1);
    Session game(true);
    int step = 0;
    const auto pass = [&](int steps) {
        while (steps-- > 0) game.step(++step / 60.0);
    };
    check(game.can() && !game.active() && game.code(0) == -1, "no invitation yet");
    game.invite("Me", 2);
    check(game.host() && game.active() && game.code(0) == -1, "asking for a code");
    pass(30);
    check_same(game.state(), "open", "findable");
    check(game.code(-1) == -1 && game.code(0) == 3 && game.code(3) == 11 && game.code(4) == -1, "the four things");
    pass(180);
    check_same(game.state(), "knocking", "a visitor");
    check_same(game.friend_name(), "Robin", "his name");
    check(game.friend_name(0) == "Me" && game.friend_name(1) == "Robin" && game.friend_name(2).empty(), "names by place");
    check_same(game.state(1), "knocking", "visitor in the first free place");
    check_same(game.state(2), "off", "still room");
    const int first = game.visit(1);
    game.answer(3, true);
    check_same(game.state(1), "knocking", "an answer belongs to one place");
    game.answer(1, false);
    check_same(game.state(), "open", "still findable");
    pass(180);
    check(game.visit(1) != first, "another visit under the same name");
    game.answer(true);
    check_same(game.state(), "joining", "coming in");
    pass(30);
    check_same(game.state(), "together", "here");
    game.tell(0xffffffffu);
    check(game.told() == 0xffffffffu, "all 32 bits");
    game.part(1);
    check_same(game.state(), "open", "the invitation stays");
    game.leave();
    check(!game.host() && !game.active() && game.friend_name().empty() && game.code(0) == -1, "alone again");

    game.join({{1, 2, 3, 4}}, "Me", 2);
    pass(30);
    check_same(game.why(), "no_game", "wrong code");
    check(!game.active(), "no longer looking");
    game.join({{3, 7, 0, 11}}, "Me", 2);
    check_same(game.state(), "looking", "as a guest");
    check(game.active(), "looking for the host");
    pass(90);
    check_same(game.state(), "together", "found");
    game.tell(17);
    check(!game.host() && !game.told(), "the guest cannot change the word");
    SDL_setenv("BEYOND_TEST_FOUR", "1", 1);
    Session four(true);
    four.invite("Host", 4);
    for (int i = 1; i <= 3; i++) {
        for (int n = 0; n < 210; n++) four.step(++step / 60.0);
        check_same(four.state(i), "knocking", "another visitor");
        check(four.visit(i) == 1, "first visit in this place");
        four.answer(i, true);
    }
    for (int n = 0; n < 30; n++) four.step(++step / 60.0);
    check(four.friend_name(1) == "Robin" && four.friend_name(2) == "Iris" && four.friend_name(3) == "Finn", "three friends");
    four.part(2);
    check_same(four.state(2), "off", "an empty place");
    check_same(four.state(3), "together", "the third stays");
    four.leave();
    four.join({{3, 7, 0, 11}}, "Me", 4);
    for (int n = 0; n < 90; n++) four.step(++step / 60.0);
    check(four.place() == 2 && four.friend_name(2) == "Me" && four.told() == 0x07070703u, "second of three guests");
    return result();
}
