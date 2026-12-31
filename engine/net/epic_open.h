// Isolated open-dungeon bridge. No production entry point. The trial supplies an
// already authenticated device and drives the same C SDK callbacks as an Epic room.
// Keep the bridge and device alive until outstanding callbacks have finished.
#pragma once

#ifdef BEYOND_EOS

#include "net/epic_room.h"
#include "net/open_peer.h"

namespace beyond::epic {

class OpenDungeon {
public:
    explicit OpenDungeon(Room& device) : device_(device) {}
    enum class Phase { kOff, kCreating, kLooking, kRetry, kJoining, kConfirming, kPublishing, kPlaying, kFull, kUnavailable };
    using Users = std::map<dungeon::Id, EOS_ProductUserId>;

    bool enter(unsigned row, uint32_t region, bool consent, bool willing);
    void changed(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo& event);
    // Called with an authenticated service snapshot. A prospective host must also
    // complete its own lobby update before it can serve the snapshot.
    // Product user IDs remain in this table and never enter a checkpoint.
    bool confirm(const dungeon::Membership& roster, const Users& users, EOS_ProductUserId owner);
    bool requested(const EOS_P2P_OnIncomingConnectionRequestInfo& event);
    bool established(const EOS_P2P_OnPeerConnectionEstablishedInfo& event);
    void step(dungeon::Pose pose);
    void pass();
    void leave();
    Phase phase() const { return phase_; }
    const std::string& name() const { return name_; }
    const std::string& bucket() const { return bucket_; }
    dungeon::Peer player;

private:
    Room& device_;
    Phase phase_ = Phase::kOff;
    std::string name_, bucket_;
    EOS_HLobbySearch search_ = nullptr;
    EOS_P2P_SocketId socket_{EOS_P2P_SOCKETID_API_LATEST, "BeyondOpen"};
    Users users_;
    std::set<dungeon::Id> relayed_;
    bool willing_ = false, creator_ = false;
    unsigned epoch_ = 0, waiting_ = 0, searches_ = 0;
    void publish(const dungeon::Membership& roster, dungeon::Id local);

    void find();
    void found(Result result);
    void fail(Result result);
    dungeon::Id lookup(EOS_ProductUserId user) const;
};

}  // namespace beyond::epic

#endif
