#include "net/epic.h"

#ifndef BEYOND_EOS

#include <cstdio>

namespace beyond {
namespace {

struct EpicMeeting final : Meeting {
    State current = State::kOff;

    void step(double) override {}
    void invite(const std::string&, int, const Code*) override { current = State::kFailed; }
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
std::unique_ptr<Meeting> epic_meeting(const std::string&, uint32_t) { return std::make_unique<EpicMeeting>(); }

}  // namespace beyond

#else

#include "net/epic_room.h"
#include "net/epic_open.h"
#include "core/log.h"

#include <SDL_stdinc.h>
#include <string_view>
#include <utility>

namespace beyond::epic {
namespace {

struct EpicWire final : Wire {
    EpicWire(const std::shared_ptr<Room>& current, Peer& other) : link(current), peer(other), generation(peer.generation) {}

    std::shared_ptr<Room> link;
    Peer& peer;
    uint64_t generation;

    void step(double now) override {
        if (peer.generation == generation) link->step(now);
    }
    void send(const uint8_t* bytes, size_t size) override {
        if (state() != State::kClosed && bytes && size && size <= 1100) link->send(peer, bytes, size, false);
    }
    bool take(std::vector<uint8_t>& packet) override {
        if (state() == State::kClosed || peer.packets.empty()) return false;
        packet = std::move(peer.packets.front());
        peer.packets.pop_front();
        return true;
    }
    State state() const override {
        if (peer.generation != generation || peer.state != Meeting::State::kTogether) return State::kClosed;
        return link->now - peer.heard > 1 ? State::kSilent : State::kOpen;
    }
    // A picture can ask several times. One packet holds the steps since the last answer.
    double interval() const override { return 1.0 / 64; }
    bool relayed() const override { return peer.generation == generation && peer.relay; }
};

struct EpicMeeting final : Meeting {
    explicit EpicMeeting(std::shared_ptr<Room> room) : link(std::move(room)) {}
    ~EpicMeeting() override {
        if (in_dungeon()) link->dungeon->stop(Why::kNothing);
        leave();
    }

    std::shared_ptr<Room> link;

    bool can_open_dungeon() const override { return true; }
    bool in_dungeon() const override { return link->dungeon && !link->dungeon->stopped; }
    std::shared_ptr<dungeon::OpenGame> open_dungeon(bool consent, bool willing) override {
        if (!consent || link->starting || link->busy || link->retiring || !link->lobby.empty() ||
            (link->dungeon && !link->dungeon->drained()) || (link->state != State::kOff && link->state != State::kFailed)) return {};
        link->dungeon = std::make_shared<OpenDungeon>(*link, willing);
        link->state = State::kOff;
        link->why = Why::kNothing;
        link->starting = true;
        return link->dungeon;
    }
    void step(double now) override { link->step(now); }
    void invite(const std::string& name, int most, const Code* shared) override {
        link->most = most;
        link->shared = shared != nullptr;
        link->start(State::kAsking, shared ? *shared : Code{}, name);
    }
    void join(const Code& code, const std::string& name) override { link->start(State::kLooking, code, name); }
    void leave() override { if (!in_dungeon()) link->stop(); }
    Code code() const override { return link->code; }

    Peer* guest(int place) const {
        return link->host && place > 0 && place < link->most ? &link->peers[static_cast<size_t>(place)] : nullptr;
    }
    State state(int place) const override {
        const auto* peer = guest(place);
        return peer ? peer->state : State::kOff;
    }
    unsigned visit(int place) const override {
        const auto* peer = guest(place);
        return peer ? peer->visit : 0;
    }
    std::string friend_name(int place) const override {
        const auto* peer = guest(place);
        return peer ? peer->name : "";
    }
    void answer(int place, bool yes) override {
        if (auto* peer = guest(place)) link->answer(*peer, yes);
    }
    void full(int place) override {
        auto* peer = guest(place);
        if (!peer || peer->state != State::kKnocking) return;
        const uint8_t full = '=';
        link->send(*peer, &full, 1, true);
        if (!peer->id) return;
        peer->state = State::kOff;
        peer->deadline = link->now + 5;
    }
    void part(int place) override {
        if (auto* peer = guest(place)) {
            if (peer->id) link->kick(peer->id);
            link->disconnect(*peer);
        }
    }
    std::unique_ptr<Wire> take_wire(int place) override { return take(guest(place)); }
    std::unique_ptr<Wire> take(Peer* peer) {
        if (!peer || peer->state != State::kTogether || peer->taken) return {};
        peer->taken = true;
        return std::make_unique<EpicWire>(link, *peer);
    }

