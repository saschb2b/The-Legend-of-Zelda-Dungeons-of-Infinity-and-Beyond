// The invitation and the four things on it, for the pages of the game.
#include "library/engine.h"
#include "library/library.h"
#include "system/platform.h"

namespace beyond {

namespace {

Session& session(Call& call) { return call.engine().session; }

// The Xbox UWP package allows downloads but lacks private network access.
#if defined(BEYOND_XBOX)
constexpr bool kNetworkPlay = false;
#else
constexpr bool kNetworkPlay = true;
#endif

Value can(Call& call) { return kNetworkPlay && session(call).can() ? 1 : 0; }
Value at_home(Call& call) { return kNetworkPlay && session(call).at_home() ? 1 : 0; }
Value internet(Call& call) { return kNetworkPlay && session(call).online() ? 1 : 0; }
Value firewall(Call& call) {
#if defined(_WIN32) && !defined(BEYOND_XBOX)
    return session(call).waiting_for_knock(Clock::now());
#else
    (void)call;
    return false;
#endif
}
Value allowed(Call& call) { return session(call).allowed() ? 1 : 0; }
Value returns(Call& call) { return static_cast<double>(call.engine().window.returns()); }
Value settings(Call& call) {
    const auto before = returns(call);
    if (call.engine().options.together_test || open_app_settings()) return before;
    return -1;
}
Value allow(Call& call) {
    session(call).allow_internet(call.yes(0));
    return {};
}
Value invite(Call& call) {
    if (call.engine().open_dungeon) return {};
    session(call).invite(std::string(call.text(0)), call.engine().world.party.most_apart, call.count() > 1 && call.yes(1));
    return {};
}
Value copy_code(Call& call) {
    return session(call).host() && session(call).code(0) >= 0 && !call.engine().files.guest() && has_clipboard() && set_clipboard(std::string(call.text(0)));
}
Value join(Call& call) {
    if (call.engine().open_dungeon) return {};
    Meeting::Code code{};
    int place = 0;
    for (auto& thing : code.things) {
        const int number = call.whole(place++);
        if (number < 0 || number >= 12) return {};
        thing = static_cast<uint8_t>(number);
    }
    session(call).join(code, std::string(call.text(4)), call.engine().world.party.most_apart);
    return {};
}
Value answer(Call& call) {
    if (call.engine().open_dungeon) return {};
    if (call.count() == 2) session(call).answer(call.whole(0), call.yes(1));
    else session(call).answer(call.yes(0));
    return {};
}
Value leave(Call& call) {
    if (call.engine().open_dungeon) return {};
    if (call.count()) session(call).part(call.whole(0));
    else session(call).leave();
    return {};
}
Value tell(Call& call) {
    if (call.engine().open_dungeon) return {};
    session(call).tell(static_cast<uint32_t>(call.int64(0)));
    return {};
}
Value local_place(Call& call) { return session(call).place(); }
Value visit(Call& call) { return session(call).visit(call.whole(0)); }
Value told(Call& call) { return static_cast<double>(session(call).told()); }
Value state(Call& call) { return call.count() ? session(call).state(call.whole(0)) : session(call).state(); }
Value why(Call& call) { return session(call).why(); }
Value code(Call& call) { return session(call).code(call.whole(0)); }
Value friend_name(Call& call) { return call.count() ? session(call).friend_name(call.whole(0)) : session(call).friend_name(); }
Value host(Call& call) { return session(call).host() ? 1 : 0; }

const Function net_functions[] = {
    {"beyond_net_can", 0, 0, can},
    {"beyond_net_home", 0, 0, at_home},
    {"beyond_net_firewall", 0, 0, firewall},
    {"beyond_net_internet", 0, 0, internet},
    {"beyond_net_allowed", 0, 0, allowed},
    {"beyond_net_allow", 1, 1, allow},
    {"beyond_net_settings", 0, 0, settings},
    {"beyond_net_returns", 0, 0, returns},
    {"beyond_net_invite", 1, 2, invite},
    {"beyond_net_copy_code", 1, 1, copy_code},
    {"beyond_net_join", 5, 5, join},
    {"beyond_net_answer", 1, 2, answer},
    {"beyond_net_leave", 0, 1, leave},
    {"beyond_net_state", 0, 1, state},
    {"beyond_net_why", 0, 0, why},
    {"beyond_net_code", 1, 1, code},
    {"beyond_net_friend", 0, 1, friend_name},
    {"beyond_net_tell", 1, 1, tell},
    {"beyond_net_place", 0, 0, local_place},
    {"beyond_net_visit", 1, 1, visit},
    {"beyond_net_told", 0, 0, told},
    {"beyond_net_host", 0, 0, host},
};

}  // namespace

void add_net_functions(Scripts& scripts) { scripts.add(net_functions); }

}  // namespace beyond
