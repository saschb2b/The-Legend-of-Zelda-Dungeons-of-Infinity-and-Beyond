#include "net/epic_room.h"
#include "net/epic_open.h"

#ifdef BEYOND_EOS

#include <algorithm>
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
        if (self.dungeon || (self.state != State::kOff && self.state != State::kFailed)) self.stop(Why::kNoConnection);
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
        self.requested(event->RemoteUserId);
    });
    EOS_P2P_AddNotifyPeerConnectionEstablishedOptions open{};
    open.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONESTABLISHED_API_LATEST;
    open.LocalUserId = me;
    open.SocketId = &socket;
    established = sdk.P2P_AddNotifyPeerConnectionEstablished(p2p, &open, this, [](const EOS_P2P_OnPeerConnectionEstablishedInfo* event) {
        Room& self = room(event->ClientData);
        if (event->LocalUserId != self.me || !same_socket(event->SocketId)) return;
        if (auto* peer = self.find_peer(event->RemoteUserId)) {
            peer->relay = event->NetworkType == EOS_ENetworkConnectionType::EOS_NCT_RelayedConnection;
            log_line("Internet connection %s", peer->relay ? "relayed" : "direct");
        }
    });
    EOS_P2P_AddNotifyPeerConnectionClosedOptions close{};
    close.ApiVersion = EOS_P2P_ADDNOTIFYPEERCONNECTIONCLOSED_API_LATEST;
    close.LocalUserId = me;
    close.SocketId = &socket;
    closed = sdk.P2P_AddNotifyPeerConnectionClosed(p2p, &close, this, [](const EOS_P2P_OnRemoteConnectionClosedInfo* event) {
        Room& self = room(event->ClientData);
        if (event->LocalUserId != self.me || !same_socket(event->SocketId)) return;
        if (event->Reason == EOS_EConnectionClosedReason::EOS_CCR_ClosedByLocalUser) return;
        auto* peer = self.find_peer(event->RemoteUserId);
        if (peer && peer->state == State::kTogether) self.lost(*peer);
    });
}

Peer* Room::find_peer(EOS_ProductUserId id) {
    if (!id) return nullptr;
    for (auto& peer : peers) if (peer.id == id) return &peer;
    return nullptr;
}

void Room::requested(EOS_ProductUserId id) {
    if (!id || id == me) return;
    auto* peer = find_peer(id);
    if (!peer) {
        // The socket may speak first. Wait for the lobby to confirm membership.
        if (host && std::find(early.begin(), early.end(), id) == early.end()) {
            auto free = std::find(early.begin(), early.end(), nullptr);
            if (free != early.end()) *free = id;
            else {
                std::rotate(early.begin(), early.begin() + 1, early.end());
                early.back() = id;
            }
        }
        return;
    }
    EOS_P2P_AcceptConnectionOptions accept{};
    accept.ApiVersion = EOS_P2P_ACCEPTCONNECTION_API_LATEST;
    accept.LocalUserId = me;
    accept.RemoteUserId = id;
    accept.SocketId = &socket;
    if (sdk.P2P_AcceptConnection(p2p, &accept) != Result::EOS_Success) lost(*peer);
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
    if (dungeon) return dungeon->changed(event);
    if (retiring || lobby.empty() || !event.LobbyId || lobby != event.LobbyId) return;
    const auto id = event.TargetUserId;
    if (event.CurrentStatus == Change::EOS_LMS_JOINED) {
        if (!host || !id || id == me || find_peer(id)) return;
        for (size_t i = 1; i < static_cast<size_t>(most); ++i) {
            auto& peer = peers[i];
            if (peer.id || peer.state != State::kOff) continue;
            peer.id = id;
            peer.deadline = now + 15;
            // Only the guest opens the connection. Two simultaneous greetings can lose the relay.
            for (auto& request_id : early) {
                if (request_id != id) continue;
                request_id = nullptr;
                requested(id);
                break;
            }
            return;
        }
        return kick(id);
    }
    if (id == me && state != State::kTogether && event.CurrentStatus == Change::EOS_LMS_KICKED) return stop(Why::kRefused);
    if (event.CurrentStatus == Change::EOS_LMS_CLOSED || id == me) return stop(Why::kGone);
    for (auto& request_id : early) if (request_id == id) request_id = nullptr;
    auto* peer = find_peer(id);
    if (!peer) return;
    if (!host) return stop(Why::kGone);
    disconnect(*peer, true);
}

void Room::disconnect(Peer& peer, bool gone) {
    const auto id = peer.id;
    peer.id = nullptr;
    ++peer.generation;
    peer.deadline = peer.heard = 0;
    const bool admitted = peer.taken;
    peer.relay = peer.taken = false;
    peer.packets.clear();
    // Keep an admitted guest's place until the session has taken him out of the game.
    if (gone && admitted && peer.state == State::kTogether) peer.state = State::kFailed;
    else {
        peer.state = State::kOff;
        peer.name.clear();
    }
    if (!id) return;
    EOS_P2P_CloseConnectionOptions options{};
    options.ApiVersion = EOS_P2P_CLOSECONNECTION_API_LATEST;
    options.LocalUserId = me;
    options.RemoteUserId = id;
    options.SocketId = &socket;
    sdk.P2P_CloseConnection(p2p, &options);
}

