// The offline service stores only lobby attributes and membership. All game
// data must pass through the production P2P code, including checkpoint receipts.
#pragma once

#include <algorithm>
#include <cstring>
#include <deque>
#include <functional>
#include <utility>

#include "net/epic_open.h"
#include "net/invitation.h"
#include "net/session.h"
#include "tests/system_checks.h"

namespace beyond::epic::test {

using User = EOS_ProductUserId;
using Fields = std::map<std::string, int64_t>;
using Status = EOS_ELobbyMemberStatus;
using Relay = EOS_ERelayControl;
using Permission = EOS_ELobbyPermissionLevel;
using Route = EOS_ENetworkConnectionType;

struct Listing {
    std::string id, bucket;
    unsigned seats = 0;
    User owner = nullptr;
    bool advertised = false, invites = false, join_by_id = false;
    bool presence = false, rtc = false, from_search = false;
    Fields values;
    std::map<User, Fields> members;
};

struct OpenHub {
    std::map<std::string, Listing> rooms;
    unsigned creates = 0, finds = 0, joins = 0, passes = 0, closes = 0, packets = 0, users = 0;
    bool hidden = false, reject_relay = false, delay_create = false, delay_update = false;
    bool invites_on_publish = false, report_join_by_id = false;
    std::function<void()> pending;
};

struct OpenDevice {
    struct Letter {
        User from;
        dungeon::Packet body;
    };
    OpenHub& hub;
    Sdk fake;
    std::shared_ptr<Room> link = std::make_shared<Room>("", fake);
    Session session;
    std::shared_ptr<dungeon::OpenGame> game;
    User id = reinterpret_cast<User>(this);
    std::string number, bucket;
    std::vector<Listing> found;
    Listing* here = nullptr;
    Fields member_fields, lobby_fields;
    bool publishing = false, pending_invites = false, drop_copies = false;
    double now = 0;
    Relay relay = Relay::EOS_RC_AllowRelays;
    std::set<User> accepted;
    std::deque<Letter> inbox;
    std::function<void(User, Status)> status;
    std::function<void()> updated, logout;
    std::function<void(User)> member, request, interrupt, closed;
    Result refusal = Result::EOS_Success;  // what somebody hears who sends a packet here
    std::function<void(User, Route)> connected;

    template<class Handle> static OpenDevice& device(Handle handle) { return *reinterpret_cast<OpenDevice*>(handle); }
    static Listing& listing(EOS_HLobbyDetails details) { return *reinterpret_cast<Listing*>(details); }
    static bool ours(const EOS_P2P_SocketId* socket) { return socket && !std::strcmp(socket->SocketName, "BeyondOpen"); }

    explicit OpenDevice(OpenHub& service) : hub(service), number("local" + std::to_string(++service.users)) {
        // A pre-authenticated device. Opening the test must never try to load the SDK.
        link->platform = reinterpret_cast<EOS_HPlatform>(this);
        link->lobbies = reinterpret_cast<EOS_HLobby>(this);
        link->connect = reinterpret_cast<EOS_HConnect>(this);
        link->p2p = reinterpret_cast<EOS_HP2P>(this);
        link->me = id;
        link->rules = 25;
        session.use(invitation(epic_meeting("missing-file-for-epic-test.ini"), meeting(link)));
        fake.Platform_Tick = [](auto) {};
        fake.ProductUserId_ToString = [](auto user, auto* text, auto* size) {
            const auto& value = device(user).number;
            if (*size <= static_cast<int32_t>(value.size())) return Result::EOS_LimitExceeded;
            std::memcpy(text, value.c_str(), value.size() + 1);
            *size = static_cast<int32_t>(value.size() + 1);
            return Result::EOS_Success;
        };
        notifications();
        searches();
        lobbies();
        snapshots();
        transport();
    }

    ~OpenDevice() {
        if (link->dungeon) link->dungeon->stop(Why::kNothing);
        link->platform = nullptr;  // no platform was initialized
    }

    void enter(bool willing = true) {
        game = session.open_dungeon(true, willing);
        check(game != nullptr && !session.active() && !session.allowed(), "public game separate from private consent and wires");
    }

    void step() {
        session.step(now += 1.0 / 60);
        if (game) game->step({dungeon::kRooms, 80, 90});
    }

