// The SDK's local lobby snapshot, never a packet or a claimed seat, identifies
// each sender. A membership version fences off packets from earlier visits.
#include "net/epic_open.h"

#ifdef BEYOND_EOS

#include <cstring>

#include "core/zip.h"

namespace beyond::epic {
namespace {

using dungeon::Id;
using dungeon::Membership;
using Visibility = EOS_ELobbyAttributeVisibility;
using Type = EOS_ELobbyAttributeType;
constexpr uint32_t kMax = 0x7fffffffu;

// Opaque handles are process-local. Give the same service member the same
// game number on every device for this run. Keep the actual ID on the stack.
// A collision rejects the roster. Authorization always uses the SDK handle.
Id alias(const Sdk& sdk, EOS_ProductUserId user, uint32_t run) {
    char text[EOS_PRODUCTUSERID_MAX_LENGTH + 1]{};
    int32_t size = sizeof(text);
    if (!user || sdk.ProductUserId_ToString(user, text, &size) != Result::EOS_Success ||
        size <= 1 || size > static_cast<int32_t>(sizeof(text)) || !text[0]) return 0;
    uint32_t value = run;
    for (int32_t i = 0; i < size && text[i]; ++i) {
        value ^= static_cast<uint8_t>(text[i]);
        value *= 16777619u;
    }
    return 1u + value % kMax;
}

// The checksum only detects different orders of lobby notifications. It
// cannot name a player or elect a host. Only the local snapshot can do that.
uint32_t signature(const Membership& roster) {
    dungeon::Write out;
    out.put(roster.owner);
    for (const auto& member : roster.members) {
        out.put(member.first);
        out.put(member.second.visit);
        out.put(member.second.willing);
    }
    return crc32({out.data.data(), out.data.size()});
}

int64_t pair(uint32_t high, uint32_t low) { return (static_cast<int64_t>(high) << 32) | low; }

}  // namespace

uint64_t OpenDungeon::attribute(EOS_HLobbyDetails details, const char* key, PairStage missing, EOS_ProductUserId user) const {
    EOS_Lobby_Attribute* attr = nullptr;
    auto& sdk = device_.sdk;
    Result result;
    if (user) {
        EOS_LobbyDetails_CopyMemberAttributeByKeyOptions get{};
        get.ApiVersion = EOS_LOBBYDETAILS_COPYMEMBERATTRIBUTEBYKEY_API_LATEST;
        get.TargetUserId = user;
        get.AttrKey = key;
        result = sdk.LobbyDetails_CopyMemberAttributeByKey(details, &get, &attr);
    } else {
        EOS_LobbyDetails_CopyAttributeByKeyOptions get{};
        get.ApiVersion = EOS_LOBBYDETAILS_COPYATTRIBUTEBYKEY_API_LATEST;
        get.AttrKey = key;
        result = sdk.LobbyDetails_CopyAttributeByKey(details, &get, &attr);
    }
    if (result != Result::EOS_Success || !attr) {
        device_.trace(missing, result);
        return 0;
    }
    const auto* data = attr->Data;
    uint64_t value = 0;
    if (!data || !data->Key || std::strcmp(data->Key, key)) device_.trace(PairStage::kKey);
    else if (attr->Visibility != Visibility::EOS_LAT_PUBLIC) device_.trace(PairStage::kVisibility);
    else if (data->ValueType != Type::EOS_AT_INT64 || data->Value.AsInt64 <= 0) device_.trace(PairStage::kValue);
    else value = static_cast<uint64_t>(data->Value.AsInt64);
    sdk.Lobby_Attribute_Release(attr);
    return value;
}

void OpenDungeon::publish(const Membership* roster, bool member) {
    auto& sdk = device_.sdk;
    Membership first;
    if (member && founding_) {
        device_.trace(PairStage::kFounder);
        first.owner = alias(sdk, me_, run_);
        if (!first.owner || !willing_) return stop(Why::kGone);
        first.members.emplace(first.owner, dungeon::Member{visit_, willing_});
        first.run = run_;
        first.term = first.revision = 1;
        roster = &first;
    }
    if (roster && (roster->term > kMax || roster->committed >= kMax || !roster->revision)) return stop(Why::kGone);
    EOS_Lobby_UpdateLobbyModificationOptions edit{};
    edit.ApiVersion = EOS_LOBBY_UPDATELOBBYMODIFICATION_API_LATEST;
    edit.LocalUserId = me_;
    edit.LobbyId = lobby_.c_str();
    EOS_HLobbyModification changes = nullptr;
    device_.trace(PairStage::kEdit);
    auto result = sdk.Lobby_UpdateLobbyModification(device_.lobbies, &edit, &changes);
    if (result != Result::EOS_Success) return fail(result);
    EOS_Lobby_AttributeData data{};
    data.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
    data.ValueType = Type::EOS_AT_INT64;
    if (member) {
        // Only this member may set its willingness. PRIVATE would hide it
        // from the other members, including an incoming owner.
        data.Key = "OPEN_VISIT";
        data.Value.AsInt64 = 2 * static_cast<int64_t>(visit_) + (willing_ ? 1 : 0);
        EOS_LobbyModification_AddMemberAttributeOptions add{};
        add.ApiVersion = EOS_LOBBYMODIFICATION_ADDMEMBERATTRIBUTE_API_LATEST;
        add.Attribute = &data;
        add.Visibility = Visibility::EOS_LAT_PUBLIC;
        device_.trace(PairStage::kAddVisit);
        result = sdk.LobbyModification_AddMemberAttribute(changes, &add);
    }
    if (roster) {
        const auto add = [&](const char* key, int64_t value, PairStage at) {
            if (result != Result::EOS_Success) return;
            device_.trace(at);
            data.Key = key;
            data.Value.AsInt64 = value;
            EOS_LobbyModification_AddAttributeOptions options{};
            options.ApiVersion = EOS_LOBBYMODIFICATION_ADDATTRIBUTE_API_LATEST;
            options.Attribute = &data;
            options.Visibility = Visibility::EOS_LAT_PUBLIC;
            result = sdk.LobbyModification_AddAttribute(changes, &options);
        };
        add("OPEN_RUN", pair(roster->run, visit_), PairStage::kAddRun);
        add("OPEN_EPOCH", pair(roster->term, roster->revision), PairStage::kAddEpoch);
        add("OPEN_SET", pair(roster->committed + 1, signature(*roster)), PairStage::kAddSet);
        stamped_ = roster->revision;
        publish_after_ = device_.now + 0.75;
        if (member && result == Result::EOS_Success) {
            EOS_LobbyModification_SetPermissionLevelOptions show{};
            show.ApiVersion = EOS_LOBBYMODIFICATION_SETPERMISSIONLEVEL_API_LATEST;
            show.PermissionLevel = EOS_ELobbyPermissionLevel::EOS_LPL_PUBLICADVERTISED;
            device_.trace(PairStage::kAdvertise);
            result = sdk.LobbyModification_SetPermissionLevel(changes, &show);
        }
        // Keep the search listing and the invitation policy in the same update.
        // Confirm both again from the service before opening any peer connections.
        if (member && result == Result::EOS_Success) {
            EOS_LobbyModification_SetInvitesAllowedOptions invites{};
            invites.ApiVersion = EOS_LOBBYMODIFICATION_SETINVITESALLOWED_API_LATEST;
            invites.bInvitesAllowed = EOS_FALSE;
            device_.trace(PairStage::kDisableInvites);
            result = sdk.LobbyModification_SetInvitesAllowed(changes, &invites);
        }
    }
    if (result == Result::EOS_Success) {
        EOS_Lobby_UpdateLobbyOptions options{};
        options.ApiVersion = EOS_LOBBY_UPDATELOBBY_API_LATEST;
        options.LobbyModificationHandle = changes;
        busy_ = true;
        device_.trace(PairStage::kPublish);
        sdk.Lobby_UpdateLobby(device_.lobbies, &options, this, [](const EOS_Lobby_UpdateLobbyCallbackInfo* event) {
            auto& self = open_room(event->ClientData);
            if (!self.completed(event->ResultCode)) return;
            self.device_.trace(PairStage::kPublished);
            if (!event->LobbyId || self.lobby_ != event->LobbyId) return self.stop(Why::kGone);
            // Re-read after the response. A member can have left or a new
            // owner can have been appointed during this call.
            self.dirty_ = true;
        });
    } else fail(result);
    sdk.LobbyModification_Release(changes);
}

void OpenDungeon::pause() {
    player.offline();
    playing_ = false;
    if (deadline_ == 0) deadline_ = device_.now + 15;
    refresh_ = device_.now + 1;
}

void OpenDungeon::changed(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo& event) {
    if (stopped || !joined_ || !event.LobbyId || lobby_ != event.LobbyId) return;
    using Change = EOS_ELobbyMemberStatus;
    const auto status = event.CurrentStatus;
    if (status == Change::EOS_LMS_CLOSED || (event.TargetUserId == me_ &&
        (status == Change::EOS_LMS_KICKED || status == Change::EOS_LMS_LEFT || status == Change::EOS_LMS_DISCONNECTED))) {
        joined_ = false;
        return stop(Why::kGone);
    }
    if (status == Change::EOS_LMS_PROMOTED) promoted_ = event.TargetUserId;
    // Only the owner runs the game. When somebody else goes, everybody plays on until the owner has written it down.
    const auto owner = users_.find(player.roster().owner);
    if (status == Change::EOS_LMS_PROMOTED || owner == users_.end() ||
        (owner->second == event.TargetUserId && status != Change::EOS_LMS_JOINED)) pause();
    dirty_ = true;
}

bool OpenDungeon::read(EOS_HLobbyDetails details, EOS_ProductUserId& owner, Membership& roster, Users& users,
                       uint32_t& leader, uint32_t& checksum) {
    auto& sdk = device_.sdk;
    EOS_LobbyDetails_CopyInfoOptions info_options{};
    info_options.ApiVersion = EOS_LOBBYDETAILS_COPYINFO_API_LATEST;
    EOS_LobbyDetails_Info* info = nullptr;
    const auto result = sdk.LobbyDetails_CopyInfo(details, &info_options, &info);
    if (result != Result::EOS_Success || !info) return device_.mismatch(PairStage::kInfo, result);
    owner = info->LobbyOwnerUserId;
    const bool valid = compatible(*info);
    const bool same = info->LobbyId && lobby_ == info->LobbyId;
    sdk.LobbyDetails_Info_Release(info);
    if (!valid) return false;
    if (!same) return device_.mismatch(PairStage::kLobby);
    if (promoted_ && owner != promoted_) return device_.mismatch(PairStage::kOwner);
    const auto run = attribute(details, "OPEN_RUN", PairStage::kRun);
    if (!run) return false;
    const auto epoch = attribute(details, "OPEN_EPOCH", PairStage::kEpoch);
    if (!epoch) return false;
    const auto set = attribute(details, "OPEN_SET", PairStage::kSet);
    if (!set) return false;
    roster.run = static_cast<uint32_t>(run >> 32);
    leader = static_cast<uint32_t>(run);
    roster.term = static_cast<uint32_t>(epoch >> 32);
    roster.revision = static_cast<uint32_t>(epoch);
    roster.committed = static_cast<uint32_t>(set >> 32) - 1;
    checksum = static_cast<uint32_t>(set);
    if (roster.run != run_ || !leader) return device_.mismatch(PairStage::kRunMismatch);
    if (!roster.term || !roster.revision || !(set >> 32) || roster.term < player.roster().term ||
        roster.revision < player.roster().revision) return device_.mismatch(PairStage::kRevision);
    EOS_LobbyDetails_GetMemberCountOptions count{};
    count.ApiVersion = EOS_LOBBYDETAILS_GETMEMBERCOUNT_API_LATEST;
    auto size = sdk.LobbyDetails_GetMemberCount(details, &count);
    if (!size || size > seats_) return device_.mismatch(PairStage::kMemberCount);
    std::set<EOS_ProductUserId> present;
    std::set<uint32_t> visits;
    for (uint32_t i = 0; i < size; ++i) {
        EOS_LobbyDetails_GetMemberByIndexOptions index{};
        index.ApiVersion = EOS_LOBBYDETAILS_GETMEMBERBYINDEX_API_LATEST;
        index.MemberIndex = i;
        const auto user = sdk.LobbyDetails_GetMemberByIndex(details, &index);
        if (!user || !present.insert(user).second) return device_.mismatch(PairStage::kMember);
        const auto seat = attribute(details, "OPEN_VISIT", PairStage::kVisit, user);
        if (!seat) {
            if (user == owner || user == me_) return false;
            continue;  // the service admits before the member can opt in to keeping a copy
        }
        const auto visit = static_cast<uint32_t>(seat >> 1);
        const bool willing = (seat & 1) != 0;
        const auto who = alias(sdk, user, run_);
        if (seat > UINT32_MAX || !visit || !visits.insert(visit).second || !who || !users.emplace(who, user).second)
            return device_.mismatch(PairStage::kDuplicate);
        if (user == me_ && (visit != visit_ || willing != willing_)) return device_.mismatch(PairStage::kVisitMismatch);
        roster.members.emplace(who, dungeon::Member{visit, willing});
        if (user == owner) roster.owner = who;
    }
    if (!roster.owner || !visits.count(visit_) || !present.count(me_)) return device_.mismatch(PairStage::kMissing);
    return true;
}

void OpenDungeon::inspect() {
    EOS_Lobby_CopyLobbyDetailsHandleOptions copy{};
    copy.ApiVersion = EOS_LOBBY_COPYLOBBYDETAILSHANDLE_API_LATEST;
    copy.LocalUserId = me_;
    copy.LobbyId = lobby_.c_str();
    EOS_HLobbyDetails details = nullptr;
    const auto result = device_.sdk.Lobby_CopyLobbyDetailsHandle(device_.lobbies, &copy, &details);
    if (result != Result::EOS_Success || !details) {
        device_.trace(PairStage::kDetails, result);
        return pause();
    }
    EOS_ProductUserId owner = nullptr;
    Membership roster;
    Users users;
    uint32_t leader = 0, checksum = 0;
    const bool valid = read(details, owner, roster, users, leader, checksum);
    device_.sdk.LobbyDetails_Release(details);
    if (!valid) return pause();
    const auto local = alias(device_.sdk, me_, run_);
    if (!users.count(local) || users.at(local) != me_) {
        device_.trace(PairStage::kLocal);
        return pause();
    }
    promoted_ = nullptr;
    if (owner != me_) passing_ = false;
    if (roster.members.at(roster.owner).visit != leader) {
        device_.trace(PairStage::kLeader);
        pause();
        if (owner == me_ && !passing_) inherit(roster, users, local);
        return;
    }
    // The game goes on with the last agreed roster as long as the same owner runs it, and this looks again in a moment.
    const auto& agreed = player.roster();
    const bool settled = playing_ && roster.term == agreed.term && roster.owner == agreed.owner;
    const auto hold = [&] {
        if (settled) refresh_ = device_.now + 0.25;
        else pause();
    };
    if (owner == me_ && (passing_ || !willing_ || stamped_ != roster.revision)) {
        device_.trace(PairStage::kStamp);
        return hold();
    }
    // Somebody has come or gone, or a successor sleeps. Only the owner writes down with whom the run goes on.
    const bool sleeper = player.overdue() && roster.revision == agreed.revision;
    if (checksum != signature(roster) || sleeper) {
        device_.trace(PairStage::kChecksum);
        hold();
        if (owner == me_ && device_.now >= publish_after_) {
            ++roster.revision;
            roster.committed = player.copy().change;
            publish(&roster, false);
        }
        return;
    }
    if (!roster.members.at(roster.owner).willing || (founding_ && owner != me_)) {
        device_.trace(PairStage::kAuthority);
        return stop(Why::kGone);
    }
    if (playing_ && roster.revision == player.roster().revision && roster.term == player.roster().term &&
        users == users_ && signature(player.roster()) == checksum) return connect();
    install(roster, users, local);
}

void OpenDungeon::inherit(Membership& roster, const Users& users, Id local) {
    // EOS may assign the lobby to a guest who declined hosting. Such a guest
    // can promote a volunteer, but must never take a step as game host.
    const auto& previous = player.roster();
    if (previous.run != roster.run || previous.term != roster.term || previous.revision != roster.revision ||
        !previous.present(local, visit_)) return stop(Why::kGone);
    const auto backups = previous.backups();
    for (auto candidate : backups) {
        if (candidate != local) continue;
        if (!willing_ || !player.loaded(previous.revision) || player.copy().id != run_ ||
            player.copy().change < roster.committed) return stop(Why::kGone);
        if (device_.now < publish_after_) return;
        ++roster.term;
        ++roster.revision;
        roster.committed = player.copy().change;
        return publish(&roster, false);
    }
    for (auto candidate : backups) {
        if (roster.present(candidate, previous.members.at(candidate).visit) && roster.members.at(candidate).willing &&
            users_.at(candidate) == users.at(candidate)) return promote(users.at(candidate));
    }
    stop(Why::kGone);
}

void OpenDungeon::install(const Membership& roster, const Users& users, Id local) {
    device_.trace(PairStage::kInstall);
    if (!player.notice(roster, local)) return stop(Why::kGone);
    device_.trace(PairStage::kPlaying);
    founding_ = false;
    playing_ = true;
    refresh_ = 0;
    if (!leaving) deadline_ = 0;
    users_ = users;
    connect();
    if (leaving && (!player.serving() || roster.backups().empty())) stop(Why::kNothing);
}

void OpenDungeon::promote(EOS_ProductUserId next) {
    if (busy_ || passing_ || !next || next == me_) return;
    EOS_Lobby_PromoteMemberOptions options{};
    options.ApiVersion = EOS_LOBBY_PROMOTEMEMBER_API_LATEST;
    options.LocalUserId = me_;
    options.TargetUserId = next;
    options.LobbyId = lobby_.c_str();
    pause();
    passing_ = busy_ = true;
    device_.trace(PairStage::kPromote);
    device_.sdk.Lobby_PromoteMember(device_.lobbies, &options, this, [](const EOS_Lobby_PromoteMemberCallbackInfo* event) {
        auto& self = open_room(event->ClientData);
        if (!self.completed(event->ResultCode)) return;
        if (self.leaving) {
            self.handed_off_ = true;
            self.stop(Why::kNothing);
        } else self.dirty_ = true;
    });
}

}  // namespace beyond::epic

#endif
