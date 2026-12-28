#include "net/epic_room.h"

#ifdef BEYOND_EOS

#include <cstring>

#include "core/log.h"

namespace beyond::epic {
namespace {

bool same_socket(const EOS_P2P_SocketId* socket) { return socket && std::strcmp(socket->SocketName, "Beyond") == 0; }

std::string checked_name(const std::string& text) {
    std::string result;
    for (char c : text) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_') result += c;
        if (result.size() == 12) break;
    }
    return result.empty() ? "Player" : result;
}

}  // namespace

void Room::watch() {
    EOS_Connect_AddNotifyAuthExpirationOptions expiry{};
    expiry.ApiVersion = EOS_CONNECT_ADDNOTIFYAUTHEXPIRATION_API_LATEST;
    renew = sdk.Connect_AddNotifyAuthExpiration(connect, &expiry, this, [](const EOS_Connect_AuthExpirationCallbackInfo* event) {
        Room& self = room(event->ClientData);
        if (!self.renewing && event->LocalUserId == self.me) {
            self.renewing = true;
            self.login();
        }
    });
    EOS_Connect_AddNotifyLoginStatusChangedOptions change{};
    change.ApiVersion = EOS_CONNECT_ADDNOTIFYLOGINSTATUSCHANGED_API_LATEST;
    status = sdk.Connect_AddNotifyLoginStatusChanged(connect, &change, this, [](const EOS_Connect_LoginStatusChangedCallbackInfo* event) {
        Room& self = room(event->ClientData);
        if (event->LocalUserId != self.me || event->CurrentStatus == EOS_ELoginStatus::EOS_LS_LoggedIn) return;
        if (self.state != State::kOff && self.state != State::kFailed) self.stop(Why::kNoConnection);
        self.me = nullptr;
    });

    EOS_Lobby_AddNotifyLobbyMemberStatusReceivedOptions members{};
    members.ApiVersion = EOS_LOBBY_ADDNOTIFYLOBBYMEMBERSTATUSRECEIVED_API_LATEST;
    member = sdk.Lobby_AddNotifyLobbyMemberStatusReceived(lobbies, &members, this, [](const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo* event) {
        room(event->ClientData).changed(*event);
    });
    EOS_P2P_AddNotifyPeerConnectionRequestOptions incoming{};
    incoming.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONREQUEST_API_LATEST;
    incoming.LocalUserId = me;
    incoming.SocketId = &socket;
    request = sdk.P2P_AddNotifyPeerConnectionRequest(p2p, &incoming, this, [](const EOS_P2P_OnIncomingConnectionRequestInfo* event) {
        Room& self = room(event->ClientData);
        if (self.lobby.empty() || event->LocalUserId != self.me || !same_socket(event->SocketId)) return;
        // The lobby and the socket may tell us in either order. Only accept the other member.
        if (self.host && !self.peer && self.state == State::kOpen) self.early_request = event->RemoteUserId;
        else if (self.peer && self.peer == event->RemoteUserId) self.accept_request();
    });
    EOS_P2P_AddNotifyPeerConnectionEstablishedOptions open{};
    open.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONESTABLISHED_API_LATEST;
    open.LocalUserId = me;
    open.SocketId = &socket;
    established = sdk.P2P_AddNotifyPeerConnectionEstablished(p2p, &open, this, [](const EOS_P2P_OnPeerConnectionEstablishedInfo* event) {
        Room& self = room(event->ClientData);
        if (event->RemoteUserId == self.peer && event->LocalUserId == self.me && same_socket(event->SocketId)) {
            self.relay = event->NetworkType == EOS_ENetworkConnectionType::EOS_NCT_RelayedConnection;
            log_line("Internet connection %s", self.relay ? "relayed" : "direct");
        }
    });
    EOS_P2P_AddNotifyPeerConnectionClosedOptions close{};
    close.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONCLOSED_API_LATEST;
    close.LocalUserId = me;
    close.SocketId = &socket;
    closed = sdk.P2P_AddNotifyPeerConnectionClosed(p2p, &close, this, [](const EOS_P2P_OnRemoteConnectionClosedInfo* event) {
        Room& self = room(event->ClientData);
        if (event->RemoteUserId != self.peer || event->LocalUserId != self.me || !same_socket(event->SocketId)) return;
        if (event->Reason != EOS_EConnectionClosedReason::EOS_CCR_ClosedByLocalUser && self.state == State::kTogether) self.stop(Why::kGone);
    });
}

void Room::accept_request() {
    EOS_P2P_AcceptConnectionOptions accept{};
    accept.ApiVersion = EOS_P2P_ACCEPTCONNECTION_API_LATEST;
    accept.LocalUserId = me;
    accept.RemoteUserId = peer;
    accept.SocketId = &socket;
    if (sdk.P2P_AcceptConnection(p2p, &accept) != Result::EOS_Success) stop(Why::kGone);
}

void Room::unwatch() {
    if (renew) sdk.Connect_RemoveNotifyAuthExpiration(connect, renew);
    if (status) sdk.Connect_RemoveNotifyLoginStatusChanged(connect, status);
    if (member) sdk.Lobby_RemoveNotifyLobbyMemberStatusReceived(lobbies, member);
    if (request) sdk.P2P_RemoveNotifyPeerConnectionRequest(p2p, request);
    if (established) sdk.P2P_RemoveNotifyPeerConnectionEstablished(p2p, established);
    if (closed) sdk.P2P_RemoveNotifyPeerConnectionClosed(p2p, closed);
    renew = status = member = request = established = closed = 0;
}