    // The line between these two times out, and both hear of it.
    void cut(OpenDevice& other) {
        accepted.erase(other.id);
        other.accepted.erase(id);
        closed(other.id);
        other.closed(id);
    }

    void gone(User successor = nullptr) {
        auto* room = here;
        if (!room) return;
        const auto key = room->id;
        room->members.erase(id);
        if (room->owner == id) {
            room->owner = successor ? successor : room->members.empty() ? nullptr : room->members.begin()->first;
            if (room->owner) for (const auto& entry : room->members) device(entry.first).status(room->owner, Status::EOS_LMS_PROMOTED);
        }
        for (const auto& entry : room->members) device(entry.first).status(id, Status::EOS_LMS_DISCONNECTED);
        if (game && !game->stopped) status(id, Status::EOS_LMS_DISCONNECTED);
        here = nullptr;
        if (room->members.empty()) hub.rooms.erase(key);
    }

    void notifications() {
        fake.Connect_AddNotifyAuthExpiration = [](auto, const auto*, auto, auto) { return EOS_NotificationId{1}; };
        fake.Connect_AddNotifyLoginStatusChanged = [](auto handle, const auto*, auto context, auto callback) {
            auto& target = device(handle);
            target.logout = [context, callback, &target] {
                EOS_Connect_LoginStatusChangedCallbackInfo event{};
                event.ClientData = context;
                event.LocalUserId = target.id;
                event.CurrentStatus = EOS_ELoginStatus::EOS_LS_NotLoggedIn;
                callback(&event);
            };
            return EOS_NotificationId{2};
        };
        fake.Lobby_AddNotifyLobbyMemberStatusReceived = [](auto handle, const auto*, auto context, auto callback) {
            auto& target = device(handle);
            target.status = [context, callback, &target](User who, Status change) {
                EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo event{};
                event.ClientData = context;
                event.LobbyId = target.here->id.c_str();
                event.TargetUserId = who;
                event.CurrentStatus = change;
                callback(&event);
            };
            return EOS_NotificationId{3};
        };
        fake.Lobby_AddNotifyLobbyUpdateReceived = [](auto handle, const auto*, auto context, auto callback) {
            auto& target = device(handle);
            target.updated = [context, callback, &target] {
                EOS_Lobby_LobbyUpdateReceivedCallbackInfo event{};
                event.ClientData = context;
                event.LobbyId = target.here->id.c_str();
                callback(&event);
            };
            return EOS_NotificationId{4};
        };
        fake.Lobby_AddNotifyLobbyMemberUpdateReceived = [](auto handle, const auto*, auto context, auto callback) {
            auto& target = device(handle);
            target.member = [context, callback, &target](User who) {
                EOS_Lobby_LobbyMemberUpdateReceivedCallbackInfo event{};
                event.ClientData = context;
                event.LobbyId = target.here->id.c_str();
                event.TargetUserId = who;
                callback(&event);
            };
            return EOS_NotificationId{5};
        };
        fake.Lobby_RemoveNotifyLobbyUpdateReceived = [](auto handle, auto) { device(handle).updated = {}; };
        fake.Lobby_RemoveNotifyLobbyMemberUpdateReceived = [](auto handle, auto) { device(handle).member = {}; };
        fake.P2P_AddNotifyPeerConnectionRequest = [](auto handle, const auto* options, auto context, auto callback) {
            auto& target = device(handle);
            if (ours(options->SocketId)) target.request = [context, callback, &target](User who) {
                EOS_P2P_SocketId socket{EOS_P2P_SOCKETID_API_LATEST, "BeyondOpen"};
                EOS_P2P_OnIncomingConnectionRequestInfo event{};
                event.ClientData = context;
                event.LocalUserId = target.id;
                event.RemoteUserId = who;
                event.SocketId = &socket;
                callback(&event);
            };
            return EOS_NotificationId{6};
        };
        fake.P2P_AddNotifyPeerConnectionEstablished = [](auto handle, const auto* options, auto context, auto callback) {
            auto& target = device(handle);
            if (ours(options->SocketId)) target.connected = [context, callback, &target](User who, Route type) {
                EOS_P2P_SocketId socket{EOS_P2P_SOCKETID_API_LATEST, "BeyondOpen"};
                EOS_P2P_OnPeerConnectionEstablishedInfo event{};
                event.ClientData = context;
                event.LocalUserId = target.id;
                event.RemoteUserId = who;
                event.SocketId = &socket;
                event.NetworkType = type;
                callback(&event);
            };
            return EOS_NotificationId{7};
        };
        fake.P2P_AddNotifyPeerConnectionInterrupted = [](auto handle, const auto*, auto context, auto callback) {
            auto& target = device(handle);
            target.interrupt = [context, callback, &target](User who) {
                EOS_P2P_SocketId socket{EOS_P2P_SOCKETID_API_LATEST, "BeyondOpen"};
                EOS_P2P_OnPeerConnectionInterruptedInfo event{};
                event.ClientData = context;
                event.LocalUserId = target.id;
                event.RemoteUserId = who;
                event.SocketId = &socket;
                callback(&event);
            };
            return EOS_NotificationId{8};
        };
        fake.P2P_AddNotifyPeerConnectionClosed = [](auto handle, const auto*, auto context, auto callback) {
            auto& target = device(handle);
            target.closed = [context, callback, &target](User who) {
                EOS_P2P_SocketId socket{EOS_P2P_SOCKETID_API_LATEST, "BeyondOpen"};
                EOS_P2P_OnRemoteConnectionClosedInfo event{};
                event.ClientData = context;
                event.LocalUserId = target.id;
                event.RemoteUserId = who;
                event.SocketId = &socket;
                event.Reason = EOS_EConnectionClosedReason::EOS_CCR_TimedOut;
                callback(&event);
            };
            return EOS_NotificationId{9};
        };
        fake.P2P_RemoveNotifyPeerConnectionClosed = [](auto handle, auto) { device(handle).closed = {}; };
        fake.P2P_RemoveNotifyPeerConnectionInterrupted = [](auto handle, auto) { device(handle).interrupt = {}; };
        fake.P2P_RemoveNotifyPeerConnectionEstablished = [](auto handle, auto) { device(handle).connected = {}; };
        fake.P2P_RemoveNotifyPeerConnectionRequest = [](auto handle, auto) { device(handle).request = {}; };
    }

