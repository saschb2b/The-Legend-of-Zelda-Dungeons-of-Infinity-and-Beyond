#include "net/broadcast.h"
#include "net/home.h"
#include "net/nearby.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using State = Meeting::State;

void interfaces() {
    home::Broadcasts list;
    // Windows can put a VPN before Wi-Fi. Both should hear the knock.
    list.add(0x1a010203, 0xff000000, true, true);
    list.add(0xc0a80207, 0xffffff00, true, true);
    list.add(0xc0a80208, 0xffffff00, true, true);
    list.add(0xc0a80207, 0xffffff00, true, true);
    list.add(0x0a030405, 0xfffffe00, true, true);
    list.add(0x0a040001, 0xffffffff, true, true);
    list.add(0x0a050001, 0xffffff00, false, true);
    list.add(0x0a060001, 0xffffff00, true, false);
    check(list.local == std::vector<uint32_t>{0x1a010203, 0xc0a80207, 0xc0a80208, 0x0a030405}, "ask for phones from each local address");
    home::Attempts round;
    check(!round.blocked(), "no network tried yet");
    round.add(true);
    round.add(true);
    check(round.blocked(), "every network refused the knock");
    round.add(false);
    round.add(true);
    check(!round.blocked(), "Wi-Fi worked between two refusals");
    check(list.addresses == std::vector<uint32_t>{0x1affffff, 0xc0a802ff, 0x0a0305ff}, "one call on each network with broadcast");
}

void service() {
    using namespace home;
    std::vector<uint8_t> reply(std::begin(kQuestion), std::end(kQuestion));
    reply[2] = 0x84;
    reply[7] = 1;
    reply.insert(reply.end(), {0xc0, 12, 0, 12, 0, 1, 0, 0, 0, 10, 0, 37, 34, 'H', '-'});
    reply.insert(reply.end(), 32, 'E');
    reply.insert(reply.end(), {0xc0, 12});
    for (size_t i = 0; i < reply.size(); ++i) check(!nearby({reply.data(), i}, false), "unfinished service");
    const Bytes message{reply.data(), reply.size()};
    check(nearby(message, false) && !nearby(message, true), "a phone invites");
    reply[sizeof kQuestion + 13] = 'G';
    check(nearby(message, true) && !nearby(message, false), "a phone wants to join");
    reply.back() = static_cast<uint8_t>(reply.size() - 2);
    check(!nearby(message, true), "a pointer to itself");
    reply.pop_back();
    reply.pop_back();
    reply.insert(reply.end(), kQuestion + 12, std::end(kQuestion) - 4);
    reply[sizeof kQuestion + 11] = static_cast<uint8_t>(35 + sizeof kQuestion - 16);
    check(nearby({reply.data(), reply.size()}, true), "whole name");
    reply.back() = 1;
    check(!nearby({reply.data(), reply.size()}, true), "another service");
}

void several(bool loop) {
    auto meeting = [loop] { return loop ? loop_meeting() : home_meeting(43879); };
    auto host = meeting();
    host->invite("Host", 4);
    const auto code = host->code();
    std::unique_ptr<Meeting> guests[5];
    std::unique_ptr<Wire> here[4], there[4];
    const char* names[] = {"", "Robin", "Iris", "Finn", "Iris"};
    for (int i = 1; i <= 4; i++) {
        guests[i] = meeting();
        guests[i]->join(code, names[i]);
        guests[i]->step(0);
        host->step(0);
        guests[i]->step(0);
        if (i <= 3) check(host->state(i) == State::kKnocking && host->friend_name(i) == names[i], "each knocks once");
    }
    check(guests[4]->why() == Meeting::Why::kFull, "no fifth place");
    for (int i : {3, 1, 2}) {
        host->answer(i, true);
        guests[i]->step(0.1);
        here[i] = host->take_wire(i);
        there[i] = guests[i]->take_wire();
        check(here[i] && there[i] && !host->take_wire(i), "one wire for this guest");
        if (!here[i] || !there[i]) return;
        check(host->state() == State::kTogether && host->state(i) == State::kTogether, "others may still knock");
    }

    std::vector<uint8_t> got;
    for (uint8_t i = 1; i <= 3; i++) {
        there[i]->send(&i, 1);
        here[i]->send(&i, 1);
    }
    for (int i = 3; i >= 1; i--) {
        check(here[i]->take(got) && got.size() == 1 && got[0] == i && !here[i]->take(got), "only this guest's packet");
        check(there[i]->take(got) && got.size() == 1 && got[0] == i && !there[i]->take(got), "only the answer for this guest");
    }

    const auto visit = host->visit(2);
    host->part(2);
    check(host->state(2) == State::kOff && host->code().things == code.things, "the middle place is free again");
    check(here[2]->state() == Wire::State::kClosed && !there[2]->take(got) && there[2]->state() == Wire::State::kClosed, "both ends close");
    guests[4]->join(code, names[4]);
    guests[4]->step(1);
    host->step(1);
    check(host->state(2) == State::kKnocking && host->visit(2) != visit, "another visitor with the same name");
    host->answer(2, true);
    guests[4]->step(1);
    auto replacement = host->take_wire(2);
    check(replacement && guests[4]->take_wire() && here[2]->state() == Wire::State::kClosed, "the old wire stays closed");
    check(here[1]->state() == Wire::State::kOpen && here[3]->state() == Wire::State::kOpen, "the others keep their wires");
    guests[1]->leave();
    host->step(2);
    check(host->state(1) == State::kFailed && host->state(3) == State::kTogether, "only the first guest goes");
    host->part(1);
    check(host->state(1) == State::kOff, "free after part");
    host->leave();
    check(!there[3]->take(got) && there[3]->state() == Wire::State::kClosed, "the host goes");
}

}  // namespace

int main() {
    interfaces();
    service();
    auto host = loop_meeting(), guest = loop_meeting();
    if (!host || !guest) return 0;
    host->invite("A friend with a long name", 2);
    check(host->state() == State::kOpen, "invitation");
    auto code = host->code();
    code.things[0] = static_cast<uint8_t>((code.things[0] + 1) % 12);
    guest->join(code, "Somebody");
    guest->step(0);
    host->step(0);
    guest->step(6);
    check(host->state() == State::kOpen && guest->why() == Meeting::Why::kNoGame, "wrong code");

    auto other = loop_meeting(0xab123456);
    other->join(host->code(), "Robin");
    other->step(7);
    host->step(7);
    other->step(7);
    check(host->state() == State::kOpen && other->why() == Meeting::Why::kOtherVersion, "other rules, no place taken");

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
    auto third = loop_meeting();
    third->join(host->code(), "Iris");
    third->step(11);
    host->step(11);
    third->step(11);
    check(third->why() == Meeting::Why::kFull && host->state(2) == State::kOff, "no third place in a game for two");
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
    host->leave();
    several(true);
    several(false);
    return result();
}
