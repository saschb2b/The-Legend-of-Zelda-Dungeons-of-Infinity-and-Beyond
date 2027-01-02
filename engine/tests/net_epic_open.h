// Exercise the real meeting, roster, lobby search and relayed packet path
// without platform initialization, accounts, credentials or a network.
#pragma once

#include "tests/net_epic_directory.h"

namespace beyond::epic::test {

inline void run_steps(unsigned count, std::initializer_list<OpenDevice*> players) {
    for (unsigned i = 0; i < count; ++i) for (auto* peer : players) peer->step();
}

inline void open_consent() {
    OpenHub hub;
    OpenDevice guest(hub);
    check(guest.session.can_open_dungeon() && !guest.session.open_dungeon(false, true) &&
          !hub.finds && !hub.creates && !guest.status, "a menu or No cannot start the service");
    guest.enter();
    guest.game->leave();
    guest.step();
    check(guest.game->stopped && !hub.finds && !guest.status && !guest.link->starting, "cancel before the first tick");
    hub.reject_relay = true;
    guest.enter();
    guest.step();
    check(guest.game->stopped && guest.game->why == Why::kNoConnection && !hub.finds && !hub.creates,
          "no fallback to direct discovery");
    hub.reject_relay = false;
    guest.enter(false);
    run_steps(260, {&guest});
    check(guest.game->stopped && guest.game->why == Why::kNoGame && !hub.creates, "no unwilling founder");
    hub.delay_create = true;
    guest.enter();
    guest.step();
    guest.game->leave();
    check(guest.game->stopped && !guest.session.open_dungeon(true, true) && hub.pending, "cancel during reservation");
    if (hub.pending) hub.pending();
    check(hub.rooms.empty() && guest.relay == Relay::EOS_RC_AllowRelays && !guest.request, "late reservation is left and settings restored");
    hub.delay_create = false;
    hub.delay_update = true;
    guest.enter();
    guest.step();
    guest.session.step(guest.now += 31);
    check(guest.game->stopped && guest.game->why == Why::kNoAnswer && !guest.game->player.serving(), "owner publication deadline");
    if (hub.pending) hub.pending();
    check(!guest.game->player.serving() && hub.rooms.empty(), "delayed publication cannot revive the canceled host");
    hub.delay_update = false;
    guest.enter();
    run_steps(8, {&guest});
    check(guest.game->player.serving(), "the device can host after cleanup");
    guest.logout();
    check(guest.game->stopped && guest.game->why == Why::kNoConnection && hub.rooms.empty(), "lost device authentication closes the public game");
}

inline void open_diagnostics() {
    OpenHub hub;
    hub.report_join_by_id = true;
    OpenDevice host(hub);
    host.link->test_pair = true;
    hub.reject_relay = true;
    host.enter();
    host.step();
    check(host.game->stopped && host.link->pair_stage == PairStage::kForceRelay && host.link->pair_result == Result::EOS_Disabled,
          "pair records the relay error before discovery");

    hub.reject_relay = false;
    hub.delay_update = true;
    host.enter();
    host.step();
    if (!host.here || !hub.pending) return check(false, "expected pending publication");
    check(host.link->pair_stage == PairStage::kPublish && host.link->pair_result == Result::EOS_Success,
          "new reservation waits for publication without the old error");
    host.here->bucket += "-wrong";
    hub.pending();
    host.step();
    check(!host.game->player.serving() && host.link->pair_stage == PairStage::kBucket,
          "pair distinguishes an incompatible lobby from a slow update");
    host.here->bucket = host.bucket;
    host.here->members.at(host.id).clear();
    host.session.step(host.now += 2);
    check(!host.game->player.serving() && host.link->pair_stage == PairStage::kVisit && host.link->pair_result == Result::EOS_NotFound,
          "missing local consent is identified without logging its value");
    host.session.step(host.now += 31);
    check(host.game->stopped && host.game->why == Why::kNoAnswer && hub.rooms.empty() &&
          host.link->pair_stage == PairStage::kVisit && host.link->pair_result == Result::EOS_NotFound,
          "timeout and cleanup preserve the last failed snapshot check");
}

inline void open_privacy() {
    OpenHub hub;
    OpenDevice host(hub), guest(hub);
    host.link->test_pair = guest.link->test_pair = true;
    hub.invites_on_publish = true;  // A change of visibility may bring its own default.
    hub.report_join_by_id = true;  // The live public snapshot reports this despite the creation flag.
    const auto disable = host.fake.LobbyModification_SetInvitesAllowed;
    host.fake.LobbyModification_SetInvitesAllowed = [](auto, const auto*) { return Result::EOS_AccessDenied; };
    host.enter();
    host.step();
    check(host.game->stopped && hub.rooms.empty() && host.link->pair_stage == PairStage::kDisableInvites &&
          host.link->pair_result == Result::EOS_AccessDenied, "failure to disable invites cancels publication");

    host.fake.LobbyModification_SetInvitesAllowed = disable;
    host.enter();
    run_steps(8, {&host});
    if (!host.here || !host.updated) return check(false, "expected advertised room");
    check(host.game->player.serving() && host.game->player.ready() && host.here->advertised &&
          !host.here->invites && host.here->join_by_id, "a public owner starts when the service reports join by ID");

    host.here->invites = true;
    host.updated();
    host.step();
    guest.enter(false);
    guest.step();
    check(!host.game->player.serving() && !hub.joins && host.link->pair_stage == PairStage::kInvites &&
          guest.link->pair_stage == PairStage::kInvites, "both clients reject an invitation-enabled snapshot");
    host.here->invites = false;
    host.here->presence = true;
    host.updated();
    host.step();
    guest.session.step(guest.now += 5);
    check(!host.game->player.serving() && !hub.joins && guest.game->stopped && host.link->pair_stage == PairStage::kFeatures &&
          guest.link->pair_stage == PairStage::kFeatures, "both clients reject presence even when invitations are off");
    host.here->presence = false;
    host.here->rtc = true;
    host.updated();
    host.step();
    guest.enter(false);
    guest.step();
    check(!host.game->player.serving() && !hub.joins && host.link->pair_stage == PairStage::kFeatures &&
          guest.link->pair_stage == PairStage::kFeatures, "both clients reject voice rooms before joining");
    host.here->rtc = false;
    host.here->advertised = false;
    host.updated();
    host.step();
    check(!host.game->player.serving() && host.link->pair_stage == PairStage::kPermission,
          "the reported capability cannot make an unlisted room public");

    host.here->advertised = true;
    host.updated();
    host.step();
    guest.session.step(guest.now += 5);
    run_steps(150, {&host, &guest});
    check(hub.joins == 1 && guest.here && guest.here == host.here && guest.here->join_by_id &&
          host.game->player.serving() && guest.game->player.ready() && host.game->player.roster().members.size() == 2 &&
          guest.link->dungeon && guest.link->dungeon->relayed(host.game->player.local()),
          "the guest uses the public search result and a confirmed relay when join by ID is reported");
    guest.game->leave();
    run_steps(90, {&host});
    host.game->leave();
}

inline void open_race() {
    OpenHub hub;
    hub.report_join_by_id = true;
    OpenDevice host(hub), guest(hub), stranger(hub);
    host.enter();
    run_steps(8, {&host});
    check(host.game->player.serving() && host.game->player.ready() && hub.rooms.size() == 1, "the only willing player can begin");
    const auto run = host.game->player.roster().run;
    host.session.invite("Friend", 4);
    check(!host.session.active() && !host.session.open_dungeon(true, true), "the owner cannot start a second meeting");
    if (!host.request) return check(false, "public listener");
    host.request(stranger.id);
    check(host.accepted.empty(), "a stranger cannot identify itself as a member");
    hub.hidden = true;
    guest.enter();
    run_steps(60, {&host, &guest});
    check(hub.finds == 2 && hub.creates == 2 && hub.rooms.size() == 1 && !hub.joins, "the collision waits for indexing");
    hub.hidden = false;
    run_steps(260, {&host, &guest});
    auto& owner = host.game->player;
    auto& other = guest.game->player;
    check(hub.finds == 3 && hub.joins == 1 && owner.roster().members.size() == 2 && other.ready() &&
          owner.local() == other.roster().owner && owner.roster().run == other.roster().run &&
          owner.roster().revision == other.roster().revision, "two clients converge on one occupied game");
    if (!other.ready() || !host.link->dungeon || !guest.link->dungeon) return;
    check(host.link->dungeon->relayed(other.local()) && guest.link->dungeon->relayed(owner.local()), "both endpoints confirm a relay");
    const auto queued = guest.inbox.size();
    host.interrupt(guest.id);
    run_steps(6, {&host});
    check(!host.link->dungeon->relayed(other.local()) && guest.inbox.size() == queued, "no game packets while the relay is interrupted");
    host.connected(guest.id, Route::EOS_NCT_RelayedConnection);
    check(other.ask({dungeon::Act::kBreach, 0, dungeon::kRooms, 4}), "guest opens a path");
    run_steps(20, {&host, &guest});
    check(hub.packets && other.answer() == 1 && owner.view().routes.count(4), "guest action arrives via the SDK");
    check(owner.ask({dungeon::Act::kArena, 0, dungeon::kRooms, owner.local()}), "host chooses a solo arena");
    run_steps(15, {&host, &guest});
    check(owner.answer() == 1, "solo arena started");
    for (int tick = 0; tick < 8; ++tick) {
        host.session.step(host.now += 1.0 / 60);
        host.game->step({});
        guest.step();
    }
    const auto& hero = owner.copy().heroes.at(owner.local());
    check(hero.pose.room == dungeon::kRooms && hero.arena == owner.local(), "a pause keeps the last pose and arena");
    host.game->step({0, 12, 30, 2, 1});
    check(!hero.pose.room && hero.pose.x == 12 && !hero.arena, "a real entrance pose still moves to room zero");
    run_steps(12, {&host, &guest});
    auto old = host.link->dungeon;
    host.game->leave();
    run_steps(150, {&host, &guest});
    check(hub.passes == 1 && old->handed_off() && old->drained() && !owner.serving() && other.serving() &&
          other.roster().term == 2 && other.roster().members.size() == 1 && other.view().routes.count(4), "one survivor serves after a confirmed handoff");
    const auto was = owner.local();
    const auto visit = owner.roster().members.at(was).visit;
    host.enter();
    run_steps(160, {&host, &guest});
    check(!host.game->player.serving() && host.game->player.ready() && host.game->player.local() == was &&
          !other.roster().present(was, visit) && other.serving(), "former host returns only as a guest on a fresh visit");
    host.game->leave();
    run_steps(100, {&guest});
    guest.game->leave();
    check(hub.rooms.empty(), "the last departure releases the name");
    guest.enter();
    run_steps(10, {&guest});
    check(guest.game->player.roster().run != run && !guest.game->player.view().routes.count(4), "fresh run after empty");
}

inline void open_hard_loss() {
    OpenHub hub;
    OpenDevice host(hub), observer(hub), backup(hub);
    host.enter();
    run_steps(10, {&host});
    observer.enter(false);
    backup.enter();
    run_steps(180, {&host, &observer, &backup});
    check(host.game->player.roster().members.size() == 3 && observer.accepted.size() == 1 && !observer.accepted.count(backup.id) &&
          !observer.game->player.copy().id, "a guest-only member receives neither a backup nor a guest line");
    check(observer.game->player.ask({dungeon::Act::kBreach, 0, dungeon::kRooms, 8}), "prepare a change before a hard loss");
    run_steps(20, {&host, &observer, &backup});
    check(observer.game->player.answer() == 1, "change confirmed");
    host.gone(observer.id);
    check(!observer.game->player.serving() && !host.game->player.serving(), "a promotion alone cannot make a server");
    run_steps(180, {&observer, &backup});
    check(hub.passes == 1 && !observer.game->player.serving() && backup.game->player.serving() &&
          observer.game->player.view().routes.count(8) && backup.game->player.view().routes.count(8),
          "an unwilling successor passes lobby ownership to a current volunteer");
    backup.game->leave();
    run_steps(10, {&observer, &backup});
    check(observer.game->stopped && !observer.game->player.serving() && hub.rooms.empty(), "no volunteer, no invented replacement");
}

// Two come within a moment, one leaves and one disappears. Nobody else stands still for it or is missing in the picture.
inline void open_arrivals() {
    OpenHub hub;
    OpenDevice host(hub), stays(hub), leaves(hub), breaks(hub);
    host.enter();
    run_steps(10, {&host});
    stays.enter();
    run_steps(180, {&host, &stays});
    auto& owner = host.game->player;
    auto& other = stays.game->player;
    check(owner.ready() && other.ready() && owner.roster().members.size() == 2, "two play");
    unsigned still = 0;
    const auto play = [&](unsigned steps, std::initializer_list<OpenDevice*> more) {
        for (unsigned i = 0; i < steps; ++i) {
            run_steps(1, {&host, &stays});
            run_steps(1, more);
            if (!owner.ready() || !other.ready() || !owner.view().others.count(other.local()) || !other.view().others.count(owner.local())) ++still;
        }
    };
    leaves.enter();
    play(5, {&leaves});
    breaks.enter();
    play(5, {&leaves, &breaks});
    check(other.ask({dungeon::Act::kBreach, 0, dungeon::kRooms, 14}), "a door in the middle of it");
    play(120, {&leaves, &breaks});
    check(!still && owner.roster().members.size() == 4 && other.view().others.size() == 3 && other.answer() == 1, "nobody stands still when two arrive");
    leaves.game->leave();
    play(5, {&leaves, &breaks});
    breaks.gone();
    play(120, {});
    check(!still && owner.roster().members.size() == 2 && other.view().others.size() == 1, "nor when one leaves and one disappears");
    leaves.enter();
    for (int i = 0; i < 600 && (!leaves.here || leaves.here->members.at(leaves.id).empty()); ++i) play(1, {&leaves});
    hub.pending = {};
    hub.delay_update = true;  // the owner writes the newcomer down, and the service takes its time
    play(60, {&leaves});
    check(hub.pending && owner.roster().members.size() == 2 && !still, "nobody waits for the service");
    hub.delay_update = false;
    const auto finish = hub.pending;
    hub.pending = {};
    if (finish) finish();
    play(60, {&leaves});
    check(!still && owner.roster().members.size() == 3 && leaves.game->player.ready(), "then there are three");
    host.gone(stays.id);
    stays.step();
    check(!other.ready(), "without an owner everybody waits");
    run_steps(180, {&stays, &leaves});
    check(other.serving() && other.view().routes.count(14) && leaves.game->player.ready(), "until the next one is written down");
}

// The line of one player breaks or is full. Everybody else plays on meanwhile, and a little later it is there again.
inline void open_lost_line() {
    OpenHub hub;
    OpenDevice host(hub), backup(hub), guest(hub);
    host.enter();
    run_steps(10, {&host});
    backup.enter();
    guest.enter(false);
    run_steps(180, {&host, &backup, &guest});
    auto& owner = host.game->player;
    auto& other = backup.game->player;
    auto& loses = guest.game->player;
    check(owner.roster().members.size() == 3 && other.ready() && loses.ready(), "three play");
    unsigned still = 0;
    const auto play = [&](unsigned steps) {
        for (unsigned i = 0; i < steps; ++i) {
            run_steps(1, {&host, &backup, &guest});
            if (!owner.ready() || !other.ready() || other.view().others.size() != 2) ++still;
        }
    };
    host.cut(guest);
    check(other.ask({dungeon::Act::kBreach, 0, dungeon::kRooms, 10}), "a door for the one with a line");
    play(30);
    check(!still && other.answer() == 1, "nobody else stands still for a lost line");
    check(loses.ask({dungeon::Act::kBreach, 0, dungeon::kRooms, 11}), "a door for the one without");
    play(90);
    check(host.link->dungeon->relayed(loses.local()) && guest.link->dungeon->relayed(owner.local()) && loses.answer() == 1,
          "the line is there again, and the door is open");
    for (auto refusal : {Result::EOS_LimitExceeded, Result::EOS_NoConnection}) {
        backup.refusal = refusal;
        check(loses.ask({dungeon::Act::kBreach, 0, dungeon::kRooms, refusal == Result::EOS_NoConnection ? 12u : 13u}), "the next door");
        play(60);
        if (loses.answer() || host.game->stopped) return check(false, "a full line ends no game");
        backup.refusal = Result::EOS_Success;
        play(120);
        check(host.link->dungeon->relayed(other.local()) && loses.answer() == 1, "the other copy arrives when there is room again");
    }
    check(owner.ready() && other.ready() && owner.roster().members.size() == 3, "all three are still there");
}

// A phone in a pocket. Its player stays in the lobby and on the line, but nothing answers there any more.
inline void open_sleeper() {
    OpenHub hub;
    OpenDevice host(hub), guest(hub), sleeper(hub);
    host.enter();
    run_steps(10, {&host});
    guest.enter();
    sleeper.enter();
    run_steps(180, {&host, &guest, &sleeper});
    auto& player = guest.game->player;
    check(host.game->player.roster().members.size() == 3 && player.ready() && sleeper.game->player.copy().id, "both guests keep a copy");
    check(player.ask({dungeon::Act::kBreach, 0, dungeon::kRooms, 9}), "a door");
    run_steps(60, {&host, &guest});
    check(!player.answer(), "a second of silence holds the receipt back");
    run_steps(120, {&host, &guest});
    check(player.answer() == 1, "then the run goes on without the sleeper");
    const auto revision = player.roster().revision;
    run_steps(20 * dungeon::kSecond, {&host, &guest});
    check(host.game->player.serving() && !host.game->stopped && player.ready() && player.roster().revision == revision,
          "and it does not end after fifteen seconds");
    host.gone(sleeper.id);
    run_steps(180, {&sleeper, &guest});
    check(sleeper.game->stopped && player.serving() && player.view().routes.count(9), "the sleeper cannot take over, whoever kept up does");
}

inline void open_boundaries() {
    OpenHub hub;
    OpenDevice host(hub), guest(hub), probe(hub), other(hub);
    host.enter();
    run_steps(8, {&host});
    probe.link->test_pair = true;
    probe.enter();
    other.link->rules = 26;
    other.enter();
    guest.enter();
    run_steps(150, {&host, &guest, &probe, &other});
    check(hub.rooms.size() == 3 && probe.here != host.here && other.here != host.here &&
          probe.here && probe.here->seats == 2 && guest.here == host.here, "separate test bucket and version even with stray search results");
    check(probe.link->pair_stage == PairStage::kPlaying && host.link->pair_stage == PairStage::kStart,
          "only the opt-in pair records stages");
    if (!guest.connected) return check(false, "expected connection listeners");
    auto notify = guest.connected;
    notify(host.id, Route::EOS_NCT_DirectConnection);
    check(guest.game->stopped && guest.game->why == Why::kNoConnection && hub.closes && guest.accepted.empty(),
          "a renegotiation to direct fails closed");
    run_steps(150, {&host});
    guest.drop_copies = true;
    guest.enter();
    run_steps(120, {&host, &guest});
    check(host.game->player.roster().members.size() == 2 && !guest.game->player.loaded(host.game->player.roster().revision),
          "returning member missed the current checkpoint");
    host.gone(guest.id);
    run_steps(8, {&guest});
    check(!guest.game->player.serving() && guest.game->stopped, "an unconfirmed replacement cannot recreate the run");
}

inline void open_capacity() {
    OpenHub hub;
    OpenDevice host(hub), extra(hub), overflow(hub), choose(hub);
    std::vector<std::unique_ptr<OpenDevice>> peers;
    host.enter();
    run_steps(8, {&host});
    for (unsigned i = 1; i < dungeon::kSeats; ++i) {
        auto& next = peers.emplace_back(std::make_unique<OpenDevice>(hub));
        next->enter();
        next->step();
    }
    for (int i = 0; i < 180; ++i) {
        host.step();
        for (auto& peer : peers) peer->step();
    }
    check(host.game->player.roster().members.size() == 32 && host.accepted.size() == 31 &&
          host.game->player.view().others.size() == 31, "32 including the host in one room");
    for (auto& peer : peers) check(peer->game->player.ready() && peer->accepted.size() == 1, "only the host has a line to each guest");
    extra.enter(false);
    run_steps(260, {&extra});
    check(extra.game->stopped && !extra.here && hub.rooms.size() == 1 && hub.joins == 31, "the 33rd cannot join the full game");
    overflow.enter();
    run_steps(265, {&overflow});
    check(hub.rooms.size() == 2 && overflow.here != host.here && overflow.game->player.serving(), "a second willing founder can open another slot");
    peers.back()->game->leave();
    choose.enter(false);
    choose.step();
    check(choose.here == host.here && choose.here != overflow.here, "the fuller compatible room wins even when listed last");
    choose.game->leave();
    for (auto& peer : peers) peer->game->leave();
    run_steps(120, {&host});
    host.game->leave();
    overflow.game->leave();
    check(hub.rooms.empty(), "both lobbies emptied");
}

inline void open_dungeon() {
    open_consent();
    open_diagnostics();
    open_privacy();
    open_race();
    open_hard_loss();
    open_arrivals();
    open_lost_line();
    open_sleeper();
    open_boundaries();
    open_capacity();
    std::puts("Open dungeon SDK mock: consent, occupied rooms, 32 seats, relay, handoff, hard loss and last exit");
}

}  // namespace beyond::epic::test
