// The service remembers the highest acknowledged transaction independently of
// the volunteers still present. A later movement tick alone cannot replace a sale.
#pragma once

#include "net/open_peer.h"

namespace beyond::dungeon {

class Recovery {
public:
    bool observe(Membership& lobby, Id from, const Packet& packet) {
        uint32_t tick = 0, change = 0;
        if (!Peer::loaded_packet(packet, lobby, from, tick, change) || from == lobby.owner ||
            !lobby.members.at(from).willing || change < lobby.committed) return false;
        const auto visit = lobby.members.at(from).visit;
        auto& copy = loaded_[from];
        if (copy.run == lobby.run && copy.term == lobby.term && copy.visit == visit &&
            (change < copy.change || (change == copy.change && tick <= copy.tick))) return false;
        copy = {lobby.run, lobby.term, visit, tick, change};
        lobby.committed = change;
        return true;
    }

    Id successor(const Membership& lobby, Id requested = 0) const {
        Id next = 0;
        for (const auto& member : loaded_) {
            const auto& copy = member.second;
            if (member.first == lobby.owner || (requested && requested != member.first) ||
                copy.run != lobby.run || copy.term != lobby.term || copy.change != lobby.committed ||
                !lobby.present(member.first, copy.visit) || !lobby.members.at(member.first).willing) continue;
            if (!next || copy.tick > loaded_.at(next).tick) next = member.first;
        }
        return next;
    }

private:
    struct Copy {
        uint32_t run, term, visit, tick, change;
    };
    std::map<Id, Copy> loaded_;
};

}  // namespace beyond::dungeon
