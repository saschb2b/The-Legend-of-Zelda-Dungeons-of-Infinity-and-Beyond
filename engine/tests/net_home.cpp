#include "net/home.h"
#include "tests/system_checks.h"

using namespace beyond;

int main() {
    auto host = loop_meeting(), guest = loop_meeting();
    if (!host || !guest) return 0;
    using State = Meeting::State;
    host->invite("A friend with a long name");
    check(host->state() == State::kOpen, "invitation");
    auto code = host->code();
    code.things[0] = static_cast<uint8_t>((code.things[0] + 1) % 12);
    guest->join(code, "Somebody");
    guest->step(0);
    host->step(0);
    guest->step(6);
    check(host->state() == State::kOpen && guest->why() == Meeting::Why::kNoGame, "wrong code");

    for (bool yes : {false, true}) {
        guest->join(host->code(), "Robin");
        guest->step(10);
        host->step(10);
        guest->step(10);
        check(host->state() == State::kKnocking && host->friend_name() == "Robin", "the host sees who comes");
        check(guest->state() == State::kJoining && guest->friend_name() == "A friend wit", "the guest waits");
        check(!guest->take_wire() && !host->take_wire(), "no wire without an answer");
        host->answer(yes);
        guest->step(11);
        if (!yes) check(host->state() == State::kOpen && guest->why() == Meeting::Why::kRefused, "no");
    }
    auto one = host->take_wire(), two = guest->take_wire();
    check(one && two && !host->take_wire() && !guest->take_wire(), "a wire each, once");
    if (!one || !two) return result();
    std::vector<uint8_t> sent(1101, 123), got;
    one->send(sent.data(), sent.size());
    check(!two->take(got), "too big");
    sent.pop_back();
    one->send(sent.data(), sent.size());
    check(two->take(got) && got == sent, "one way");
    two->send(sent.data(), sent.size());
    check(one->take(got) && got == sent, "and back");
    guest->leave();
    check(!one->take(got) && one->state() == Wire::State::kClosed, "the guest goes");
    return result();
}