    void searches() {
        fake.Lobby_CreateLobbySearch = [](auto handle, const auto*, auto* search) {
            *search = reinterpret_cast<EOS_HLobbySearch>(handle);
            return Result::EOS_Success;
        };
        fake.LobbySearch_SetParameter = [](auto search, const auto* match) {
            auto& target = device(search);
            check(!std::strcmp(match->Parameter->Key, EOS_LOBBY_SEARCH_BUCKET_ID) &&
                  match->ComparisonOp == EOS_EComparisonOp::EOS_CO_EQUAL && target.relay == Relay::EOS_RC_ForceRelays,
                  "look for the open bucket only after forcing relay");
            target.bucket = match->Parameter->Value.AsUtf8;
            return Result::EOS_Success;
        };
        fake.LobbySearch_Find = [](auto search, const auto*, auto context, auto callback) {
            auto& target = device(search);
            ++target.hub.finds;
            target.found.clear();
            for (const auto& entry : target.hub.rooms) {
                const auto& lobby = entry.second;
                if (lobby.advertised && !target.hub.hidden && lobby.members.size() < lobby.seats)
                    target.found.insert(target.found.begin(), lobby);  // reverse and include incompatible results
            }
            EOS_LobbySearch_FindCallbackInfo event{};
            event.ClientData = context;
            event.ResultCode = Result::EOS_Success;
            callback(&event);
        };
        fake.LobbySearch_GetSearchResultCount = [](auto search, const auto*) {
            return static_cast<uint32_t>(device(search).found.size());
        };
        fake.LobbySearch_CopySearchResultByIndex = [](auto search, const auto* options, auto* details) {
            const auto& all = device(search).found;
            if (options->LobbyIndex >= all.size()) return Result::EOS_NotFound;
            auto* result = new Listing(all[options->LobbyIndex]);
            result->from_search = true;
            *details = reinterpret_cast<EOS_HLobbyDetails>(result);
            return Result::EOS_Success;
        };
        fake.LobbySearch_Release = [](auto) {};
    }