void Room::lost(Peer& peer) {
    if (!host) return stop(Why::kGone);
    if (peer.id) kick(peer.id);
    disconnect(peer, true);
}

void Room::send(Peer& peer, const uint8_t* bytes, size_t size, bool control) {
    EOS_P2P_SendPacketOptions options{};
    options.ApiVersion = EOS_P2P_SENDPACKET_API_LATEST;
    options.LocalUserId = me;
    options.RemoteUserId = peer.id;
    options.SocketId = &socket;
    options.Channel = control ? 1 : 0;
    options.Data = bytes;
    options.DataLengthBytes = static_cast<uint32_t>(size);
    options.bAllowDelayedDelivery = EOS_TRUE;
    const bool reliable = control || bytes[0] == kPackedState;
    options.Reliability = reliable ? EOS_EPacketReliability::EOS_PR_ReliableOrdered : EOS_EPacketReliability::EOS_PR_UnreliableUnordered;
    if (sdk.P2P_SendPacket(p2p, &options) != Result::EOS_Success && reliable) lost(peer);
}

void Room::receive() {
    EOS_P2P_ReceivePacketOptions options{};
    options.ApiVersion = EOS_P2P_RECEIVEPACKET_API_LATEST;
    options.LocalUserId = me;
    options.MaxDataSizeBytes = EOS_P2P_MAX_PACKET_SIZE;
    uint8_t bytes[EOS_P2P_MAX_PACKET_SIZE];
    for (int i = 0; !lobby.empty() && i < 256; ++i) {
        EOS_ProductUserId sender = nullptr;
        EOS_P2P_SocketId from{};
        uint8_t channel = 0;
        uint32_t size = 0;
        if (sdk.P2P_ReceivePacket(p2p, &options, &sender, &from, &channel, bytes, &size) != Result::EOS_Success) break;
        auto* peer = find_peer(sender);
        if (!peer || !same_socket(&from)) continue;
        if (!size || size > 1100 || channel > 1) lost(*peer);
        else if (channel == 1) handshake(*peer, bytes, size);
        else if (peer->state == State::kTogether || (host && peer->state == State::kJoining)) {
            // After our yes the first buttons may overtake the receipt on the control channel.
            if (peer->packets.size() >= 2048) {
                lost(*peer);
                continue;
            }
            peer->heard = now;
            peer->packets.emplace_back(bytes, bytes + size);
        }
    }
}

void Room::greet(Peer& peer) {
    const auto hello = "?" + checked_name(name);
    send(peer, reinterpret_cast<const uint8_t*>(hello.data()), hello.size(), true);
}

void Room::answer(Peer& peer, bool yes) {
    if (!host || peer.state != State::kKnocking) return;
    if (!yes) return lost(peer);
    peer.state = State::kJoining;
    peer.deadline = now + 10;
    const uint8_t accept = '+';
    send(peer, &accept, 1, true);
}

void Room::kick(EOS_ProductUserId id) {
    EOS_Lobby_KickMemberOptions options{};
    options.ApiVersion = EOS_LOBBY_KICKMEMBER_API_LATEST;
    options.LobbyId = lobby.c_str();
    options.LocalUserId = me;
    options.TargetUserId = id;
    // The place can belong to somebody else when the answer comes.
    sdk.Lobby_KickMember(lobbies, &options, nullptr, [](const EOS_Lobby_KickMemberCallbackInfo* event) {
        if (event->ResultCode != Result::EOS_Success) log_line("Could not remove a lobby member.");
    });
}

void Room::handshake(Peer& peer, const uint8_t* bytes, size_t size) {
    if (bytes[0] == '?' && size >= 2 && size <= 13 && peer.name.empty()) {
        peer.name = checked_name(std::string(reinterpret_cast<const char*>(bytes + 1), size - 1));
        if (host) {
            ++peer.visit;
            peer.state = State::kKnocking;
            peer.deadline = now + 60;
            greet(peer);
        }
        return;
    }
    if (!host && peer.state == State::kJoining && size == 1 && bytes[0] == '=') return stop(Why::kFull);
    if (peer.state != State::kJoining || size != 1 || peer.name.empty() || bytes[0] != (host ? '!' : '+')) return lost(peer);
    peer.state = State::kTogether;
    peer.deadline = 0;
    peer.heard = now;
    if (!host) {
        state = State::kTogether;
        deadline = 0;
        const uint8_t received = '!';
        send(peer, &received, 1, true);
    }
}

}  // namespace beyond::epic

#endif
