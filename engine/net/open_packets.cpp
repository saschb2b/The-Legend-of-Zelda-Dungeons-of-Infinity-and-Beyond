#include "net/open_packets.h"

#include <utility>

#include "core/zip.h"

namespace beyond::dungeon {

Packet Run::checkpoint() const {
    Write out;
    out.put(id);
    out.put(tick);
    out.put(change);
    for (auto ring : keys) out.put(ring);
    out.list(routes);
    out.put(static_cast<uint32_t>(heroes.size()));
    for (const auto& entry : heroes) {
        const auto& hero = entry.second;
        out.put(entry.first);
        out.put(hero.visit);
        out.pose(hero.pose);
        out.put(hero.last);
        out.put(hero.accepted);
        out.put(hero.purse);
        out.put(hero.landing);
        out.put(hero.crystals);
        out.put(hero.arena);
        out.put(hero.down);
        out.put(hero.finished);
        out.put(hero.inviting);
        out.put(hero.contributed);
        out.put(hero.won);
        out.list(hero.claims);
        out.put(static_cast<uint32_t>(hero.bag.size()));
        for (const auto& item : hero.bag) {
            out.put(item.first);
            out.put(item.second);
        }
    }
    out.put(static_cast<uint32_t>(rooms.size()));
    for (const auto& entry : rooms) {
        out.put(entry.first);
        out.put(entry.second.empty);
        out.put(entry.second.pack);
        out.put(entry.second.cleared);
        out.list(entry.second.helped);
        out.list(entry.second.flames);
        out.put(static_cast<uint32_t>(entry.second.wounds.size()));
        for (const auto& damage : entry.second.wounds) {
            out.wide(damage.first);
            out.put(damage.second);
        }
    }
    out.put(static_cast<uint32_t>(arenas.size()));
    for (const auto& entry : arenas) {
        out.put(entry.first);
        out.list(entry.second);
    }
    if (out.data.size() > kCopy) return {};
    return std::move(out.data);
}

bool Run::load(const Packet& packet) {
    if (packet.size() > kCopy) return false;
    Read in(packet);
    Run trial;
    trial.id = in.get();
    trial.tick = in.get();
    trial.change = in.get();
    for (auto& ring : trial.keys) ring = in.get();
    in.list(trial.routes);
    for (auto n = in.count(); n && in.good; --n) {
        const auto who = in.get();
        if (!who || trial.heroes.count(who)) return false;
        auto& hero = trial.heroes[who];
        hero.visit = in.get();
        hero.pose = in.pose();
        hero.last = in.get();
        hero.accepted = in.get();
        hero.purse = in.get();
        hero.landing = in.get();
        hero.crystals = in.get();
        hero.arena = in.get();
        hero.down = in.get() != 0;
        hero.finished = in.get() != 0;
        hero.inviting = in.get() != 0;
        hero.contributed = in.get() != 0;
        hero.won = in.get() != 0;
        if (hero.accepted > hero.last || hero.landing >= kFloors * kRooms) return false;
        in.list(hero.claims);
        for (auto left = in.count(65536); left && in.good; --left) {
            const auto item = in.get(), amount = in.get();
            if (item > 65535 || amount > 65535 || !hero.bag.emplace(item, amount).second) return false;
        }
    }
    for (auto n = in.count(kRooms * kFloors); n && in.good; --n) {
        const auto where = in.get();
        if (where >= kRooms * kFloors || trial.rooms.count(where)) return false;
        auto& room = trial.rooms[where];
        room.empty = in.get();
        room.pack = in.get();
        room.cleared = in.get() != 0;
        if (room.empty > trial.tick || !room.pack) return false;
        in.list(room.helped);
        in.list(room.flames);
        for (auto left = in.count(); left && in.good; --left) {
            const auto key = in.wide();
            const auto amount = in.get();
            if (!amount || !room.wounds.emplace(key, amount).second) return false;
        }
    }
    for (auto n = in.count(kSeats); n && in.good; --n) {
        const auto leader = in.get();
        if (!leader || trial.arenas.count(leader)) return false;
        auto& group = trial.arenas[leader];
        in.list(group, 4);
        for (auto who : group) if (!trial.heroes.count(who) || trial.heroes.at(who).arena != leader) return false;
    }
    for (const auto& entry : trial.heroes) {
        const auto leader = entry.second.arena;
        if (leader && (!trial.arenas.count(leader) || !trial.arenas.at(leader).count(entry.first))) return false;
    }
    if (!in.done() || !trial.id) return false;
    *this = std::move(trial);
    return true;
}

Packet changes(const Packet& before, const Packet& after) {
    constexpr size_t kSame = 4, kAhead = 48;  // so many equal numbers join the two again, and so far it looks for them
    const Bytes old{before.data(), before.size()}, now{after.data(), after.size()};
    const size_t had = before.size() / 4, has = after.size() / 4;
    const auto equal = [&](size_t i, size_t j) { return old.u32(i * 4) == now.u32(j * 4); };
    const auto joins = [&](size_t i, size_t j) {
        if (i > had || j > has) return false;
        for (size_t n = 0; n < kSame; ++n, ++i, ++j) {
            if (i == had || j == has) return i == had && j == has;
            if (!equal(i, j)) return false;
        }
        return true;
    };
    Write out;
    for (size_t i = 0, j = 0; i < had || j < has;) {
        size_t keep = 0;
        while (i + keep < had && j + keep < has && equal(i + keep, j + keep)) ++keep;
        i += keep;
        j += keep;
        size_t drop = had - i, add = has - j;
        for (size_t far = 1, found = 0; far <= kAhead && !found; ++far) {
            for (size_t less = 0; less <= far && !found; ++less) {
                if (!joins(i + less, j + far - less)) continue;
                drop = less;
                add = far - less;
                found = 1;
            }
        }
        for (auto number : {keep, drop, add}) out.put(static_cast<uint32_t>(number));
        for (i += drop; add; --add) out.put(now.u32(j++ * 4));
        if (out.data.size() >= after.size()) return {};
    }
    return std::move(out.data);
}

Packet renewed(const Packet& before, const Packet& changes) {
    Read in(changes);
    Packet out;
    size_t at = 0;
    while (in.good && in.at < in.input.size) {
        const size_t keep = size_t{in.get()} * 4, drop = size_t{in.get()} * 4, add = size_t{in.get()} * 4;
        if (!in.good || keep > before.size() - at || drop > before.size() - at - keep || !in.input.has(in.at, add) || out.size() + keep + add > kCopy) return {};
        out.insert(out.end(), before.data() + at, before.data() + at + keep);
        out.insert(out.end(), changes.data() + in.at, changes.data() + in.at + add);
        at += keep + drop;
        in.at += add;
    }
    return in.good && at == before.size() ? out : Packet{};
}

Packet Run::view(const Membership& roster, Id who) const {
    RoomView image;
    image.capture(*this, roster, who);
    return image.packet(*this, who);
}

void RoomView::capture(const Run& run, const Membership& roster, Id who) {
    const auto& mine = run.heroes.at(who);
    room_ = mine.pose.room;
    arena_ = mine.arena;
    auto& out = fields_;
    out.data.clear();
    figures_.clear();
    const auto room = run.rooms.find(room_);
    if (room == run.rooms.end()) return;
    out.put(mine.last);
    out.put(mine.accepted);
    out.put(room_);
    out.put(run.keys[mine.pose.floor()]);
    out.put(room->second.pack);
    out.put(room->second.cleared);
    out.put(arena_);
    out.list(room->second.flames);
    const auto& wounds = room->second.wounds;
    const auto group = uint64_t{mine.arena} << 32;
    const auto from = wounds.lower_bound(group), through = wounds.upper_bound(group | UINT32_MAX);
    out.put(static_cast<uint32_t>(std::distance(from, through)));
    for (auto it = from; it != through; ++it) {
        out.put(static_cast<uint32_t>(it->first));
        out.put(it->second);
    }
    // Key claims have a kind above the room number in a checkpoint. Expose
    // them as room-local marks alongside doors without changing the saved set.
    const auto& routes = run.routes;
    const auto begin = uint64_t{room_} << 32, end = uint64_t{room_ + 1} << 32;
    const auto tag = static_cast<uint64_t>(Act::kKey) << 48;
    const auto first = routes.lower_bound(begin), last = routes.lower_bound(end);
    const auto keys = routes.lower_bound(tag | begin), past = routes.lower_bound(tag | end);
    out.put(static_cast<uint32_t>(std::distance(first, last) + std::distance(keys, past)));
    for (auto it = first; it != last; ++it) out.put(static_cast<uint32_t>(*it));
    for (auto it = keys; it != past; ++it) out.put(16777216u + static_cast<uint32_t>(*it));
    for (const auto& member : roster.members) {
        const auto& other = run.heroes.at(member.first);
        if (member.first != who && other.pose.room == room_ && other.arena == arena_ && !other.finished)
            figures_.push_back({member.first, other.pose});
    }
}

Packet RoomView::packet(const Run& run, Id who) const {
    const auto& mine = run.heroes.at(who);
    if (fields_.data.empty() || mine.pose.room != room_) return {};
    Write out;
    out.data.reserve(max_bytes());
    out.put(run.tick);
    out.data.insert(out.data.end(), fields_.data.begin(), fields_.data.end());
    for (const auto& figure : figures_) {
        const auto& other = run.heroes.at(figure.who);
        if (other.pose.room != room_) continue;
        // A pending arena change must not show movement in a different group.
        const bool together = mine.arena == arena_ && other.arena == arena_;
        out.put(figure.who);
        out.pose(together ? other.pose : figure.pose);
    }
    return std::move(out.data);
}

bool View::read(const Packet& packet) {
    Read in(packet);
    View next;
    next.tick = in.get();
    next.last = in.get();
    next.accepted = in.get();
    next.room = in.get();
    next.keys = in.get();
    next.pack = in.get();
    next.cleared = in.get() != 0;
    next.arena = in.get();
    if (next.tick < tick || next.room >= kRooms * kFloors || next.accepted > next.last) return false;
    in.list(next.flames);
    for (auto n = in.count(); n && in.good; --n) {
        const auto key = in.get(), amount = in.get();
        if (!amount || !next.wounds.emplace(key, amount).second) return false;
    }
    for (auto n = in.count(); n && in.good; --n) next.routes.insert(in.get());
    while (in.good && in.at < in.input.size) {
        const auto who = in.get();
        const auto pose = in.pose();
        if (!who || pose.room != next.room || next.others.size() >= kSeats - 1 || !next.others.emplace(who, pose).second) return false;
    }
    if (!in.done()) return false;
    *this = std::move(next);
    return true;
}

}  // namespace beyond::dungeon
