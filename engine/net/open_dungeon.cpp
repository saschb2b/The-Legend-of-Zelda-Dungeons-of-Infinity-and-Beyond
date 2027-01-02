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
        owner = run = term = committed = 0;
        aliases.clear();
    } else if (who == owner) {
        // Promotion must be an explicit service event, even with one guest left.
        owner = 0;
    }
}

namespace {

uint64_t source(uint32_t room, uint32_t spot) { return (uint64_t{room} << 32) | spot; }

// Two spots of the same room, x + 2048 * y
bool near(uint32_t a, uint32_t b) {
    const int dx = static_cast<int>(a % 2048) - static_cast<int>(b % 2048);
    const int dy = static_cast<int>(a / 2048) - static_cast<int>(b / 2048);
    return dx * dx + dy * dy <= 48 * 48;
}

}  // namespace

void Run::reconcile(const Membership& roster) {
    if (id != roster.run || roster.members.empty()) {
        *this = {};
        id = roster.run;
    }
    for (const auto& entry : roster.members) {
        // The same person comes back under the same number, but with a new adventure. What the last one
        // took, bought or did would refuse it everything, and a hero who fell then could not even walk.
        auto& hero = heroes[entry.first];
        if (hero.visit == entry.second.visit) continue;
        hero = {};
        hero.visit = entry.second.visit;
    }
    for (auto it = arenas.begin(); it != arenas.end();) {
        const auto arena = it->first;
        auto& group = it->second;
        for (auto member = group.begin(); member != group.end();) {
            auto& hero = heroes.at(*member);
            if (roster.members.count(*member) && hero.arena == arena) {
                ++member;
                continue;
            }
            hero.arena = 0;
            hero.contributed = hero.inviting = hero.won = false;
            member = group.erase(member);
        }
        ++it;
        settle(arena);
    }
    // Whoever has gone does not need what they had. Otherwise the record grows with every visitor.
    for (auto it = heroes.begin(); it != heroes.end();) {
        if (roster.members.count(it->first)) {
            ++it;
            continue;
        }
        for (auto& room : rooms) room.second.helped.erase(it->first);
        it = heroes.erase(it);
    }
}

// Takes somebody out of his fight.
void Run::part(Id who) {
    auto& hero = heroes.at(who);
    const auto arena = hero.arena;
    if (!arena) return;
    hero.arena = 0;
    hero.contributed = hero.inviting = hero.won = false;
    arenas.at(arena).erase(who);
    settle(arena);
}

// A fight is over for the whole group at once, when the boss of each of them has fallen. Until then the first
// victors belong to it, so they and those who still fight see each other.
void Run::settle(uint32_t arena) {
    const auto group = arenas.at(arena);
    if (std::any_of(group.begin(), group.end(), [&](Id who) { return !heroes.at(who).won; })) return;
    for (auto who : group) {
        auto& hero = heroes.at(who);
        hero.arena = 0;
        hero.contributed = hero.inviting = hero.won = false;
    }
    forget(arena);
}

