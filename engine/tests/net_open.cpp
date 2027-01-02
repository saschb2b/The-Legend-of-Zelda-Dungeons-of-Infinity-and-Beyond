// No account, SDK or game files. Drive the same membership, transactions and packets as the game.
#include "net/open_recovery.h"
#include "tests/system_checks.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <deque>
#include <utility>

using namespace beyond;
using namespace beyond::dungeon;

namespace {

void lifetime() {
    Directory service;
    auto& rain = service.rows[0];
    check(!rain.join(11, false), "no unwilling founder");
    check(!rain.join(11, true, false), "no direct path");
    auto first = rain.join(11, true);
    auto next = rain.join(22, true);
    check(first && next && first != next && rain.owner == first, "first arrival wins");
    check(!rain.join(22, true), "one seat per identity");
    auto run = rain.run;
    for (unsigned i = 3; i <= 32; ++i) check(rain.join(100 + i, true) != 0, "fills");
    check(!rain.join(33, true), "full");
    auto term = rain.term;
    check(!rain.promote(next, term, first), "only the owner can promote");
    check(rain.promote(first, term, next), "service confirms ownership");
    check(!rain.promote(first, term, next), "no delayed promotion");
    auto visit = rain.members.at(first).visit;
    rain.depart(first, visit);
    check(rain.join(11, true) == first && rain.members.at(first).visit != visit, "return with fresh visit");
    rain.depart(first, visit);
    check(rain.members.size() == 32, "late disconnect");
    while (rain.members.size() > 1) {
        auto id = rain.members.begin()->first;
        if (id == next) id = rain.members.rbegin()->first;
        rain.depart(id, rain.members.at(id).visit);
    }
    check(rain.run == run && rain.owner == next, "one survivor");
    rain.depart(next, rain.members.at(next).visit);
    check(!rain.run && !rain.owner && rain.join(11, true) && rain.run != run, "empty then fresh");
}

void rules() {
    Lobby lobby;
    Run run;
    for (unsigned i = 1; i <= 8; ++i) lobby.join(i, true);
    run.reconcile(lobby);
    for (Id i = 1; i <= 8; ++i) run.move(i, {7 * kRooms + 2, 48, 96});
    const auto apply = [&](Id id, Act kind, uint32_t spot, uint32_t item = 0, uint32_t amount = 0, uint32_t cost = 0) {
        const auto& hero = run.heroes.at(id);
        if (kind == Act::kKey || kind == Act::kDrop || kind == Act::kSale || kind == Act::kChest) spot += 96 << 11;
        return run.apply(id, {kind, hero.last + 1, hero.pose.room, spot, item, amount, cost, hero.pose.spot()});
    };
    const uint32_t room = 7 * kRooms + 2;
    check(!run.apply(1, {Act::kDrop, 1, room, 44, 40, 100, 0, 48 + 96 * 2048}), "no remote pickup");
    check(apply(1, Act::kKey, 21) && !apply(2, Act::kKey, 21), "one floor key");
    check(apply(2, Act::kDoor, 12, room + 1) && !apply(1, Act::kDoor, 12, room + 1) &&
          run.open(room + 1, 12) && !run.keys[7], "both sides, one charge");
    View locks;
    constexpr uint32_t marker = 16777216 + 21 + 96 * 2048;
    check(locks.read(run.view(lobby, 8)) && locks.routes.count(marker) && locks.routes.count(12) && !locks.keys,
          "a spent shared key still marks its chest for another hero");
    run.move(8, {room + 1, 48, 96});
    run.step(lobby);
    check(locks.read(run.view(lobby, 8)) && !locks.routes.count(marker) && locks.routes.count(12),
          "the chest marker belongs only to its room while the door stays open on both sides");
    run.move(8, {room, 48, 96});
    check(apply(1, Act::kTorch, 22) && apply(2, Act::kTorch, 23), "light a room together");
    for (Id id : {1u, 2u}) {
        check(apply(id, Act::kChest, 40, 4, 1) && !apply(id, Act::kChest, 40, 4, 1), "private chest");
        check(apply(id, Act::kDrop, 31, 40, 60) && !apply(id, Act::kDrop, 31, 40, 60), "private drop");
        check(apply(id, Act::kDrop, 31, 5, 4), "another find on the same spot");
        check(apply(id, Act::kSale, 20, 36, 1, 50) && !apply(id, Act::kSale, 20, 36, 1, 50), "personal stock");
        check(run.heroes.at(id).purse == 10 && run.heroes.at(id).bag.at(36) == 1, "charged only on delivery");
    }
    // An ordinary key in personal stock is paid for once by each buyer.
    constexpr uint32_t key = 20 + 3 * 256;
    const Action buy{Act::kSale, run.heroes.at(1).last + 1, room, 24 + 96 * 2048, key, 2, 5, 48 + 96 * 2048};
    check(run.apply(1, buy) && run.apply(1, buy) && !apply(1, Act::kSale, 24, key, 2, 5) &&
          run.heroes.at(1).purse == 5 && !run.heroes.at(1).bag.count(key) && run.keys[7] == 1 && !run.keys[0],
          "an indexed key sale adds one floor key even with a retry and quantity two");
    check(apply(2, Act::kSale, 24, key, 2, 2) && run.heroes.at(2).purse == 8 && run.keys[7] == 2,
          "a coupon lowers the price for one of two buyers");
    check(!apply(1, Act::kSale, 145, 20, 1) && run.keys[7] == 2, "a remote sale cannot add a key");
    // Hero 3 found a rupee chest. The host has never heard of that money, or of his shelf without the potion.
    check(!run.heroes.at(3).purse && apply(3, Act::kSale, 20, 12, 1, 300) && !run.heroes.at(3).purse &&
          run.heroes.at(3).bag.at(12) == 1 && !apply(3, Act::kSale, 20, 12, 1, 300),
          "another price, other stock and rupees from a chest buy once");
    check(apply(1, Act::kFall, 0) && apply(2, Act::kHelp, 1) && !apply(3, Act::kHelp, 1), "one rescuer");
    check(apply(1, Act::kHit, 55, 768, 384, 1) && apply(2, Act::kHit, 55, 768, 512, 1), "both hit one enemy");
    View nearby;
    check(nearby.read(run.view(lobby, 3)) && nearby.wounds.at(55) == 768, "other players see one defeat");
    const auto swing = [&](Id id, uint32_t pack, std::vector<Blow> more) {
        return run.apply(id, {Act::kHit, run.heroes.at(id).last + 1, room, 60, 512, 256, pack, 0, std::move(more)});
    };
    check(swing(1, 1, {{61, 512, 512}, {62, 512, 128}}) && nearby.read(run.view(lobby, 3)) && nearby.wounds.at(60) == 256 && nearby.wounds.at(61) == 512 && nearby.wounds.at(62) == 128,
          "one swing for three");
    check(!swing(2, 2, {{62, 512, 128}}) && swing(2, 1, {{61, 512, 512}, {62, 512, 128}, {63, 0, 1}}) && nearby.read(run.view(lobby, 3)) &&
          nearby.wounds.at(60) == 512 && nearby.wounds.at(61) == 512 && nearby.wounds.at(62) == 256 && !nearby.wounds.count(63), "one of them had fallen already, and the others feel it");
    check(!swing(3, 1, {{61, 512, 512}}) && swing(3, 1, {{62, 512, 1}}), "a swing counts if it hits anybody who still stands");
    check(apply(1, Act::kClear, 0), "clear");
    check(!apply(1, Act::kHit, 0) && apply(2, Act::kHit, 56, 768, 256, 1) && nearby.read(run.view(lobby, 3)) && nearby.cleared && nearby.wounds.at(56) == 256,
          "whoever hides is fought together in a cleared room, too");
    run.step(lobby);
    for (Id i = 1; i <= 8; ++i) run.move(i, {i * kRooms, 80, 120});
    for (unsigned i = 1; i < kRecovery; ++i) run.step(lobby);
    check(run.rooms.at(room).cleared, "no early return");
    run.step(lobby);
    check(run.rooms.at(room).pack == 2 && !run.rooms.at(room).cleared && run.open(room, 12), "ordinary pack returns, routes stay");
    for (Id i = 1; i <= 8; ++i) {
        run.move(i, {room, 70, 32});
        if (i == 1) check(!apply(i, Act::kHit, 55, 768, 64, 1) && run.rooms.at(room).wounds.empty(), "no damage from the last pack");
        if (i == 5) check(!apply(i, Act::kArena, 1), "fifth companion waits for nobody");
        check(apply(i, Act::kArena, 0) && apply(i, Act::kHit, 0), "parallel arenas");
    }
    check(apply(2, Act::kHit, 55, 768, 128, 2) && nearby.read(run.view(lobby, 4)) && nearby.wounds.at(55) == 128 &&
          nearby.read(run.view(lobby, 5)) && nearby.wounds.empty(), "boss damage stays with the group");
    check(apply(1, Act::kWon, 0) && run.heroes.at(4).crystals == 128 && !run.heroes.at(5).crystals, "only this arena");
    check(run.move(1, {room + 1, 70, 32}) && run.move(1, {room, 70, 32}), "out of the room and in again");
    check(apply(1, Act::kArena, 1) && !apply(2, Act::kArena, 1) && !apply(1, Act::kWon, 0), "solo attempt has no inherited hits");
    check(apply(1, Act::kFall, 0) && !run.heroes.at(1).arena && run.heroes.at(5).arena == 5, "a wipe resets only this attempt");
    Run restored;
    const auto saved = run.checkpoint();
    check(restored.load(saved) && saved == restored.checkpoint(), "complete checkpoint");
    for (size_t size = 0; size < saved.size(); size += 17)
        check(!restored.load(Packet(saved.data(), saved.data() + size)) && saved == restored.checkpoint(), "partial copies never load");
    for (auto floor : {3u, 11u, 13u}) {
        run.move(1, {floor * kRooms, 48, 72});
        check(apply(1, Act::kArena, 1) && apply(1, Act::kHit, 0) && apply(1, Act::kWon, 0), "personal victory");
    }
    check(apply(1, Act::kFinish, 0) && !apply(2, Act::kFinish, 0) && run.move(2, {2 * kRooms, 16, 44}), "one ends, the others continue");
}

// Somebody leaves and presses Play now again. The same run may still be there, and it knows them.
void fresh_return(bool noticed) {
    Lobby lobby;
    Run run;
    const Id friendly = lobby.join(11, true), leaving = lobby.join(22, true);
    run.reconcile(lobby);
    constexpr uint32_t room = 3 * kRooms + 5, chest = 40 + 96 * 2048;
    const auto act = [&](Id id, Act kind, uint32_t spot, uint32_t item = 0, uint32_t amount = 0) {
        return run.apply(id, {kind, run.heroes.at(id).last + 1, room, spot, item, amount, 0, run.heroes.at(id).pose.spot()});
    };
    for (Id id : {friendly, leaving}) {
        check(run.move(id, {room, 48, 96}) && act(id, Act::kChest, chest, 4, 1) && act(id, Act::kArena, 0) &&
              act(id, Act::kHit, 0), "both open their chest and enter the fight");
    }
    check(act(leaving, Act::kFall, 0) && !run.move(leaving, {room, 50, 96}), "one falls");
    lobby.depart(leaving, lobby.members.at(leaving).visit);
    if (noticed) run.reconcile(lobby);
    check(lobby.join(22, true) == leaving, "the same number for the same person");
    run.reconcile(lobby);
    const auto& hero = run.heroes.at(leaving);
    check(!hero.last && hero.claims.empty() && hero.bag.empty() && !hero.down && !hero.arena, "a new visit begins with nothing");
    check(run.arenas.at(friendly).size() == 1 && run.heroes.at(friendly).arena == friendly, "the fight goes on without the old visit");
    check(run.move(leaving, {room, 48, 96}) && act(leaving, Act::kChest, chest, 4, 1), "the returning player walks and opens the chest");
    check(!act(friendly, Act::kChest, chest, 4, 1), "nobody who stayed opens it twice");
    Run taken;
    check(taken.load(run.checkpoint()), "a copy of the run");
    taken.reconcile(lobby);
    check(taken.checkpoint() == run.checkpoint(), "another host knows every visit");
}

// An open dungeon stays open as long as somebody is in it. Whoever goes leaves nothing behind, or one day the
// record is too large to pass on and the run ends for everybody.
void gone_for_good() {
    Lobby lobby;
    Run run;
    const Id stays = lobby.join(1, true);
    run.reconcile(lobby);
    check(run.move(stays, {kRooms, 48, 96}), "somebody is always there");
    size_t first = 0;
    bool same = true;
    for (uint64_t visitor = 2; visitor < 1200; ++visitor) {
        const Id who = lobby.join(visitor, false);
        run.reconcile(lobby);
        const auto act = [&](Act kind, uint32_t spot, uint32_t item = 0, uint32_t amount = 0, uint32_t cost = 0) {
            const auto& hero = run.heroes.at(who);
            return run.apply(who, {kind, hero.last + 1, hero.pose.room, spot, item, amount, cost, hero.pose.spot()});
        };
        bool all = run.move(who, {2 * kRooms, 48, 96}) && act(Act::kHit, 0);
        for (uint32_t i = 0; i < 100; ++i) all = all && run.move(who, {2 * kRooms, 2 * i, 96}) && act(Act::kDrop, 2 * i + 96 * 2048, 40, 1);
        all = all && run.move(who, {3 * kRooms, 48, 96}) && act(Act::kArena, who) && act(Act::kHit, 55, 14 * 256, 256, 1);
        if (visitor % 2) all = all && act(Act::kWon, 0);
        if (visitor <= 3) check(all, "a visitor strikes, finds a hundred things and fights a boss");
        lobby.depart(who, lobby.members.at(who).visit);
        run.reconcile(lobby);
        if (visitor == 2) first = run.checkpoint().size();
        same = same && run.checkpoint().size() == first;
    }
    check(first && same, "a thousand visitors later the record is as large as after the first one");
}

// An enemy falls at another place in every player's game, and a pot breaks somewhere else. The key of that room is still only one.
void one_key() {
    Lobby lobby;
    Run run;
    const Id first = lobby.join(11, true), second = lobby.join(22, true);
    run.reconcile(lobby);
    constexpr uint32_t room = 3 * kRooms + 5;
    const auto take = [&](Id id, uint32_t from) { return run.apply(id, {Act::kKey, run.heroes.at(id).last + 1, from, 1}); };
    check(run.move(first, {room, 900, 700}) && run.move(second, {room, 48, 96}), "two in one room");
    check(take(first, room) && !take(second, room) && run.keys[3] == 1, "one key, wherever it lay");
    check(!take(second, room + 1) && run.move(second, {room + 1, 48, 96}) && take(second, room + 1) && run.keys[3] == 2,
          "the next room has one of its own, for whoever is there");
}

// Every game has a boss of its own, and that of a friend falls a moment later. So the first victory must not end the fight of the others.
void group_boss() {
    Lobby lobby;
    Run run;
    Id id[5];
    for (int i = 0; i < 5; ++i) id[i] = lobby.join(static_cast<uint64_t>(11 * (i + 1)), true);
    run.reconcile(lobby);
    constexpr uint32_t room = 7 * kRooms + 5, life = 55, energy = 14 * 256;
    const auto act = [&](Id who, Act kind, uint32_t spot, uint32_t item = 0, uint32_t amount = 0, uint32_t cost = 0) {
        return run.apply(who, {kind, run.heroes.at(who).last + 1, room, spot, item, amount, cost});
    };
    struct Seen { uint32_t arena, lost; size_t others; };
    const auto sees = [&](Id who, uint32_t arena, uint32_t lost, size_t others) {
        View view;
        if (!view.read(run.view(lobby, who))) return false;
        return view.arena == arena && (view.wounds.count(life) ? view.wounds.at(life) : 0) == lost && view.others.size() == others;
    };
    for (Id who : {id[0], id[1], id[2]}) check(run.move(who, {room, 48, 96}) && act(who, Act::kArena, 0), "three go in together");
    check(act(id[0], Act::kHit, life, energy, energy - 256, 1) && act(id[1], Act::kHit, life, energy, 256, 1), "two of them strike");
    check(sees(id[0], id[0], energy, 2) && sees(id[1], id[0], energy, 2) && sees(id[2], id[0], energy, 2), "all three know that it has nothing left");

    check(act(id[0], Act::kWon, 0) && !act(id[0], Act::kWon, 0), "the first victory, and only once");
    check(run.heroes.at(id[0]).crystals == 128 && run.heroes.at(id[1]).crystals == 128 && !run.heroes.at(id[2]).crystals, "a crystal for whoever has struck");
    check(sees(id[1], id[0], energy, 2) && sees(id[2], id[0], energy, 2), "the others still know what their boss has lost");
    check(sees(id[0], id[0], energy, 2), "the victor and the others still see each other");
    check(run.move(id[3], {room, 48, 96}) && act(id[3], Act::kArena, 0) && sees(id[3], id[3], 0, 0), "nobody joins them any more, a new attempt is another one");

    check(run.move(id[0], {room + 1, 48, 96}) && run.move(id[0], {room, 48, 96}) && sees(id[1], id[0], energy, 1), "the victor leaves, and the fight keeps its number");
    check(act(id[3], Act::kFall, 0) && !run.heroes.at(id[3]).arena && act(id[0], Act::kArena, 0) && run.heroes.at(id[0]).arena == id[1],
          "whoever began that fight can begin another one meanwhile");
    check(sees(id[0], id[1], 0, 0) && sees(id[2], id[0], energy, 1), "and the two do not mix");
    Run copy;
    check(copy.load(run.checkpoint()) && copy.checkpoint() == run.checkpoint(), "another host can take over in the middle of it");

    check(act(id[1], Act::kWon, 0) && run.heroes.at(id[1]).arena == id[0], "the second boss falls");
    check(!act(id[2], Act::kWon, 0) && act(id[2], Act::kHit, 0) && act(id[2], Act::kWon, 0) && run.heroes.at(id[2]).crystals == 128, "the last one needs a part in it");
    check(!run.arenas.count(id[0]) && !run.heroes.at(id[1]).arena && !run.heroes.at(id[2]).arena, "now it is over for all of them");
    check(act(id[1], Act::kArena, 0) && run.heroes.at(id[1]).arena == id[1], "and they can begin again, with whoever is at it already");

    // Somebody goes out of a fight that he began, and comes back while a friend is still in it.
    check(run.move(id[4], {room, 48, 96}) && act(id[4], Act::kArena, 0) && run.heroes.at(id[4]).arena == id[1], "a friend comes in time");
    check(run.move(id[1], {room + 1, 48, 96}) && run.move(id[1], {room, 48, 96}) && act(id[1], Act::kArena, 0) && run.heroes.at(id[1]).arena == id[1] &&
          run.arenas.at(id[1]).size() == 3, "back in the same fight");
}

void transfer(bool hard, int cut) {
    Lobby lobby;
    Peer first, second;
    lobby.join(1, true);
    first.notice(lobby, 1);
    lobby.join(2, true);
    first.notice(lobby, 1);
    second.notice(lobby, 2);
    Packet delayed;
    auto exchange = [&](Peer& from, Peer& to) {
        for (const auto& mail : from.outgoing) {
            check(mail.second.size() <= kPacket, "bounded packets");
            to.receive(from.local(), mail.second);
            to.receive(from.local(), mail.second);
            if (from.local() == 1) delayed = mail.second;
        }
        from.outgoing.clear();
    };
    Pose pose{260, 100, 88};
    auto play = [&]() {
        first.step(pose);
        second.step(pose);
        exchange(first, second);
        exchange(second, first);
    };
    for (int i = 0; i < 10; ++i) play();
    check(second.ready() && second.view().others.size() == 1, "late arrival sees host");
    check(second.ask({Act::kDrop, 0, 260, 99 + 88 * 2048, 40, 60, 0, 88 + 88 * 2048}), "guest picks up rupees");
    for (int i = 0; i < 12; ++i) play();
    check(second.answer() == 1 && !second.answer(), "one receipt");
    check(second.ask({Act::kSale, 0, 260, 88 + 88 * 2048, 36, 1, 50, 88 + 88 * 2048}), "guest buys");
    for (int i = 0; i < cut; ++i) play();
    const auto old = static_cast<Membership>(lobby);
    if (!hard) {
        first.retiring();
        check(!first.successor(), "wait for final receipt");
        for (int i = 0; i < 6; ++i) play();
        check(first.successor() == 2 && first.copy().checkpoint() == second.copy().checkpoint(), "agreed copy");
    }
    first.offline();
    check(lobby.promote(1, lobby.term, 2), "promotion notice");
    lobby.depart(1, old.members.at(1).visit);
    check(second.notice(lobby, 2) && second.serving() && !first.serving(), "one survivor serves");
    for (int i = 0; i < 12; ++i) second.step(pose);
    check(second.answer() == 1 && !second.answer(), "sale resumed");
    const auto& hero = second.copy().heroes.at(2);
    check(hero.purse == 10 && hero.bag.at(36) == 1, "sale never paid twice");
    pose.room = 261;
    second.step(pose);
    check(!second.notice(old, 2) && second.serving(), "stale service notice refused");
    Peer returning;
    check(lobby.join(1, true) == 1 && returning.notice(lobby, 1) && second.notice(lobby, 2), "old host returns as guest");
    second.receive(1, delayed);
    for (int i = 0; i < 14; ++i) {
        second.step(pose);
        returning.step({260, 32, 32});
        exchange(second, returning);
        exchange(returning, second);
    }
    check(second.serving() && !returning.serving() && second.view().others.empty() && returning.view().others.empty(), "independent rooms");
    second.offline();
    for (unsigned i = 0; i <= kReturn; ++i) second.step(pose);
    check(!second.serving() && second.expired(), "no owner on silence");
}

void lose_backup(bool both_loaded) {
    Lobby lobby;
    Recovery recovery;
    std::array<Peer, 3> players;
    for (Id i = 1; i <= 3; ++i) lobby.join(i, true);
    for (Id i = 1; i <= 3; ++i) players[i - 1].notice(lobby, i);
    auto& host = players[0];
    auto& buyer = players[2];
    Packet previous;
    const auto play = [&](bool sale) {
        for (auto& peer : players) {
            peer.step({kRooms, 48, 96});
            for (const auto& mail : peer.outgoing) {
                if (sale && !both_loaded && peer.serving() && mail.first == 3 && mail.second.front() == kPackedState) continue;
                if (mail.first == 1 && recovery.observe(lobby, peer.local(), mail.second) && peer.local() == 3 && !sale) previous = mail.second;
                players[mail.first - 1].receive(peer.local(), mail.second);
            }
            peer.outgoing.clear();
        }
    };
    for (int tick = 0; tick < 12; ++tick) play(false);
    const auto pile = 48 + 96 * 2048;
    check(buyer.ask({Act::kDrop, 0, kRooms, pile, 40, 60, 0, pile}), "buyer has funds");
    for (int tick = 0; tick < 12; ++tick) play(false);
    check(buyer.answer() == 1 && !previous.empty() && players[1].copy().checkpoint() == buyer.copy().checkpoint(),
          "two backups at the same tick before the sale");
    const Action purchase{Act::kSale, 0, kRooms, pile - 4, 36, 1, 50, pile};
    check(buyer.ask(purchase), "sale with two volunteers");
    for (int tick = 0; tick < 12; ++tick) play(true);
    check(buyer.answer() == 1 && players[1].copy().heroes.at(3).purse == 10, "one acknowledged sale");
    check((buyer.copy().heroes.at(3).purse == 10) == both_loaded, "selective loss really happened");
    check(!recovery.observe(lobby, 3, previous), "late confirmation cannot supersede a later purchase");
    host.receive(3, previous);
    lobby.depart(2, lobby.members.at(2).visit);
    host.offline();  // no refresh between the two departures
    auto next = recovery.successor(lobby);
    if (!both_loaded) {
        check(!next && !recovery.successor(lobby, 3), "do not promote a stale copy after the only current backup leaves");
        check(lobby.promote(1, lobby.term, 3) && !buyer.notice(lobby, 3) && !buyer.serving(), "a stale owner must also refuse to serve");
        return;
    }
    check(next == 3 && lobby.promote(1, lobby.term, next), "choose the current survivor");
    lobby.depart(1, lobby.members.at(1).visit);
    check(buyer.notice(lobby, 3) && buyer.serving(), "survivor takes over alone");
    for (int tick = 0; tick < 6; ++tick) buyer.step({kRooms, 48, 96});
    check(buyer.ask(purchase), "try the same purchase again");
    for (int tick = 0; tick < 6; ++tick) buyer.step({kRooms, 48, 96});
    const auto& hero = buyer.copy().heroes.at(3);
    check(buyer.answer() == -1 && hero.purse == 10 && hero.bag.at(36) == 1, "the charge and purchase survive exactly once");
}

// The EOS lobby holds no per-sale journal. Every advertised replacement must
// have loaded a change before a receipt can become visible in that mode.
void public_receipts() {
    Lobby lobby;
    Peer host, first, last;
    for (Id i = 1; i <= 3; ++i) lobby.join(i, true);
    for (auto* peer : {&host, &first, &last}) peer->require_all_backups();
    host.notice(lobby, 1);
    first.notice(lobby, 2);
    last.notice(lobby, 3);
    const auto play = [&](bool deliver_last) {
        for (auto* peer : {&host, &first, &last}) {
            peer->step({kRooms, 30, 30});
            for (const auto& mail : peer->outgoing) {
                if (!deliver_last && mail.first == 3 && mail.second.front() == kPackedState) continue;
                auto& target = mail.first == 1 ? host : mail.first == 2 ? first : last;
                target.receive(peer->local(), mail.second);
            }
            peer->outgoing.clear();
        }
    };
    for (int tick = 0; tick < 12; ++tick) play(true);
    check(first.ask({Act::kDrop, 0, kRooms, 30 + 30 * 2048, 40, 60, 0, 30 + 30 * 2048}), "public guest requests a drop");
    for (int tick = 0; tick < 20; ++tick) play(false);
    check(first.copy().change > last.copy().change && !first.answer(), "one stale volunteer holds back the receipt");
    for (int tick = 0; tick < 30; ++tick) play(true);
    check(first.answer() == 1 && first.copy().change == last.copy().change, "all replacements own the public receipt");
    // Even the host's game view cannot add a peer to the authenticated roster.
    for (int tick = 0; tick < 3; ++tick) host.step({kRooms, 30, 30});
    bool attempted = false;
    for (auto& mail : host.outgoing) {
        if (mail.first != 2 || mail.second.front() == kPackedState || mail.second.size() < 16) continue;
        mail.second[mail.second.size() - 16] = 77;  // final nearby actor, outside this roster
        first.receive(1, mail.second);
        attempted = true;
    }
    check(attempted && !first.view().others.count(77), "only authenticated aliases in a room view");
    const auto revision = lobby.revision;
    check(last.loaded(revision) && !last.loaded(revision + 1), "only a copy for this membership qualifies");
}

// A phone in a pocket. Its player is still in the lobby, but nothing answers there any more.
void sleeping_successor() {
    Lobby lobby;
    std::array<Peer, 3> players;
    for (Id i = 1; i <= 3; ++i) lobby.join(i, true);
    for (Id i = 1; i <= 3; ++i) {
        players[i - 1].require_all_backups();
        players[i - 1].notice(lobby, i);
    }
    auto& host = players[0];
    auto& guest = players[1];
    auto& sleeper = players[2];
    const auto play = [&](unsigned ticks, bool sleeps) {
        for (unsigned tick = 0; tick < ticks; ++tick) {
            if (host.overdue()) {  // the service writes down a new revision for the owner
                ++lobby.revision;
                lobby.committed = host.copy().change;
                for (auto* peer : {&host, &guest}) check(peer->notice(lobby, peer->local()), "the next revision");
            }
            for (auto& peer : players) {
                if (sleeps && &peer == &sleeper) continue;
                peer.step({kRooms, 30, 30});
                for (const auto& mail : peer.outgoing) {
                    if (!sleeps || mail.first != 3) players[mail.first - 1].receive(peer.local(), mail.second);
                }
                peer.outgoing.clear();
            }
        }
    };
    play(12, false);
    check(guest.ask({Act::kBreach, 0, kRooms, 5}), "a door");
    play(kPatience / 2, true);
    check(!guest.answer(), "a second of silence holds the receipt back");
    play(kPatience, true);
    check(guest.answer() == 1 && guest.view().routes.count(5), "then the run goes on without the sleeper");
    for (unsigned door : {6u, 7u}) {
        check(guest.ask({Act::kBreach, 0, kRooms, door}), "the next door");
        play(20, true);
        check(guest.answer() == 1, "nobody waits for a sleeper twice");
    }
    play(2 * kReturn, true);
    check(host.serving() && !host.expired() && guest.ready() && lobby.revision == 4, "for as long as they like");
    auto taken = lobby;
    check(taken.promote(1, taken.term, 3) && !sleeper.notice(taken, 3), "a sleeper cannot take over with the old copy");
    check(sleeper.notice(lobby, 3), "awake again");
    play(kSecond, false);
    check(sleeper.ready() && !sleeper.loaded(lobby.revision) && !host.overdue(), "they play, and have no copy yet");
    play(kRecovery, false);
    check(sleeper.loaded(lobby.revision) && sleeper.copy().change == host.copy().change && lobby.revision == 4, "later they keep a copy again");
}

void moving_receipt() {
    Lobby lobby;
    Peer host, buyer, backup;
    for (Id i = 1; i <= 3; ++i) lobby.join(i, true);
    host.require_all_backups();
    host.notice(lobby, 1);
    buyer.notice(lobby, 2);
    backup.notice(lobby, 3);
    std::vector<Packet> held;
    const auto deliver = [&](Peer& from, bool delay) {
        for (const auto& mail : from.outgoing) {
            if (delay && mail.first == 3 && mail.second.front() == kPackedState) held.push_back(mail.second);
            else (mail.first == 1 ? host : mail.first == 2 ? buyer : backup).receive(from.local(), mail.second);
        }
        from.outgoing.clear();
    };
    const auto play = [&](unsigned x, bool delay) {
        buyer.step({kRooms, x, 40});
        if (delay && x == 41) {
            const auto sent = std::any_of(buyer.outgoing.begin(), buyer.outgoing.end(),
                [](const auto& mail) { return mail.second.front() == kPackedState; });
            check(sent, "a new pickup leaves on the next step between movement packets");
        }
        deliver(buyer, false);
        backup.step({kRooms, 60, 40});
        deliver(backup, false);
        host.step({kRooms, x + 20, 40});
        deliver(host, delay);
    };
    for (int tick = 0; tick < 12; ++tick) play(40, false);
    constexpr uint32_t spot = 41 + 40 * 2048;
    check(buyer.ask({Act::kKey, 0, kRooms, spot}), "request a shared key");
    for (unsigned x = 41; x <= 52; ++x) play(x, true);
    check(!held.empty() && buyer.copy().keys[1] == 1 && backup.copy().keys[1] == 0 &&
          !host.view().keys && !buyer.view().keys && !backup.view().keys && buyer.view().routes.empty() &&
          host.view().routes.empty() && backup.view().routes.empty() && !buyer.view().last && !buyer.answer(),
          "one loaded backup cannot reveal a key or a receipt");
    const auto moved = [](const Peer& peer, Id who, uint32_t before) {
        const auto& others = peer.view().others;
        return others.count(who) && others.at(who).x > before;
    };
    check(moved(host, 2, 46) && moved(buyer, 1, 66) && moved(backup, 2, 46),
          "both directions keep moving while the second checkpoint is in flight");

    for (const auto& packet : held) backup.receive(1, packet);
    deliver(backup, false);
    host.step({kRooms, 73, 40});
    deliver(host, false);
    check(buyer.answer() == 1 && !buyer.answer() && buyer.view().keys == 1 && backup.copy().keys[1] == 1 &&
          buyer.view().routes.count(16777216 + spot),
          "the final acknowledgment releases one receipt without a cadence wait");
}

// A local owner with no volunteers can confirm a change in a single step.
// Even then a bystander should see only the ordinary 20 Hz room traffic.
void busy_receipts() {
    Lobby lobby;
    Peer host, buyer, observer;
    for (Id i = 1; i <= 3; ++i) lobby.join(i, i == 1);
    host.notice(lobby, 1);
    buyer.notice(lobby, 2);
    observer.notice(lobby, 3);
    unsigned bystander = 0, bulk = 0;
    const auto play = [&] {
        for (auto* peer : {&buyer, &observer, &host}) {
            peer->step({kRooms, 60, 60});
            for (const auto& mail : peer->outgoing) {
                if (mail.first == 3) ++bystander;
                if (mail.first == 2 && mail.second.front() == kPackedState) ++bulk;
                auto& to = mail.first == 1 ? host : mail.first == 2 ? buyer : observer;
                to.receive(peer->local(), mail.second);
            }
            peer->outgoing.clear();
        }
    };
    for (int i = 0; i < 12; ++i) play();
    bystander = 0;
    for (unsigned i = 1; i <= 12; ++i) {
        check(host.ask({Act::kBreach, 0, kRooms, i}) && buyer.ask({Act::kBreach, 0, kRooms, 100 + i}),
              "two players can keep requesting changes");
        play();
        check(host.answer() == 1 && buyer.answer() == 1, "small receipts reach their owners promptly");
    }
    check(bystander == 4 && observer.view().routes.size() == 24, "rapid receipts preserve 20 Hz for bystanders");
    for (unsigned i = 0; i < 240; ++i) {
        if (!host.ask({Act::kBreach, 0, kRooms, 200 + i})) return check(false, "prepare a multipart room");
        play();
        if (host.answer() != 1) return check(false, "a local receipt never waits on a multipart view");
    }
    bulk = 0;
    check(buyer.ask({Act::kBreach, 0, kRooms, 500}), "request in a multipart room");
    play();
    check(!bulk, "a large ordered room does not jump ahead of its normal cadence");
    play();
    play();
    check(bulk == 2 && buyer.answer() == 1 && !buyer.answer(), "one multipart view delivers the receipt within three steps");
}

// Four players who are all equally far from each other. What one of them sends reaches the others so many steps later.
struct Apart {
    struct Mail { Id from, to; Packet bytes; };
    std::array<Peer, 4> players;
    std::vector<std::vector<Mail>> transit;
    unsigned tick = 0;
    explicit Apart(unsigned steps) : transit(steps + 1) {
        Lobby lobby;
        for (Id i = 1; i <= players.size(); ++i) lobby.join(i, true);
        for (Id i = 1; i <= players.size(); ++i) {
            players[i - 1].require_all_backups();
            players[i - 1].notice(lobby, i);
        }
    }
    void arrive() {
        for (auto& letter : std::exchange(transit[tick % transit.size()], {})) players[letter.to - 1].receive(letter.from, letter.bytes);
    }
    void step(Id who, Pose pose) {
        auto& peer = players[who - 1];
        peer.step(pose);
        for (auto& mail : peer.outgoing) transit[(tick + transit.size() - 1) % transit.size()].push_back({who, mail.first, std::move(mail.second)});
        peer.outgoing.clear();
    }
};

// A fight of four who strike all the time, 67 ms apart. The host has a copy on its way in almost every step, and whatever reaches it meanwhile has its turn right after that.
// One of them once got a single stroke through in a minute, and no chest opened for them either.
void busy_fight() {
    constexpr unsigned kWay = 4;
    Apart apart(kWay);
    auto& tick = apart.tick;
    std::array<unsigned, 4> asked{}, strokes{}, longest{};
    unsigned waited = 0, answers = 0;
    for (; tick < 60 * kSecond; ++tick) {
        apart.arrive();
        for (Id who = 1; who <= asked.size(); ++who) {
            auto& peer = apart.players[who - 1];
            auto& since = asked[who - 1];
            if (peer.answer()) {
                longest[who - 1] = std::max(longest[who - 1], tick - since);
                waited += tick - since;
                ++answers;
            }
            if (peer.ask({Act::kHit, 0, kRooms, who, 65535 * 256, 1, 1})) since = tick, ++strokes[who - 1];
            apart.step(who, {kRooms, 40 + who, 40});
        }
    }
    std::printf("strokes of four, 67 ms apart: %u answers after %.1f steps, of each of them %u %u %u %u\n",
        answers, static_cast<double>(waited) / answers, strokes[0], strokes[1], strokes[2], strokes[3]);
    for (Id who = 1; who <= asked.size(); ++who) {
        check(std::max(longest[who - 1], 60 * kSecond - asked[who - 1]) <= 6 * kWay + 6, "every stroke has its turn");
    }
}

// Somebody runs over a find and on, or through a door, before the host hears of it. It is theirs all the same.
void walks_on() {
    constexpr uint32_t way = 7, room = kRooms, next = room + 1;
    Apart apart(way);
    auto& runner = apart.players[2];
    Pose pose{room, 40, 40};
    const auto play = [&](unsigned steps, unsigned pace) {
        for (; steps; --steps, ++apart.tick, pose.x += pace) {
            apart.arrive();
            for (Id who = 1; who <= 4; ++who) {
                if (who != 3) apart.players[who - 1].answer(), apart.players[who - 1].ask({Act::kHit, 0, room, who, 65535 * 256, 1, 1});
                apart.step(who, who == 3 ? pose : Pose{room, 60, 60});
            }
        }
    };
    const auto takes = [&](uint32_t spot) { return runner.ask({Act::kDrop, 0, pose.room, spot, 40, 5, 0, pose.spot()}); };
    play(60, 0);
    check(takes(44 + 40 * 2048), "a find beside him");
    play(60, 3);
    check(pose.x == 220 && runner.answer() == 1, "he has run on, and it is his");
    play(20, 0);
    check(takes(230 + 40 * 2048), "one more before the door");
    play(1, 0);
    pose = {next, 8, 40};
    play(60, 1);
    check(runner.answer() == 1 && runner.view().room == next, "and through the door");
    check(runner.ask({Act::kDrop, 0, room, 244 + 40 * 2048, 40, 5, 0, 240 + 40 * 2048}), "one that he had touched before it, and the line was busy");
    play(60, 0);
    check(runner.answer() == 1, "is his as well");
    check(takes(200 + 40 * 2048), "nobody reaches so far");
    play(60, 0);
    check(runner.answer() == -1, "wherever he says that he stood");
    check(runner.ask({Act::kArena, 0, next, 0}), "a challenge");
    play(1, 0);
    pose = {next + 1, 8, 40};
    play(60, 0);
    check(runner.answer() == -1 && !runner.view().arena, "but nobody fights a boss from behind a door");
    check(runner.ask({Act::kHit, 0, pose.room, 1, 512, 256, 1}) && runner.also({2, 512, 256}) && runner.also({3, 512, 256}), "a swing at three");
    play(1, 0);
    check(!runner.also({4, 512, 256}), "it is on its way");
    play(60, 0);
    check(runner.answer() == 1 && runner.view().wounds.size() == 3, "and all three feel it at once");
}

void simultaneous() {
    Lobby lobby;
    std::array<Peer, kSeats> players;
    for (unsigned i = 1; i <= kSeats; ++i) lobby.join(i, true);
    for (unsigned i = 0; i < kSeats; ++i) players[i].notice(lobby, i + 1);
    auto play = [&](bool lose) {
        for (auto& player : players) {
            player.step({kRooms, 48, 96});
            for (const auto& mail : player.outgoing) {
                if (lose && player.serving() && mail.second.front() == kPackedState) continue;
                players[mail.first - 1].receive(player.local(), mail.second);
            }
            player.outgoing.clear();
        }
    };
    for (int tick = 0; tick < 12; ++tick) play(false);
    for (auto& peer : players) check(peer.ask({Act::kDrop, 0, kRooms, 48 + 96 * 2048, 40, 60, 0, 48 + 96 * 2048}), "same pile at once");
    // Discard the first copy. No receipt is visible before a volunteer confirms the retry.
    for (int tick = 0; tick < 15; ++tick) play(true);
    for (auto& peer : players) check(!peer.answer(), "no early receipt");
    for (int tick = 0; tick < 30; ++tick) play(false);
    for (auto& peer : players) check(peer.answer() == 1 && !peer.answer(), "every player received one share");
    check(players.front().copy().change == kSeats, "one ordered change per player");
}

// A successor has the last copy already. So it only gets what is new, and that fits into one packet however long the adventure lasts.
void only_news() {
    unsigned dice = 7;
    const auto roll = [&](unsigned sides) { return dice = dice * 1664525u + 1013904223u, (dice >> 8) % sides; };
    Lobby lobby;
    Run run;
    for (unsigned i = 1; i <= 6; ++i) lobby.join(i, true);
    run.reconcile(lobby);
    Packet held = run.checkpoint();
    size_t longest = 0;
    bool fits = true;
    for (unsigned turn = 0; turn < 4000; ++turn) {
        const Id who = 1 + roll(6);
        if (turn == 2500) lobby.depart(6, lobby.members.at(6).visit);
        if (turn == 2600) lobby.join(6, true), run.reconcile(lobby);
        const uint32_t room = (1 + turn / 400) * kRooms + roll(20), spot = roll(300) + (roll(200) << 11);
        run.move(who, {room, spot % 2048, spot / 2048});
        const Act kinds[] = {Act::kKey, Act::kDrop, Act::kChest, Act::kHit, Act::kTorch, Act::kClear, Act::kArena, Act::kSale};
        run.apply(who, {kinds[roll(8)], run.heroes.at(who).last + 1, room, spot, 1 + roll(40), 1 + roll(9), 0, spot});
        for (unsigned i = roll(30); i; --i) run.step(lobby);
        const auto next = run.checkpoint(), news = changes(held, next);
        fits = fits && !news.empty() && renewed(held, news) == next;
        if (turn != 2600) longest = std::max(longest, news.size());  // there somebody comes back, and all that they had goes
        // Cut short or damaged on the way it may not fit, but it never does any harm.
        auto broken = news;
        broken[roll(static_cast<unsigned>(broken.size()))] ^= static_cast<uint8_t>(1 + roll(255));
        if (roll(2)) broken.resize(roll(static_cast<unsigned>(broken.size())));
        renewed(held, broken);
        if (turn % 3) held = next;
    }
    std::printf("the last copy has %zu bytes, what was new in one never more than %zu\n", held.size(), longest);
    check(fits && held.size() > 20000 && longest < 1000, "a copy made of the last one and the news");
    check(renewed(held, changes(held, held)) == held && changes(held, {}).empty() && renewed({}, changes(held, run.checkpoint())).empty(), "no news, and nothing to add them to");
}

void crowd(unsigned count, bool spread) {
    Lobby lobby;
    std::vector<Peer> players(count);
    for (unsigned i = 1; i <= count; ++i) lobby.join(i, true);
    for (unsigned i = 0; i < count; ++i) players[i].notice(lobby, i + 1);
    uint64_t bytes = 0, backups = 0;
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    for (unsigned tick = 0; tick < 600; ++tick) {
        for (unsigned i = 0; i < count; ++i) {
            auto& peer = players[i];
            peer.step({spread ? (i % 12 + 1) * kRooms + i : kRooms, 20 + i, 40 + tick % 160});
            for (const auto& mail : peer.outgoing) {
                if (!i) {
                    bytes += mail.second.size();
                    if (mail.second.front() == kPackedState) backups += mail.second.size();
                }
                players[mail.first - 1].receive(i + 1, mail.second);
            }
            peer.outgoing.clear();
        }
    }
    const auto seconds = std::chrono::duration<double>(Clock::now() - start).count();
    for (const auto& peer : players) check(peer.ready() && peer.view().others.size() == (spread ? 0u : count - 1), "room interest");
    std::printf("%u players %s, %llu bytes/s including %llu bytes/s backups, 600 steps in %.3f s\n",
        count, spread ? "apart" : "together", static_cast<unsigned long long>(bytes / 10),
        static_cast<unsigned long long>(backups / 10), seconds);
}

}  // namespace

int main() {
    lifetime();
    rules();
    fresh_return(false);
    fresh_return(true);
    gone_for_good();
    one_key();
    group_boss();
    simultaneous();
    busy_fight();
    walks_on();
    public_receipts();
    sleeping_successor();
    moving_receipt();
    busy_receipts();
    lose_backup(false);
    lose_backup(true);
    only_news();
    for (int i = 0; i < 100; ++i) transfer(i % 2 != 0, (i / 2) % 12);
    for (unsigned n : {4u, 8u, 16u, 32u}) {
        crowd(n, false);
        crowd(n, true);
    }
    return result();
}
