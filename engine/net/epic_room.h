// A single platform and device. An invitation may end with a service call still in flight.
#pragma once

#ifdef BEYOND_EOS

#include "net/epic.h"
#include "net/epic_sdk.h"

#include <deque>

namespace beyond::epic {

using State = Meeting::State;
using Why = Meeting::Why;
using Code = Meeting::Code;
using Result = EOS_EResult;

struct Room {
    explicit Room(const std::string& path) : file(path) {}
    ~Room();

    Sdk& sdk = library();
    std::string file;
    EOS_HPlatform platform = nullptr;
    EOS_HConnect connect = nullptr;
    EOS_HLobby lobbies = nullptr;
    EOS_HP2P p2p = nullptr;
    EOS_ProductUserId me = nullptr, peer = nullptr, early_request = nullptr;
    EOS_HLobbySearch search = nullptr;
    EOS_NotificationId renew = 0, status = 0, member = 0, request = 0, established = 0, closed = 0;
    EOS_P2P_SocketId socket{EOS_P2P_SOCKETID_API_LATEST, "Beyond"};

    State state = State::kOff;
    Why why = Why::kNothing;
    Code code{};
    std::string name, other, lobby;
    bool host = false, taken = false, relay = false;
    bool starting = false, busy = false, retiring = false, renewing = false;
    bool any_version = false;
    int attempts = 0;
    double now = -1, began = 0, deadline = 0, again = 0, heard = 0;
    uint64_t generation = 0;
    std::deque<std::vector<uint8_t>> packets;

    void start(State first, Code things, const std::string& player);
    void step(double seconds);
    void stop(Why reason = Why::kNothing);
    bool finished(Result result);
    void fail(Result result);
    void begin();
    void login();
    void ready(EOS_ProductUserId user);
    void create();
    void publish();
    void find();
    void found();
    void enter(EOS_HLobbyDetails details);
    void depart();
    void departed(Result result);
    void changed(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo& event);
    void watch();
    void unwatch();
    void accept_request();
    void greet();
    void answer(bool yes);
    void disconnect();
    void send(const uint8_t* bytes, size_t size, bool control);
    void receive();
    void handshake(const uint8_t* bytes, size_t size);
};

inline Room& room(void* context) { return *static_cast<Room*>(context); }

}  // namespace beyond::epic

#endif
