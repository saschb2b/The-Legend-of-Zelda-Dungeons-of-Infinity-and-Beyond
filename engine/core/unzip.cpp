// Unpacking zlib streams. All pictures of the game go through this at the start, so it is made for speed.
#include <algorithm>
#include <array>
#include <memory>

#include "core/deflate.h"
#include "core/zip.h"

namespace beyond {
namespace {

using namespace deflate;

// The bits of a stream, the lowest of each byte first. Past its end come zeros.
struct BitReader {
    Bytes in;
    size_t at = 0;      // the next byte to take
    uint64_t bits = 0;  // taken, but not used yet
    int filled = 0;     // how many of them

    // Afterwards at least 56 bits are there.
    void refill() {
        if (in.has(at, 8)) {
            uint64_t next;
            memcpy(&next, in.data + at, sizeof next);
            bits |= next << filled;
            at += static_cast<size_t>((63 - filled) >> 3);
            filled |= 56;
        } else {
            for (; filled <= 56; filled += 8) bits |= uint64_t{in.u8(at++)} << filled;
        }
    }
    // The next bits, which must be there already. At most 16.
    uint32_t take(int count) {
        const uint32_t value = static_cast<uint32_t>(bits) & ((1u << count) - 1);
        drop(count);
        return value;
    }
    void drop(int count) {
        bits >>= count;
        filled -= count;
    }
    // Goes to the beginning of the next byte and gives back those that were taken too early.
    void align() {
        at -= static_cast<size_t>(filled >> 3);
        bits = 0;
        filled = 0;
    }
    bool past_end() const { return at > in.size + static_cast<size_t>(filled >> 3); }
};

// What the next bits of the stream mean. Bits 0-3: length of the code. Bits 4-7: number of extra bits after it.
// Bits 8-11: one of the kinds. From bit 16 on: the byte, the smallest length or distance, or the place of a second table.
using Entry = uint32_t;
constexpr Entry kByte = 1 << 8, kEnd = 1 << 9, kSecond = 1 << 10, kWrong = 1 << 11;

constexpr int code_bits(Entry entry) { return static_cast<int>(entry & 15); }
constexpr int extra_bits(Entry entry) { return static_cast<int>(entry >> 4 & 15); }
constexpr uint32_t value_of(Entry entry) { return entry >> 16; }
constexpr Entry entry_of(Range range) { return Entry{range.first} << 16 | Entry{range.extra} << 4; }

constexpr Entry meaning_of_length(int symbol) {
    if (symbol < kEndSymbol) return kByte | static_cast<Entry>(symbol) << 16;
    if (symbol == kEndSymbol) return kEnd;
    return symbol < kLengthSymbols ? entry_of(kLengths[symbol - kEndSymbol - 1]) : kWrong;
}
constexpr Entry meaning_of_distance(int symbol) { return symbol < kDistanceSymbols ? entry_of(kDistances[symbol]) : kWrong; }
constexpr Entry meaning_of_itself(int symbol) { return static_cast<Entry>(symbol) << 16; }

// Finds the symbol for the next bits. The first kMain bits are a place in the table. The few codes that are longer, up to
// kLongest bits, lead to a second table for the rest of their bits, which lies behind the first.
template <int kSymbols, int kMain, int kLongest>
class CodeTable {
public:
    // `meaning` gives a symbol's entry without the length of its code.
    bool build(const uint8_t* lengths, int count, Entry (*meaning)(int symbol)) {
        uint16_t codes[kSymbols];
        if (!number_codes(lengths, count, codes)) return false;
        const int longest = *std::max_element(lengths, lengths + count);
        const int second_bits = longest > kMain ? longest - kMain : 0;
        std::fill_n(entries_.begin(), size_t{1} << kMain, kWrong);
        size_t used = size_t{1} << kMain;
        for (int symbol = 0; symbol < count; ++symbol) {
            const int bits = lengths[symbol];
            if (bits == 0) continue;
            const Entry entry = meaning(symbol) | static_cast<Entry>(bits);
            const size_t code = codes[symbol];
            if (bits <= kMain) {
                // Whatever follows the code, it is this symbol.
                for (size_t i = code; i < size_t{1} << kMain; i += size_t{1} << bits) entries_[i] = entry;
                continue;
            }
            Entry& first = entries_[code & kMask];
            if (!(first & kSecond)) {
                first = kSecond | static_cast<Entry>(used) << 16 | static_cast<Entry>(second_bits) << 4;
                std::fill_n(entries_.begin() + static_cast<std::ptrdiff_t>(used), size_t{1} << second_bits, kWrong);
                used += size_t{1} << second_bits;
            }
            for (size_t i = code >> kMain; i < size_t{1} << second_bits; i += size_t{1} << (bits - kMain)) {
                entries_[value_of(first) + i] = entry;
            }
        }
        return true;
    }

