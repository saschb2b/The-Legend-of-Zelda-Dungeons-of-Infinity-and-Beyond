#include "net/epic.h"

#ifndef BEYOND_EOS

#include <cstdio>

namespace beyond {
namespace {

struct EpicMeeting final : Meeting {
    State current = State::kOff;

    void step(double) override {}
    void invite(const std::string&) override { current = State::kFailed; }
    void join(const Code&, const std::string&) override { current = State::kFailed; }
    void answer(bool) override {}
    void leave() override { current = State::kOff; }
    State state() const override { return current; }
    Why why() const override { return current == State::kFailed ? Why::kNotInThisProgram : Why::kNothing; }
    Code code() const override { return {}; }
    std::string friend_name() const override { return {}; }
    std::unique_ptr<Wire> take_wire() override { return {}; }
};

}  // namespace

bool epic_compiled() { return false; }

int check_epic() {
    std::puts("Online play is not in this program.");
    return 1;
}

bool test_epic_pages(bool) { return false; }
bool epic_available(const std::string&) { return false; }
std::unique_ptr<Meeting> epic_meeting(const std::string&) { return std::make_unique<EpicMeeting>(); }

}  // namespace beyond

#else

#include "net/epic_room.h"
#include "core/log.h"

#include <SDL_stdinc.h>
#include <string_view>
#include <utility>

namespace beyond::epic {
namespace {

struct EpicWire final : Wire {
    explicit EpicWire(const std::shared_ptr<Room>& current) : link(current), generation(current->generation) {}

    std::shared_ptr<Room> link;
    uint64_t generation;

    void step(double now) override {
        if (link->generation == generation) link->step(now);
    }
    void send(const uint8_t* bytes, size_t size) override {
        if (state() != State::kClosed && bytes && size && size <= 1100) link->send(bytes, size, false);
    }
    bool take(std::vector<uint8_t>& packet) override {
        if (state() == State::kClosed || link->packets.empty()) return false;
        packet = std::move(link->packets.front());
        link->packets.pop_front();
        return true;
    }
    State state() const override {
        if (link->generation != generation || link->state != Meeting::State::kTogether) return State::kClosed;
        return link->now - link->heard > 1 ? State::kSilent : State::kOpen;
    }
    bool relayed() const override { return link->relay; }
};

struct EpicMeeting final : Meeting {
    explicit EpicMeeting(const std::string& file) : link(std::make_shared<Room>(file)) {}
    ~EpicMeeting() override { leave(); }

    std::shared_ptr<Room> link;

