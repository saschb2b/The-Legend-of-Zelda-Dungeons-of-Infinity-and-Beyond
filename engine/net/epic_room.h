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

// Place zero on a guest's device is its host. Only a host uses places one to three.
struct Peer {
    EOS_ProductUserId id = nullptr;
    State state = State::kOff;
    std::string name;
    unsigned visit = 0;
    uint64_t generation = 0;
    bool taken = false, relay = false;
    double deadline = 0, heard = 0;
    std::deque<std::vector<uint8_t>> packets;
};

class OpenDungeon;

struct Room {
    explicit Room(const std::string& path, Sdk& service = library()) : sdk(service), file(path) {}
    ~Room();

    std::string bucket() const;
    uint32_t rules = 0;
    Sdk& sdk;
    std::string file;
    EOS_HPlatform platform = nullptr;
    EOS_HConnect connect = nullptr;
    EOS_HLobby lobbies = nullptr;
    EOS_HP2P p2p = nullptr;
    EOS_ProductUserId me = nullptr;
    int most = 0;
    std::array<Peer, 4> peers;
    // One device, but never a private wire and a public dungeon at the same time.
    std::shared_ptr<OpenDungeon> dungeon;
    bool test_pair = false;  // test_net_epic only, separate discovery namespace and two places
    std::array<EOS_ProductUserId, 3> early{};
    EOS_HLobbySearch search = nullptr;
    EOS_NotificationId renew = 0, status = 0, member = 0, request = 0, established = 0, closed = 0;
    EOS_P2P_SocketId socket{EOS_P2P_SOCKETID_API_LATEST, "Beyond"};

    State state = State::kOff;
    Why why = Why::kNothing;
    Code code{};
    std::string name, lobby;
    bool host = false;
    bool starting = false, busy = false, retiring = false, renewing = false;
    bool any_version = false, shared = false;
    int attempts = 0;
    double now = -1, began = 0, deadline = 0, again = 0;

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
    Peer* find_peer(EOS_ProductUserId id);
    void requested(EOS_ProductUserId id);
    void greet(Peer& peer);
    void answer(Peer& peer, bool yes);
    void kick(EOS_ProductUserId id);
    void disconnect(Peer& peer, bool gone = false);
    void lost(Peer& peer);
    void send(Peer& peer, const uint8_t* bytes, size_t size, bool control);
    void receive();
    void handshake(Peer& peer, const uint8_t* bytes, size_t size);
};

std::unique_ptr<Meeting> meeting(std::shared_ptr<Room> link);

inline Room& room(void* context) { return *static_cast<Room*>(context); }

}  // namespace beyond::epic

#endif