void Room::changed(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo& event) {
    using Change = EOS_ELobbyMemberStatus;
    if (retiring || lobby.empty() || !event.LobbyId || lobby != event.LobbyId) return;
    if (event.CurrentStatus == Change::EOS_LMS_JOINED) {
        if (host && !peer && event.TargetUserId != me && state == State::kOpen) {
            peer = event.TargetUserId;
            deadline = now + 15;
            // Only the guest opens the connection. Two simultaneous greetings can lose the relay.
            if (early_request == peer) accept_request();
            early_request = nullptr;
        }
        return;
    }
    if (event.TargetUserId == me && event.CurrentStatus == Change::EOS_LMS_KICKED) return stop(Why::kRefused);
    if (event.CurrentStatus == Change::EOS_LMS_CLOSED || event.TargetUserId == me) return stop(Why::kGone);
    if (event.TargetUserId != peer) return;
    if (!host || state == State::kTogether) return stop(Why::kGone);
    disconnect();
    state = State::kOpen;
    deadline = 0;
}

void Room::disconnect() {
    early_request = nullptr;
    if (peer) {
        EOS_P2P_CloseConnectionOptions options{};
        options.ApiVersion = EOS_P2P_CLOSECONNECTION_API_LATEST;
        options.LocalUserId = me;
        options.RemoteUserId = peer;
        options.SocketId = &socket;
        sdk.P2P_CloseConnection(p2p, &options);
        peer = nullptr;
    }
    packets.clear();
    other.clear();
}

void Room::send(const uint8_t* bytes, size_t size, bool control) {
    EOS_P2P_SendPacketOptions options{};
    options.ApiVersion = EOS_P2P_SENDPACKET_API_LATEST;
    options.LocalUserId = me;
    options.RemoteUserId = peer;
    options.SocketId = &socket;
    options.Channel = control ? 1 : 0;
    options.Data = bytes;
    options.DataLengthBytes = static_cast<uint32_t>(size);
    options.bAllowDelayedDelivery = EOS_TRUE;
    const bool reliable = control || bytes[0] == kPackedState;
    options.Reliability = reliable ? EOS_EPacketReliability::EOS_PR_ReliableOrdered : EOS_EPacketReliability::EOS_PR_UnreliableUnordered;
    if (sdk.P2P_SendPacket(p2p, &options) != Result::EOS_Success && reliable) stop(Why::kGone);
}

void Room::receive() {
    EOS_P2P_ReceivePacketOptions options{};
    options.ApiVersion = EOS_P2P_RECEIVEPACKET_API_LATEST;
    options.LocalUserId = me;
    options.MaxDataSizeBytes = EOS_P2P_MAX_PACKET_SIZE;
    uint8_t bytes[EOS_P2P_MAX_PACKET_SIZE];
    for (int i = 0; peer && i < 256; ++i) {
        EOS_ProductUserId sender = nullptr;
        EOS_P2P_SocketId from{};
        uint8_t channel = 0;
        uint32_t size = 0;
        if (sdk.P2P_ReceivePacket(p2p, &options, &sender, &from, &channel, bytes, &size) != Result::EOS_Success) break;
        if (sender != peer || !same_socket(&from) || lobby.empty()) continue;
        if (!size || size > 1100 || channel > 1) return stop(Why::kGone);
        if (channel == 1) handshake(bytes, size);
        else if (state == State::kTogether || (host && state == State::kJoining)) {
            // After our yes the first buttons may overtake the receipt on the control channel.
            if (packets.size() >= 2048) return stop(Why::kGone);
            heard = now;
            packets.emplace_back(bytes, bytes + size);
        }
    }
}

// Only the other member learns the name. The host waits for a receipt before sending the adventure.
void Room::greet() {
    const auto hello = "?" + checked_name(name);
    send(reinterpret_cast<const uint8_t*>(hello.data()), hello.size(), true);
}

void Room::answer(bool yes) {
    if (!host || state != State::kKnocking || !peer || busy) return;
    if (yes) {
        state = State::kJoining;
        deadline = now + 10;
        const uint8_t accept = '+';
        return send(&accept, 1, true);
    }
    EOS_Lobby_KickMemberOptions options{};
    options.ApiVersion = EOS_LOBBY_KICKMEMBER_API_LATEST;
    options.LobbyId = lobby.c_str();
    options.LocalUserId = me;
    options.TargetUserId = peer;
    busy = true;
    sdk.Lobby_KickMember(lobbies, &options, this, [](const EOS_Lobby_KickMemberCallbackInfo* event) {
        Room& self = room(event->ClientData);
        if (self.finished(event->ResultCode)) {
            self.disconnect();
            self.deadline = 0;
            self.state = State::kOpen;
        }
    });
}

void Room::handshake(const uint8_t* bytes, size_t size) {
    if (bytes[0] == '?' && size >= 2 && size <= 13 && other.empty()) {
        other = checked_name(std::string(reinterpret_cast<const char*>(bytes + 1), size - 1));
        if (host && state == State::kOpen) {
            state = State::kKnocking;
            deadline = 0;
            greet();
        }
        return;
    }
    if (state != State::kJoining || size != 1 || other.empty() || bytes[0] != (host ? '!' : '+')) return stop(Why::kGone);
    state = State::kTogether;
    deadline = 0;
    heard = now;
    if (!host) {
        const uint8_t received = '!';
        send(&received, 1, true);
    }
}

}  // namespace beyond::epic

#endif
