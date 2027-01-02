#include "net/packets.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/log.h"
#include "core/zip.h"

namespace beyond {

namespace {

constexpr uint8_t kReceived = 2, kButtons = 3, kHello = 4;
constexpr size_t kHead = 6, kCheck = 4;
using sets::put;

std::vector<uint8_t> header(uint8_t kind, uint32_t round) {
    std::vector<uint8_t> result{kind, kWireVersion};
    put(result, round);
    return result;
}

uint32_t milliseconds(double seconds) {
    return static_cast<uint32_t>(static_cast<uint64_t>(seconds * 1000 + 0.5));
}

}  // namespace

Packets::Packets(std::unique_ptr<Wire> wire, bool host, double now, int guest, int most)
    : host_(host), place_(host ? 0 : 1), most_(most), now_(now) {
    add(host ? guest : 0, std::move(wire), now);
}

void Packets::add(int guest, std::unique_ptr<Wire> wire, double now) {
    forget_outfits(guest);
    auto& line = lines_[guest];
    line = {};
    line.wire = std::move(wire);
    line.heard = now;
    line.next = now;
    line.needs = host_;
}

void Packets::part(int guest) {
    withdraw(guest, true);
    lines_[guest] = {};
    gone_ = true;
    for (const auto& line : lines_) if (line.wire) gone_ = false;
}

// Only the missing player may have seen steps beyond this point. He gets a fresh copy on return.
void Packets::withdraw(int index, bool gone) {
    forget_outfits(index);
    const auto bit = static_cast<uint8_t>(1u << index);
    if (gone) {
        places_ &= static_cast<uint8_t>(~bit);
        away_ &= static_cast<uint8_t>(~bit);
    } else away_ |= bit;
    uint32_t through = frame_;
    for (int i = 1; i < 4; ++i) if (i != index) through = std::max(through, lines_[i].offered);
    for (auto f = through; f < end_; f++) {
        auto& step = steps_[f % kHistory];
        if (gone) step.places &= static_cast<uint8_t>(~bit);
        step.away = static_cast<uint8_t>((step.away & ~bit) | (step.places & away_ & bit));
    }
}

bool Packets::silent() const {
    // When just two play they can wait for one another as before.
    const int guests = places_ >> 1;
    if (host_ && (guests & (guests - 1))) return false;
    for (const auto& line : lines_) if (line.wire && !line.sleeping && now_ - line.heard >= 0.5) return true;
    return false;
}

void Packets::name(int i, const std::string& value) {
    if (names_[i] == value) return;
    names_[i] = value.substr(0, 12);
    ++names_version_;
}

void Packets::begin(int index, uint32_t round, uint32_t start, size_t size) {
    forget_outfits(index);
    auto& line = lines_[index];
    line.round = round;
    line.first = 0;
    line.pieces.assign((size + kPiece - 1) / kPiece, -1);
    line.needs = line.playing = false;
    line.frame = line.start = line.offered = start;
    line.end = host_ ? start + 2 : start;
    line.other = {};
    line.sent = -1;
}

bool Packets::wants_game() const {
    for (const auto& line : lines_) if (line.needs) return true;
    return false;
}

void Packets::resend_game() {
    if (host_) for (auto& line : lines_) if (line.wire && !line.sleeping) line.needs = true;
}

void Packets::give_game(Block bytes) {
    if (!host_ || bytes.empty() || bytes.size() > kLimit) {
        gone_ = true;
        return;
    }
    // With just two, a comparison that fails starts a fresh count for both.
    int guests = 0;
    for (const auto& line : lines_) if (line.wire) ++guests;
    if (differs_ && guests == 1) {
        frame_ = 0;
        end_ = 2;
        slow_until_ = 120;
        started_ = false;
        ours_ = {};
        std::fill(steps_.begin(), steps_.end(), StepSet{});
    }
    auto game = std::make_shared<Block>(std::move(bytes));
    for (int i = 1; i < 4; i++) {
        auto& line = lines_[i];
        if (!line.needs) continue;
        begin(i, line.round + 1, frame_, game->size());
        line.game = game;
        for (auto f = frame_; f < frame_ + 2; f++) {
            auto& step = steps_[f % kHistory];
            if (!(step.places & (1u << i)) || (step.away & (1u << i))) step.hands[i] = {};
        }
    }
    differs_ = false;
}

bool Packets::has_game() const {
    const auto& line = lines_[0];
    return !host_ && line.game && line.first == line.pieces.size();
}

Packets::Block Packets::take_game() {
    if (!has_game()) return {};
    auto& line = lines_[0];
    line.playing = true;
    frame_ = line.start;
    end_ = frame_ + 2;
    slow_until_ = frame_ + 120;
    steps_[frame_ % kHistory] = steps_[(frame_ + 1) % kHistory] = {};
    ours_ = {};
    differs_ = false;
    return std::move(*std::exchange(line.game, {}));
}

void Packets::send(Line& line, Block& packet) {
    put(packet, crc32({packet.data(), packet.size()}));
    line.wire->send(packet.data(), packet.size());
}

void Packets::step(double now, bool defer_if_ready) {
    now_ = now;
    if (gone_) return;
    for (int i = 0; i < 4; ++i) {
        auto& line = lines_[i];
        if (!line.wire) continue;
        line.wire->step(now);
        Block packet;
        bool good = true;
        for (int n = 0; n < 128 && line.wire->take(packet); ++n) {
            // Even a good picture says nothing about the next buttons. A bad one costs only the picture.
            if (!packet.empty() && packet.front() == kOutfitPacket) {
                if (pictures_ && line.playing && !line.sleeping && !line.needs) read_outfit(i, {packet.data(), packet.size()});
                continue;
            }
            good = read(i, {packet.data(), packet.size()});
            if (!good) break;
            // A wake reply overtaken by the new copy says nothing about its progress.
            if (!host_ && !line.playing && packet[0] == kHello) continue;
            // The guest can still send, but no longer hears us. Only his next buttons mean he is back.
            if (host_ && line.playing && packet[0] == kHello) {
                if (line.sleeping && now - line.sent >= 0.1) {
                    auto reply = header(kHello, 0);
                    send(line, reply);
                    line.sent = now;
                }
                continue;
            }
            if (line.sleeping) {
                line.sleeping = false;
                line.needs = true;
                log_line("Together: place %d back", i);
            }
            line.heard = now;
        }
        const int guests = places_ >> 1;
        const bool several = host_ && (guests & (guests - 1));
        const double quiet = now - line.heard;
        if (!good || line.wire->state() == Wire::State::kClosed || quiet >= (!several && line.frame < slow_until_ ? 30 : 10)) {
            part(i);
            continue;
        }
        if (several && line.playing && !line.sleeping && quiet >= 1) {
            line.sleeping = true;
            withdraw(i, false);
            log_line("Together: place %d away", i);
        }
        if (host_ && !line.sleeping && frame_ > line.frame + kHistory - 64) line.needs = true;
    }
    if (host_ && started_) plan(frame_);
    const bool defer = defer_if_ready && ready() && !silent();
    for (int i = 0; i < 4; ++i) {
        auto& line = lines_[i];
        if (!line.wire || line.needs || line.sleeping) continue;
        if (defer && line.playing) {
            if (host_ && line.game) send_game(i);
            continue;
        }
        transmit(i, now, false);
    }
    if (pictures_ && !gone_) send_outfits();
}

bool Packets::flush(double now) {
    now_ = now;
    if (gone_) return false;
    if (host_ && started_) plan(frame_);
    bool sent = false;
    for (int i = 0; i < 4; ++i) if (transmit(i, now, true)) sent = true;
    return sent;
}

bool Packets::transmit(int index, double now, bool fresh_only) {
    auto& line = lines_[index];
    if (!line.wire || line.needs || line.sleeping) return false;
    bool sent = host_ && line.game && send_game(index);
    if (fresh_only && (line.sent >= 0 || !line.playing)) return sent;
    const double wait = line.playing && ready() ? 0.025 : 0.008;
    if (now < line.next || (line.sent >= 0 && now - line.sent < wait)) return sent;
    const double interval = line.wire->interval();
    // Leaky-bucket pacing keeps the sustained rate within 1/interval while tolerating monitor refresh jitter (e.g. 75/144/165 Hz).
    line.next = std::max(line.next, now - 0.75 * interval) + interval;
    line.sent = now;
    // With a new copy it is his turn. The host says nothing until the first buttons come, however long this device needed to take it over.
    if (!host_ && line.playing && line.end > line.start && now - line.heard >= 0.5) {
        auto hello = header(kHello, 0);
        send(line, hello);
    } else if (line.playing) send_buttons(index);
    else if (!host_) {
        auto receipt = header(line.round ? kReceived : kHello, line.round);
        if (line.round) {
            put(receipt, static_cast<uint32_t>(line.first));
            for (size_t block = 0; block < 8; block++) {
                uint32_t mask = 0;
                for (size_t bit = 0; bit < 32; bit++) {
                    const size_t n = line.first + block * 32 + bit;
                    if (n < line.pieces.size() && line.pieces[n] == 0) mask |= 1u << bit;
                }
                put(receipt, mask);
            }
        }
        send(line, receipt);
    }
    return true;
}

bool Packets::send_game(int index) {
    auto& line = lines_[index];
    auto& game = *line.game;
    int left = 32;
    for (size_t n = line.first; n < std::min(line.pieces.size(), line.first + 256) && left; n++) {
        if (line.pieces[n] == 0 || (line.pieces[n] > 0 && now_ - line.pieces[n] < 0.25)) continue;
        line.pieces[n] = std::max(now_, 0.000001);
        Block packet = header(kPackedState, line.round);
        put(packet, static_cast<uint32_t>(game.size()));
        put(packet, static_cast<uint32_t>(n));
        put(packet, line.start);
        packet.push_back(static_cast<uint8_t>(index));
        const size_t at = n * kPiece;
        packet.insert(packet.end(), game.data() + at, game.data() + std::min<size_t>(at + kPiece, game.size()));
        send(line, packet);
        left--;
    }
    return left < 32;
}

// Once offered to any guest, a step keeps its membership and its word.
void Packets::plan(uint32_t frame) {
    auto& set = steps_[frame % kHistory];
    if (set.places) return;
    set.places = places_;
    set.away = away_;
    set.word = word_;
}

bool Packets::available(uint32_t frame, int except) const {
    if (frame < frame_) return true;
    if (!started_ || frame >= end_) return false;
    const auto& set = steps_[frame % kHistory];
    for (int i = 1; i < 4; ++i) {
        if (i == except || !(set.places & (1u << i)) || (set.away & (1u << i)) || !connected(i)) continue;
        if (frame >= lines_[i].end || frame >= lines_[i].frame + 12) return false;
    }
    return true;
}

void Packets::send_buttons(int index) {
    auto& line = lines_[index];
    Block packet = header(kButtons, line.round);
    put(packet, milliseconds(now_));
    put(packet, line.echo ? line.echo + milliseconds(now_ - line.echo_at) : 0);
    put(packet, frame_);
    put(packet, ours_.frame);
    put(packet, ours_.value);
    const auto first = host_ ? line.frame : std::max(line.start, frame_ > 12 ? frame_ - 12 : 0);
    auto end = first;
    if (host_) {
        while (end < end_ && end - first < kBatch) {
            if (end >= frame_) plan(end);
            if (!available(end, index)) break;
            ++end;
        }
        line.offered = std::max(line.offered, end);
    } else end = end_;
    put(packet, first);
    put(packet, end);
    const auto count = end - first;
    if (host_) {
        const auto flags = packet.size();
        packet.resize(flags + (count + 7) / 8);
        StepSet last;
        for (unsigned i = 0; i < count; ++i) {
            const auto& set = steps_[(first + i) % kHistory];
            if (set.word == last.word && set.places == last.places && set.away == last.away) continue;
            packet[flags + i / 8] |= static_cast<uint8_t>(1u << (i % 8));
            packet.push_back(static_cast<uint8_t>(set.places | (set.away << 4)));
            put(packet, set.word);
            last = set;
        }
    }
    for (int i = 0; i < 4; i++) if (host_ ? i != index : i == place_) {
        sets::write(packet, count, [&](unsigned offset) {
            const auto& set = steps_[(first + offset) % kHistory];
            return !host_ || (set.places & (1u << i)) ? set.hands[i] : Hands{};
        });
    }
    // His buttons travel to this device, then to the farthest of the others.
    if (host_) {
        const auto trip = static_cast<unsigned>(std::round(farthest(index)));
        packet.push_back(static_cast<uint8_t>(trip));
        packet.push_back(static_cast<uint8_t>(trip >> 8));
    }
    put(packet, names_version_);
    if (host_ && line.names != names_version_) for (const auto& name : names_) {
        packet.push_back(static_cast<uint8_t>(name.size()));
        packet.insert(packet.end(), name.begin(), name.end());
    }
    send(line, packet);
}

bool Packets::read(int index, Bytes packet) {
    auto& line = lines_[index];
    if (packet.size < kHead + kCheck || packet.size > 1100) return false;
    packet.size -= kCheck;
    if (crc32(packet) != Bytes{packet.data + packet.size, kCheck}.u32(0)) return false;
    if (packet.u8(1) != kWireVersion) {
        version_ = true;
        return false;
    }
    const auto kind = packet.u8(0);
    const uint32_t round = packet.u32(2);
    if (kind == kHello) return (host_ || line.playing || line.round > 1) && !round && packet.size == kHead;
    if (!round || round > line.round + 1) return false;
    if (round < line.round) return true;
    if (kind == kPackedState) {
        const uint32_t size = packet.u32(6), n = packet.u32(10), start = packet.u32(14);
        const int guest = packet.u8(18);
        if (host_ || !size || size > kLimit || n > (size - 1) / kPiece || packet.size != 19 + std::min(kPiece, size - n * kPiece) ||
            guest < 1 || guest >= most_ || start > 0x7fffffffu) return false;
        if (round > line.round) {
            place_ = guest;
            begin(index, round, start, size);
            line.game = std::make_shared<Block>(size);
        }
        if (line.playing) return true;
        if (!line.game || line.game->size() != size || guest != place_ || start != line.start) return false;
        std::copy(packet.data + 19, packet.data + packet.size, line.game->data() + n * kPiece);
        line.pieces[n] = 0;
        while (line.first < line.pieces.size() && line.pieces[line.first] == 0) line.first++;
        return true;
    }
    if (round != line.round) return false;
    if (kind == kReceived) {
        const uint32_t first = packet.u32(6);
        if (!host_ || packet.size != 42 || first > line.pieces.size()) return false;
        line.first = std::max(line.first, static_cast<size_t>(first));
        for (size_t i = 0; i < 256 && first + i < line.pieces.size(); i++) {
            if (packet.u8(10 + i / 8) & (1u << (i % 8))) line.pieces[first + i] = 0;
        }
        return true;
    }
    if (kind != kButtons || packet.size < 38 || (!host_ && !line.playing)) return false;
    const uint32_t frame = packet.u32(14), first = packet.u32(26), end = packet.u32(30), count = end - first;
    if (frame > 0x7fffffffu || first < line.start || end < first || end > frame + 12 || count > (host_ ? 24u : kBatch)) return false;
    if (host_ && (frame > line.offered || first > frame || end < frame)) return false;
    if (!host_ && (frame > frame_ + kHistory || first > frame_)) return false;
    if (frame < line.frame) return true;
    if (first > line.end && first > frame_) return false;
    StepSet read[24]{};
    size_t at = 34;
    if (!host_) {
        const auto flags = at;
        at += (count + 7) / 8;
        StepSet last;
        for (unsigned i = 0; i < count; ++i) {
            if (packet.u8(flags + i / 8) & (1u << (i % 8))) {
                last.places = packet.u8(at) & 15;
                last.away = packet.u8(at) >> 4;
                last.word = packet.u32(at + 1);
                at += 5;
            }
            if (!(last.places & 1) || (last.places >> most_) || (last.away & ~last.places)) return false;
            read[i] = last;
        }
    }
    for (int i = 0; i < 4; i++) if (host_ ? i == index : i != place_) {
        if (!sets::read(packet, at, count, [&](unsigned offset, Hands b) { read[offset].hands[i] = b; })) return false;
    }
    const auto onward = host_ ? 0 : packet.u16(at);
    if (!host_) at += 2;
    if (onward > 1000 || !packet.has(at, 4)) return false;
    line.names = packet.u32(at);
    at += 4;
    if (!host_ && at < packet.size) {
        for (auto& name : names_) {
            if (!packet.has(at, 1)) return false;
            const size_t length = packet.u8(at++);
            if (length > 12 || !packet.has(at, length)) return false;
            if (line.names >= names_version_) name.assign(reinterpret_cast<const char*>(packet.data + at), length);
            at += length;
        }
        names_version_ = std::max(names_version_, line.names);
    }
    if (at != packet.size) return false;
    for (auto f = std::max(first, frame_); f < end; ++f) {
        auto& step = steps_[f % kHistory];
        auto& sent = read[f - first];
        if (host_) {
            if (f < line.end && !(step.hands[index] == sent.hands[index])) return false;
            step.hands[index] = sent.hands[index];
        } else {
            sent.hands[place_] = step.hands[place_];
            step = sent;
        }
    }
    if (host_ && (end > line.end || !line.playing)) {
        for (auto& other : lines_) if (&other != &line) other.sent = -1;
    }
    line.end = std::max(line.end, end);
    line.frame = frame;
    line.playing = true;
    line.game.reset();
    // During the transfer the others have played on. First replay their steps, then take a place in a future set.
    if (host_ && !line.sleeping && frame + 12 >= frame_) {
        places_ |= static_cast<uint8_t>(1u << index);
        away_ &= static_cast<uint8_t>(~(1u << index));
        started_ = true;
    }
    line.echo = packet.u32(6);
    line.echo_at = now_;
    if (packet.u32(10)) {
        const uint32_t trip = milliseconds(now_) - packet.u32(10);
        if (trip < 1000) {
            if (line.measured == 0) line.measured = trip;
            else line.measured += (trip - line.measured) / 16;
            adapt(host_ ? farthest(0) : line.measured + onward);
        }
    }
    line.other = {packet.u32(18), packet.u32(22)};
    if (line.other.frame > frame || line.other.frame % 60) return false;
    check(line);
    return true;
}

double Packets::farthest(int except) const {
    double trip = 0;
    for (int i = 1; i < 4; ++i) if (i != except && lines_[i].playing) trip = std::max(trip, lines_[i].measured);
    return trip;
}

void Packets::adapt(double trip) {
    // Half a round trip, in sixtieths of a second. Leave a step for a missed packet.
    want_delay_ = std::clamp(static_cast<int>(std::round(trip * 0.03)) + 1, 2, most_ == 2 ? 8 : 12);
    if (want_delay_ > delay_) {
        ++delay_;
        next_change_ = now_ + 1;
        shrink_at_ = -1;
    } else if (want_delay_ >= delay_) {
        shrink_at_ = -1;
    }
}

bool Packets::ready() const {
    if (gone_) return false;
    if (!host_) return lines_[0].playing && frame_ < lines_[0].end;
    return current().places && available(frame_, 0);
}

void Packets::finish(Buttons here) {
    if (!ready()) return;
    // Shrink only on an unchanged step so quick taps and releases are never dropped.
    if (want_delay_ < delay_ && now_ >= next_change_) {
        if (shrink_at_ < 0) shrink_at_ = now_;
        const Buttons previous = steps_[(end_ - 1) % kHistory].hands[place_];
        const double waited = now_ - shrink_at_;
        if (previous == here || (waited >= 0.1 && previous.down == here.down) || waited >= 0.25) {
            --delay_;
            next_change_ = now_ + 1;
            shrink_at_ = -1;
        }
    }
    const uint32_t end = ++frame_ + static_cast<uint32_t>(delay_);
    while (end_ < end) steps_[end_++ % kHistory].hands[place_] = here;
    steps_[(frame_ + 32) % kHistory] = {};
    for (auto& line : lines_) line.sent = -1;
}

void Packets::compare(uint32_t sum) {
    ours_ = {frame_, sum};
    for (auto& line : lines_) if (line.playing) check(line);
}

void Packets::check(Line& line) {
    if (!ours_.frame || ours_.frame <= line.start || ours_.frame != line.other.frame || ours_.value == line.other.value || line.needs || (!host_ && differs_)) return;
    log_line("Together: step %u differs, %08x here, %08x there", static_cast<unsigned>(ours_.frame), static_cast<unsigned>(ours_.value),
             static_cast<unsigned>(line.other.value));
    differs_ = true;
    line.needs = host_;
    const int guests = places_ >> 1;
    if (host_ && (guests & (guests - 1))) {
        for (int i = 1; i < 4; ++i) if (&lines_[i] == &line) withdraw(i, false);
    }
}

}  // namespace beyond
