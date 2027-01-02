// Room owns the public game until all asynchronous callbacks have returned.
// Its private lobby, codes and wires stay idle. Only EOS can install a roster.
#pragma once

#ifdef BEYOND_EOS

#include "net/epic_room.h"
#include "net/open_game.h"

namespace beyond::epic {

class OpenDungeon final : public dungeon::OpenGame {
public:
    OpenDungeon(Room& device, bool willing);
    void begin();  // after consent and device login
    void pump();   // the meeting's clock, in seconds
    void changed(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo& event);
    void step(dungeon::Pose pose) override;
    void leave() override;
    void stop(Why reason);
    void shutdown();
    bool drained() const { return stopped && !busy_ && !joined_; }
    bool relayed(dungeon::Id who) const;
    bool handed_off() const { return handed_off_; }

private:
    using Users = std::map<dungeon::Id, EOS_ProductUserId>;
    Room& device_;
    const bool willing_;
    const unsigned seats_;
    const std::string bucket_;
    std::string lobby_;
    EOS_ProductUserId me_ = nullptr, promoted_ = nullptr;
    EOS_HLobbySearch search_ = nullptr;
    EOS_P2P_SocketId socket_{EOS_P2P_SOCKETID_API_LATEST, "BeyondOpen"};
    EOS_NotificationId updated_ = 0, member_ = 0, request_ = 0, established_ = 0, closed_ = 0, interrupted_ = 0;
    EOS_ERelayControl previous_{};
    bool forced_ = false, busy_ = false, joined_ = false, dirty_ = false, playing_ = false;
    bool founding_ = false, passing_ = false, handed_off_ = false;
    unsigned reserved_ = 0, searches_ = 0;
    uint32_t visit_ = 0, run_ = 0, stamped_ = 0;
    double deadline_ = 0, retry_ = 0, refresh_ = 0, publish_after_ = 0;
    dungeon::Pose last_pose_;
    Users users_;
    std::set<EOS_ProductUserId> lines_, relays_;

    void fail(Result result);
    void depart();
    bool completed(Result result);
    std::string name(unsigned slot) const;
    bool compatible(const EOS_LobbyDetails_Info& info) const;
    void find();
    void found(Result result);
    void create();
    void join(EOS_HLobbyDetails details);
    void admitted(Result result, const char* lobby, bool creator);

    // Every change of authority must be visible in the service before playing.
    void pause();
    void inspect();
    uint64_t attribute(EOS_HLobbyDetails details, const char* key, PairStage missing, EOS_ProductUserId user = nullptr) const;
    bool read(EOS_HLobbyDetails details, EOS_ProductUserId& owner, dungeon::Membership& roster,
              Users& users, uint32_t& leader, uint32_t& signature);
    void publish(const dungeon::Membership* roster, bool member);
    void install(const dungeon::Membership& roster, const Users& users, dungeon::Id local);
    void inherit(dungeon::Membership& roster, const Users& users, dungeon::Id local);
    void promote(EOS_ProductUserId next);

    bool watch();
    void unwatch();
    bool partner(EOS_ProductUserId user) const;
    void connect();
    void lost(EOS_ProductUserId user);
    void close(EOS_ProductUserId user);
    void accept(EOS_ProductUserId user);
    void established(const EOS_P2P_OnPeerConnectionEstablishedInfo& event);
    void receive();
    void send();
};

inline OpenDungeon& open_room(void* context) { return *static_cast<OpenDungeon*>(context); }

}  // namespace beyond::epic

#endif