    void lobbies() {
        fake.Lobby_CreateLobby = [](auto handle, const auto* options, auto context, auto callback) {
            auto& target = device(handle);
            auto& service = target.hub;
            ++service.creates;
            check(!options->bDisableHostMigration && !options->bEnableRTCRoom && !options->bPresenceEnabled &&
                  !options->bAllowInvites && !options->bEnableJoinById && options->MaxLobbyMembers == (target.link->test_pair ? 2u : 32u) &&
                  options->PermissionLevel == Permission::EOS_LPL_INVITEONLY, "start unlisted with migration, no social features");
            const auto added = service.rooms.try_emplace(options->LobbyId);
            if (added.second) {
                auto& lobby = added.first->second;
                lobby.id = options->LobbyId;
                lobby.bucket = options->BucketId;
                lobby.owner = target.id;
                lobby.seats = options->MaxLobbyMembers;
                lobby.invites = options->bAllowInvites != EOS_FALSE;
                lobby.join_by_id = options->bEnableJoinById != EOS_FALSE;
                lobby.members[target.id] = {};
                target.here = &lobby;
            }
            const auto finish = [context, callback, &target, success = added.second] {
                EOS_Lobby_CreateLobbyCallbackInfo event{};
                event.ClientData = context;
                event.ResultCode = success ? Result::EOS_Success : Result::EOS_Lobby_LobbyAlreadyExists;
                if (success) event.LobbyId = target.here->id.c_str();
                callback(&event);
            };
            if (service.delay_create) service.pending = finish;
            else finish();
        };
        fake.Lobby_JoinLobby = [](auto handle, const auto* options, auto context, auto callback) {
            auto& target = device(handle);
            const auto& result = listing(options->LobbyDetailsHandle);
            auto& lobby = target.hub.rooms.at(result.id);
            ++target.hub.joins;
            check(result.from_search && target.bucket == lobby.bucket && lobby.advertised && lobby.members.size() < lobby.seats &&
                  !options->bPresenceEnabled && !lobby.invites && !lobby.presence && !lobby.rtc, "join only through a compatible search result");
            target.here = &lobby;
            lobby.members[target.id] = {};
            for (const auto& entry : lobby.members) device(entry.first).status(target.id, Status::EOS_LMS_JOINED);
            EOS_Lobby_JoinLobbyCallbackInfo event{};
            event.ClientData = context;
            event.ResultCode = Result::EOS_Success;
            event.LobbyId = lobby.id.c_str();
            callback(&event);
        };
        fake.Lobby_PromoteMember = [](auto handle, const auto* options, auto context, auto callback) {
            auto& target = device(handle);
            auto& lobby = *target.here;
            check(lobby.owner == target.id && lobby.members.count(options->TargetUserId), "only the service owner can promote a member");
            ++target.hub.passes;
            lobby.owner = options->TargetUserId;
            for (const auto& entry : lobby.members) device(entry.first).status(lobby.owner, Status::EOS_LMS_PROMOTED);
            EOS_Lobby_PromoteMemberCallbackInfo event{};
            event.ClientData = context;
            event.ResultCode = Result::EOS_Success;
            event.LobbyId = lobby.id.c_str();
            callback(&event);
        };
        fake.Lobby_LeaveLobby = [](auto handle, const auto*, auto context, auto callback) {
            device(handle).gone();
            EOS_Lobby_LeaveLobbyCallbackInfo event{};
            event.ClientData = context;
            event.ResultCode = Result::EOS_Success;
            callback(&event);
        };
        fake.Lobby_UpdateLobbyModification = [](auto handle, const auto* options, auto* changes) {
            auto& target = device(handle);
            if (!target.here || target.here->id != options->LobbyId) return Result::EOS_AccessDenied;
            target.lobby_fields.clear();
            target.member_fields.clear();
            target.publishing = false;
            *changes = reinterpret_cast<EOS_HLobbyModification>(handle);
            return Result::EOS_Success;
        };
        fake.LobbyModification_AddMemberAttribute = [](auto changes, const auto* options) {
            auto& target = device(changes);
            check(!std::strcmp(options->Attribute->Key, "OPEN_VISIT") && options->Attribute->ValueType == EOS_ELobbyAttributeType::EOS_AT_INT64 &&
                  options->Visibility == EOS_ELobbyAttributeVisibility::EOS_LAT_PUBLIC, "numeric opt-in visible to members");
            target.member_fields[options->Attribute->Key] = options->Attribute->Value.AsInt64;
            return Result::EOS_Success;
        };
        fake.LobbyModification_AddAttribute = [](auto changes, const auto* options) {
            auto& target = device(changes);
            if (target.here->owner != target.id) return Result::EOS_AccessDenied;
            check(options->Visibility == EOS_ELobbyAttributeVisibility::EOS_LAT_PUBLIC &&
                  options->Attribute->ValueType == EOS_ELobbyAttributeType::EOS_AT_INT64, "ownership only by shared numeric stamps");
            target.lobby_fields[options->Attribute->Key] = options->Attribute->Value.AsInt64;
            return Result::EOS_Success;
        };
        fake.LobbyModification_SetPermissionLevel = [](auto changes, const auto* options) {
            auto& target = device(changes);
            target.publishing = options->PermissionLevel == Permission::EOS_LPL_PUBLICADVERTISED;
            target.pending_invites = target.hub.invites_on_publish;
            return Result::EOS_Success;
        };
        fake.LobbyModification_SetInvitesAllowed = [](auto changes, const auto* options) {
            auto& target = device(changes);
            if (!target.publishing || target.here->owner != target.id) return Result::EOS_AccessDenied;
            target.pending_invites = options->bInvitesAllowed != EOS_FALSE;
            return Result::EOS_Success;
        };
        fake.LobbyModification_Release = [](auto) {};
        fake.Lobby_UpdateLobby = [](auto handle, const auto*, auto context, auto callback) {
            auto& target = device(handle);
            auto& lobby = *target.here;
            for (const auto& field : target.lobby_fields) lobby.values[field.first] = field.second;
            for (const auto& field : target.member_fields) lobby.members.at(target.id)[field.first] = field.second;
            if (target.publishing) {
                lobby.advertised = true;
                lobby.invites = target.pending_invites;
                if (target.hub.report_join_by_id) lobby.join_by_id = true;
            }
            for (const auto& item : lobby.members) {
                auto& other = device(item.first);
                if (!target.lobby_fields.empty() && other.updated) other.updated();
                if (!target.member_fields.empty() && other.member) other.member(target.id);
            }
            const auto finish = [context, callback, name = lobby.id] {
                EOS_Lobby_UpdateLobbyCallbackInfo event{};
                event.ClientData = context;
                event.ResultCode = Result::EOS_Success;
                event.LobbyId = name.c_str();
                callback(&event);
            };
            if (target.hub.delay_update) target.hub.pending = finish;
            else finish();
        };
    }

