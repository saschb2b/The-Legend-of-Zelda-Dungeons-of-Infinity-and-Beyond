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

void put(std::vector<uint8_t>& packet, uint32_t value) {
    for (int i = 0; i < 4; i++) packet.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

std::vector<uint8_t> header(uint8_t kind, uint32_t round) {
    std::vector<uint8_t> result{kind, kWireVersion};
    put(result, round);
    return result;
}

uint32_t milliseconds(double seconds) {
    return static_cast<uint32_t>(static_cast<uint64_t>(seconds * 1000));
}

}  // namespace

Packets::Packets(std::unique_ptr<Wire> wire, bool host, double now)
    : wire_(std::move(wire)), host_(host), needs_game_(host), now_(now), heard_(now) {}

void Packets::begin(uint32_t round, size_t size) {
    round_ = round;
    first_ = 0;
    pieces_.assign((size + kPiece - 1) / kPiece, -1);
    needs_game_ = playing_ = differs_ = false;
    frame_ = theirs_ = 0;
    slow_until_ = 120;  // The first steps bring the first picture of a room that this computer may never have drawn.
    here_ = there_ = {};
    ours_ = other_ = {};
    sent_ = -1;
}

void Packets::give_game(Block bytes) {
    if (!host_ || bytes.empty() || bytes.size() > kLimit) {
        gone_ = true;
        return;
    }
    game_ = std::move(bytes);
    begin(round_ + 1, game_.size());
}

Packets::Block Packets::take_game() {
    if (!has_game()) return {};
    playing_ = true;
    return std::exchange(game_, {});
}

void Packets::send(Block& packet) {
    put(packet, crc32({packet.data(), packet.size()}));
    wire_->send(packet.data(), packet.size());
}

void Packets::step(double now) {
    now_ = now;
    if (gone_) return;
    wire_->step(now);
    Block packet;
    for (int i = 0; i < 128 && wire_->take(packet); i++) {
        if (!read({packet.data(), packet.size()})) {
            gone_ = true;
            return;
        }
        heard_ = now;
    }
    // Loading the first picture of a new room may take longer than the line can be silent in play.
    if (wire_->state() == Wire::State::kClosed || now - heard_ >= (theirs_ < slow_until_ ? 30 : 10)) {
        gone_ = true;
        return;
    }
    if (host_ && !game_.empty()) send_game();
    if (sent_ >= 0 && now - sent_ < 0.008) return;
    sent_ = now;
    if (playing_) send_buttons();
    else if (!host_) {
        auto receipt = header(round_ ? kReceived : kHello, round_);
        if (round_) {
            put(receipt, static_cast<uint32_t>(first_));
            for (size_t block = 0; block < 8; block++) {
                uint32_t mask = 0;
                for (size_t bit = 0; bit < 32; bit++) {
                    const size_t n = first_ + block * 32 + bit;
                    if (n < pieces_.size() && pieces_[n] == 0) mask |= 1u << bit;
                }
                put(receipt, mask);
            }
        }
        send(receipt);
    }
}

// Fill up to one window ahead of the first hole. Give a late receipt time to come before repeating a piece.
void Packets::send_game() {
    int left = 32;
    for (size_t n = first_; n < std::min(pieces_.size(), first_ + 256) && left; n++) {
        if (pieces_[n] == 0 || (pieces_[n] > 0 && now_ - pieces_[n] < 0.25)) continue;
        pieces_[n] = std::max(now_, 0.000001);
        Block packet = header(kPackedState, round_);
        put(packet, static_cast<uint32_t>(game_.size()));
        put(packet, static_cast<uint32_t>(n));
        const size_t at = n * kPiece;
        packet.insert(packet.end(), game_.data() + at, game_.data() + std::min(at + kPiece, game_.size()));
        send(packet);
        left--;
    }
}

void Packets::send_buttons() {
    Block packet = header(kButtons, round_);
    put(packet, milliseconds(now_));
    put(packet, echo_ ? echo_ + milliseconds(now_ - echo_at_) : 0);
    put(packet, frame_);
    put(packet, ours_.frame);
    put(packet, ours_.value);
    const uint32_t first = frame_ > 8 ? frame_ - 8 : 0;
    put(packet, first);
    put(packet, here_.end);
    for (uint32_t i = first; i < here_.end; i++) {
        const Buttons& b = here_.buttons[i % kHistory];
        put(packet, b.down);
        put(packet, static_cast<uint16_t>(b.x) | static_cast<uint32_t>(static_cast<uint16_t>(b.y)) << 16);
        put(packet, static_cast<uint16_t>(b.right_x) | static_cast<uint32_t>(static_cast<uint16_t>(b.right_y)) << 16);
    }
    send(packet);
}

