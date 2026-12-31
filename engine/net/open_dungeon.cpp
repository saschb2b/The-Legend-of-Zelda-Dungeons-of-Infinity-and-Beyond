#include "net/open_dungeon.h"

#include <algorithm>
#include <utility>

namespace beyond::dungeon {

bool Membership::present(Id who, uint32_t visit) const {
    const auto member = members.find(who);
    return member != members.end() && member->second.visit == visit;
}

std::vector<Id> Membership::backups() const {
    std::vector<Id> result;
    for (const auto& entry : members) if (entry.first != owner && entry.second.willing) result.push_back(entry.first);
    std::sort(result.begin(), result.end(), [&](Id a, Id b) { return members.at(a).visit < members.at(b).visit; });
    if (result.size() > 2) result.resize(2);
    return result;
}

Id Lobby::join(uint64_t handle, bool willing, bool relay) {
    if (!handle || !relay || members.size() >= kSeats || (!owner && (run || !willing))) return 0;
    if (!run) {
        run = next_run++;
        term = 1;
    }
    const Id who = aliases.emplace(handle, static_cast<Id>(aliases.size() + 1)).first->second;
    if (members.count(who)) return 0;
    members[who] = {++revision, willing};
    if (!owner) owner = who;
    return who;
}

bool Lobby::promote(Id from, uint32_t generation, Id to) {
    if (from != owner || term != generation || !to || to == from || !members.count(to) || !members.at(to).willing) return false;
    owner = to;
    ++term;
    ++revision;
    return true;
}

void Lobby::depart(Id who, uint32_t visit) {
    if (!present(who, visit)) return;
    members.erase(who);
    ++revision;
    if (members.empty()) {
        owner = run = term = 0;
        aliases.clear();
    } else if (who == owner) {
        // Promotion must be an explicit service event, even with one guest left.
        owner = 0;
    }
}

namespace {

uint64_t source(uint32_t room, uint32_t spot) { return (uint64_t{room} << 32) | spot; }

bool near(const Pose& a, const Pose& b) {
    const int dx = static_cast<int>(a.x) - static_cast<int>(b.x);
    const int dy = static_cast<int>(a.y) - static_cast<int>(b.y);
    return a.room == b.room && dx * dx + dy * dy <= 48 * 48;
}

}  // namespace

void Run::reconcile(const Membership& roster) {
    if (id != roster.run || roster.members.empty()) {
        *this = {};
        id = roster.run;
    }
    for (const auto& entry : roster.members) heroes.try_emplace(entry.first);
    for (auto it = arenas.begin(); it != arenas.end();) {
        auto& group = it->second;
        for (auto member = group.begin(); member != group.end();) {
            if (roster.members.count(*member)) ++member;
            else {
                heroes.at(*member).arena = 0;
                member = group.erase(member);
            }
        }
        if (group.empty()) it = arenas.erase(it);
        else ++it;
    }
}

void Run::step(const Membership& roster) {
    ++tick;
    for (const auto& entry : roster.members) rooms[heroes.at(entry.first).pose.room].empty = tick;
    for (auto& entry : rooms) {
        auto& room = entry.second;
        if (room.cleared && tick - room.empty >= kRecovery) {
            room.cleared = false;
            room.helped.clear();
            ++room.pack;
            ++change;
        }
    }
}

bool Run::move(Id who, Pose pose) {
    const auto found = heroes.find(who);
    if (!pose.valid() || found == heroes.end()) return false;
    auto& hero = found->second;
    if (hero.down || hero.finished) return false;
    if (hero.pose.floor() != pose.floor()) hero.landing = pose.room;
    if (hero.arena && hero.pose.room != pose.room) {
        auto& group = arenas.at(hero.arena);
        group.erase(who);
        if (group.empty()) arenas.erase(hero.arena);
        hero.arena = 0;
    }
    hero.pose = pose;
    return true;
}

bool Run::open(uint32_t room, uint32_t spot) const { return routes.count(source(room, spot)) != 0; }

bool Run::apply(Id who, const Action& action) {
    const auto found = heroes.find(who);
    if (found == heroes.end() || !action.number) return false;
    auto& hero = found->second;
    if (action.number == hero.last) return hero.accepted == hero.last;
    if (action.number != hero.last + 1) return false;
    hero.last = action.number;
    ++change;
    if (hero.down || hero.finished || hero.pose.room != action.room || !perform(who, hero, action)) return false;
    hero.accepted = hero.last;
    return true;
}

bool Run::perform(Id who, Hero& hero, const Action& action) {
    const auto floor = hero.pose.floor();
    const auto place = source(action.room, action.spot);
    const auto claim = place | (static_cast<uint64_t>(action.kind) << 48);
    auto& room = rooms[action.room];
    switch (action.kind) {
    case Act::kBreach:
        return routes.insert(place).second;
    case Act::kKey:
        if (!routes.insert(claim).second) return false;
        ++keys[floor];
        return true;
    case Act::kDoor: {
        const auto other = action.item;
        if (other / kRooms != floor || !keys[floor] || open(action.room, action.spot)) return false;
        --keys[floor];
        routes.insert(place);
        routes.insert(source(other, action.spot));
        return true;
    }
    case Act::kSale:
    case Act::kChest:
    case Act::kDrop: {
        if (hero.claims.count(claim) || !action.quantity || action.quantity > 9999 || action.item > 65535 ||
            action.cost > hero.purse || (action.kind != Act::kSale && action.cost)) return false;
        const auto offer = offers.emplace(claim, Offer{action.item, action.quantity, action.cost}).first->second;
        if (offer.item != action.item || offer.quantity != action.quantity || offer.cost != action.cost) return false;
        if (offer.item != 40 && hero.bag[offer.item] > 65535 - offer.quantity) return false;
        hero.claims.insert(claim);
        hero.purse -= offer.cost;
        if (offer.item == 40) hero.purse += offer.quantity;  // ItemClass.Rupee
        else hero.bag[offer.item] += offer.quantity;
        return true;
    }
    case Act::kTorch:
        room.helped.insert(who);
        return room.flames.insert(action.spot).second;
    case Act::kHit:
        if (room.cleared && !hero.arena) return false;
        room.helped.insert(who);
        return true;
    case Act::kClear:
        if (room.cleared || !room.helped.count(who)) return false;
        room.cleared = true;
        room.empty = tick;
        return true;
    case Act::kArena: {
        // The leader's alias names the attempt. A separate invitation is needed for company.
        const auto leader = action.spot;
        if (hero.arena || !leader || (leader != who && (!arenas.count(leader) ||
            heroes.at(leader).pose.room != action.room || arenas.at(leader).size() >= 4))) return false;
        if (leader == who && arenas.count(leader)) return false;
        arenas[leader].insert(who);
        hero.arena = leader;
        return true;
    }
    case Act::kWon: {
        if (!hero.arena || !room.helped.count(who) || (floor != 3 && floor != 7 && floor != 11 && floor != 13)) return false;
        const auto arena = hero.arena;
        for (auto player : arenas.at(arena)) {
            auto& friend_hero = heroes.at(player);
            if (room.helped.count(player)) friend_hero.crystals |= 1u << floor;
            friend_hero.arena = 0;
        }
        arenas.erase(arena);
        return true;
    }
    case Act::kFall:
        hero.down = true;
        return true;
    case Act::kHelp: {
        const auto friend_entry = heroes.find(action.spot);
        if (friend_entry == heroes.end() || !friend_entry->second.down || !near(hero.pose, friend_entry->second.pose)) return false;
        friend_entry->second.down = false;
        room.helped.insert(who);
        return true;
    }
    case Act::kFinish:
        if (floor != 13 || hero.crystals != ((1u << 3) | (1u << 7) | (1u << 11) | (1u << 13))) return false;
        hero.finished = true;
        return true;
    case Act::kCount:
        return false;
    }
    return false;
}

}  // namespace beyond::dungeon