    void step(double now) override { link->step(now); }
    void invite(const std::string& name) override { link->start(State::kAsking, {}, name); }
    void join(const Code& code, const std::string& name) override { link->start(State::kLooking, code, name); }
    void answer(bool yes) override { link->answer(yes); }
    void leave() override { link->stop(); }
    State state() const override { return link->state; }
    Why why() const override { return link->why; }
    Code code() const override { return link->code; }
    std::string friend_name() const override { return link->other; }
    std::unique_ptr<Wire> take_wire() override {
        if (state() != State::kTogether || link->taken) return {};
        link->taken = true;
        return std::make_unique<EpicWire>(link);
    }
};

}  // namespace

Room::~Room() {
    if (!platform) return;
    unwatch();
    if (search) sdk.LobbySearch_Release(search);
    sdk.Platform_Release(platform);
    sdk.stop_at_exit();
}

void Room::start(State first, Code things, const std::string& player) {
    stop();
    state = first;
    code = things;
    name = player;
    starting = true;
}

void Room::step(double seconds) {
    if (seconds == now) return;  // the meeting and the wire share a clock
    now = seconds;
    if (platform) sdk.Platform_Tick(platform);
    if (retiring || (starting && renewing)) return;
    if (starting) {
        starting = false;
        host = state == State::kAsking;
        taken = relay = any_version = false;
        attempts = 0;
        began = now;
        deadline = now + 30;
        begin();
    }
    if (again != 0 && now >= again) {
        again = 0;
        find();
    }
    if (peer && !lobby.empty()) receive();
    if (deadline != 0 && now >= deadline) stop(Why::kNoAnswer);
    // Packets gives a slow device longer for a new copy than for the next buttons. Leave that decision to it.
    if (state == State::kTogether && now - heard >= 30) stop(Why::kGone);
}

void Room::stop(Why reason) {
    state = reason == Why::kNothing ? State::kOff : State::kFailed;
    why = reason;
    starting = false;
    deadline = again = 0;
    ++generation;
    disconnect();
    retiring = true;
    if (!busy) depart();
}

void Room::fail(Result result) {
    log_line("Internet service error %s", sdk.EResult_ToString(result));
    if (result == Result::EOS_NoConnection || result == Result::EOS_NetworkDisconnected) stop(Why::kNoConnection);
    else if (result == Result::EOS_Lobby_TooManyPlayers) stop(Why::kFull);
    else if (result == Result::EOS_NotFound) stop(Why::kNoGame);
    else stop(Why::kNoAnswer);
}

// Do not start a second room while the first can still give us a lobby to destroy.
bool Room::finished(Result result) {
    busy = false;
    if (retiring) depart();
    else if (result != Result::EOS_Success) fail(result);
    else return true;
    return false;
}

void Room::begin() {
    if (!platform) {
        Settings settings;
        if (!settings.read(file)) return stop(Why::kNotInThisProgram);
        if (!sdk.load()) return stop(sdk.lacks_runtime ? Why::kRuntime : Why::kNotInThisProgram);
        platform = settings.open(sdk);
        if (!platform) {
            sdk.stop_at_exit();
            return stop(Why::kNoAnswer);
        }
        connect = sdk.Platform_GetConnectInterface(platform);
        lobbies = sdk.Platform_GetLobbyInterface(platform);
        p2p = sdk.Platform_GetP2PInterface(platform);
    }
    const char* relay_only = SDL_getenv("BEYOND_TEST_ONLINE_RELAY");
    if (relay_only && std::string_view(relay_only) == "1") {
        EOS_P2P_SetRelayControlOptions control{};
        control.ApiVersion = EOS_P2P_SETRELAYCONTROL_API_LATEST;
        control.RelayControl = EOS_ERelayControl::EOS_RC_ForceRelays;
        const auto result = sdk.P2P_SetRelayControl(p2p, &control);
        if (result != Result::EOS_Success) return fail(result);
    }
    if (me) return ready(me);
    unwatch();
    EOS_Connect_CreateDeviceIdOptions options{};
    options.ApiVersion = EOS_CONNECT_CREATEDEVICEID_API_LATEST;
    options.DeviceModel = "Beyond";
    busy = true;
    sdk.Connect_CreateDeviceId(connect, &options, this, [](const EOS_Connect_CreateDeviceIdCallbackInfo* event) {
        Room& self = room(event->ClientData);
        const auto result = event->ResultCode;
        if (self.finished(result == Result::EOS_DuplicateNotAllowed ? Result::EOS_Success : result)) self.login();
    });
}

void Room::login() {
    EOS_Connect_Credentials credentials{};
    credentials.ApiVersion = EOS_CONNECT_CREDENTIALS_API_LATEST;
    credentials.Type = EOS_EExternalCredentialType::EOS_ECT_DEVICEID_ACCESS_TOKEN;
    EOS_Connect_UserLoginInfo info{};
    info.ApiVersion = EOS_CONNECT_USERLOGININFO_API_LATEST;
    info.DisplayName = "Player";
    EOS_Connect_LoginOptions options{};
    options.ApiVersion = EOS_CONNECT_LOGIN_API_LATEST;
    options.Credentials = &credentials;
    options.UserLoginInfo = &info;
    if (!renewing) busy = true;
    sdk.Connect_Login(connect, &options, this, [](const EOS_Connect_LoginCallbackInfo* event) {
        Room& self = room(event->ClientData);
        if (self.renewing) {
            self.renewing = false;
            if (event->ResultCode != Result::EOS_Success || self.me != event->LocalUserId) {
                if (!self.retiring && self.state != State::kOff && self.state != State::kFailed) self.stop(Why::kNoConnection);
                self.me = nullptr;
            }
        } else if (event->ResultCode == Result::EOS_InvalidUser && !self.retiring) {
            EOS_Connect_CreateUserOptions user{};
            user.ApiVersion = EOS_CONNECT_CREATEUSER_API_LATEST;
            user.ContinuanceToken = event->ContinuanceToken;
            self.sdk.Connect_CreateUser(self.connect, &user, &self, [](const EOS_Connect_CreateUserCallbackInfo* created) {
                Room& owner = room(created->ClientData);
                if (owner.finished(created->ResultCode)) owner.ready(created->LocalUserId);
            });
        } else if (self.finished(event->ResultCode)) self.ready(event->LocalUserId);
    });
}

void Room::ready(EOS_ProductUserId user) {
    me = user;
    log_line("Internet sign-in took %.3f s", now - began);
    if (!member) watch();
    if (!member || !request || !established || !closed || !renew || !status) {
        unwatch();
        return stop(Why::kNoAnswer);
    }
    if (host) create();
    else find();
}

}  // namespace beyond::epic

namespace beyond {

bool epic_compiled() { return true; }
std::unique_ptr<Meeting> epic_meeting(const std::string& file) { return std::make_unique<epic::EpicMeeting>(file); }

}  // namespace beyond

#endif