bool Packets::read(Bytes packet) {
    if (packet.size < kHead + kCheck || packet.size > 1100) return false;
    packet.size -= kCheck;
    if (crc32(packet) != Bytes{packet.data + packet.size, kCheck}.u32(0)) return false;
    if (packet.u8(1) != kWireVersion) {
        version_ = true;
        return false;
    }
    const auto kind = packet.u8(0);
    const uint32_t round = packet.u32(2);
    if (kind == kHello) return host_ && !round && packet.size == kHead;
    if (!round || round > round_ + 1) return false;
    if (round < round_) return true;
    if (kind == kPackedState) {
        const uint32_t size = packet.u32(6), n = packet.u32(10);
        if (host_ || !size || size > kLimit || n > (size - 1) / kPiece || packet.size != 14 + std::min(kPiece, size - n * kPiece)) return false;
        if (round > round_) {
            begin(round, size);
            game_.resize(size);
        }
        if (playing_) return true;
        if (game_.size() != size) return false;
        std::copy(packet.data + 14, packet.data + packet.size, game_.data() + n * kPiece);
        pieces_[n] = 0;
        while (first_ < pieces_.size() && pieces_[first_] == 0) first_++;
        return true;
    }
    if (round != round_) return false;
    if (kind == kReceived) {
        const uint32_t first = packet.u32(6);
        if (!host_ || packet.size != 42 || first > pieces_.size()) return false;
        first_ = std::max(first_, static_cast<size_t>(first));
        for (size_t i = 0; i < 256 && first + i < pieces_.size(); i++) {
            if (packet.u8(10 + i / 8) & (1u << (i % 8))) pieces_[first + i] = 0;
        }
        return true;
    }
    if (kind != kButtons || packet.size < 34 || (!host_ && !playing_)) return false;
    const uint32_t frame = packet.u32(14), first = packet.u32(26), end = packet.u32(30);
    if (frame > 0x7fffffffu || frame > frame_ + 10 || first > frame || end < frame || end > frame + 8 ||
        end - first > kHistory || packet.size != 34 + (end - first) * 12) return false;
    if (frame < theirs_) return true;
    if (first > there_.end) return false;
    for (uint32_t i = first; i < end; i++) {
        const size_t at = 34 + (i - first) * 12;
        Buttons b{packet.u32(at), packet.i16(at + 4), packet.i16(at + 6), packet.i16(at + 8), packet.i16(at + 10)};
        Buttons& before = there_.buttons[i % kHistory];
        if (i < there_.end && !(before == b)) return false;
        before = b;
    }
    there_.end = std::max(there_.end, end);
    theirs_ = frame;
    playing_ = true;
    game_.clear();
    echo_ = packet.u32(6);
    echo_at_ = now_;
    if (packet.u32(10)) {
        const uint32_t trip = milliseconds(now_) - packet.u32(10);
        if (trip < 1000) {
            // One missed echo adds a whole step. Count the mean and leave one step for that.
            if (measured_ == 0) measured_ = trip;
            else measured_ += (trip - measured_) / 16;
            const int want = std::clamp(static_cast<int>(std::round(measured_ * 0.03)) + 1, 2, 8);
            if (want > delay_ || (want < delay_ && now_ >= next_change_)) {
                delay_ += want > delay_ ? 1 : -1;
                next_change_ = now_ + 1;
            }
        }
    }
    other_ = {packet.u32(18), packet.u32(22)};
    if (other_.frame > frame || other_.frame % 60) return false;
    check();
    return true;
}

bool Packets::ready() const { return playing_ && !gone_ && !needs_game_ && frame_ < there_.end && frame_ < theirs_ + 8; }

Packets::Buttons Packets::held(int hero) const {
    return (hero == (host_ ? 0 : 1) ? here_ : there_).buttons[frame_ % kHistory];
}

void Packets::finish(Buttons here) {
    if (!ready()) return;
    const uint32_t end = ++frame_ + static_cast<uint32_t>(delay_);
    while (here_.end < end) here_.buttons[here_.end++ % kHistory] = here;
    sent_ = -1;
}

void Packets::compare(uint32_t sum) {
    ours_ = {frame_, sum};
    check();
}

void Packets::check() {
    if (!ours_.frame || ours_.frame != other_.frame || ours_.value == other_.value || differs_) return;
    log_line("Together: step %u differs, %08x here, %08x there", ours_.frame, ours_.value, other_.value);
    differs_ = true;
    needs_game_ = host_;
}

}  // namespace beyond