    static Result value(const Fields& fields, const char* key, EOS_Lobby_Attribute** attr) {
        if (!fields.count(key)) return Result::EOS_NotFound;
        auto* data = new EOS_Lobby_AttributeData{};
        data->Key = key;
        data->ValueType = EOS_ELobbyAttributeType::EOS_AT_INT64;
        data->Value.AsInt64 = fields.at(key);
        *attr = new EOS_Lobby_Attribute{};
        (*attr)->Data = data;
        (*attr)->Visibility = EOS_ELobbyAttributeVisibility::EOS_LAT_PUBLIC;
        return Result::EOS_Success;
    }

    void snapshots() {
        fake.Lobby_CopyLobbyDetailsHandle = [](auto handle, const auto* options, auto* details) {
            auto& target = device(handle);
            if (!target.here || target.here->id != options->LobbyId || target.id != options->LocalUserId) return Result::EOS_NotFound;
            *details = reinterpret_cast<EOS_HLobbyDetails>(new Listing(*target.here));
            return Result::EOS_Success;
        };
        fake.LobbyDetails_CopyInfo = [](auto details, const auto*, auto* info) {
            const auto& lobby = listing(details);
            auto* data = new EOS_LobbyDetails_Info{};
            data->LobbyId = lobby.id.c_str();
            data->BucketId = lobby.bucket.c_str();
            data->bAllowHostMigration = EOS_TRUE;
            data->bAllowInvites = lobby.invites ? EOS_TRUE : EOS_FALSE;
            data->bAllowJoinById = lobby.join_by_id ? EOS_TRUE : EOS_FALSE;
            data->bPresenceEnabled = lobby.presence ? EOS_TRUE : EOS_FALSE;
            data->bRTCRoomEnabled = lobby.rtc ? EOS_TRUE : EOS_FALSE;
            data->PermissionLevel = lobby.advertised ? Permission::EOS_LPL_PUBLICADVERTISED : Permission::EOS_LPL_INVITEONLY;
            data->LobbyOwnerUserId = lobby.owner;
            data->MaxMembers = lobby.seats;
            data->AvailableSlots = lobby.seats - static_cast<unsigned>(lobby.members.size());
            *info = data;
            return Result::EOS_Success;
        };
        fake.LobbyDetails_Info_Release = [](auto* info) { delete info; };
        fake.LobbyDetails_Release = [](auto details) { delete &listing(details); };
        fake.LobbyDetails_GetMemberCount = [](auto details, const auto*) {
            return static_cast<uint32_t>(listing(details).members.size());
        };
        fake.LobbyDetails_GetMemberByIndex = [](auto details, const auto* index) {
            const auto& members = listing(details).members;
            return std::next(members.begin(), index->MemberIndex)->first;
        };
        fake.LobbyDetails_CopyAttributeByKey = [](auto details, const auto* options, auto* attr) {
            return value(listing(details).values, options->AttrKey, attr);
        };
        fake.LobbyDetails_CopyMemberAttributeByKey = [](auto details, const auto* options, auto* attr) {
            return value(listing(details).members.at(options->TargetUserId), options->AttrKey, attr);
        };
        fake.Lobby_Attribute_Release = [](auto* attr) { delete attr->Data; delete attr; };
    }

