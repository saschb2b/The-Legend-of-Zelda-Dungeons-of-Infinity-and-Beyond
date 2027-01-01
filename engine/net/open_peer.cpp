#include "net/open_peer.h"

#include <algorithm>
#include <utility>

#include "core/zip.h"

namespace beyond::dungeon {

namespace {

constexpr uint32_t kProtocol = 0x01444f;  // OD, version 1
constexpr unsigned kHeader = 32;
constexpr unsigned kPart = kPacket - kHeader;
uint32_t sum(const Packet& bytes) { return crc32({bytes.data(), bytes.size()}); }

}  // namespace

bool Peer::loaded_packet(const Packet& packet, const Membership& roster, Id from, uint32_t& tick, uint32_t& change) {
    Read in(packet);
    if (packet.size() != kHeader + 12 || (in.get() >> 8) != kProtocol || in.get() != roster.run ||
        in.get() != roster.term || in.get() != roster.revision || !roster.present(from, in.get()) ||
        in.get() != static_cast<uint32_t>(Kind::kLoaded) || in.get() != 12 || in.get() != 0) return false;
    tick = in.get();
    change = in.get();
    in.get();  // the host checks the digest
    return in.done();
}

bool Peer::notice(const Membership& service, Id local) {
    if (expired_ || !local || !service.run || !service.term || !service.revision || service.members.size() > kSeats ||
        !service.members.count(local) || !service.members.count(service.owner)) return false;
    if (roster_.run) {
        if (service.run != roster_.run || local_ != local || service.term < roster_.term ||
            service.revision < roster_.revision || (service.term == roster_.term && service.owner != roster_.owner)) return false;
        if (service.revision == roster_.revision) {
            if (service.term != roster_.term || service.members.size() != roster_.members.size()) return false;
            for (const auto& member : service.members) {
                if (!roster_.present(member.first, member.second.visit) ||
                    member.second.willing != roster_.members.at(member.first).willing) return false;
            }
            if (connected_) return true;
        }
    }
    const bool founder = !roster_.run && service.owner == local && service.term == 1;
    const bool holding = service.owner == local && service.members.at(local).willing && copy_.id == service.run;
    if (service.owner == local && ((!founder && !holding) || copy_.change < service.committed)) return false;
    if (service.revision != roster_.revision) view_.others.clear();
    if (service.term != roster_.term) {
        view_ = {};
        retiring_ = false;
    }
    local_ = local;
    roster_ = service;
    connected_ = true;
    silent_ = 0;
    loaded_.clear();
    received_.clear();
    acted_.clear();
    state_ = {};
    room_ = {};
    sent_.clear();
    outgoing.clear();
    waiting_ = false;
    if (founder || holding) {
        copy_.reconcile(roster_);
        refresh_ = true;
    }
    return true;
}

void Peer::offline() {
    connected_ = false;
    outgoing.clear();
}

// The first byte selects ordered delivery on the existing wire. Only poses and room
// views may be replaced by a later one. Split large checkpoints below the wire limit.
void Peer::send(Id to, Kind kind, const Packet& body) {
    if (body.empty() || body.size() > kCopy) return;
    const bool reliable = kind != Kind::kMove && kind != Kind::kView;
    for (size_t offset = 0; offset < body.size(); offset += kPart) {
        Write out;
        out.put(kProtocol << 8 | (reliable || body.size() > kPart ? kPackedState : 2u));
        out.put(roster_.run);
        out.put(roster_.term);
        out.put(roster_.revision);
        out.put(roster_.members.at(local_).visit);
        out.put(static_cast<uint32_t>(kind));
        out.put(static_cast<uint32_t>(body.size()));
        out.put(static_cast<uint32_t>(offset));
        const auto count = std::min(body.size() - offset, static_cast<size_t>(kPart));
        out.data.insert(out.data.end(), body.data() + offset, body.data() + offset + count);
        outgoing.emplace_back(to, std::move(out.data));
    }
}

void Peer::receive(Id from, const Packet& packet) {
    if (!connected_ || !from || from == local_ || packet.size() <= kHeader || packet.size() > kPacket) return;
    Read in(packet);
    if ((in.get() >> 8) != kProtocol || in.get() != roster_.run || in.get() != roster_.term ||
        in.get() != roster_.revision || !roster_.present(from, in.get())) return;
    const auto kind = static_cast<Kind>(in.get());
    const auto total = in.get(), offset = in.get();
    if (!total || total > kCopy || offset >= total || offset % kPart || packet.size() - kHeader != std::min<uint32_t>(kPart, total - offset)) return;
    if (from == roster_.owner) {
        if (kind != Kind::kView && kind != Kind::kCheckpoint) return;
        if (kind == Kind::kCheckpoint && !roster_.members.at(local_).willing) return;
        if (total <= kPart) {
            accept(kind, Packet(packet.begin() + kHeader, packet.end()));
            return;
        }
        auto& assembling = kind == Kind::kView ? room_ : state_;
        if (!offset) {
            assembling.data.clear();
            assembling.size = total;
        }
        if (offset != assembling.data.size() || total != assembling.size) return;
        assembling.data.insert(assembling.data.end(), packet.begin() + kHeader, packet.end());
        if (assembling.data.size() == total) {
            accept(kind, assembling.data);
            assembling.data.clear();
        }
        return;
    }
    if (!serving() || offset || total > kPart) return;
    if (kind == Kind::kLoaded) {
        const auto tick = in.get(), change = in.get(), digest = in.get();
        const auto targets = roster_.backups();
        if (!in.done() || tick != stamp_ || change != sending_ || digest != digest_ ||
            std::find(targets.begin(), targets.end(), from) == targets.end()) return;
        loaded_.insert(from);
        if (all_backups_ && loaded_.size() != targets.size()) return;
        waiting_ = false;
        confirmed_ = sending_;
        sent_.clear();
        return;
    }
    if (retiring_) return;
    if (kind == Kind::kMove) {
        const auto number = in.get();
        const auto pose = in.pose();
        if (in.done() && number > received_[from] && copy_.move(from, pose)) received_[from] = number;
    } else if (kind == Kind::kRequest) {
        const Action action{static_cast<Act>(in.get()), in.get(), in.get(), in.get(), in.get(), in.get(), in.get()};
        if (in.done() && action.kind < Act::kCount) apply(from, action);
    }
}

void Peer::accept(Kind kind, const Packet& body) {
    if (kind == Kind::kView) {
        View next;
        if (!next.read(body) || !next.pack || next.tick < view_.tick || next.last < view_.last) return;
        for (const auto& other : next.others) {
            if (other.first == local_ || !roster_.members.count(other.first)) return;
        }
        view_ = std::move(next);
        silent_ = 0;
        return;
    }
    Run candidate;
    if (!candidate.load(body) || candidate.id != roster_.run || candidate.tick < copy_.tick ||
        candidate.change < copy_.change || !candidate.heroes.count(local_)) return;
    for (const auto& member : roster_.members) if (!candidate.heroes.count(member.first)) return;
    copy_ = std::move(candidate);
    copy_revision_ = roster_.revision;
    Write ack;
    ack.put(copy_.tick);
    ack.put(copy_.change);
    ack.put(sum(body));
    send(roster_.owner, Kind::kLoaded, ack.data);
    silent_ = 0;
}

void Peer::backup() {
    const auto targets = roster_.backups();
    refresh_ = false;
    acted_.clear();
    stamp_ = copy_.tick;
    loaded_.clear();
    if (targets.empty()) {
        confirmed_ = copy_.change;
        return;
    }
    sent_ = copy_.checkpoint();
    if (sent_.empty()) {
        offline();
        return;
    }
    digest_ = sum(sent_);
    sending_ = copy_.change;
    waiting_ = true;
    retry_ = frame_ + kSecond / 2;
    for (auto target : targets) send(target, Kind::kCheckpoint, sent_);
}

void Peer::show() {
    // Don't expose a receipt or a route until a willing successor can reproduce it.
    if (copy_.change != confirmed_) return;
    for (const auto& entry : roster_.members) {
        auto body = copy_.view(roster_, entry.first);
        if (entry.first == local_) view_.read(body);
        else send(entry.first, Kind::kView, body);
    }
}

void Peer::apply(Id from, const Action& action) {
    // Actions from different players in this step share one agreed copy.
    if (!waiting_ && !retiring_ && action.number == copy_.heroes.at(from).last + 1 && acted_.insert(from).second) {
        copy_.apply(from, action);
        refresh_ = true;
    }
}

void Peer::step(Pose pose) {
    ++frame_;
    if (expired_) return;
    if (!connected_ || !serving() || waiting_) {
        if (++silent_ >= kReturn) {
            offline();
            expired_ = true;
            return;
        }
    } else silent_ = 0;
    if (!connected_) return;
    const bool send_now = frame_ % 3 == 0;
    if (serving()) {
        if (!retiring_) {
            copy_.move(local_, pose);
            copy_.step(roster_);
            if (pending_.number) apply(local_, pending_);
        }
        // Retry the same bytes and stamp. A later receipt cannot confirm an earlier copy.
        if (waiting_ && frame_ >= retry_) {
            retry_ = frame_ + kSecond / 2;
            for (auto target : roster_.backups()) send(target, Kind::kCheckpoint, sent_);
        }
        if (!waiting_ && (refresh_ || copy_.change != confirmed_ || copy_.tick - stamp_ >= kBackup)) backup();
        if (send_now && connected_) show();
    } else if (send_now) {
        Write movement;
        movement.put(frame_);
        movement.pose(pose);
        send(roster_.owner, Kind::kMove, movement.data);
        if (pending_.number > view_.last) {
            Write request;
            request.put(static_cast<uint32_t>(pending_.kind));
            request.put(pending_.number);
            request.put(pending_.room);
            request.put(pending_.spot);
            request.put(pending_.item);
            request.put(pending_.quantity);
            request.put(pending_.cost);
            send(roster_.owner, Kind::kRequest, request.data);
        }
    }
}

bool Peer::ask(Action action) {
    if (!ready() || pending_.number || retiring_ || action.room != view_.room) return false;
    action.number = view_.last + 1;
    pending_ = action;
    return true;
}

int Peer::answer() {
    if (!ready() || !pending_.number || view_.last < pending_.number) return 0;
    const bool granted = view_.accepted == pending_.number;
    pending_ = {};
    return granted ? 1 : -1;
}

void Peer::retiring() {
    if (!serving()) return;
    retiring_ = true;
    refresh_ = true;
}

Id Peer::successor() const {
    if (!serving() || !retiring_ || waiting_ || refresh_) return 0;
    for (auto target : roster_.backups()) if (loaded_.count(target)) return target;
    return 0;
}

}  // namespace beyond::dungeon
