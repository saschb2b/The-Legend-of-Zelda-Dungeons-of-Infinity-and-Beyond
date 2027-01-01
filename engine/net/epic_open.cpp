// The menu offers one search, independent of the four-picture code. Fill a
// compatible room before reserving another. The service arbitrates each name.
#include "net/epic_open.h"

#ifdef BEYOND_EOS

#include <random>

namespace beyond::epic {
namespace {

// Visit numbers and run seeds are never proof of identity.
uint32_t fresh() {
    std::random_device draw;
    return 1u + static_cast<uint32_t>(draw()) % 0x7fffffffu;
}

constexpr unsigned kRooms = 3;
constexpr unsigned kResults = 32;

}  // namespace

OpenDungeon::OpenDungeon(Room& device, bool willing)
    : device_(device), willing_(willing), seats_(device.test_pair ? 2u : dungeon::kSeats),
      bucket_((device.test_pair ? "BeyondPair2-" : "BeyondOpen2-") + std::to_string(device.rules)) {
    player.require_all_backups();
}

void OpenDungeon::begin() {
    if (stopped) return;
    device_.trace(PairStage::kOpen);
    me_ = device_.me;
    if (!me_ || !device_.sdk.supports_open()) return stop(Why::kRuntime);
    if (!watch()) return stop(Why::kNoConnection);
    visit_ = fresh();
    deadline_ = device_.now + 30;
    find();
}

void OpenDungeon::pump() {
    if (!me_ || stopped) return;
    if (deadline_ != 0 && device_.now >= deadline_) return stop(Why::kNoAnswer);
    if (busy_) return;
    if (retry_ != 0 && device_.now >= retry_) {
        retry_ = 0;
        find();
    } else if (joined_ && (dirty_ || (refresh_ != 0 && device_.now >= refresh_))) {
        dirty_ = false;
        refresh_ = 0;
        inspect();
    }
}

void OpenDungeon::fail(Result result) {
    device_.trace(device_.pair_stage, result);
    if (result == Result::EOS_Lobby_TooManyPlayers) stop(Why::kFull);
    else if (result == Result::EOS_NotFound) stop(Why::kNoGame);
    else if (result == Result::EOS_NetworkDisconnected || result == Result::EOS_NoConnection) stop(Why::kNoConnection);
    else stop(Why::kNoAnswer);
}

bool OpenDungeon::completed(Result result) {
    busy_ = false;
    if (stopped) depart();
    else if (result != Result::EOS_Success) fail(result);
    else return true;
    return false;
}

std::string OpenDungeon::name(unsigned slot) const { return bucket_ + "-" + std::to_string(slot); }

bool OpenDungeon::compatible(const EOS_LobbyDetails_Info& info) const {
    if (!info.LobbyId) return device_.mismatch(PairStage::kLobby);
    if (!info.BucketId || bucket_ != info.BucketId) return device_.mismatch(PairStage::kBucket);
    if (!info.LobbyOwnerUserId) return device_.mismatch(PairStage::kOwner);
    if (info.PermissionLevel != EOS_ELobbyPermissionLevel::EOS_LPL_PUBLICADVERTISED) return device_.mismatch(PairStage::kPermission);
    if (info.MaxMembers != seats_ || info.AvailableSlots >= seats_) return device_.mismatch(PairStage::kSeats);
    if (!info.bAllowHostMigration) return device_.mismatch(PairStage::kMigration);
    if (info.bRTCRoomEnabled || info.bPresenceEnabled) return device_.mismatch(PairStage::kFeatures);
    if (info.bAllowInvites) return device_.mismatch(PairStage::kInvites);
    // EOS can report bAllowJoinById on public listings even with bEnableJoinById off.
    // We only join via a checked search handle. The service roster identifies peers.
    return true;
}

void OpenDungeon::find() {
    auto& sdk = device_.sdk;
    EOS_Lobby_CreateLobbySearchOptions options{};
    options.ApiVersion = EOS_LOBBY_CREATELOBBYSEARCH_API_LATEST;
    options.MaxResults = kResults;
    device_.trace(PairStage::kSearch);
    auto result = sdk.Lobby_CreateLobbySearch(device_.lobbies, &options, &search_);
    if (result != Result::EOS_Success) return fail(result);
    EOS_Lobby_AttributeData data{};
    data.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
    data.Key = EOS_LOBBY_SEARCH_BUCKET_ID;
    data.ValueType = EOS_ELobbyAttributeType::EOS_AT_STRING;
    data.Value.AsUtf8 = bucket_.c_str();
    EOS_LobbySearch_SetParameterOptions match{};
    match.ApiVersion = EOS_LOBBYSEARCH_SETPARAMETER_API_LATEST;
    match.Parameter = &data;
    match.ComparisonOp = EOS_EComparisonOp::EOS_CO_EQUAL;
    device_.trace(PairStage::kFilter);
    result = sdk.LobbySearch_SetParameter(search_, &match);
    if (result != Result::EOS_Success) return found(result);
    EOS_LobbySearch_FindOptions query{};
    query.ApiVersion = EOS_LOBBYSEARCH_FIND_API_LATEST;
    query.LocalUserId = me_;
    ++searches_;
    busy_ = true;
    device_.trace(PairStage::kFind);
    sdk.LobbySearch_Find(search_, &query, this, [](const EOS_LobbySearch_FindCallbackInfo* event) {
        open_room(event->ClientData).found(event->ResultCode);
    });
}

void OpenDungeon::found(Result result) {
    auto& sdk = device_.sdk;
    EOS_LobbySearch_GetSearchResultCountOptions count{};
    count.ApiVersion = EOS_LOBBYSEARCH_GETSEARCHRESULTCOUNT_API_LATEST;
    const auto size = !stopped && result == Result::EOS_Success ? sdk.LobbySearch_GetSearchResultCount(search_, &count) : 0u;
    EOS_HLobbyDetails best = nullptr;
    unsigned free = seats_;
    const unsigned limit = device_.test_pair ? 1u : kRooms;
    for (uint32_t i = 0; i < size && i < kResults; ++i) {
        EOS_LobbySearch_CopySearchResultByIndexOptions copy{};
        copy.ApiVersion = EOS_LOBBYSEARCH_COPYSEARCHRESULTBYINDEX_API_LATEST;
        copy.LobbyIndex = i;
        EOS_HLobbyDetails details = nullptr;
        if (sdk.LobbySearch_CopySearchResultByIndex(search_, &copy, &details) != Result::EOS_Success) continue;
        EOS_LobbyDetails_CopyInfoOptions read_info{};
        read_info.ApiVersion = EOS_LOBBYDETAILS_COPYINFO_API_LATEST;
        EOS_LobbyDetails_Info* info = nullptr;
        if (sdk.LobbyDetails_CopyInfo(details, &read_info, &info) == Result::EOS_Success) {
            if (compatible(*info) && info->LobbyOwnerUserId != me_) {
                for (unsigned slot = 0; slot < limit; ++slot) {
                    const auto id = name(slot);
                    if (id != info->LobbyId) continue;
                    reserved_ |= 1u << slot;
                    const auto places = info->AvailableSlots;
                    if (!places || places > free || (places == free && id >= lobby_)) break;
                    const auto run = static_cast<uint32_t>(attribute(details, "OPEN_RUN", PairStage::kRun) >> 32);
                    if (!run) break;
                    if (best) sdk.LobbyDetails_Release(best);
                    best = details;
                    free = places;
                    lobby_ = id;
                    run_ = run;
                    break;
                }
            }
            sdk.LobbyDetails_Info_Release(info);
        }
        if (best != details) sdk.LobbyDetails_Release(details);
    }
    sdk.LobbySearch_Release(search_);
    search_ = nullptr;
    if (!completed(result)) return;
    if (best) {
        join(best);
        sdk.LobbyDetails_Release(best);
        return;
    }
    if (!willing_) {
        if (searches_ == 1 && !reserved_) retry_ = device_.now + 4;
        else stop(reserved_ ? Why::kFull : Why::kNoGame);
        return;
    }
    for (unsigned slot = 0; slot < limit; ++slot) {
        if (reserved_ & (1u << slot)) continue;
        reserved_ |= 1u << slot;
        lobby_ = name(slot);
        return create();
    }
    stop(Why::kFull);
}

void OpenDungeon::create() {
    EOS_Lobby_CreateLobbyOptions create_lobby{};
    create_lobby.ApiVersion = EOS_LOBBY_CREATELOBBY_API_LATEST;
    create_lobby.LocalUserId = me_;
    create_lobby.MaxLobbyMembers = seats_;
    create_lobby.BucketId = bucket_.c_str();
    create_lobby.LobbyId = lobby_.c_str();
    create_lobby.bDisableHostMigration = EOS_FALSE;
    create_lobby.bAllowInvites = EOS_FALSE;
    create_lobby.bEnableJoinById = EOS_FALSE;
    create_lobby.bPresenceEnabled = EOS_FALSE;
    create_lobby.bEnableRTCRoom = EOS_FALSE;
    create_lobby.PermissionLevel = EOS_ELobbyPermissionLevel::EOS_LPL_INVITEONLY;
    busy_ = true;
    device_.trace(PairStage::kReserve);
    device_.sdk.Lobby_CreateLobby(device_.lobbies, &create_lobby, this, [](const EOS_Lobby_CreateLobbyCallbackInfo* event) {
        open_room(event->ClientData).admitted(event->ResultCode, event->LobbyId, true);
    });
}

void OpenDungeon::join(EOS_HLobbyDetails details) {
    EOS_Lobby_JoinLobbyOptions options{};
    options.ApiVersion = EOS_LOBBY_JOINLOBBY_API_LATEST;
    options.LocalUserId = me_;
    options.LobbyDetailsHandle = details;
    options.bPresenceEnabled = EOS_FALSE;
    busy_ = true;
    device_.trace(PairStage::kJoin);
    device_.sdk.Lobby_JoinLobby(device_.lobbies, &options, this, [](const EOS_Lobby_JoinLobbyCallbackInfo* event) {
        open_room(event->ClientData).admitted(event->ResultCode, event->LobbyId, false);
    });
}

void OpenDungeon::admitted(Result result, const char* lobby, bool creator) {
    // A racing owner may still be publishing. Full lobbies can vanish from
    // search altogether. Give the same bucket time to index before spilling over.
    if (!stopped && searches_ <= kRooms && ((creator && result == Result::EOS_Lobby_LobbyAlreadyExists) ||
        (!creator && (result == Result::EOS_Lobby_TooManyPlayers || result == Result::EOS_NotFound)))) {
        busy_ = false;
        device_.trace(PairStage::kRetry, result);
        retry_ = device_.now + 4;
        return;
    }
    joined_ = result == Result::EOS_Success;
    if (!completed(result)) return;
    device_.trace(PairStage::kAdmission);
    if (!lobby || lobby_ != lobby) return stop(Why::kGone);
    if (creator) {
        founding_ = true;
        run_ = fresh();
    }
    // The creator first records its own consent, run and version in one update.
    // Other players may change only their own member attribute.
    publish(nullptr, true);
}

void OpenDungeon::leave() {
    if (stopped || leaving) return;
    leaving = true;
    if (!me_) return device_.stop();
    if (!player.serving() || player.roster().backups().empty()) return stop(Why::kNothing);
    deadline_ = device_.now + 15;
    player.retiring();
}

void OpenDungeon::stop(Why reason) {
    if (stopped) return;
    why = reason;
    stopped = true;
    playing_ = false;
    player.offline();
    unwatch();
    if (!busy_) depart();
}

void OpenDungeon::depart() {
    if (!joined_ || busy_) return;
    // Never destroy a public lobby. A join may have arrived after the last count.
    EOS_Lobby_LeaveLobbyOptions options{};
    options.ApiVersion = EOS_LOBBY_LEAVELOBBY_API_LATEST;
    options.LocalUserId = me_;
    options.LobbyId = lobby_.c_str();
    busy_ = true;
    device_.sdk.Lobby_LeaveLobby(device_.lobbies, &options, this, [](const EOS_Lobby_LeaveLobbyCallbackInfo* event) {
        auto& self = open_room(event->ClientData);
        self.busy_ = self.joined_ = false;
        if (event->ResultCode != Result::EOS_Success && event->ResultCode != Result::EOS_NotFound) self.why = Why::kNoConnection;
    });
}

void OpenDungeon::shutdown() {
    stop(Why::kNothing);
    if (search_) device_.sdk.LobbySearch_Release(search_);
    search_ = nullptr;
}

}  // namespace beyond::epic

#endif
