// Exercise the SDK boundary, including the actual transport callbacks. Never load a
// runtime or log in. A fake device is its opaque user handle, only in this test.
#pragma once

#include <cstring>
#include <deque>
#include <functional>

#include "net/epic_open.h"
#include "tests/system_checks.h"

namespace beyond::epic::test {

struct OpenHub {
    dungeon::Lobby row;
    OpenDungeon::Users users;
    std::string name, bucket;
    unsigned creates = 0, finds = 0, joins = 0, passes = 0, closes = 0, packets = 0;
    bool full = false, delay = false, indexing = false;
    std::function<void()> pending;
};

struct OpenDevice {
    struct Letter {
        EOS_ProductUserId from;
        dungeon::Packet body;
    };
    OpenHub& hub;
    Sdk fake;
    Room link{"", fake};
    OpenDungeon game{link};
    dungeon::Id number = 0;
    std::deque<Letter> inbox;

    static OpenDevice& device(EOS_ProductUserId user) { return *reinterpret_cast<OpenDevice*>(user); }
    static OpenHub& service(EOS_HLobbySearch query) { return *reinterpret_cast<OpenHub*>(query); }
    void admit() {
        number = hub.row.join(reinterpret_cast<uintptr_t>(this), true);
        hub.users[number] = link.me;
    }
    explicit OpenDevice(OpenHub& service_hub) : hub(service_hub) {
        link.me = reinterpret_cast<EOS_ProductUserId>(this);
        link.lobbies = reinterpret_cast<EOS_HLobby>(&hub);
        link.rules = 25;
        fake.P2P_SetRelayControl = [](auto, const auto* options) {
            check(options->RelayControl == EOS_ERelayControl::EOS_RC_ForceRelays, "force relay before discovery");
            return Result::EOS_Success;
        };
        fake.Lobby_CreateLobby = [](auto, const auto* options, auto context, auto callback) {
            auto& guest = device(options->LocalUserId);
            auto& server = guest.hub;
            check(!options->bDisableHostMigration && !options->bEnableRTCRoom && !options->bPresenceEnabled &&
                !options->bAllowInvites && options->MaxLobbyMembers == 32 &&
                options->PermissionLevel == EOS_ELobbyPermissionLevel::EOS_LPL_INVITEONLY, "migration, 32 including owner, no social features");
            EOS_Lobby_CreateLobbyCallbackInfo event{};
            event.ClientData = context;
            if (server.creates++ == 0) {
                server.name = options->LobbyId;
                server.bucket = options->BucketId;
                guest.admit();
                event.ResultCode = Result::EOS_Success;
                event.LobbyId = server.name.c_str();
            } else {
                check(server.name == options->LobbyId && server.bucket == options->BucketId, "same row, same reservation");
                event.ResultCode = Result::EOS_Lobby_LobbyAlreadyExists;
            }
            callback(&event);
        };
        fake.Lobby_UpdateLobbyModification = [](auto, const auto* options, auto* changes) {
            auto& host = device(options->LocalUserId);
            if (host.number != host.hub.row.owner || host.hub.name != options->LobbyId) return Result::EOS_AccessDenied;
            *changes = reinterpret_cast<EOS_HLobbyModification>(&host);
            return Result::EOS_Success;
        };
        fake.LobbyModification_AddAttribute = [](auto changes, const auto* options) {
            auto& host = *reinterpret_cast<OpenDevice*>(changes);
            check(!std::strcmp(options->Attribute->Key, "OPEN_TERM") &&
                options->Attribute->Value.AsInt64 == host.hub.row.term &&
                options->Visibility == EOS_ELobbyAttributeVisibility::EOS_LAT_PRIVATE, "only the term, only for members");
            return Result::EOS_Success;
        };
        fake.LobbyModification_SetPermissionLevel = [](auto, const auto* options) {
            check(options->PermissionLevel == EOS_ELobbyPermissionLevel::EOS_LPL_PUBLICADVERTISED, "publish after admission");
            return Result::EOS_Success;
        };
        fake.LobbyModification_Release = [](auto) {};
        fake.Lobby_UpdateLobby = [](auto, const auto* options, auto context, auto callback) {
            auto& host = *reinterpret_cast<OpenDevice*>(options->LobbyModificationHandle);
            const auto update = [&host, context, callback] {
                EOS_Lobby_UpdateLobbyCallbackInfo event{};
                event.ClientData = context;
                event.ResultCode = Result::EOS_Success;
                event.LobbyId = host.hub.name.c_str();
                callback(&event);
            };
            if (host.hub.delay) host.hub.pending = update;
            else update();
        };
        fake.Lobby_CreateLobbySearch = [](auto server, const auto*, auto* search) {
            *search = reinterpret_cast<EOS_HLobbySearch>(server);
            return Result::EOS_Success;
        };
        fake.LobbySearch_SetLobbyId = [](auto search, const auto* options) {
            auto& row = service(search);
            check(row.name == options->LobbyId, "exact ID only after collision");
            ++row.finds;
            return Result::EOS_Success;
        };
        fake.LobbySearch_Find = [](auto, const auto*, auto context, auto callback) {
            EOS_LobbySearch_FindCallbackInfo event{};
            event.ClientData = context;
            event.ResultCode = Result::EOS_Success;
            callback(&event);
        };
        fake.LobbySearch_CopySearchResultByIndex = [](auto search, const auto*, auto* details) {
            if (service(search).indexing) return Result::EOS_NotFound;
            *details = reinterpret_cast<EOS_HLobbyDetails>(search);
            return Result::EOS_Success;
        };
        fake.LobbySearch_Release = [](auto) {};
        fake.LobbyDetails_CopyInfo = [](auto details, const auto*, auto* info) {
            auto& row = *reinterpret_cast<OpenHub*>(details);
            auto* data = new EOS_LobbyDetails_Info{};
            data->LobbyId = row.name.c_str();
            data->BucketId = row.bucket.c_str();
            data->bAllowHostMigration = EOS_TRUE;
            data->LobbyOwnerUserId = row.users.at(row.row.owner);
            data->MaxMembers = 32;
            data->AvailableSlots = row.full ? 0u : 32u - static_cast<unsigned>(row.users.size());
            *info = data;
            return Result::EOS_Success;
        };
        fake.LobbyDetails_Info_Release = [](auto* info) { delete info; };
        fake.LobbyDetails_Release = [](auto) {};
        fake.Lobby_JoinLobby = [](auto, const auto* options, auto context, auto callback) {
            auto& guest = device(options->LocalUserId);
            ++guest.hub.joins;
            guest.admit();
            EOS_Lobby_JoinLobbyCallbackInfo event{};
            event.ClientData = context;
            event.ResultCode = Result::EOS_Success;
            event.LobbyId = guest.hub.name.c_str();
            callback(&event);
        };
        fake.Lobby_PromoteMember = [](auto, const auto* options, auto context, auto callback) {
            auto& host = device(options->LocalUserId);
            auto& row = host.hub.row;
            ++host.hub.passes;
            check(row.promote(host.number, row.term, device(options->TargetUserId).number), "promote the loaded member");
            EOS_Lobby_PromoteMemberCallbackInfo event{};
            event.ClientData = context;
            event.ResultCode = Result::EOS_Success;
            callback(&event);
        };
        fake.Lobby_LeaveLobby = [](auto, const auto* options, auto context, auto callback) {
            auto& guest = device(options->LocalUserId);
            auto& row = guest.hub.row;
            row.depart(guest.number, row.members.at(guest.number).visit);
            guest.hub.users.erase(guest.number);
            EOS_Lobby_LeaveLobbyCallbackInfo event{};
            event.ClientData = context;
            event.ResultCode = Result::EOS_Success;
            callback(&event);
        };
        fake.P2P_AcceptConnection = [](auto, const auto* options) {
            check(!std::strcmp(options->SocketId->SocketName, "BeyondOpen"), "separate open socket");
            return Result::EOS_Success;
        };
        fake.P2P_CloseConnection = [](auto, const auto* options) {
            ++device(options->LocalUserId).hub.closes;
            return Result::EOS_Success;
        };
        fake.P2P_SendPacket = [](auto, const auto* options) {
            auto& target = device(options->RemoteUserId);
            const auto* data = static_cast<const uint8_t*>(options->Data);
            check(std::strcmp(options->SocketId->SocketName, "BeyondOpen") == 0 && options->Channel == 4 &&
                options->DataLengthBytes <= dungeon::kPacket && (data[0] == kPackedState) ==
                (options->Reliability == EOS_EPacketReliability::EOS_PR_ReliableOrdered), "separate channel, bounded packet, delivery class");
            target.inbox.push_back({options->LocalUserId, {data, data + options->DataLengthBytes}});
            ++target.hub.packets;
            return Result::EOS_Success;
        };
        fake.P2P_ReceivePacket = [](auto, const auto* options, auto* sender, auto* socket, auto* channel, auto* data, auto* size) {
            auto& target = device(options->LocalUserId);
            if (target.inbox.empty()) return Result::EOS_NotFound;
            const auto& letter = target.inbox.front();
            *sender = letter.from;
            *socket = EOS_P2P_SocketId{EOS_P2P_SOCKETID_API_LATEST, "BeyondOpen"};
            *channel = 4;
            *size = static_cast<uint32_t>(letter.body.size());
            std::memcpy(data, letter.body.data(), *size);
            target.inbox.pop_front();
            return Result::EOS_Success;
        };
    }

