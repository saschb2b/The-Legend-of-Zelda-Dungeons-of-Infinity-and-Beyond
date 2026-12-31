#include "net/epic_open.h"

#ifdef BEYOND_EOS

#include <cstring>
#include <memory>

namespace beyond::epic {
namespace {

OpenDungeon& open_room(void* context) { return *static_cast<OpenDungeon*>(context); }

}  // namespace

bool OpenDungeon::enter(unsigned row, uint32_t region, bool consent, bool willing) {
    if (!consent || phase_ != Phase::kOff || row >= std::size(dungeon::kRows) ||
        !device_.me || !device_.lobby.empty() || !device_.sdk.LobbySearch_SetLobbyId || !device_.sdk.Lobby_PromoteMember) return false;
    EOS_P2P_SetRelayControlOptions control{};
    control.ApiVersion = EOS_P2P_SETRELAYCONTROL_API_LATEST;
    control.RelayControl = EOS_ERelayControl::EOS_RC_ForceRelays;
    if (device_.sdk.P2P_SetRelayControl(device_.p2p, &control) != Result::EOS_Success) {
        phase_ = Phase::kUnavailable;
        return false;
    }
    willing_ = willing;
    bucket_ = "BeyondOpen1-" + std::to_string(region) + "-" + std::to_string(device_.rules);
    name_ = bucket_ + "-" + dungeon::kRows[row];
    if (!willing_) {
        find();
        return true;
    }
    EOS_Lobby_CreateLobbyOptions create{};
    create.ApiVersion = EOS_LOBBY_CREATELOBBY_API_LATEST;
    create.LocalUserId = device_.me;
    create.MaxLobbyMembers = dungeon::kSeats;
    create.BucketId = bucket_.c_str();
    create.LobbyId = name_.c_str();
    create.bDisableHostMigration = EOS_FALSE;
    create.PermissionLevel = EOS_ELobbyPermissionLevel::EOS_LPL_INVITEONLY;
    phase_ = Phase::kCreating;
    device_.sdk.Lobby_CreateLobby(device_.lobbies, &create, this, [](const EOS_Lobby_CreateLobbyCallbackInfo* event) {
        auto& self = open_room(event->ClientData);
        if (event->ResultCode == Result::EOS_Lobby_LobbyAlreadyExists) return self.find();
        if (event->ResultCode != Result::EOS_Success || !event->LobbyId || self.name_ != event->LobbyId) return self.fail(event->ResultCode);
        self.creator_ = true;
        self.phase_ = Phase::kConfirming;
    });
    return true;
}

void OpenDungeon::fail(Result result) {
    player.offline();
    phase_ = result == Result::EOS_Lobby_TooManyPlayers ? Phase::kFull : Phase::kUnavailable;
}

void OpenDungeon::find() {
    ++searches_;
    EOS_Lobby_CreateLobbySearchOptions options{};
    options.ApiVersion = EOS_LOBBY_CREATELOBBYSEARCH_API_LATEST;
    options.MaxResults = 1;
    auto& sdk = device_.sdk;
    auto result = sdk.Lobby_CreateLobbySearch(device_.lobbies, &options, &search_);
    if (result != Result::EOS_Success) return fail(result);
    EOS_LobbySearch_SetLobbyIdOptions exact{};
    exact.ApiVersion = EOS_LOBBYSEARCH_SETLOBBYID_API_LATEST;
    exact.LobbyId = name_.c_str();
    result = sdk.LobbySearch_SetLobbyId(search_, &exact);
    if (result != Result::EOS_Success) return found(result);
    EOS_LobbySearch_FindOptions query{};
    query.ApiVersion = EOS_LOBBYSEARCH_FIND_API_LATEST;
    query.LocalUserId = device_.me;
    phase_ = Phase::kLooking;
    sdk.LobbySearch_Find(search_, &query, this, [](const EOS_LobbySearch_FindCallbackInfo* event) {
        open_room(event->ClientData).found(event->ResultCode);
    });
}

void OpenDungeon::found(Result result) {
    auto& sdk = device_.sdk;
    EOS_HLobbyDetails details = nullptr;
    if (result == Result::EOS_Success) {
        EOS_LobbySearch_CopySearchResultByIndexOptions copy{};
        copy.ApiVersion = EOS_LOBBYSEARCH_COPYSEARCHRESULTBYINDEX_API_LATEST;
        result = sdk.LobbySearch_CopySearchResultByIndex(search_, &copy, &details);
    }
    sdk.LobbySearch_Release(search_);
    search_ = nullptr;
    if (result == Result::EOS_NotFound && searches_ == 1) {
        // A winning creator may still be preparing the room. Keep the same ID.
        phase_ = Phase::kRetry;
        waiting_ = 0;
        return;
    }
    if (result != Result::EOS_Success) return fail(result);
    EOS_LobbyDetails_CopyInfoOptions read{};
    read.ApiVersion = EOS_LOBBYDETAILS_COPYINFO_API_LATEST;
    EOS_LobbyDetails_Info* info = nullptr;
    result = sdk.LobbyDetails_CopyInfo(details, &read, &info);
    if (result == Result::EOS_Success) {
        if (!info->LobbyId || name_ != info->LobbyId || !info->BucketId || bucket_ != info->BucketId ||
            !info->bAllowHostMigration || !info->LobbyOwnerUserId || info->MaxMembers != dungeon::kSeats ||
            info->bRTCRoomEnabled || info->bPresenceEnabled) result = Result::EOS_InvalidParameters;
        else if (!info->AvailableSlots) result = Result::EOS_Lobby_TooManyPlayers;
        sdk.LobbyDetails_Info_Release(info);
    }
    if (result == Result::EOS_Success) {
        EOS_Lobby_JoinLobbyOptions join{};
        join.ApiVersion = EOS_LOBBY_JOINLOBBY_API_LATEST;
        join.LocalUserId = device_.me;
        join.LobbyDetailsHandle = details;
        phase_ = Phase::kJoining;
        sdk.Lobby_JoinLobby(device_.lobbies, &join, this, [](const EOS_Lobby_JoinLobbyCallbackInfo* event) {
            auto& self = open_room(event->ClientData);
            if (event->ResultCode != Result::EOS_Success || !event->LobbyId || self.name_ != event->LobbyId) return self.fail(event->ResultCode);
            self.phase_ = Phase::kConfirming;
        });
    } else fail(result);
    sdk.LobbyDetails_Release(details);
}

void OpenDungeon::changed(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo& event) {
    if (!event.LobbyId || name_ != event.LobbyId || (phase_ != Phase::kPlaying && phase_ != Phase::kPublishing && phase_ != Phase::kConfirming)) return;
    ++epoch_;
    player.offline();
    relayed_.clear();
    using Change = EOS_ELobbyMemberStatus;
    const auto status = event.CurrentStatus;
    const bool lost = status == Change::EOS_LMS_CLOSED || (event.TargetUserId == device_.me &&
        (status == Change::EOS_LMS_KICKED || status == Change::EOS_LMS_LEFT || status == Change::EOS_LMS_DISCONNECTED));
    phase_ = lost ? Phase::kUnavailable : Phase::kConfirming;
}

dungeon::Id OpenDungeon::lookup(EOS_ProductUserId user) const {
    for (const auto& entry : users_) if (entry.second == user) return entry.first;
    return 0;
}

bool OpenDungeon::confirm(const dungeon::Membership& roster, const Users& users, EOS_ProductUserId owner) {
    if (phase_ != Phase::kConfirming || !owner || !users.count(roster.owner) || users.at(roster.owner) != owner ||
        users.size() != roster.members.size() || (creator_ && !player.local() && owner != device_.me)) return false;
    std::set<EOS_ProductUserId> present;
    dungeon::Id local = 0;
    for (const auto& entry : users) {
        if (!entry.first || !entry.second || !roster.members.count(entry.first) || !present.insert(entry.second).second) return false;
        if (entry.second == device_.me) local = entry.first;
    }
    if (!local || roster.members.at(local).willing != willing_) return false;
    if (owner == device_.me) {
        if (!willing_) return false;
        users_ = users;
        publish(roster, local);
        return phase_ == Phase::kPublishing || phase_ == Phase::kPlaying;
    }
    if (!player.notice(roster, local)) return false;
    users_ = users;
    phase_ = Phase::kPlaying;
    waiting_ = 0;
    return true;
}

// The confirmation belongs to one membership change. A callback for an older roster
// cannot wake up a displaced host, even if it arrives after the next promotion.
void OpenDungeon::publish(const dungeon::Membership& roster, dungeon::Id local) {
    auto& sdk = device_.sdk;
    EOS_Lobby_UpdateLobbyModificationOptions edit{};
    edit.ApiVersion = EOS_LOBBY_UPDATELOBBYMODIFICATION_API_LATEST;
    edit.LocalUserId = device_.me;
    edit.LobbyId = name_.c_str();
    EOS_HLobbyModification changes = nullptr;
    Result result = sdk.Lobby_UpdateLobbyModification(device_.lobbies, &edit, &changes);
    if (result != Result::EOS_Success) return fail(result);
    EOS_Lobby_AttributeData stamp{};
    stamp.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
    stamp.Key = "OPEN_TERM";
    stamp.ValueType = EOS_ELobbyAttributeType::EOS_AT_INT64;
    stamp.Value.AsInt64 = roster.term;
    EOS_LobbyModification_AddAttributeOptions add{};
    add.ApiVersion = EOS_LOBBYMODIFICATION_ADDATTRIBUTE_API_LATEST;
    add.Attribute = &stamp;
    add.Visibility = EOS_ELobbyAttributeVisibility::EOS_LAT_PRIVATE;
    result = sdk.LobbyModification_AddAttribute(changes, &add);
    EOS_LobbyModification_SetPermissionLevelOptions show{};
    show.ApiVersion = EOS_LOBBYMODIFICATION_SETPERMISSIONLEVEL_API_LATEST;
    show.PermissionLevel = EOS_ELobbyPermissionLevel::EOS_LPL_PUBLICADVERTISED;
    if (result == Result::EOS_Success) result = sdk.LobbyModification_SetPermissionLevel(changes, &show);
    if (result == Result::EOS_Success) {
        EOS_Lobby_UpdateLobbyOptions options{};
        options.ApiVersion = EOS_LOBBY_UPDATELOBBY_API_LATEST;
        options.LobbyModificationHandle = changes;
        phase_ = Phase::kPublishing;
        struct Update {
            OpenDungeon& room;
            unsigned epoch;
            dungeon::Membership roster;
            dungeon::Id local;
        };
        sdk.Lobby_UpdateLobby(device_.lobbies, &options, new Update{*this, ++epoch_, roster, local},
            [](const EOS_Lobby_UpdateLobbyCallbackInfo* event) {
                std::unique_ptr<Update> update(static_cast<Update*>(event->ClientData));
                auto& self = update->room;
                if (self.epoch_ != update->epoch || self.phase_ != Phase::kPublishing) return;
                if (event->ResultCode != Result::EOS_Success || !event->LobbyId || self.name_ != event->LobbyId ||
                    !self.player.notice(update->roster, update->local)) return self.fail(event->ResultCode);
                self.phase_ = Phase::kPlaying;
                self.waiting_ = 0;
            });
    } else fail(result);
    sdk.LobbyModification_Release(changes);
}

bool OpenDungeon::requested(const EOS_P2P_OnIncomingConnectionRequestInfo& event) {
    if (phase_ != Phase::kPlaying || event.LocalUserId != device_.me || !event.SocketId ||
        std::strcmp(event.SocketId->SocketName, socket_.SocketName) != 0) return false;
    const auto other = lookup(event.RemoteUserId);
    if (!other || other == player.local() || (!player.serving() && other != player.roster().owner)) return false;
    EOS_P2P_AcceptConnectionOptions accept{};
    accept.ApiVersion = EOS_P2P_ACCEPTCONNECTION_API_LATEST;
    accept.SocketId = &socket_;
    accept.LocalUserId = event.LocalUserId;
    accept.RemoteUserId = event.RemoteUserId;
    return device_.sdk.P2P_AcceptConnection(device_.p2p, &accept) == Result::EOS_Success;
}

bool OpenDungeon::established(const EOS_P2P_OnPeerConnectionEstablishedInfo& event) {
    if (phase_ != Phase::kPlaying || event.LocalUserId != device_.me || !event.SocketId ||
        std::strcmp(event.SocketId->SocketName, socket_.SocketName) != 0) return false;
    const auto other = lookup(event.RemoteUserId);
    if (!other || other == player.local() || (!player.serving() && other != player.roster().owner)) return false;
    if (event.NetworkType != EOS_ENetworkConnectionType::EOS_NCT_RelayedConnection) {
        relayed_.erase(other);
        EOS_P2P_CloseConnectionOptions close{};
        close.ApiVersion = EOS_P2P_CLOSECONNECTION_API_LATEST;
        close.LocalUserId = device_.me;
        close.RemoteUserId = event.RemoteUserId;
        close.SocketId = &socket_;
        device_.sdk.P2P_CloseConnection(device_.p2p, &close);
        return false;
    }
    relayed_.insert(other);
    return true;
}

void OpenDungeon::step(dungeon::Pose pose) {
    if (phase_ == Phase::kRetry) {
        if (++waiting_ >= 10 * dungeon::kSecond) {
            waiting_ = 0;
            find();
        }
        return;
    }
    if (phase_ != Phase::kPlaying) {
        if ((phase_ == Phase::kPublishing || phase_ == Phase::kConfirming) && ++waiting_ >= dungeon::kReturn)
            fail(Result::EOS_NoConnection);
        return;
    }
    constexpr uint8_t kChannel = 4;
    EOS_P2P_ReceivePacketOptions receive{};
    receive.ApiVersion = EOS_P2P_RECEIVEPACKET_API_LATEST;
    receive.LocalUserId = device_.me;
    receive.MaxDataSizeBytes = EOS_P2P_MAX_PACKET_SIZE;
    receive.RequestedChannel = &kChannel;
    for (int i = 0; i < 256; ++i) {
        EOS_ProductUserId from = nullptr;
        EOS_P2P_SocketId socket{};
        uint8_t channel = 0, bytes[EOS_P2P_MAX_PACKET_SIZE];
        uint32_t size = 0;
        if (device_.sdk.P2P_ReceivePacket(device_.p2p, &receive, &from, &socket, &channel, bytes, &size) != Result::EOS_Success) break;
        const auto who = lookup(from);
        if (relayed_.count(who) && size <= dungeon::kPacket && channel == kChannel && !std::strcmp(socket.SocketName, socket_.SocketName))
            player.receive(who, dungeon::Packet(bytes, bytes + size));
    }
    player.step(pose);
    for (const auto& mail : player.outgoing) {
        if (!relayed_.count(mail.first)) continue;
        EOS_P2P_SendPacketOptions options{};
        options.ApiVersion = EOS_P2P_SENDPACKET_API_LATEST;
        options.LocalUserId = device_.me;
        options.RemoteUserId = users_.at(mail.first);
        options.SocketId = &socket_;
        options.Channel = kChannel;
        options.Data = mail.second.data();
        options.DataLengthBytes = static_cast<uint32_t>(mail.second.size());
        const bool reliable = mail.second.front() == kPackedState;
        options.Reliability = reliable ? EOS_EPacketReliability::EOS_PR_ReliableOrdered : EOS_EPacketReliability::EOS_PR_UnreliableUnordered;
        if (device_.sdk.P2P_SendPacket(device_.p2p, &options) != Result::EOS_Success && reliable) {
            phase_ = Phase::kUnavailable;
            break;
        }
    }
    player.outgoing.clear();
    if (player.expired() || phase_ != Phase::kPlaying) fail(Result::EOS_NoConnection);
}

void OpenDungeon::pass() {
    const auto next = player.successor();
    if (!next || phase_ != Phase::kPlaying || !relayed_.count(next)) return;
    EOS_Lobby_PromoteMemberOptions promote{};
    promote.ApiVersion = EOS_LOBBY_PROMOTEMEMBER_API_LATEST;
    promote.LocalUserId = device_.me;
    promote.TargetUserId = users_.at(next);
    promote.LobbyId = name_.c_str();
    phase_ = Phase::kConfirming;
    player.offline();
    device_.sdk.Lobby_PromoteMember(device_.lobbies, &promote, this, [](const EOS_Lobby_PromoteMemberCallbackInfo* event) {
        if (event->ResultCode != Result::EOS_Success) open_room(event->ClientData).fail(event->ResultCode);
    });
}

void OpenDungeon::leave() {
    if (phase_ != Phase::kPlaying) return;
    if (player.serving() && player.roster().members.size() > 1) {
        player.retiring();
        return;
    }
    phase_ = Phase::kOff;
    player.offline();
    // Leaving the last member releases the ID. Never destroy a row while a join may be in flight.
    EOS_Lobby_LeaveLobbyOptions options{};
    options.ApiVersion = EOS_LOBBY_LEAVELOBBY_API_LATEST;
    options.LocalUserId = device_.me;
    options.LobbyId = name_.c_str();
    device_.sdk.Lobby_LeaveLobby(device_.lobbies, &options, this, [](const EOS_Lobby_LeaveLobbyCallbackInfo* event) {
        if (event->ResultCode != Result::EOS_Success) open_room(event->ClientData).fail(event->ResultCode);
    });
}

}  // namespace beyond::epic

#endif
