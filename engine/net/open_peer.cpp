#include "net/open_peer.h"

#include <algorithm>
#include <utility>

#include "core/zip.h"

namespace beyond::dungeon {

namespace {

constexpr uint32_t kProtocol = 0x01444f;  // OD, version 1
constexpr unsigned kHeader = 32;
constexpr unsigned kPart = kPacket - kHeader;
constexpr unsigned kInterval = kSecond / 20;
constexpr double kTeleport = 32;  // room pixels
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
    if (service.revision != roster_.revision) {
        if (overdue()) for (auto target : awake()) if (!loaded_.count(target)) asleep_[target] = frame_ + kRecovery;
        for (auto it = asleep_.begin(); it != asleep_.end();) {
            if (service.present(it->first, roster_.members.at(it->first).visit)) ++it;
            else it = asleep_.erase(it);
        }
        // Whoever is gone or came again leaves the picture. Everybody else stays in it.
        for (auto it = view_.others.begin(); it != view_.others.end();) {
            const auto before = roster_.members.find(it->first);
            if (before != roster_.members.end() && service.present(it->first, before->second.visit)) ++it;
            else it = view_.others.erase(it);
        }
    }
    if (service.term != roster_.term) {
        view_ = {};
        motion_.clear();
        retiring_ = false;
    }
    published_.clear();
    local_ = local;
    roster_ = service;
    connected_ = true;
    silent_ = 0;
    loaded_.clear();
    received_.clear();
    acted_.clear();
    asked_meanwhile_.clear();
    receipts_.clear();
    state_ = {};
    room_ = {};
    sent_.clear();
    base_.clear();
    holds_.clear();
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
    motion_.clear();
    published_.clear();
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
        if (kind != Kind::kView && kind != Kind::kCheckpoint && kind != Kind::kNews) return;
        if (kind != Kind::kView && !roster_.members.at(local_).willing) return;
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
        const auto targets = awake();
        if (!in.done() || tick != stamp_ || change != sending_ || digest != digest_ ||
            std::find(targets.begin(), targets.end(), from) == targets.end()) return;
        loaded_.insert(from);
        holds_[from] = digest;
        if (!waiting_ || (all_backups_ && loaded_.size() != targets.size())) return;
        waiting_ = false;
        confirm(sending_);
        base_ = std::move(sent_);
        base_digest_ = digest_;
        sent_.clear();
        for (const auto& request : std::exchange(asked_meanwhile_, {})) apply(request.first, request.second);
        return;
    }
    if (retiring_) return;
    if (kind == Kind::kMove) {
        const auto number = in.get();
        const auto pose = in.pose();
        if (in.done() && number > received_[from] && copy_.move(from, pose)) received_[from] = number;
        // They walk again, so they are awake. Not at once, or a bad line holds everybody up again and again.
        const auto sleeper = asleep_.find(from);
        if (sleeper != asleep_.end() && frame_ >= sleeper->second) {
            asleep_.erase(sleeper);
            refresh_ = true;
        }
    } else if (kind == Kind::kRequest) {
        Action action{static_cast<Act>(in.get()), in.get(), in.get(), in.get(), in.get(), in.get(), in.get(), in.get(), {}};
        for (auto n = in.count(kBlows); n && in.good; --n) action.more.push_back({in.get(), in.get(), in.get()});
        if (!in.done() || action.kind >= Act::kCount) return;
        // A busy fight has a copy on its way almost all the time. Whoever had to hit the moment between two of them waited for seconds
        if (waiting_) asked_meanwhile_[from] = action;
        else apply(from, action);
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
    if (kind == Kind::kNews) {
        Read in(body);
        const auto before = in.get(), after = in.get();
        if (!in.good || held_.empty() || sum(held_) != before) return;
        const auto whole = renewed(held_, Packet(body.begin() + static_cast<std::ptrdiff_t>(in.at), body.end()));
        if (!whole.empty() && sum(whole) == after) accept(Kind::kCheckpoint, whole);
        return;  // if it does not fit, the host sends a whole copy half a second later
    }
    Run candidate;
    if (!candidate.load(body) || candidate.id != roster_.run || candidate.tick < copy_.tick ||
        candidate.change < copy_.change || !candidate.heroes.count(local_)) return;
    for (const auto& member : roster_.members) if (!candidate.heroes.count(member.first)) return;
    copy_ = std::move(candidate);
    copy_revision_ = roster_.revision;
    held_ = body;
    Write ack;
    ack.put(copy_.tick);
    ack.put(copy_.change);
    ack.put(sum(body));
    send(roster_.owner, Kind::kLoaded, ack.data);
    silent_ = 0;
}

std::vector<Id> Peer::awake() const {
    auto targets = roster_.backups();
    targets.erase(std::remove_if(targets.begin(), targets.end(), [&](Id who) { return asleep_.count(who) != 0; }), targets.end());
    return targets;
}

void Peer::backup() {
    const auto targets = awake();
    refresh_ = false;
    stamp_ = copy_.tick;
    asked_ = frame_;
    loaded_.clear();
    if (targets.empty()) {
        confirm(copy_.change);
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
    Write news;
    news.put(base_digest_);
    news.put(digest_);
    const auto fresh = base_.empty() ? Packet{} : changes(base_, sent_);
    news.data.insert(news.data.end(), fresh.begin(), fresh.end());
    for (auto target : targets) {
        const auto holds = holds_.find(target);
        const bool follows = !fresh.empty() && holds != holds_.end() && holds->second == base_digest_;
        send(target, follows ? Kind::kNews : Kind::kCheckpoint, follows ? news.data : sent_);
    }
}

void Peer::confirm(uint32_t change) {
    if (change == confirmed_) return;
    confirmed_ = change;
    if (copy_.change != confirmed_) return;
    // A second player's request can arrive in the same receive loop. Preserve
    // this receipt before the next change, even if it needs another round trip.
    for (const auto& entry : roster_.members) published_[entry.first].capture(copy_, roster_, entry.first);
    receipts_.swap(acted_);
    acted_.clear();
}

void Peer::show() {
    const bool regular = since_send_ >= kInterval;
    if (regular) since_send_ = 0;
    for (const auto& entry : roster_.members) {
        const auto who = entry.first;
        // Only a buyer's own small receipt should go out early. Keep the
        // ordinary cadence for observers and large ordered transfers.
        if (!regular && who != local_ && !receipts_.count(who)) continue;
        auto& image = published_[who];
        if (regular && copy_.change == confirmed_) image.capture(copy_, roster_, who);
        if (!regular && who != local_ && image.max_bytes() > kPart) continue;
        const auto body = image.packet(copy_, who);
        if (body.empty()) continue;
        if (who == local_) view_.read(body);
        else send(who, Kind::kView, body);
    }
    receipts_.clear();
}

Peer::Position Peer::picture(Id who) const {
    const auto actor = view_.others.find(who);
    if (actor == view_.others.end()) return {};
    const auto found = motion_.find(who);
    if (found != motion_.end() && roster_.present(who, found->second.visit)) return found->second.position;
    const auto& pose = actor->second;
    return {static_cast<double>(pose.x), static_cast<double>(pose.y)};
}

void Peer::animate(uint32_t room) {
    if (!ready() || room != view_.room) {
        motion_.clear();
        return;
    }
    for (auto it = motion_.begin(); it != motion_.end();) {
        if (!view_.others.count(it->first)) it = motion_.erase(it);
        else ++it;
    }
    for (const auto& entry : view_.others) {
        const auto& pose = entry.second;
        const auto visit = roster_.members.at(entry.first).visit;
        auto& track = motion_[entry.first];
        const double dx = pose.x - track.position.x, dy = pose.y - track.position.y;
        if (visit != track.visit || pose.room != track.target.room || dx * dx + dy * dy > kTeleport * kTeleport) {
            track.position = {static_cast<double>(pose.x), static_cast<double>(pose.y)};
            track.remaining = 0;
        } else if (pose.x != track.target.x || pose.y != track.target.y) {
            // Retarget from this picture on jitter. Stop at the sample even if the next one is lost.
            track.remaining = kInterval;
        }
        track.target = pose;
        track.visit = visit;
        if (track.remaining) {
            track.position.x += dx / track.remaining;
            track.position.y += dy / track.remaining;
            --track.remaining;
        }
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
    ++since_send_;
    if (serving()) {
        if (!retiring_) {
            copy_.move(local_, pose);
            copy_.step(roster_);
            if (pending_.number) apply(local_, pending_);
        }
        // Retry the same bytes and stamp. A later receipt cannot confirm an earlier copy.
        if (waiting_ && frame_ >= retry_) {
            retry_ = frame_ + kSecond / 2;
            for (auto target : awake()) if (!loaded_.count(target)) send(target, Kind::kCheckpoint, sent_);
        }
        if (!waiting_ && (refresh_ || copy_.change != confirmed_ || copy_.tick - stamp_ >= kBackup)) backup();
        if (connected_ && (since_send_ >= kInterval || !receipts_.empty())) show();
    } else if (since_send_ >= kInterval) {
        since_send_ = 0;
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
            request.put(pending_.stood);
            request.put(static_cast<uint32_t>(pending_.more.size()));
            for (const auto& blow : pending_.more) {
                request.put(blow.spot);
                request.put(blow.energy);
                request.put(blow.loss);
            }
            send(roster_.owner, Kind::kRequest, request.data);
        }
    }
    animate(pose.room);
}

bool Peer::ask(Action action) {
    if (!ready() || pending_.number || retiring_ || action.room != view_.room || action.more.size() > kBlows) return false;
    action.number = view_.last + 1;
    pending_ = std::move(action);
    asked_in_ = frame_;
    // Send the latest movement before the first request. Retries stay at 20 Hz.
    if (!serving()) since_send_ = kInterval;
    return true;
}

bool Peer::also(const Blow& blow) {
    if (pending_.kind != Act::kHit || !pending_.number || asked_in_ != frame_ || pending_.more.size() >= kBlows) return false;
    pending_.more.push_back(blow);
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
    for (auto target : awake()) if (loaded_.count(target)) return target;
    return 0;
}

}  // namespace beyond::dungeon
