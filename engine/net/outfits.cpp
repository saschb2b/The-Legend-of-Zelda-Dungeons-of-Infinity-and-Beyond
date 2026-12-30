// One drawing per place. The host offers to share, guests answer, and each side must hear its own offer back.
#include "net/packets.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <utility>

#include "core/zip.h"

namespace beyond {

namespace {

using Block = Packets::Block;
using sets::put;
constexpr size_t kSheet = Packets::kOutfitSheet, kBoth = kSheet + Packets::kOutfitPalette;
constexpr size_t kChunk = 1024, kChunks = 226;  // room for the zlib headers even with no savings
constexpr uint8_t kReport = 4;  // other packets give the place, 0 to 3
constexpr size_t kHead = 15, kData = kHead + 10, kMask = (kChunks + 7) / 8, kRow = 8 + kMask;

void clean(Block& pixels) {
    for (size_t i = 0; i < pixels.size(); i += 4)
        if (!pixels[i + 3]) pixels[i] = pixels[i + 1] = pixels[i + 2] = 0;
}

// A new visit, even to the same place in the same adventure, must not accept an old yes.
uint32_t offer(bool yes) {
    static std::atomic<uint32_t> next{2};
    return next.fetch_add(2, std::memory_order_relaxed) + (yes ? 1u : 0u);
}

struct Picture {
    Packets::Outfit pixels;
    Block packed;
    uint32_t version = 0;  // odd with a drawing, even when it has gone

    void replace(Block bytes, bool sends) {
        version = (version & ~1u) + (bytes.empty() ? 2u : 3u);
        pixels.reset();
        packed = Block{};
        if (bytes.empty()) return;
        if (sends) packed = zip({bytes.data(), bytes.size()}, Packing::kQuick);
        pixels = std::make_shared<const Block>(std::move(bytes));
    }
};

struct Incoming {
    uint32_t version = 0;
    Block packed;
    std::array<uint8_t, kMask> have{};
    size_t left = 0, size = 0;
    double until = 0;
    bool done = false;

    void piece(Bytes packet, double now) {
        if (done || !(version & 1) || packet.size <= kData || packet.u32(kHead) != version) return;
        const size_t length = packet.u32(kHead + 4), n = packet.u8(kHead + 9), at = n * kChunk;
        const auto palette = packet.u8(kHead + 8);
        if (palette > 1 || length > kChunk * kChunks || at >= length || packet.size != kData + std::min(kChunk, length - at)) return;
        if (packed.empty()) {
            size = palette ? kBoth : kSheet;
            packed.resize(length);
            left = (length + kChunk - 1) / kChunk;
            until = now + 90;
        }
        const auto bit = static_cast<uint8_t>(1u << (n % 8));
        if (length != packed.size() || size != (palette ? kBoth : kSheet) || (have[n / 8] & bit)) return;
        std::copy_n(packet.data + kData, packet.size - kData, packed.data() + at);
        have[n / 8] |= bit;
        --left;
    }
};

struct Outgoing {
    uint32_t version = 0;
    std::vector<double> again;
    double until = 0;

    void receipt(Bytes packet, size_t at) {
        if (version != packet.u32(at)) return;
        for (size_t n = 0; n < again.size(); ++n)
            if (packet.u8(at + 4 + n / 8) & (1u << (n % 8))) again[n] = -1;
        while (!again.empty() && again.back() < 0) again.pop_back();
    }

    size_t piece(const Picture& picture, double now) {
        const auto& bytes = picture.packed;
        if (bytes.empty() || bytes.size() > kChunks * kChunk) return kChunks;
        if (version != picture.version) {
            version = picture.version;
            again.assign((bytes.size() + kChunk - 1) / kChunk, 0);
            until = now + 90;
        }
        if (now >= until) return kChunks;
        for (size_t n = 0; n < again.size(); ++n) {
            if (again[n] < 0 || again[n] > now) continue;
            again[n] = now + 0.4;
            return n;
        }
        return kChunks;
    }
};

struct Exchange {
    uint32_t mine = 0, other = 0;
    bool agreed = false;
    double next = 0, report = 0, heard = 0;
    int turn = 0;
    Incoming in[4];
    Outgoing out[4];
};

}  // namespace

struct Packets::Pictures {
    bool enabled = false;
    double withdrawing = 0, unpack_at = 0;
    Picture own, friends[4];
    Exchange lines[4];

    void announce() {
        for (auto& line : lines) line.report = 0;
    }

    // Only the host has a separate line to each place. A guest hears about everyone through line zero.
    void clear(int index) {
        for (int i = 0; i < 4; ++i) {
            if ((index == 0 || index == i) && friends[i].pixels) {
                friends[i].replace({}, false);
                announce();
            }
        }
        const double next_send = lines[index].next;
        lines[index] = {};
        lines[index].next = next_send;
    }

    void report(int index, int place, Bytes packet, double now) {
        if (packet.size != kHead && packet.size != kHead + 4 * kRow) return;
        auto& line = lines[index];
        const uint32_t other = packet.u32(7), echo = packet.u32(11);
        if (!other || other < line.other || (index && echo != line.mine)) return;
        if (other != line.other) {
            const auto mine = line.mine;
            clear(index);
            line.mine = mine;
            line.other = other;
        }
        if (!(other & 1) || !line.mine || echo != line.mine) return;
        if (!line.agreed) line.report = 0;
        line.agreed = true;
        line.heard = now;
        if (packet.size == kHead) return;
        for (int i = 0; i < 4; ++i) {
            const size_t at = kHead + static_cast<size_t>(i) * kRow;
            line.out[i].receipt(packet, at + 4);
            if (i == place || (index && index != i)) continue;
            const auto version = packet.u32(at);
            auto& in = line.in[i];
            if (version <= in.version) continue;
            in = {};
            in.version = version;
            if (friends[i].pixels) {
                friends[i].replace({}, false);
                announce();
            }
        }
    }