    Entry find(uint64_t bits) const {
        const Entry entry = entries_[static_cast<size_t>(bits) & kMask];
        if (!(entry & kSecond)) return entry;
        return entries_[value_of(entry) + (static_cast<uint32_t>(bits) >> kMain & ((1u << extra_bits(entry)) - 1))];
    }

private:
    static constexpr size_t kMask = (size_t{1} << kMain) - 1;
    // Codes are given out without gaps, so every second table but the last one is full and has two symbols or more.
    static constexpr size_t kSeconds = kLongest > kMain ? kSymbols / 2 + 1 : 0;
    std::array<Entry, (size_t{1} << kMain) + (kSeconds << (kLongest - kMain))> entries_;
};

class Unpacker {
public:
    Unpacker(Bytes in, std::vector<uint8_t>& out, size_t size) : out_(out), wanted_(size) { in_.in = in; }

    bool run() {
        in_.refill();
        const uint32_t method = in_.take(8), flags = in_.take(8);
        if ((method & 15) != 8 || method >> 4 > 7 || (method << 8 | flags) % 31 != 0 || flags & 0x20) return false;

        // The best that a stream can do is to repeat 258 bytes with 2 bits. Without this look, a damaged picture could ask
        // for any amount of memory.
        if (wanted_ != kUnknownSize && wanted_ / 1032 > in_.in.size) return false;
        out_.clear();
        out_.resize((wanted_ != kUnknownSize ? wanted_ : 4 * in_.in.size) + kSlack);
        for (bool last = false; !last;) {
            in_.refill();
            last = in_.take(1) != 0;
            const uint32_t kind = in_.take(2);
            const bool good = kind == 0 ? copy_block() : (kind == 1 ? fixed_code() : kind == 2 && sent_code()) && read_block();
            if (!good || size_ > wanted_) return false;
        }
        if (wanted_ != kUnknownSize && wanted_ != size_) return false;
        out_.resize(size_);

        in_.align();
        uint32_t sum = 0;
        for (size_t i = 0; i < 4; ++i) sum = sum << 8 | in_.in.u8(in_.at + i);
        return in_.in.has(in_.at, 4) && sum == adler32({out_.data(), out_.size()});
    }

private:
    // What one round of read_block may write: two bytes, the longest match, and up to 32 bytes too many in copy_match.
    static constexpr size_t kSlack = 2 + kLongestMatch + 32;

    // Makes sure that `count` more bytes and the slack fit. False if that is more than the caller wants.
    bool make_room(size_t count) {
        if (size_ > wanted_ || count > wanted_ - size_) return false;
        const size_t needed = size_ + count + kSlack;
        if (needed > out_.size()) out_.resize(std::max(needed, 2 * out_.size()));
        return true;
    }

    // A block that is not packed (3.2.4).
    bool copy_block() {
        in_.align();
        const size_t count = in_.in.u16(in_.at);
        if (in_.in.u16(in_.at + 2) != (count ^ 0xFFFF) || !in_.in.has(in_.at + 4, count) || !make_room(count)) return false;
        if (count) memcpy(out_.data() + size_, in_.in.data + in_.at + 4, count);
        in_.at += 4 + count;
        size_ += count;
        return true;
    }

    bool fixed_code() {
        uint8_t lengths[288];
        for (int i = 0; i < 288; ++i) lengths[i] = fixed_length(i);
        uint8_t distances[32];
        std::fill_n(distances, 32, uint8_t{5});
        return lengths_.build(lengths, 288, meaning_of_length) && distances_.build(distances, 32, meaning_of_distance);
    }

    // The code that stands at the beginning of the block (3.2.7).
    bool sent_code() {
        const int length_count = static_cast<int>(in_.take(5)) + 257, distance_count = static_cast<int>(in_.take(5)) + 1;
        const int order_count = static_cast<int>(in_.take(4)) + 4;
        if (length_count > kLengthSymbols || distance_count > kDistanceSymbols) return false;
        uint8_t order[kOrderCount] = {};
        for (int i = 0; i < order_count; ++i) {
            in_.refill();
            order[kOrder[i]] = static_cast<uint8_t>(in_.take(3));
        }
        CodeTable<kOrderCount, 7, 7> table;
        if (!table.build(order, kOrderCount, meaning_of_itself)) return false;

        uint8_t lengths[kLengthSymbols + kDistanceSymbols];
        for (int i = 0; i < length_count + distance_count;) {
            in_.refill();
            const Entry entry = table.find(in_.bits);
            if (entry & kWrong) return false;
            in_.drop(code_bits(entry));
            const uint32_t symbol = value_of(entry);
            uint8_t length = 0;
            int times = 1;
            if (symbol < 16) length = static_cast<uint8_t>(symbol);
            else if (symbol == 17) times = 3 + static_cast<int>(in_.take(3));
            else if (symbol == 18) times = 11 + static_cast<int>(in_.take(7));
            else {
                if (i == 0) return false;
                length = lengths[i - 1];
                times = 3 + static_cast<int>(in_.take(2));
            }
            if (i + times > length_count + distance_count) return false;
            for (; times > 0; --times) lengths[i++] = length;
        }
        return lengths_.build(lengths, length_count, meaning_of_length) &&
               distances_.build(lengths + length_count, distance_count, meaning_of_distance);
    }

