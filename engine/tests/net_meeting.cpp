#include "net/session.h"
#include "tests/system_checks.h"

using namespace beyond;

int main() {
    Meeting::Code code{};
    check(Session::read_code("join:3-7-0-11", code) && code.things == Meeting::Code{{3, 7, 0, 11}}.things, "read the code");
    for (const char* bad : {"3-7-0-11", "join:1-1-1", "join:12-0-0-0", "join:0-0-0-0-", "join:--1-1", "join:0-1-2-3-4"})
        check(!Session::read_code(bad, code), bad);
    Session alone;
    check(!alone.can() && !alone.host() && !alone.active(), "no library");
    alone.invite("Me");
    check_same(alone.state(), "failed", "no meeting");
    check_same(alone.why(), "not_here", "says what is missing");
    alone.leave();
    check_same(alone.state(), "off", "back");

    Session game(true);
    int step = 0;
    const auto pass = [&](int steps) {
        while (steps-- > 0) game.step(++step / 60.0);
    };
    check(game.can() && !game.active() && game.code(0) == -1, "no invitation yet");
    game.invite("Me");
    check(game.host() && game.active() && game.code(0) == -1, "asking for a code");
    pass(30);
    check_same(game.state(), "open", "findable");
    check(game.code(-1) == -1 && game.code(0) == 3 && game.code(3) == 11 && game.code(4) == -1, "the four things");
    pass(180);
    check_same(game.state(), "knocking", "a visitor");
    check_same(game.friend_name(), "Robin", "his name");
    game.answer(false);
    check_same(game.state(), "open", "still findable");
    pass(180);
    game.answer(true);
    check_same(game.state(), "joining", "coming in");
    pass(30);
    check_same(game.state(), "together", "here");
    game.leave();
    check(!game.host() && !game.active() && game.friend_name().empty() && game.code(0) == -1, "alone again");

    game.join({{1, 2, 3, 4}}, "Me");
    pass(30);
    check_same(game.why(), "no_game", "wrong code");
    check(!game.active(), "no longer looking");
    game.join({{3, 7, 0, 11}}, "Me");
    check_same(game.state(), "looking", "as a guest");
    check(game.active(), "looking for the host");
    pass(90);
    check_same(game.state(), "together", "found");
    check(!game.host(), "the guest");
    return result();
}
