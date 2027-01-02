// Little-endian, length checked. Only the test relay carries a membership notice.
// With Epic it must come from the service, never from another player's packet.
#pragma once

#include "core/bytes.h"
#include "net/open_dungeon.h"

namespace beyond::dungeon {

struct Write {
    Packet data;
    void put(uint32_t value) {
        for (int shift = 0; shift < 32; shift += 8) data.push_back(static_cast<uint8_t>(value >> shift));
    }
    void wide(uint64_t value) {
        put(static_cast<uint32_t>(value));
        put(static_cast<uint32_t>(value >> 32));
    }
    void pose(const Pose& p) {
        put(p.room);
        put(p.x | (p.y << 16));
        put(p.facing | (p.frame << 8));
    }
    template<class Range>
    void list(const Range& range) {
        put(static_cast<uint32_t>(range.size()));
        for (const auto& entry : range) wide(entry);
    }
};

struct Read {
    explicit Read(const Packet& bytes) : input{bytes.data(), bytes.size()} {}
    Bytes input;
    size_t at = 0;
    bool good = true;
    bool done() const { return good && at == input.size; }
    uint32_t get() {
        if (!input.has(at, 4)) good = false;
        const auto value = input.u32(at);
        at += 4;
        return value;
    }
    uint64_t wide() {
        const auto low = get();
        return low | (static_cast<uint64_t>(get()) << 32);
    }
    Pose pose() {
        const uint32_t room = get(), xy = get(), look = get();
        Pose p{room, xy & 65535, xy >> 16, look & 255, look >> 8};
        if (!p.valid()) good = false;
        return p;
    }
    uint32_t count(size_t limit = kCopy) {
        const auto n = get();
        if (!good || n > limit || !input.has(at, n * 4)) good = false;
        return good ? n : 0;
    }
    template<class Number>
    void list(std::set<Number>& values, size_t limit = kCopy) {
        for (auto n = count(limit); n && good; --n) {
            const auto value = wide();
            const auto entry = static_cast<Number>(value);
            if (value != entry || !values.insert(entry).second) good = false;
        }
    }
};

// What is new in the later one of two checkpoints. Both are rows of numbers, most of them stay the same and a few come in between.
// Empty if a whole one is shorter. The second function puts it into the earlier one, and is empty if it does not fit.
Packet changes(const Packet& before, const Packet& after);
Packet renewed(const Packet& before, const Packet& changes);

// A recipient's last confirmed room. While a newer checkpoint is in flight,
// refresh only the tick and the positions of people already visible here.
class RoomView {
public:
    void capture(const Run& run, const Membership& roster, Id who);
    size_t max_bytes() const { return 4 + fields_.data.size() + 16 * figures_.size(); }
    Packet packet(const Run& run, Id who) const;

private:
    struct Figure {
        Id who;
        Pose pose;
    };
    Write fields_;
    std::vector<Figure> figures_;
    uint32_t room_ = 0, arena_ = 0;
};

struct View {
    uint32_t tick = 0, last = 0, accepted = 0, room = 0, pack = 0, keys = 0, arena = 0;
    bool cleared = false;
    std::map<Id, Pose> others;
    std::map<uint32_t, uint32_t> wounds;
    std::set<uint32_t> routes, flames;
    bool read(const Packet& packet);
};

}  // namespace beyond::dungeon
