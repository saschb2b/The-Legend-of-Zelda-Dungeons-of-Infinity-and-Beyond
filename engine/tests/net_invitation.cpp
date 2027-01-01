// The second port stands in for the service. No account or internet connection.
#include "net/home.h"
#include "net/invitation.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using State = Meeting::State;
using Why = Meeting::Why;
constexpr uint16_t kHouse = 43880, kOther = 43881;

std::unique_ptr<Meeting> both() { return invitation(home_meeting(kHouse), home_meeting(kOther)); }

void together() {
    auto host = both();
    check(!host->can_open_dungeon() && !host->open_dungeon(true, true), "two local lines cannot find public games");
    host->allow_internet(true);
    host->invite("Host", 4);
    const auto code = host->code();
    auto a = both(), b = home_meeting(kOther), c = home_meeting(kHouse), d = home_meeting(kOther);
    auto knock = [&](Meeting& guest, const char* name) {
        guest.join(code, name);
        guest.step(1);
        host->step(1);
        guest.step(1);
    };
    a->allow_internet(true);
    knock(*a, "Robin");
    a->step(3);
    check(a->state() == State::kJoining && a->friend_name() == "Host", "stay with the host at home while waiting");
    knock(*b, "Iris");
    knock(*c, "Finn");
    check(host->friend_name(1) == "Robin" && host->friend_name(2) == "Iris" && host->friend_name(3) == "Finn", "three places in order");
    knock(*d, "Another");
    check(d->why() == Why::kFull && d->state() == State::kFailed, "full between the two lines");
    for (int i : {3, 1, 2}) host->answer(i, true);
    std::unique_ptr<Wire> here[4], there[4];
    int i = 0;
    for (auto* guest : {a.get(), b.get(), c.get()}) {
        ++i;
        guest->step(4);
        here[i] = host->take_wire(i);
        there[i] = guest->take_wire();
        check(here[i] && there[i] && !host->take_wire(i), "one wire for each guest");
        if (!here[i] || !there[i]) return;
        const auto n = static_cast<uint8_t>(i);
        there[i]->send(&n, 1);
    }
    for (i = 3; i >= 1; --i) {
        std::vector<uint8_t> got;
        check(here[i]->take(got) && got.size() == 1 && got[0] == i, "the right wire");
    }
    const auto first = host->visit(2);
    b->leave();
    host->step(5);
    check(host->state(2) == State::kFailed, "the middle place waits for part");
    host->part(2);
    knock(*d, "Iris");
    check(first != host->visit(2) && host->friend_name(2) == "Iris", "same name, new visit");
    host->answer(2, false);
    check(host->state(2) == State::kOff && host->state(3) == State::kTogether && host->code().things == code.things, "same places and code");
    host->leave();
    check(host->state() == State::kOff && here[3]->state() == Wire::State::kClosed, "both lines close");
    for (auto port : {kHouse, kOther}) {
        auto other = home_meeting(port);
        other->invite("Next", 2);
        check(other->state() == State::kOpen, "the next invitation can use that port");
    }
}

void open_later() {
    auto host = both(), visitor = home_meeting(kOther), local = home_meeting(kHouse);
    host->invite("Host", 4);
    const auto code = host->code();
    visitor->join(code, "Robin");
    visitor->step(1);
    host->step(1);
    check(host->state() == State::kOpen, "no service before permission");
    host->allow_internet(true);
    visitor->step(2);
    host->step(2);
    visitor->step(2);
    check(host->friend_name(1) == "Robin" && host->code().things == code.things, "open later with the same code");
    visitor->leave();
    host->step(3);
    check(host->state(1) == State::kOff, "take back a knock");
    local->join(code, "Iris");
    local->step(4);
    host->step(4);
    local->step(4);
    host->answer(1, true);
    local->leave();
    host->step(5);
    check(host->state(1) == State::kOff, "leave before the game starts");
}

void retry() {
    auto other = home_meeting(kOther), host = both(), local = home_meeting(kHouse), visitor = home_meeting(kOther);
    other->invite("Another", 2);
    host->invite("Host", 4);
    const auto code = host->code();
    host->allow_internet(true);
    check(host->state() == State::kOpen && host->why() == Why::kNoConnection, "only the second invitation failed");
    local->join(code, "Robin");
    local->step(1);
    host->step(1);
    host->answer(1, true);
    local->step(1);
    other->leave();
    host->allow_internet(true);
    check(host->online() && host->why() == Why::kNothing && host->code().things == code.things, "try the same code again");
    visitor->join(code, "Iris");
    visitor->step(2);
    host->step(2);
    check(host->state(1) == State::kTogether && host->friend_name(2) == "Iris", "retry leaves the first friend in place");
}

void missed_knocks() {
    auto guest = both();
    guest->allow_internet(true);
    Meeting::Code code{{1, 5, 2, 8}};
    guest->join(code, "Robin");
    guest->step(1);
    guest->step(1.5);
    // Nobody was listening for the first two knocks.
    auto host = home_meeting(kHouse);
    host->invite("Here", 2, &code);
    guest->step(2.2);
    host->step(2.3);
    guest->step(2.4);
    check(guest->state() == State::kJoining && guest->friend_name() == "Here", "a third knock can still find the host at home");
}

void first_at_home() {
    auto host = home_meeting(kOther), guest = both();
    host->invite("Away", 2);
    guest->join(host->code(), "Iris");
    guest->step(1);
    guest->step(3.4);
    check(guest->state() == State::kLooking, "the same time at home before asking permission");
    guest->step(3.5);
    host->step(3.5);
    check(guest->why() == Why::kNoGame && host->state() == State::kOpen, "without permission stop at home");

    guest->allow_internet(true);
    guest->step(4);
    host->step(4);
    guest->step(4);
    check(host->friend_name() == "Iris", "permission continues the same search");
    guest->leave();
    host->step(5);
    guest->join(host->code(), "Iris");
    for (double t : {8., 9., 10.4}) guest->step(t);
    host->step(10.4);
    check(host->state() == State::kOpen, "wait for an answer at home first");
    guest->step(10.5);
    guest->step(10.6);
    host->step(10.6);
    guest->step(10.6);
    check(host->friend_name() == "Iris" && guest->friend_name() == "Away", "look on the internet after two and a half seconds");
    host->answer(false);
    guest->step(11);
    check(guest->why() == Why::kRefused, "no is final");
}

}  // namespace

int main() {
    if (!home_meeting(kHouse)) return 0;
    together();
    open_later();
    retry();
    missed_knocks();
    first_at_home();
    return result();
}
