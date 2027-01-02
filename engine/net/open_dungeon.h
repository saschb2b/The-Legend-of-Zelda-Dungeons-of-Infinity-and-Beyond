// The open game has no Party places. Id is a short-lived alias assigned on first admission
// and visit changes on every return. Account handles never go in the game or on the wire.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace beyond::dungeon {

using Id = uint32_t;
using Packet = std::vector<uint8_t>;
constexpr unsigned kSeats = 32;
constexpr unsigned kRooms = 256;
constexpr unsigned kFloors = 14;
constexpr unsigned kSecond = 60;
constexpr unsigned kBackup = 2 * kSecond;
constexpr unsigned kReturn = 15 * kSecond;
constexpr unsigned kPatience = 2 * kSecond;
constexpr unsigned kRecovery = 60 * kSecond;
constexpr unsigned kPacket = 1100;
constexpr unsigned kCopy = 1024 * 1024;
constexpr unsigned kBlows = 16;  // what one request can tell of a fight
constexpr const char* kRows[] = {"Rain", "Ember", "Frost"};

struct Member {
    uint32_t visit = 0;
    bool willing = false;
};

// Only the lobby service assigns these numbers. No election from a timeout on a player's device.
struct Membership {
    uint32_t run = 0, term = 0, revision = 0;
    uint32_t committed = 0;  // highest transaction acknowledged in this run, even after its holder leaves
    Id owner = 0;
    std::map<Id, Member> members;

    bool present(Id who, uint32_t visit) const;
    std::vector<Id> backups() const;
};

// Stand-in for the service, also used by the local network driver. The opaque handles
// belong to the service alone and are forgotten when the last player leaves.
struct Lobby : Membership {
    Id join(uint64_t handle, bool willing, bool relay = true);
    bool promote(Id from, uint32_t generation, Id to);
    void depart(Id who, uint32_t visit);
    void first_run(uint32_t seed) { next_run = seed; }

private:
    uint32_t next_run = 1;
    std::map<uint64_t, Id> aliases;
};

struct Directory {
    std::array<Lobby, 3> rows;
};

struct Pose {
    uint32_t room = 0, x = 0, y = 0, facing = 0, frame = 0;
    uint32_t floor() const { return room / kRooms; }
    uint32_t spot() const { return x + 2048 * y; }
    bool valid() const { return floor() < kFloors && x < 2048 && y < 2048 && facing < 4 && frame < 256; }
};

// Each action names a source in its room, never an instance number or a path.
// The item and quantity refer to the game's item tables. The host trusts a player's own
// game with what a shop offers there, and with what is in the purse. `stood` is where the player
// was when he asked, in the same numbers as a spot. When it gets here he has walked on.
enum class Act : uint32_t { kBreach, kKey, kDoor, kChest, kSale, kDrop, kTorch, kHit, kClear, kArena, kWon, kFall, kHelp, kFinish, kCount };
struct Blow {
    uint32_t spot = 0, energy = 0, loss = 0;
};
struct Action {
    Act kind = Act::kBreach;
    uint32_t number = 0, room = 0, spot = 0, item = 0, quantity = 0, cost = 0, stood = 0;
    std::vector<Blow> more;  // a sword that swings round hits several at once
};

struct Hero {
    Pose pose;
    uint32_t before = 0;  // the room that he came from. Only the host needs it, and only for a moment
    uint32_t visit = 0;   // the one that all of this belongs to
    // The purse counts what passed the host, never what somebody may spend.
    uint32_t last = 0, accepted = 0, purse = 0, landing = 0, crystals = 0, arena = 0;
    bool down = false, finished = false, inviting = false, contributed = false;
    bool won = false;  // his boss has fallen, that of a friend may still stand
    std::set<uint64_t> claims;
    std::map<uint32_t, uint32_t> bag;
};

struct Room {
    uint32_t empty = 0, pack = 1;
    bool cleared = false;
    std::set<Id> helped;
    std::set<uint32_t> flames;
    // Damage is in 1/256 hearts. High word selects an arena, zero for an ordinary encounter.
    std::map<uint64_t, uint32_t> wounds;
};

// One authoritative copy and at most two willing successors. Ticks are game steps.
struct Run {
    uint32_t id = 0, tick = 0, change = 0;
    std::map<Id, Hero> heroes;
    std::map<uint32_t, Room> rooms;
    std::array<uint32_t, kFloors> keys{};
    std::set<uint64_t> routes;
    std::map<uint32_t, std::set<Id>> arenas;

    void reconcile(const Membership& roster);
    void step(const Membership& roster);
    bool move(Id who, Pose pose);
    bool apply(Id who, const Action& action);
    bool open(uint32_t room, uint32_t spot) const;
    Packet checkpoint() const;
    bool load(const Packet& packet);
    Packet view(const Membership& roster, Id who) const;

private:
    bool perform(Id who, Hero& hero, const Action& action);
    bool strike(Room& room, uint32_t arena, const Blow& blow);
    void part(Id who);
    void settle(uint32_t arena);
    void forget(uint32_t arena);
};

}  // namespace beyond::dungeon