// What its boss has lost goes with a fight, so the next one under this number begins anew.
void Run::forget(uint32_t arena) {
    arenas.erase(arena);
    for (auto& room : rooms) {
        auto& wounds = room.second.wounds;
        wounds.erase(wounds.lower_bound(source(arena, 0)), wounds.upper_bound(source(arena, UINT32_MAX)));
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
            room.wounds.clear();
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
    if (hero.pose.room != pose.room) {
        part(who);
        hero.before = hero.pose.room;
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
    // He may be through the next door already. But whoever fights a boss, falls or helps somebody does it where he is
    const bool was_there = action.kind < Act::kArena && hero.before == action.room;
    if (hero.down || hero.finished || (hero.pose.room != action.room && !was_there) || !perform(who, hero, action)) return false;
    hero.accepted = hero.last;
    return true;
}

bool Run::strike(Room& room, uint32_t arena, const Blow& blow) {
    if (!blow.energy || blow.energy > 65535 * 256 || !blow.loss || blow.loss > blow.energy) return false;
    auto& dealt = room.wounds[source(arena, blow.spot)];
    if (dealt >= blow.energy) return false;
    dealt = std::min(blow.energy, dealt + blow.loss);
    return true;
}

bool Run::perform(Id who, Hero& hero, const Action& action) {
    const auto floor = action.room / kRooms;
    const auto place = source(action.room, action.spot);
    auto claim = place | (static_cast<uint64_t>(action.kind) << 48);
    if (action.kind == Act::kDrop) claim |= uint64_t{action.item & 255u} << 52;  // two finds can lie on the same spot
    auto& room = rooms[action.room];
    // The key of a room has no place: it lies elsewhere in every player's game
    if (action.kind == Act::kDrop || action.kind == Act::kChest || action.kind == Act::kSale) {
        if (action.spot >= 2048 * 2048 || !near(action.stood, action.spot)) return false;
    }
    switch (action.kind) {
    case Act::kBreach:
        if (!routes.insert(place).second) return false;
        if (action.item && action.item / kRooms == floor) routes.insert(source(action.item, action.spot));
        return true;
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
        // Stock and price are personal: what somebody owns, a coupon or a curse changes both. Rupees also
        // come out of chests, where nobody asks the host. So only the player's own game knows what it can pay.
        if (hero.claims.count(claim) || !action.quantity || action.quantity > 9999 || action.item > 65535 ||
            (action.kind != Act::kSale && action.cost)) return false;
        // Each ordinary key that somebody buys goes on the floor ring.
        const bool key = action.kind == Act::kSale && (action.item & 255u) == 20;  // ItemClass.Key
        if (!key && action.item != 40 && hero.bag[action.item] > 65535 - action.quantity) return false;
        hero.claims.insert(claim);
        hero.purse -= std::min(hero.purse, action.cost);
        if (key) ++keys[floor];
        else if (action.item == 40) hero.purse += action.quantity;  // ItemClass.Rupee
        else hero.bag[action.item] += action.quantity;
        return true;
    }
    case Act::kTorch:
        room.helped.insert(who);
        return room.flames.insert(action.spot).second;
    case Act::kHit: {
        // Foes that hide need not fall before a room is cleared. So somebody can still be fought there.
        const bool strikes = action.quantity || !action.more.empty();
        if (!hero.arena && room.cleared && !strikes) return false;
        if (strikes) {
            // The pack number rejects an attack that was still in flight at respawn.
            if (action.cost != room.pack) return false;
            bool counts = strike(room, hero.arena, {action.spot, action.item, action.quantity});
            for (const auto& blow : action.more) counts = strike(room, hero.arena, blow) || counts;
            if (!counts) return false;
        }
        if (hero.arena) hero.contributed = true;
        else room.helped.insert(who);
        return true;
    }
    case Act::kClear:
        if (hero.arena || room.cleared || !room.helped.count(who)) return false;
        room.cleared = true;
        room.empty = tick;
        return true;
    case Act::kArena: {
        // A zero asks for company. A solo attempt uses the player's own alias and
        // never accepts another player, including after a change of host.
        if (hero.arena || (action.spot && action.spot != who)) return false;
        auto group = action.spot ? arenas.end() : std::find_if(arenas.begin(), arenas.end(), [&](const auto& entry) {
            return entry.second.size() < 4 && std::any_of(entry.second.begin(), entry.second.end(), [&](Id member) {
                return heroes.at(member).inviting && heroes.at(member).pose.room == action.room;
            });
        });
        if (group == arenas.end()) {
            // A group goes on without the one who began it, under the same number. He may begin another one meanwhile.
            Id name = who;
            while (arenas.count(name)) ++name;
            group = arenas.emplace(name, std::set<Id>{}).first;
        }
        group->second.insert(who);
        hero.arena = group->first;
        hero.inviting = !action.spot;
        hero.contributed = false;
        return true;
    }
    case Act::kWon: {
        if (!hero.arena || !hero.contributed || (floor != 3 && floor != 7 && floor != 11 && floor != 13)) return false;
        // The boss of each of the others falls a moment later. Until then they need to know how much
        // energy it has lost, but nobody can join them any more.
        for (auto player : arenas.at(hero.arena)) {
            auto& friend_hero = heroes.at(player);
            if (friend_hero.contributed) friend_hero.crystals |= 1u << floor;
            friend_hero.inviting = false;
        }
        hero.contributed = false;
        hero.won = true;
        settle(hero.arena);
        return true;
    }
    case Act::kFall: {
        hero.down = true;
        if (!hero.arena) return true;
        const auto attempt = hero.arena;
        const auto& group = arenas.at(attempt);
        if (std::any_of(group.begin(), group.end(), [&](Id member) { return !heroes.at(member).down; })) return true;
        for (auto member : group) {
            auto& fallen = heroes.at(member);
            fallen.arena = 0;
            fallen.down = fallen.inviting = fallen.contributed = fallen.won = false;
            fallen.pose.room = fallen.landing;
        }
        forget(attempt);
        return true;
    }
    case Act::kHelp: {
        const auto friend_entry = heroes.find(action.spot);
        if (friend_entry == heroes.end() || !friend_entry->second.down || hero.arena != friend_entry->second.arena ||
            friend_entry->second.pose.room != action.room || !near(action.stood, friend_entry->second.pose.spot())) return false;
        friend_entry->second.down = false;
        if (hero.arena) hero.contributed = true;
        else room.helped.insert(who);
        return true;
    }
    case Act::kFinish:
        if (floor != 13 || hero.crystals != ((1u << 3) | (1u << 7) | (1u << 11) | (1u << 13))) return false;
        part(who);
        hero.finished = true;
        return true;
    case Act::kCount:
        return false;
    }
    return false;
}

}  // namespace beyond::dungeon