    // The guest knows only the host. A caller for two sees the first guest as before.
    Peer& other() const { return link->peers[link->host ? 1 : 0]; }
    void answer(bool yes) override { answer(1, yes); }
    State state() const override {
        if (!link->host || link->state != State::kOpen) return link->state;
        if (kWireVersion == 1 && other().state == State::kFailed) return State::kFailed;
        for (State active : {State::kTogether, State::kJoining, State::kKnocking}) {
            for (const auto& peer : link->peers) if (peer.state == active) return active;
        }
        return State::kOpen;
    }
    Why why() const override { return kWireVersion == 1 && other().state == State::kFailed ? Why::kGone : link->why; }
    std::string friend_name() const override { return other().name; }
    std::unique_ptr<Wire> take_wire() override { return take(&other()); }
};

}  // namespace

std::unique_ptr<Meeting> meeting(std::shared_ptr<Room> link) { return std::make_unique<EpicMeeting>(std::move(link)); }

Room::~Room() {
    if (dungeon) dungeon->shutdown();
    if (!platform) return;
    unwatch();
    if (search) sdk.LobbySearch_Release(search);
    sdk.Platform_Release(platform);
    sdk.stop_at_exit();
}

void Room::start(State first, Code things, const std::string& player) {
    if (dungeon && !dungeon->stopped) return;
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
    if (dungeon && dungeon->stopped) {
        if (!dungeon->drained()) return;
        dungeon.reset();
    }
    if (retiring || (starting && renewing)) return;
    if (starting) {
        starting = false;
        host = state == State::kAsking;
        any_version = false;
        attempts = 0;
        began = now;
        deadline = now + 30;
        begin();
    }
    if (dungeon) {
        if (deadline != 0 && now >= deadline) stop(Why::kNoAnswer);
        else dungeon->pump();
        return;
    }
    if (again != 0 && now >= again) {
        again = 0;
        find();
    }
    if (!lobby.empty()) receive();
    if (deadline != 0 && now >= deadline) stop(Why::kNoAnswer);
    // Packets gives a slow device longer for a new copy than for the next buttons. Leave that decision to it.
    for (auto& peer : peers) {
        if (peer.deadline != 0 && now >= peer.deadline) lost(peer);
        else if (peer.state == State::kTogether && now - peer.heard >= 30) lost(peer);
    }
}

void Room::stop(Why reason) {
    if (dungeon && !dungeon->stopped) {
        dungeon->stop(reason);
        reason = Why::kNothing;
    }
    state = reason == Why::kNothing ? State::kOff : State::kFailed;
    why = reason;
    starting = false;
    deadline = again = 0;
    retiring = true;
    early = {};
    for (auto& peer : peers) disconnect(peer);
    if (!busy) depart();
}

void Room::fail(Result result) {
    if (test_pair) pair_result = result;
    else log_line("Internet service error %s", sdk.EResult_ToString(result));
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
        trace(PairStage::kSettings);
        if (!settings.read(file)) return stop(Why::kNotInThisProgram);
        trace(PairStage::kLoad);
        if (!sdk.load()) return stop(sdk.lacks_runtime ? Why::kRuntime : Why::kNotInThisProgram);
        trace(PairStage::kPlatform);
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
    if (!dungeon && relay_only && std::string_view(relay_only) == "1") {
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
    trace(PairStage::kDevice);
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
    if (!renewing) {
        busy = true;
        trace(PairStage::kLogin);
    }
    sdk.Connect_Login(connect, &options, this, [](const EOS_Connect_LoginCallbackInfo* event) {
        Room& self = room(event->ClientData);
        if (self.renewing) {
            self.renewing = false;
            if (event->ResultCode != Result::EOS_Success || self.me != event->LocalUserId) {
                if (!self.retiring && (self.dungeon || (self.state != State::kOff && self.state != State::kFailed))) self.stop(Why::kNoConnection);
                self.me = nullptr;
            }
        } else if (event->ResultCode == Result::EOS_InvalidUser && !self.retiring) {
            EOS_Connect_CreateUserOptions user{};
            user.ApiVersion = EOS_CONNECT_CREATEUSER_API_LATEST;
            user.ContinuanceToken = event->ContinuanceToken;
            self.trace(PairStage::kCreateUser);
            self.sdk.Connect_CreateUser(self.connect, &user, &self, [](const EOS_Connect_CreateUserCallbackInfo* created) {
                Room& owner = room(created->ClientData);
                if (owner.finished(created->ResultCode)) owner.ready(created->LocalUserId);
            });
        } else if (self.finished(event->ResultCode)) self.ready(event->LocalUserId);
    });
}

void Room::ready(EOS_ProductUserId user) {
    me = user;
    if (!test_pair) log_line("Internet sign-in took %.3f s", now - began);
    trace(PairStage::kListeners);
    if (!member) watch();
    if (!member || !request || !established || !closed || !renew || !status) {
        unwatch();
        return stop(Why::kNoAnswer);
    }
    if (dungeon) {
        deadline = 0;
        dungeon->begin();
        return;
    }
    if (host) create();
    else find();
}

}  // namespace beyond::epic

namespace beyond {

bool epic_compiled() { return true; }
std::unique_ptr<Meeting> epic_meeting(const std::string& file, uint32_t rules) {
    auto room = std::make_shared<epic::Room>(file);
    room->rules = rules;
    return epic::meeting(room);
}

}  // namespace beyond

#endif