    // Repack what the host actually displays. No guest's compressed stream goes to another guest.
    void finish(int index, double now) {
        auto& line = lines[index];
        if (!line.agreed) return;
        for (int i = 0; i < 4; ++i) {
            auto& in = line.in[i];
            if (in.packed.empty() || (in.left && now < in.until) || now < unpack_at) continue;
            in.done = true;
            Block packed = std::exchange(in.packed, {}), pixels;
            if (in.left) continue;
            unpack_at = now + 0.05;
            if (!unzip({packed.data(), packed.size()}, pixels, in.size)) return;
            clean(pixels);
            friends[i].replace(std::move(pixels), index != 0);
            announce();
            return;
        }
    }

    Block next(int index, int place, uint32_t round, double now) {
        auto& line = lines[index];
        if (now < line.next || (!enabled && now >= withdrawing)) return {};
        if ((!index || !enabled) && !(line.other & 1)) return {};
        if (!line.mine) line.mine = offer(enabled);
        auto header = [&](uint8_t seat) {
            Block packet{kOutfitPacket, kWireVersion};
            put(packet, round);
            packet.push_back(seat);
            put(packet, line.mine);
            put(packet, line.other);
            line.next = now + 1.0 / 30;
            return packet;
        };
        if (now >= line.report) {
            auto packet = header(kReport);
            line.report = now + 0.5;
            if (line.agreed) for (int i = 0; i < 4; ++i) {
                const auto& in = line.in[i];
                put(packet, i == place ? own.version : index && i != index ? friends[i].version : 0);
                put(packet, in.version);
                packet.insert(packet.end(), in.have.begin(), in.have.end());
            }
            return packet;
        }
        if (!line.agreed) return {};
        for (int turn = 0; turn < 4; ++turn) {
            const int i = line.turn;
            line.turn = (line.turn + 1) % 4;
            if (i == index || (!index && i != place)) continue;
            const auto& picture = i == place ? own : friends[i];
            const size_t n = line.out[i].piece(picture, now);
            if (n == kChunks) continue;
            auto packet = header(static_cast<uint8_t>(i));
            const auto& bytes = picture.packed;
            put(packet, picture.version);
            put(packet, static_cast<uint32_t>(bytes.size()));
            packet.push_back(picture.pixels->size() == kBoth ? 1 : 0);
            packet.push_back(static_cast<uint8_t>(n));
            const auto at = n * kChunk;
            packet.insert(packet.end(), bytes.data() + at, bytes.data() + std::min(at + kChunk, bytes.size()));
            return packet;
        }
        return {};
    }
};

bool Packets::share_outfit(bool yes, Block picture) {
    const bool valid = picture.empty() || picture.size() == kSheet || picture.size() == kBoth;
    if (!valid) yes = false;
    if (!pictures_ && !yes) return valid;
    if (!pictures_) pictures_ = std::make_shared<Pictures>();
    auto& p = *pictures_;
    if (p.enabled != yes) {
        p.enabled = yes;
        p.withdrawing = yes ? 0 : now_ + 4;
        for (int i = 0; i < 4; ++i) {
            // A guest's withdrawal must still answer the host's current offer.
            const auto other = p.lines[i].other;
            p.clear(i);
            p.lines[i].other = other;
        }
    }
    if (!yes) picture.clear();
    auto& own = p.own;
    if (!picture.empty()) clean(picture);
    if (own.pixels ? *own.pixels != picture : !picture.empty()) {
        own.replace(std::move(picture), true);
        p.announce();
    }
    return valid;
}

Packets::Outfit Packets::outfit(int seat) const {
    if (!pictures_ || !pictures_->enabled || gone_ || seat < 0 || seat >= 4 || seat >= most_) return {};
    return seat == place_ ? pictures_->own.pixels : pictures_->friends[seat].pixels;
}

void Packets::forget_outfits(int index) {
    if (pictures_) pictures_->clear(index);
}

void Packets::read_outfit(int index, Bytes packet) {
    auto& p = *pictures_;
    if (!p.enabled || packet.size < kHead + 4 || packet.size > 1100 || packet.u8(1) != kWireVersion || packet.u32(2) != lines_[index].round) return;
    const auto sum = packet.u32(packet.size - 4);
    packet.size -= 4;
    if (crc32(packet) != sum) return;
    const int seat = packet.u8(6);
    if (seat == kReport) return p.report(index, place_, packet, now_);
    auto& line = p.lines[index];
    if (!line.agreed || packet.u32(7) != line.other || packet.u32(11) != line.mine) return;
    if (seat >= 4 || seat >= most_ || seat == place_ || (host_ && index != seat)) return;
    line.in[seat].piece(packet, now_);
    line.report = std::min(line.report, now_ + 0.1);
}

void Packets::send_outfits() {
    auto& p = *pictures_;
    for (int i = 0; i < 4; ++i) {
        auto& line = lines_[i];
        if (!line.wire) continue;
        if (p.lines[i].agreed && now_ - p.lines[i].heard > 4) p.clear(i);
        if (!line.playing || line.game || line.needs || line.sleeping || now_ - line.heard >= 0.5 || catching_up()) continue;
        p.finish(i, now_);
        auto packet = p.next(i, place_, line.round, now_);
        if (!packet.empty()) send(line, packet);
    }
}

}  // namespace beyond