    void transport() {
        fake.P2P_GetRelayControl = [](auto handle, const auto*, auto* control) {
            *control = device(handle).relay;
            return Result::EOS_Success;
        };
        fake.P2P_SetRelayControl = [](auto handle, const auto* control) {
            auto& target = device(handle);
            if (target.hub.reject_relay) return Result::EOS_Disabled;
            target.relay = control->RelayControl;
            return Result::EOS_Success;
        };
        fake.P2P_AcceptConnection = [](auto handle, const auto* options) {
            auto& from = device(handle);
            auto& to = device(options->RemoteUserId);
            check(ours(options->SocketId) && from.relay == Relay::EOS_RC_ForceRelays && from.here && from.here == to.here,
                  "force relay and confirm membership before opening a socket");
            if (from.accepted.insert(to.id).second && to.accepted.count(from.id)) {
                from.connected(to.id, Route::EOS_NCT_RelayedConnection);
                to.connected(from.id, Route::EOS_NCT_RelayedConnection);
            }
            return Result::EOS_Success;
        };
        fake.P2P_CloseConnection = [](auto handle, const auto* options) {
            auto& target = device(handle);
            ++target.hub.closes;
            target.accepted.erase(options->RemoteUserId);
            return Result::EOS_Success;
        };
        fake.P2P_SendPacket = [](auto handle, const auto* options) {
            auto& from = device(handle);
            auto& target = device(options->RemoteUserId);
            const auto* bytes = static_cast<const uint8_t*>(options->Data);
            const bool reliable = options->Reliability == EOS_EPacketReliability::EOS_PR_ReliableOrdered;
            if (target.refusal != Result::EOS_Success) return target.refusal;
            check(ours(options->SocketId) && options->Channel == 4 && options->bDisableAutoAcceptConnection &&
                  !options->bAllowDelayedDelivery && options->DataLengthBytes <= dungeon::kPacket && from.accepted.count(target.id) &&
                  from.relay == Relay::EOS_RC_ForceRelays && (bytes[0] == kPackedState) == reliable, "relay only, no implicit connection");
            if (!target.drop_copies || !reliable)
                target.inbox.push_back({options->LocalUserId, {bytes, bytes + options->DataLengthBytes}});
            ++target.hub.packets;
            return Result::EOS_Success;
        };
        fake.P2P_ReceivePacket = [](auto handle, const auto* options, auto* sender, auto* socket, auto* channel, auto* data, auto* size) {
            auto& target = device(handle);
            if (target.inbox.empty()) return Result::EOS_NotFound;
            const auto& letter = target.inbox.front();
            check(options->RequestedChannel && *options->RequestedChannel == 4, "read only the open channel");
            *sender = letter.from;
            *socket = EOS_P2P_SocketId{EOS_P2P_SOCKETID_API_LATEST, "BeyondOpen"};
            *channel = 4;
            *size = static_cast<uint32_t>(letter.body.size());
            std::memcpy(data, letter.body.data(), *size);
            target.inbox.pop_front();
            return Result::EOS_Success;
        };
    }
};

}  // namespace beyond::epic::test
