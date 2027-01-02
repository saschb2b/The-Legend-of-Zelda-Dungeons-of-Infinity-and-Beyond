// The only public topology is a star. A socket is usable only after the
// service names the member and the SDK confirms a relayed connection.
#include "net/epic_open.h"

#ifdef BEYOND_EOS

#include <algorithm>
#include <cstring>

namespace beyond::epic {
namespace {

constexpr uint8_t kChannel = 4;
bool ours(const EOS_P2P_SocketId* socket) {
    return socket && std::strncmp(socket->SocketName, "BeyondOpen", sizeof(socket->SocketName)) == 0;
}

}  // namespace

bool OpenDungeon::watch() {
    auto& sdk = device_.sdk;
    EOS_P2P_GetRelayControlOptions get{};
    get.ApiVersion = EOS_P2P_GETRELAYCONTROL_API_LATEST;
    auto result = sdk.P2P_GetRelayControl(device_.p2p, &get, &previous_);
    if (result != Result::EOS_Success) return device_.mismatch(PairStage::kReadRelay, result);
    EOS_P2P_SetRelayControlOptions control{};
    control.ApiVersion = EOS_P2P_SETRELAYCONTROL_API_LATEST;
    control.RelayControl = EOS_ERelayControl::EOS_RC_ForceRelays;
    result = sdk.P2P_SetRelayControl(device_.p2p, &control);
    if (result != Result::EOS_Success) return device_.mismatch(PairStage::kForceRelay, result);
    forced_ = true;
    EOS_ERelayControl actual{};
    result = sdk.P2P_GetRelayControl(device_.p2p, &get, &actual);
    if (result != Result::EOS_Success || actual != control.RelayControl) return device_.mismatch(PairStage::kVerifyRelay, result);
    device_.trace(PairStage::kOpenListeners);

    EOS_Lobby_AddNotifyLobbyUpdateReceivedOptions update{};
    update.ApiVersion = EOS_LOBBY_ADDNOTIFYLOBBYUPDATERECEIVED_API_LATEST;
    updated_ = sdk.Lobby_AddNotifyLobbyUpdateReceived(device_.lobbies, &update, this, [](const EOS_Lobby_LobbyUpdateReceivedCallbackInfo* event) {
        auto& self = open_room(event->ClientData);
        if (event->LobbyId && self.lobby_ == event->LobbyId) self.dirty_ = true;
    });
    EOS_Lobby_AddNotifyLobbyMemberUpdateReceivedOptions member{};
    member.ApiVersion = EOS_LOBBY_ADDNOTIFYLOBBYMEMBERUPDATERECEIVED_API_LATEST;
    member_ = sdk.Lobby_AddNotifyLobbyMemberUpdateReceived(device_.lobbies, &member, this,
        [](const EOS_Lobby_LobbyMemberUpdateReceivedCallbackInfo* event) {
            auto& self = open_room(event->ClientData);
            if (event->LobbyId && self.lobby_ == event->LobbyId) self.dirty_ = true;
        });

    EOS_P2P_AddNotifyPeerConnectionRequestOptions request{};
    request.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONREQUEST_API_LATEST;
    request.LocalUserId = me_;
    request.SocketId = &socket_;
    request_ = sdk.P2P_AddNotifyPeerConnectionRequest(device_.p2p, &request, this,
        [](const EOS_P2P_OnIncomingConnectionRequestInfo* event) {
            auto& self = open_room(event->ClientData);
            if (event->LocalUserId == self.me_ && ours(event->SocketId) && self.playing_ && self.partner(event->RemoteUserId))
                self.accept(event->RemoteUserId);
        });
    EOS_P2P_AddNotifyPeerConnectionEstablishedOptions open{};
    open.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONESTABLISHED_API_LATEST;
    open.LocalUserId = me_;
    open.SocketId = &socket_;
    established_ = sdk.P2P_AddNotifyPeerConnectionEstablished(device_.p2p, &open, this,
        [](const EOS_P2P_OnPeerConnectionEstablishedInfo* event) { open_room(event->ClientData).established(*event); });
    EOS_P2P_AddNotifyPeerConnectionInterruptedOptions interruption{};
    interruption.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONINTERRUPTED_API_LATEST;
    interruption.LocalUserId = me_;
    interruption.SocketId = &socket_;
    interrupted_ = sdk.P2P_AddNotifyPeerConnectionInterrupted(device_.p2p, &interruption, this,
        [](const EOS_P2P_OnPeerConnectionInterruptedInfo* event) {
            auto& self = open_room(event->ClientData);
            if (event->LocalUserId == self.me_ && ours(event->SocketId)) self.relays_.erase(event->RemoteUserId);
        });
    EOS_P2P_AddNotifyPeerConnectionClosedOptions closed{};
    closed.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONCLOSED_API_LATEST;
    closed.LocalUserId = me_;
    closed.SocketId = &socket_;
    closed_ = sdk.P2P_AddNotifyPeerConnectionClosed(device_.p2p, &closed, this,
        [](const EOS_P2P_OnRemoteConnectionClosedInfo* event) {
            auto& self = open_room(event->ClientData);
            if (event->LocalUserId != self.me_ || !ours(event->SocketId) ||
                event->Reason == EOS_EConnectionClosedReason::EOS_CCR_ClosedByLocalUser) return;
            self.lost(event->RemoteUserId);
        });
    return updated_ && member_ && request_ && established_ && interrupted_ && closed_;
}

void OpenDungeon::unwatch() {
    if (!forced_) return;
    auto& sdk = device_.sdk;
    if (updated_) sdk.Lobby_RemoveNotifyLobbyUpdateReceived(device_.lobbies, updated_);
    if (member_) sdk.Lobby_RemoveNotifyLobbyMemberUpdateReceived(device_.lobbies, member_);
    if (request_) sdk.P2P_RemoveNotifyPeerConnectionRequest(device_.p2p, request_);
    if (established_) sdk.P2P_RemoveNotifyPeerConnectionEstablished(device_.p2p, established_);
    if (interrupted_) sdk.P2P_RemoveNotifyPeerConnectionInterrupted(device_.p2p, interrupted_);
    if (closed_) sdk.P2P_RemoveNotifyPeerConnectionClosed(device_.p2p, closed_);
    while (!lines_.empty()) close(*lines_.begin());
    EOS_P2P_SetRelayControlOptions restore{};
    restore.ApiVersion = EOS_P2P_SETRELAYCONTROL_API_LATEST;
    restore.RelayControl = previous_;
    if (sdk.P2P_SetRelayControl(device_.p2p, &restore) != Result::EOS_Success) why = Why::kNoConnection;
    forced_ = false;
}

// The star: the owner has a line to everybody, and everybody else one to the owner.
bool OpenDungeon::partner(EOS_ProductUserId user) const {
    const auto& roster = player.roster();
    for (const auto& member : users_) {
        if (member.second == user) return user != me_ && (roster.owner == player.local() || member.first == roster.owner);
    }
    return false;
}

void OpenDungeon::connect() {
    const auto old = lines_;
    for (auto user : old) if (!partner(user)) close(user);
    for (const auto& member : users_) if (partner(member.second) && !lines_.count(member.second)) accept(member.second);
}

// Only whoever is at the other end notices. Everybody else plays on, and a second later the line is opened again.
void OpenDungeon::lost(EOS_ProductUserId user) {
    relays_.erase(user);
    if (!lines_.erase(user) || !playing_) return;
    const double again = device_.now + 1;
    if (refresh_ == 0 || refresh_ > again) refresh_ = again;
}

void OpenDungeon::close(EOS_ProductUserId user) {
    lines_.erase(user);
    relays_.erase(user);
    EOS_P2P_CloseConnectionOptions options{};
    options.ApiVersion = EOS_P2P_CLOSECONNECTION_API_LATEST;
    options.LocalUserId = me_;
    options.RemoteUserId = user;
    options.SocketId = &socket_;
    device_.sdk.P2P_CloseConnection(device_.p2p, &options);
}

// Explicit acceptance on both ends also works when a request beat the lobby
// notification. No speculative greeting, name or gameplay packet opens a line.
void OpenDungeon::accept(EOS_ProductUserId user) {
    if (stopped || !playing_ || !user || user == me_) return;
    EOS_P2P_AcceptConnectionOptions options{};
    options.ApiVersion = EOS_P2P_ACCEPTCONNECTION_API_LATEST;
    options.LocalUserId = me_;
    options.RemoteUserId = user;
    options.SocketId = &socket_;
    lines_.insert(user);
    const auto result = device_.sdk.P2P_AcceptConnection(device_.p2p, &options);
    if (result != Result::EOS_Success) {
        device_.trace(PairStage::kAccept, result);
        if (player.serving()) lost(user);
        else stop(Why::kNoConnection);
    }
}

void OpenDungeon::established(const EOS_P2P_OnPeerConnectionEstablishedInfo& event) {
    if (stopped || event.LocalUserId != me_ || !event.RemoteUserId || !ours(event.SocketId)) return;
    if (!lines_.count(event.RemoteUserId)) return close(event.RemoteUserId);
    if (event.NetworkType != EOS_ENetworkConnectionType::EOS_NCT_RelayedConnection) {
        device_.trace(PairStage::kRelay);
        close(event.RemoteUserId);
        return stop(Why::kNoConnection);
    }
    relays_.insert(event.RemoteUserId);
}

bool OpenDungeon::relayed(dungeon::Id who) const {
    auto user = users_.find(who);
    return playing_ && user != users_.end() && relays_.count(user->second);
}

void OpenDungeon::receive() {
    EOS_P2P_ReceivePacketOptions options{};
    options.ApiVersion = EOS_P2P_RECEIVEPACKET_API_LATEST;
    options.LocalUserId = me_;
    options.MaxDataSizeBytes = EOS_P2P_MAX_PACKET_SIZE;
    options.RequestedChannel = &kChannel;
    for (int i = 0; i < 256; ++i) {
        EOS_ProductUserId from = nullptr;
        EOS_P2P_SocketId socket{};
        uint8_t channel = 0, bytes[EOS_P2P_MAX_PACKET_SIZE];
        uint32_t size = 0;
        if (device_.sdk.P2P_ReceivePacket(device_.p2p, &options, &from, &socket, &channel, bytes, &size) != Result::EOS_Success) break;
        if (channel != kChannel || !ours(&socket) || size > dungeon::kPacket || !relays_.count(from)) continue;
        for (const auto& member : users_) {
            if (member.second != from) continue;
            player.receive(member.first, dungeon::Packet(bytes, bytes + size));
            break;
        }
    }
}

void OpenDungeon::send() {
    for (const auto& mail : player.outgoing) {
        if (!relayed(mail.first)) continue;
        EOS_P2P_SendPacketOptions options{};
        options.ApiVersion = EOS_P2P_SENDPACKET_API_LATEST;
        options.LocalUserId = me_;
        options.RemoteUserId = users_.at(mail.first);
        options.SocketId = &socket_;
        options.Channel = kChannel;
        options.Data = mail.second.data();
        options.DataLengthBytes = static_cast<uint32_t>(mail.second.size());
        options.bDisableAutoAcceptConnection = EOS_TRUE;
        const bool reliable = mail.second.front() == kPackedState;
        options.Reliability = reliable ? EOS_EPacketReliability::EOS_PR_ReliableOrdered : EOS_EPacketReliability::EOS_PR_UnreliableUnordered;
        const auto result = device_.sdk.P2P_SendPacket(device_.p2p, &options);
        if (result != Result::EOS_Success && (result == Result::EOS_NoConnection || reliable)) device_.trace(PairStage::kSend, result);
        // A full or broken line concerns one player. Whatever has to arrive there is sent again until it is answered.
        if (result == Result::EOS_NoConnection) {
            lost(options.RemoteUserId);
            close(options.RemoteUserId);
        }
    }
    player.outgoing.clear();
}

void OpenDungeon::step(dungeon::Pose pose) {
    if (!playing_ || stopped) return;
    receive();
    // The window, a pause and the loading screen still pump the service.
    // Their empty step must not take the hero out of an arena.
    if (pose.room || pose.x || pose.y || pose.facing || pose.frame) last_pose_ = pose;
    player.step(last_pose_);
    if (player.expired()) return stop(Why::kGone);
    if (player.overdue() && refresh_ == 0) refresh_ = std::max(device_.now, publish_after_);
    send();
    if (leaving && playing_) {
        const auto next = player.successor();
        if (next && relayed(next)) promote(users_.at(next));
    }
}

}  // namespace beyond::epic

#endif
