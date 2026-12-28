// The invitation and the four things on it, for the pages of the game.
#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

Session& session(Call& call) { return call.engine().session; }

Value can(Call& call) { return session(call).can() ? 1 : 0; }
Value invite(Call& call) {
    session(call).invite(std::string(call.text(0)));
    return {};
}
Value join(Call& call) {
    Meeting::Code code{};
    int place = 0;
    for (auto& thing : code.things) {
        const int number = call.whole(place++);
        if (number < 0 || number >= 12) return {};
        thing = static_cast<uint8_t>(number);
    }
    session(call).join(code, std::string(call.text(4)));
    return {};
}
Value answer(Call& call) {
    session(call).answer(call.yes(0));
    return {};
}
Value leave(Call& call) {
    session(call).leave();
    return {};
}
Value state(Call& call) { return session(call).state(); }
Value why(Call& call) { return session(call).why(); }
Value code(Call& call) { return session(call).code(call.whole(0)); }
Value friend_name(Call& call) { return session(call).friend_name(); }
Value host(Call& call) { return session(call).host() ? 1 : 0; }

const Function net_functions[] = {
    {"beyond_net_can", 0, 0, can},
    {"beyond_net_invite", 1, 1, invite},
    {"beyond_net_join", 5, 5, join},
    {"beyond_net_answer", 1, 1, answer},
    {"beyond_net_leave", 0, 0, leave},
    {"beyond_net_state", 0, 0, state},
    {"beyond_net_why", 0, 0, why},
    {"beyond_net_code", 1, 1, code},
    {"beyond_net_friend", 0, 0, friend_name},
    {"beyond_net_host", 0, 0, host},
};

}  // namespace

void add_net_functions(Scripts& scripts) { scripts.add(net_functions); }

}  // namespace beyond