    bool connection(OpenDevice& other, bool relay) {
        EOS_P2P_SocketId socket{EOS_P2P_SOCKETID_API_LATEST, "BeyondOpen"};
        EOS_P2P_OnIncomingConnectionRequestInfo request{};
        request.SocketId = &socket;
        request.LocalUserId = link.me;
        request.RemoteUserId = other.link.me;
        if (!game.requested(request)) return false;
        EOS_P2P_OnPeerConnectionEstablishedInfo event{};
        event.SocketId = &socket;
        event.LocalUserId = link.me;
        event.RemoteUserId = other.link.me;
        if (relay) event.NetworkType = EOS_ENetworkConnectionType::EOS_NCT_RelayedConnection;
        return game.established(event);
    }
    void change(OpenDevice& other, EOS_ELobbyMemberStatus status) {
        EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo event{};
        event.LobbyId = hub.name.c_str();
        event.TargetUserId = other.link.me;
        event.CurrentStatus = status;
        game.changed(event);
        check(!game.player.serving(), "freeze before owner confirmation");
    }
    void confirm() {
        check(game.confirm(hub.row, hub.users, hub.users.at(hub.row.owner)), "service confirms ownership");
    }
};

inline void open_dungeon() {
    OpenHub service;
    OpenDevice host(service), friend1(service), extra(service), blocked(service);
    blocked.fake.P2P_SetRelayControl = [](auto, const auto*) { return Result::EOS_Disabled; };
    check(!blocked.game.enter(0, 0, true, true) && !host.game.enter(0, 0, false, true) && !service.creates, "consent and relay are required");
    check(host.game.enter(0, 0, true, true), "first arrival");
    service.delay = true;
    host.confirm();
    check(!host.game.player.serving(), "an owner notice alone cannot start the run");
    service.delay = false;
    service.indexing = true;
    check(friend1.game.enter(0, 0, true, true), "competing arrival");
    service.indexing = false;
    for (unsigned i = 1; i < 10 * dungeon::kSecond; ++i) friend1.game.step({});
    check(service.finds == 1 && !service.joins, "let the lobby appear before searching again");
    friend1.game.step({});
    check(service.finds == 2 && service.joins == 1, "retry the same name without another reservation");
    host.change(friend1, EOS_ELobbyMemberStatus::EOS_LMS_JOINED);
    service.pending();
    check(!host.game.player.serving(), "a late update cannot restart a stale roster");
    host.confirm();
    friend1.confirm();
    check(!host.connection(blocked, true), "no connection outside the confirmed membership");
    check(!host.connection(friend1, false) && service.closes == 1, "reject a direct route");
    check(host.connection(friend1, true) && friend1.connection(host, true), "relay established");
    service.full = true;
    check(extra.game.enter(0, 0, true, false) && extra.game.phase() == OpenDungeon::Phase::kFull && service.joins == 1 &&
        service.creates == 2 && service.finds == 3, "one reservation, no join on full, no unwilling creation");
    const auto play = [&]() {
        host.game.step({256, 96, 100});
        friend1.game.step({256, 64, 100});
    };
    for (int i = 0; i < 10; ++i) play();
    check(friend1.game.player.ask({dungeon::Act::kBreach, 0, 256, 4}), "open a path");
    for (int i = 0; i < 10; ++i) play();
    check(service.packets && friend1.game.player.answer() == 1 && host.game.player.view().routes.count(4), "guest action arrives via the SDK");
    host.game.leave();
    for (int i = 0; i < 5; ++i) play();
    host.game.pass();
    check(service.passes == 1 && !host.game.player.serving(), "old host stopped");
    for (auto* endpoint : {&host, &friend1}) {
        endpoint->change(friend1, EOS_ELobbyMemberStatus::EOS_LMS_PROMOTED);
        endpoint->confirm();
    }
    host.game.leave();
    friend1.change(host, EOS_ELobbyMemberStatus::EOS_LMS_LEFT);
    friend1.confirm();
    for (int i = 0; i < 6; ++i) friend1.game.step({256, 65, 101});
    check(friend1.game.player.serving() && friend1.game.player.view().routes.count(4), "a single survivor inherits the breach");
    friend1.game.leave();
    check(!service.row.run, "the last departure ends the run");
    OpenHub lost;
    OpenDevice alone(lost);
    check(alone.game.enter(0, 0, true, true), "candidate awaiting proof");
    lost.delay = true;
    alone.confirm();
    for (unsigned tick = 0; tick < dungeon::kReturn; ++tick) alone.game.step({});
    lost.pending();
    check(alone.game.phase() == OpenDungeon::Phase::kUnavailable && !alone.game.player.serving(), "no proof after timeout");
    std::puts("Open dungeon SDK mock: create race, exact lookup, consent, relay, full row, breach, promotion and empty row");
}

}  // namespace beyond::epic::test
