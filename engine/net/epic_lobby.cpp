#include "net/epic_room.h"

#ifdef BEYOND_EOS

#include <random>

#include "core/log.h"

namespace beyond::epic {

std::string Room::bucket() const { return "Beyond" + std::to_string(kWireVersion) + "-" + std::to_string(rules); }

namespace {

std::string letters(Code code) {
    std::string result;
    for (auto thing : code.things) result += static_cast<char>('A' + thing);
    return result;
}

EOS_Lobby_AttributeData attribute(const char* key, const char* value) {
    EOS_Lobby_AttributeData data{};
    data.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
    data.Key = key;
    data.ValueType = EOS_ELobbyAttributeType::EOS_AT_STRING;
    data.Value.AsUtf8 = value;
    return data;
}

}  // namespace

void Room::create() {
    // The service reserves the code in one operation, even if two hosts pick it at the same instant.
    if (!shared) {
        std::random_device draw;
        for (auto& thing : code.things) thing = static_cast<uint8_t>(draw() % 12);
    }
    const auto id = "Beyond" + letters(code);
    const auto version = bucket();
    EOS_Lobby_CreateLobbyOptions options{};
    options.ApiVersion = EOS_LOBBY_CREATELOBBY_API_LATEST;
    options.LocalUserId = me;
    options.MaxLobbyMembers = static_cast<uint32_t>(most);
    options.PermissionLevel = EOS_ELobbyPermissionLevel::EOS_LPL_INVITEONLY;
    options.BucketId = version.c_str();
    options.LobbyId = id.c_str();
    options.bDisableHostMigration = EOS_TRUE;
    ++attempts;
    busy = true;
    sdk.Lobby_CreateLobby(lobbies, &options, this, [](const EOS_Lobby_CreateLobbyCallbackInfo* event) {
        Room& self = room(event->ClientData);
        if (event->ResultCode == Result::EOS_Success) self.lobby = event->LobbyId;
        if (event->ResultCode == Result::EOS_Lobby_LobbyAlreadyExists && !self.shared && !self.retiring && self.attempts < 6) self.create();
        else if (self.finished(event->ResultCode)) self.publish();
    });
}

void Room::publish() {
    EOS_Lobby_UpdateLobbyModificationOptions edit{};
    edit.ApiVersion = EOS_LOBBY_UPDATELOBBYMODIFICATION_API_LATEST;
    edit.LocalUserId = me;
    edit.LobbyId = lobby.c_str();
    EOS_HLobbyModification changes = nullptr;
    Result result = sdk.Lobby_UpdateLobbyModification(lobbies, &edit, &changes);
    if (result != Result::EOS_Success) return fail(result);

    const auto things = letters(code);
    const auto data = attribute("BEYOND_CODE", things.c_str());
    EOS_LobbyModification_AddAttributeOptions add{};
    add.ApiVersion = EOS_LOBBYMODIFICATION_ADDATTRIBUTE_API_LATEST;
    add.Attribute = &data;
    add.Visibility = EOS_ELobbyAttributeVisibility::EOS_LAT_PUBLIC;
    result = sdk.LobbyModification_AddAttribute(changes, &add);
    EOS_LobbyModification_SetPermissionLevelOptions show{};
    show.ApiVersion = EOS_LOBBYMODIFICATION_SETPERMISSIONLEVEL_API_LATEST;
    show.PermissionLevel = EOS_ELobbyPermissionLevel::EOS_LPL_PUBLICADVERTISED;
    if (result == Result::EOS_Success) result = sdk.LobbyModification_SetPermissionLevel(changes, &show);
    if (result == Result::EOS_Success) {
        EOS_Lobby_UpdateLobbyOptions options{};
        options.ApiVersion = EOS_LOBBY_UPDATELOBBY_API_LATEST;
        options.LobbyModificationHandle = changes;
        busy = true;
        sdk.Lobby_UpdateLobby(lobbies, &options, this, [](const EOS_Lobby_UpdateLobbyCallbackInfo* event) {
            Room& self = room(event->ClientData);
            if (self.finished(event->ResultCode)) {
                self.state = State::kOpen;
                self.deadline = 0;
            }
        });
    } else fail(result);
    sdk.LobbyModification_Release(changes);
}

void Room::find() {
    EOS_Lobby_CreateLobbySearchOptions options{};
    options.ApiVersion = EOS_LOBBY_CREATELOBBYSEARCH_API_LATEST;
    options.MaxResults = 1;
    auto result = sdk.Lobby_CreateLobbySearch(lobbies, &options, &search);
    if (result != Result::EOS_Success) return fail(result);
    auto match = [&](const char* key, const std::string& value) {
        const auto data = attribute(key, value.c_str());
        EOS_LobbySearch_SetParameterOptions parameter{};
        parameter.ApiVersion = EOS_LOBBYSEARCH_SETPARAMETER_API_LATEST;
        parameter.Parameter = &data;
        parameter.ComparisonOp = EOS_EComparisonOp::EOS_CO_EQUAL;
        return sdk.LobbySearch_SetParameter(search, &parameter);
    };
    result = match("BEYOND_CODE", letters(code));
    if (result == Result::EOS_Success && !any_version) result = match(EOS_LOBBY_SEARCH_BUCKET_ID, bucket());
    if (result != Result::EOS_Success) return fail(result);
    EOS_LobbySearch_FindOptions query{};
    query.ApiVersion = EOS_LOBBYSEARCH_FIND_API_LATEST;
    query.LocalUserId = me;
    busy = true;
    sdk.LobbySearch_Find(search, &query, this, [](const EOS_LobbySearch_FindCallbackInfo* event) {
        Room& self = room(event->ClientData);
        if (self.finished(event->ResultCode)) self.found();
    });
}

void Room::found() {
    EOS_LobbySearch_GetSearchResultCountOptions count{};
    count.ApiVersion = EOS_LOBBYSEARCH_GETSEARCHRESULTCOUNT_API_LATEST;
    if (!sdk.LobbySearch_GetSearchResultCount(search, &count)) {
        sdk.LobbySearch_Release(search);
        search = nullptr;
        if (any_version) return stop(Why::kNoGame);
        // A newly published game may take a few seconds to appear.
        any_version = ++attempts >= 3;
        again = now + 1;
        return;
    }
    EOS_LobbySearch_CopySearchResultByIndexOptions copy{};
    copy.ApiVersion = EOS_LOBBYSEARCH_COPYSEARCHRESULTBYINDEX_API_LATEST;
    EOS_HLobbyDetails details = nullptr;
    auto result = sdk.LobbySearch_CopySearchResultByIndex(search, &copy, &details);
    sdk.LobbySearch_Release(search);
    search = nullptr;
    if (result != Result::EOS_Success) return fail(result);
    enter(details);
    sdk.LobbyDetails_Release(details);
}

void Room::enter(EOS_HLobbyDetails details) {
    EOS_LobbyDetails_CopyInfoOptions copy{};
    copy.ApiVersion = EOS_LOBBYDETAILS_COPYINFO_API_LATEST;
    EOS_LobbyDetails_Info* info = nullptr;
    const auto result = sdk.LobbyDetails_CopyInfo(details, &copy, &info);
    if (result != Result::EOS_Success) return fail(result);
    const bool same = info->BucketId && info->BucketId == bucket();
    const bool full = !info->AvailableSlots;
    const auto owner = info->LobbyOwnerUserId;
    sdk.LobbyDetails_Info_Release(info);
    if (!same) return stop(Why::kOtherVersion);
    if (full || me == owner) return stop(Why::kFull);
    if (!owner) return stop(Why::kGone);

    EOS_Lobby_JoinLobbyOptions options{};
    options.ApiVersion = EOS_LOBBY_JOINLOBBY_API_LATEST;
    options.LocalUserId = me;
    options.LobbyDetailsHandle = details;
    state = State::kJoining;
    busy = true;
    peers[0].id = owner;
    peers[0].state = State::kJoining;
    sdk.Lobby_JoinLobby(lobbies, &options, this, [](const EOS_Lobby_JoinLobbyCallbackInfo* event) {
        Room& self = room(event->ClientData);
        if (event->ResultCode == Result::EOS_Success) self.lobby = event->LobbyId;
        if (self.finished(event->ResultCode)) {
            self.deadline = self.now + 60;
            self.greet(self.peers[0]);
        }
    });
}

void Room::depart() {
    if (search) sdk.LobbySearch_Release(search);
    search = nullptr;
    if (lobby.empty()) {
        retiring = false;
        return;
    }
    busy = true;
    if (host) {
        EOS_Lobby_DestroyLobbyOptions options{};
        options.ApiVersion = EOS_LOBBY_DESTROYLOBBY_API_LATEST;
        options.LocalUserId = me;
        options.LobbyId = lobby.c_str();
        sdk.Lobby_DestroyLobby(lobbies, &options, this, [](const EOS_Lobby_DestroyLobbyCallbackInfo* event) {
            room(event->ClientData).departed(event->ResultCode);
        });
    } else {
        EOS_Lobby_LeaveLobbyOptions options{};
        options.ApiVersion = EOS_LOBBY_LEAVELOBBY_API_LATEST;
        options.LocalUserId = me;
        options.LobbyId = lobby.c_str();
        sdk.Lobby_LeaveLobby(lobbies, &options, this, [](const EOS_Lobby_LeaveLobbyCallbackInfo* event) {
            room(event->ClientData).departed(event->ResultCode);
        });
    }
    lobby.clear();
}

void Room::departed(Result result) {
    busy = retiring = false;
    if (result == Result::EOS_Success || result == Result::EOS_NotFound) log_line("Left the lobby.");
    else log_line("Could not leave the lobby (%s).", sdk.EResult_ToString(result));
}

}  // namespace beyond::epic

#endif
