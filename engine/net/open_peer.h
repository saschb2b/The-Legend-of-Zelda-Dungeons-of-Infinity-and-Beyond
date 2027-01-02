// The same endpoint plays locally, serves a dungeon and holds a backup. A Membership
// is an authenticated lobby notification. A player packet can never install one.
#pragma once

#include <utility>

#include "net/open_packets.h"
#include "net/wire.h"

namespace beyond::dungeon {

class Peer {
public:
    using Mail = std::pair<Id, Packet>;
    // Keep service time separate from game steps. A missing owner or service freezes the run.
    static bool loaded_packet(const Packet& packet, const Membership& roster, Id from, uint32_t& tick, uint32_t& change);
    // The local service journals acknowledgments. Without that journal, wait
    // for every nominated successor before exposing any changed state.
    void require_all_backups() { all_backups_ = true; }
    // One of them has not confirmed for two seconds, perhaps because that phone sleeps. The run goes on without
    // them in the next revision. They get no copy in it, so they cannot take over with an old one.
    bool overdue() const { return serving() && all_backups_ && waiting_ && frame_ - asked_ >= kPatience; }
    bool loaded(uint32_t revision) const { return revision && revision == copy_revision_; }
    bool notice(const Membership& service, Id local);
    void offline();
    void receive(Id from, const Packet& packet);
    void step(Pose pose);
    bool ask(Action action);
    bool also(const Blow& blow);  // one more, in the same step as the blow that was just asked for
    int answer();  // take the result once: +1 delivered, -1 refused, 0 not yet
    void retiring();
    Id successor() const;
    bool serving() const { return connected_ && roster_.owner == local_ && copy_.id == roster_.run; }
    bool ready() const { return connected_ && view_.pack && !expired_; }
    bool expired() const { return expired_; }
    Id local() const { return local_; }
    const View& view() const { return view_; }
    // Room pixels for drawing only. One step advances the picture, never a read.
    struct Position { double x = 0, y = 0; };
    Position picture(Id who) const;
    const Run& copy() const { return copy_; }
    const Membership& roster() const { return roster_; }
    std::vector<Mail> outgoing;

private:
    enum class Kind : uint32_t { kMove, kRequest, kView, kCheckpoint, kLoaded, kNews };
    Membership roster_;
    Id local_ = 0;
    Run copy_;
    View view_;
    Action pending_;
    std::map<Id, RoomView> published_;
    struct Motion {
        uint32_t visit = 0;
        Pose target;
        Position position;
        unsigned remaining = 0;
    };
    std::map<Id, Motion> motion_;
    unsigned since_send_ = 0;
    bool connected_ = false, retiring_ = false, expired_ = false, refresh_ = false, waiting_ = false;
    bool all_backups_ = false;
    uint32_t copy_revision_ = 0;
    uint32_t frame_ = 0, silent_ = 0, stamp_ = 0, digest_ = 0, confirmed_ = 0;
    std::map<Id, uint32_t> received_;
    std::set<Id> loaded_, acted_, receipts_;
    std::map<Id, Action> asked_meanwhile_;  // what reached the host while a copy was on its way
    struct Assembly {
        Packet data;
        uint32_t size = 0;
    } room_, state_;
    // The copy on its way and the last confirmed one. Whoever holds that one only gets what is new since then
    Packet sent_, base_;
    uint32_t base_digest_ = 0;
    std::map<Id, uint32_t> holds_;
    Packet held_;  // of a successor: the copy as it came
    uint32_t retry_ = 0, sending_ = 0, asked_ = 0, asked_in_ = 0;
    std::map<Id, uint32_t> asleep_;  // successors without a copy, and from when on they may have one again
    std::vector<Id> awake() const;
    void send(Id to, Kind kind, const Packet& body);
    void backup();
    void confirm(uint32_t change);
    void show();
    void animate(uint32_t room);
    void accept(Kind kind, const Packet& body);
    void apply(Id from, const Action& action);
};

}  // namespace beyond::dungeon
