// The C library stays unloaded until the first invitation or search.
#pragma once

#ifdef BEYOND_EOS

#include <eos_sdk.h>
#include <eos_connect.h>
#include <eos_lobby.h>
#include <eos_p2p.h>

#include <string>

namespace beyond::epic {

// Use the types from this build's headers. Nothing is imported at link time.
#define BEYOND_EPIC_FUNCTIONS(F) \
    F(Initialize) F(Shutdown) F(EResult_ToString) F(Platform_Create) F(Platform_Release) F(Platform_Tick) \
    F(Platform_GetConnectInterface) F(Platform_GetLobbyInterface) F(Platform_GetP2PInterface) \
    F(Connect_CreateDeviceId) F(Connect_Login) F(Connect_CreateUser) \
    F(Connect_AddNotifyAuthExpiration) F(Connect_RemoveNotifyAuthExpiration) \
    F(Connect_AddNotifyLoginStatusChanged) F(Connect_RemoveNotifyLoginStatusChanged) \
    F(Lobby_CreateLobby) F(Lobby_DestroyLobby) F(Lobby_JoinLobby) F(Lobby_LeaveLobby) F(Lobby_KickMember) \
    F(Lobby_AddNotifyLobbyMemberStatusReceived) F(Lobby_RemoveNotifyLobbyMemberStatusReceived) \
    F(Lobby_UpdateLobbyModification) F(LobbyModification_AddAttribute) F(LobbyModification_Release) \
    F(LobbyModification_SetPermissionLevel) F(Lobby_UpdateLobby) \
    F(Lobby_CreateLobbySearch) F(LobbySearch_SetParameter) F(LobbySearch_Find) F(LobbySearch_Release) \
    F(LobbySearch_CopySearchResultByIndex) F(LobbySearch_GetSearchResultCount) \
    F(LobbyDetails_CopyInfo) F(LobbyDetails_Info_Release) F(LobbyDetails_Release) \
    F(P2P_SetRelayControl) F(P2P_AddNotifyPeerConnectionRequest) F(P2P_RemoveNotifyPeerConnectionRequest) \
    F(P2P_AddNotifyPeerConnectionEstablished) F(P2P_RemoveNotifyPeerConnectionEstablished) \
    F(P2P_AddNotifyPeerConnectionClosed) F(P2P_RemoveNotifyPeerConnectionClosed) \
    F(P2P_AcceptConnection) F(P2P_CloseConnection) F(P2P_SendPacket) F(P2P_ReceivePacket)

// A missing open-game entry point must not disable private invitations.
#define BEYOND_EPIC_OPEN_FUNCTIONS(F) \
    F(Lobby_PromoteMember) F(Lobby_CopyLobbyDetailsHandle) F(LobbyModification_AddMemberAttribute) \
    F(LobbyModification_SetInvitesAllowed) \
    F(Lobby_AddNotifyLobbyUpdateReceived) F(Lobby_RemoveNotifyLobbyUpdateReceived) \
    F(Lobby_AddNotifyLobbyMemberUpdateReceived) F(Lobby_RemoveNotifyLobbyMemberUpdateReceived) \
    F(LobbyDetails_GetMemberCount) F(LobbyDetails_GetMemberByIndex) F(LobbyDetails_CopyMemberAttributeByKey) \
    F(LobbyDetails_CopyAttributeByKey) F(Lobby_Attribute_Release) F(ProductUserId_ToString) F(P2P_GetRelayControl) \
    F(P2P_AddNotifyPeerConnectionInterrupted) F(P2P_RemoveNotifyPeerConnectionInterrupted)

struct Sdk {
#define EPIC_POINTER(name) decltype(&EOS_##name) name = nullptr;
    BEYOND_EPIC_FUNCTIONS(EPIC_POINTER)
    BEYOND_EPIC_OPEN_FUNCTIONS(EPIC_POINTER)
#undef EPIC_POINTER

    bool supports_open() const {
#define EPIC_CHECK(name) if (!name) return false;
        BEYOND_EPIC_OPEN_FUNCTIONS(EPIC_CHECK)
#undef EPIC_CHECK
        return true;
    }

    bool lacks_runtime = false;
    bool resolve(std::string& error);
    bool load();
    void stop_at_exit();

private:
    void* library = nullptr;
    bool resolved = false, started = false, registered = false;
};

struct Settings {
    std::string product, sandbox, deployment, client, secret;

    bool read(const std::string& file);
    EOS_HPlatform open(const Sdk& sdk) const;
};

Sdk& library();

}  // namespace beyond::epic

#endif