    // All symbols of a block. Almost all of the time goes here.
    bool read_block() {
        BitReader in = in_;  // a copy of its own stays in registers although the loop writes bytes to memory
        uint8_t* to = out_.data() + size_;
        const uint8_t* full = out_.data() + out_.size() - kSlack;
        while (true) {
            if (to > full) {
                size_ = static_cast<size_t>(to - out_.data());
                if (!make_room(0)) return false;
                to = out_.data() + size_;
                full = out_.data() + out_.size() - kSlack;
            }
            in.refill();
            if (in.at > in.in.size && in.past_end()) return false;
            Entry entry = lengths_.find(in.bits);
            if (entry & kByte) {  // often there are two in a row
                in.drop(code_bits(entry));
                *to++ = static_cast<uint8_t>(value_of(entry));
                entry = lengths_.find(in.bits);
                if (entry & kByte) {
                    in.drop(code_bits(entry));
                    *to++ = static_cast<uint8_t>(value_of(entry));
                    continue;
                }
                in.refill();  // a length and a distance have up to 48 bits
            }
            if (entry & (kEnd | kWrong)) {
                in.drop(code_bits(entry));
                in_ = in;
                size_ = static_cast<size_t>(to - out_.data());
                return (entry & kEnd) != 0 && !in.past_end();
            }
            in.drop(code_bits(entry));
            const size_t length = value_of(entry) + in.take(extra_bits(entry));
            entry = distances_.find(in.bits);
            if (entry & kWrong) return false;
            in.drop(code_bits(entry));
            const size_t distance = value_of(entry) + in.take(extra_bits(entry));
            if (distance > static_cast<size_t>(to - out_.data())) return false;
            copy_match(to, distance, length);
            to += length;
        }
    }

    // Repeats `length` bytes from `distance` before, in steps of 8 or 16 bytes.
    static void copy_match(uint8_t* to, size_t distance, size_t length) {
        uint8_t* const end = to + length;
        if (distance >= 16) {
            // Most pieces are short. The loop is rarely needed, and the processor learns that.
            memcpy(to, to - distance, 16);
            memcpy(to + 16, to + 16 - distance, 16);
            for (to += 32; to < end; to += 16) memcpy(to, to - distance, 16);
        } else if (distance == 1 || distance == 2 || distance == 4) {
            // The same byte or pixel again and again: 8 bytes full of it.
            uint64_t bytes;
            memcpy(&bytes, to - distance, 8);
            if (distance == 1) bytes = (bytes & 0xFF) * 0x0101010101010101;
            else if (distance == 2) bytes = (bytes & 0xFFFF) * 0x0001000100010001;
            else bytes = (bytes & 0xFFFFFFFF) * 0x0000000100000001;
            for (; to < end; to += 16) {
                memcpy(to, &bytes, 8);
                memcpy(to + 8, &bytes, 8);
            }
        } else {
            // The bytes repeat after `distance`, so also after a multiple of it that a step of 8 bytes does not overlap.
            size_t step = distance;
            for (; step < 8; step += distance) {
                for (size_t i = 0; i < distance; ++i) to[i] = *(to + i - distance);
                to += distance;
            }
            for (; to < end; to += 8) memcpy(to, to - step, 8);
        }
    }

    BitReader in_;
    std::vector<uint8_t>& out_;  // `size_` bytes are done, the rest is room
    size_t size_ = 0;
    size_t wanted_;
    CodeTable<288, 10, kLongestCode> lengths_;
    CodeTable<32, 8, kLongestCode> distances_;
};

}  // namespace

bool unzip(Bytes in, std::vector<uint8_t>& out, size_t size) {
    const auto unpacker = std::make_unique<Unpacker>(in, out, size);  // too large for the stack of a browser
    if (unpacker->run()) return true;
    out.clear();
    return false;
}

}  // namespace beyond
