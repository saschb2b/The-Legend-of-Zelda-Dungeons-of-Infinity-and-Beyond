// Packing zlib streams.
#include "core/zip.h"

#include <algorithm>

#include "core/deflate.h"

namespace beyond {
namespace {

using namespace deflate;

class BitWriter {
public:
    explicit BitWriter(std::vector<uint8_t>& out) : out_(out) {}

    // At most 32 bits, the lowest goes first. They reach the vector in groups of 4 bytes.
    void put(uint32_t value, int count) {
        bits_ |= uint64_t{value} << filled_;
        filled_ += count;
        if (filled_ < 32) return;
        const size_t at = out_.size();
        out_.resize(at + 4);
        write_little(out_.data() + at, static_cast<uint32_t>(bits_));
        bits_ >>= 32;
        filled_ -= 32;
    }
    // Fills the last byte with zeros. Afterwards all of them are in the vector.
    void align() {
        for (; filled_ > 0; filled_ -= 8, bits_ >>= 8) out_.push_back(static_cast<uint8_t>(bits_));
        filled_ = 0;
    }

private:
    std::vector<uint8_t>& out_;
    uint64_t bits_ = 0;
    int filled_ = 0;
};

// The lengths of the best code for symbols that occur `counts` times, none longer than `longest` bits.
void best_lengths(const uint32_t* counts, int count, int longest, uint8_t* lengths) {
    std::fill_n(lengths, count, uint8_t{0});
    struct Node {
        uint32_t count;
        int parent;
    };
    std::vector<int> symbols;
    for (int i = 0; i < count; ++i) {
        if (counts[i]) symbols.push_back(i);
    }
    if (symbols.empty()) return;
    std::stable_sort(symbols.begin(), symbols.end(), [&](int a, int b) { return counts[a] < counts[b]; });

    const size_t leaves = symbols.size();
    std::vector<Node> nodes;
    for (int symbol : symbols) nodes.push_back({counts[symbol], 0});
    while (true) {
        // Huffman's method: join the two rarest nodes until one is left. The joined ones come out in rising order, so the
        // rarest node is always the first unused leaf or the first unused joined one.
        nodes.resize(leaves);
        size_t leaf = 0, joined = leaves;
        auto rarest = [&] {
            const bool is_leaf = leaf < leaves && (joined >= nodes.size() || nodes[leaf].count <= nodes[joined].count);
            return is_leaf ? leaf++ : joined++;
        };
        for (size_t left = leaves; left > 1; --left) {
            const size_t a = rarest(), b = rarest();
            nodes[a].parent = nodes[b].parent = static_cast<int>(nodes.size());
            nodes.push_back({nodes[a].count + nodes[b].count, 0});
        }
        // From the last node, the root, down: every node is one bit deeper than its parent.
        std::vector<int> depths(nodes.size(), 0);
        for (size_t i = nodes.size() - 1; i-- > 0;) depths[i] = depths[static_cast<size_t>(nodes[i].parent)] + 1;
        if (*std::max_element(depths.begin(), depths.end()) <= longest) {
            for (size_t i = 0; i < leaves; ++i) lengths[symbols[i]] = static_cast<uint8_t>(std::max(depths[i], 1));
            return;
        }
        // Too long: with counts closer to each other the codes get closer too.
        for (size_t i = 0; i < leaves; ++i) nodes[i].count = nodes[i].count / 2 + 1;
    }
}

struct Code {
    uint8_t lengths[288] = {};
    uint16_t bits[288] = {};
    void put(BitWriter& out, int symbol) const { out.put(bits[symbol], lengths[symbol]); }
};

// The place in kDistances of the range that a distance lies in: there are two for each power of 2.
constexpr int distance_symbol(size_t distance) {
    if (distance < 5) return static_cast<int>(distance) - 1;
    const uint32_t before = static_cast<uint32_t>(distance) - 1;
    const int power = 31 - __builtin_clz(before);
    return 2 * power + static_cast<int>(before >> (power - 1) & 1);
}
// The same for lengths, with four for each power of 2, and the longest one by itself.
constexpr int length_symbol(size_t length) {
    int range = static_cast<int>(length) - 3;
    if (length >= 11) {
        const uint32_t above = static_cast<uint32_t>(range);
        const int power = 31 - __builtin_clz(above);
        range = length == kLongestMatch ? 28 : 4 * (power - 1) + static_cast<int>(above >> (power - 2) & 3);
    }
    return kEndSymbol + 1 + range;
}

constexpr bool agree_with_tables() {
    for (int i = 0; i < kDistanceSymbols; ++i) {
        if (distance_symbol(kDistances[i].first) != i || (i > 0 && distance_symbol(kDistances[i].first - 1u) != i - 1)) return false;
    }
    for (int i = kEndSymbol + 1; i < kLengthSymbols; ++i) {
        const size_t first = kLengths[i - kEndSymbol - 1].first;
        if (length_symbol(first) != i || (first > 3 && length_symbol(first - 1) != i - 1)) return false;
    }
    return true;
}
static_assert(agree_with_tables());

class Packer {
public:
    Packer(Bytes in, Packing packing)
        : in_(in), quick_(packing == Packing::kQuick), writer_(out_), newest_(kHashes, kNowhere), older_(kWindow, kNowhere) {}

    std::vector<uint8_t> run() {
        out_.reserve(in_.size / 4 + 64);
        out_ = {0x78, static_cast<uint8_t>(quick_ ? 0x01 : 0xDA)};  // deflate with a window of 32 KB, packed as quickly or as well as possible
        size_t at = 0;
        while (at < in_.size) {
            Match match = find(at, 0);
            remember(at);
            // If a longer match begins one byte later, that byte is better sent alone.
            while (!quick_ && match.length > 0 && match.length < kGoodMatch) {
                const Match next = find(at + 1, match.length);
                if (next.length == 0) break;
                add(in_.data[at++]);
                remember(at);
                match = next;
            }
            if (match.length == 0) {
                add(in_.data[at++]);
            } else {
                add(match);
                if (quick_ && match.length > kShortMatch) at += match.length;
                else for (size_t end = at++ + match.length; at < end; ++at) remember(at);
            }
            if (tokens_.size() >= kBlock) end_block(at, at == in_.size);
        }
        if (block_ < in_.size || in_.size == 0) end_block(in_.size, true);
        writer_.align();
        const uint32_t sum = adler32(in_);
        for (int shift = 24; shift >= 0; shift -= 8) out_.push_back(static_cast<uint8_t>(sum >> shift));
        return std::move(out_);
    }

private:
    static constexpr int kHashBits = 15;
    static constexpr size_t kHashes = size_t{1} << kHashBits;
    static constexpr uint32_t kNowhere = 0xFFFFFFFF;
    static constexpr int kTries = 128, kQuickTries = 4;  // earlier places that are compared. More pack a little better, but slower
    static constexpr size_t kGoodMatch = 128;   // long enough to stop looking for a better one
    static constexpr size_t kShortMatch = 8;    // kQuick only remembers the places inside of a match up to this length
    static constexpr size_t kBlock = 8192;      // symbols. Every block has a code that fits its own part of the data

    struct Match {
        size_t length = 0, distance = 0;
    };
    // One byte (length 0), or a match.
    struct Token {
        uint16_t length, value;
    };

    size_t hash(size_t at) const {
        const uint32_t three = in_.data[at] | static_cast<uint32_t>(in_.data[at + 1]) << 8 | static_cast<uint32_t>(in_.data[at + 2]) << 16;
        return three * 0x9E3779B1u >> (32 - kHashBits);
    }

    // Places with the same hash form a chain from the newest to the oldest. `older_` is used around and around.
    void remember(size_t at) {
        if (!in_.has(at, 3)) return;
        uint32_t& newest = newest_[hash(at)];
        older_[at % kWindow] = newest;
        newest = static_cast<uint32_t>(at);
    }

    size_t same_bytes(const uint8_t* a, const uint8_t* b, size_t most) const {
        size_t count = 0;
        for (; count + 8 <= most; count += 8) {
            uint64_t x, y;
            memcpy(&x, a + count, 8);
            memcpy(&y, b + count, 8);
            if (x != y) return count + static_cast<size_t>((kLittleEndian ? __builtin_ctzll(x ^ y) : __builtin_clzll(x ^ y)) >> 3);
        }
        while (count < most && a[count] == b[count]) ++count;
        return count;
    }

    // The longest match at a place, if it is longer than `than`. Place `at` itself must not be remembered yet.
    Match find(size_t at, size_t than) const {
        Match best;
        if (!in_.has(at, 3)) return best;
        const size_t most = std::min(kLongestMatch, in_.size - at);
        if (than >= most) return best;
        size_t longest = std::max<size_t>(than, 2);
        const uint8_t* here = in_.data + at;
        size_t place = newest_[hash(at)];
        for (int tries = quick_ ? kQuickTries : kTries; tries > 0 && place < at && at - place <= kWindow; --tries) {
            const uint8_t* there = in_.data + place;
            if (there[longest] == here[longest]) {
                const size_t length = same_bytes(there, here, most);
                if (length > longest) {
                    longest = length;
                    best = {length, at - place};
                    if (length == most) break;
                }
            }
            const size_t before = older_[place % kWindow];
            if (before >= place) break;
            place = before;
        }
        // Three bytes from far away cost more than sent one by one.
        if (best.length == 3 && best.distance > 4096) return {};
        return best;
    }

    void add(uint8_t byte) {
        tokens_.push_back({0, byte});
        ++length_counts_[byte];
    }
    void add(Match match) {
        tokens_.push_back({static_cast<uint16_t>(match.length), static_cast<uint16_t>(match.distance)});
        ++length_counts_[length_symbol(match.length)];
        ++distance_counts_[distance_symbol(match.distance)];
    }

    // Bits that the block's symbols take with a code.
    size_t size_with(const Code& lengths, const Code& distances) const {
        size_t bits = 0;
        for (int i = 0; i < kLengthSymbols; ++i) {
            const int extra = i > kEndSymbol ? kLengths[i - kEndSymbol - 1].extra : 0;
            bits += length_counts_[i] * static_cast<size_t>(lengths.lengths[i] + extra);
        }
        for (int i = 0; i < kDistanceSymbols; ++i) {
            bits += distance_counts_[i] * static_cast<size_t>(distances.lengths[i] + kDistances[i].extra);
        }
        return bits;
    }

    // Writes the bytes from block_ to `end` in the form that is the shortest.
    void end_block(size_t end, bool last) {
        length_counts_[kEndSymbol] = 1;
        Code fixed_lengths, fixed_distances, lengths, distances;
        for (int i = 0; i < 288; ++i) fixed_lengths.lengths[i] = fixed_length(i);
        std::fill_n(fixed_distances.lengths, 32, uint8_t{5});
        best_lengths(length_counts_, kLengthSymbols, kLongestCode, lengths.lengths);
        best_lengths(distance_counts_, kDistanceSymbols, kLongestCode, distances.lengths);
        for (Code* code : {&fixed_lengths, &fixed_distances, &lengths, &distances}) number_codes(code->lengths, 288, code->bits);

        const Description description(lengths, distances);
        const size_t fixed = size_with(fixed_lengths, fixed_distances), own = description.size() + size_with(lengths, distances);
        const size_t raw = 8 * (end - block_) + 40 * ((end - block_) / kStored + 1);
        if (raw <= std::min(fixed, own)) {
            copy(end, last);
        } else {
            writer_.put(last, 1);
            writer_.put(own < fixed ? 2 : 1, 2);
            if (own < fixed) {
                description.put(writer_);
                put_symbols(lengths, distances);
            } else {
                put_symbols(fixed_lengths, fixed_distances);
            }
        }
        block_ = end;
        tokens_.clear();
        std::fill(std::begin(length_counts_), std::end(length_counts_), 0u);
        std::fill(std::begin(distance_counts_), std::end(distance_counts_), 0u);
    }

    void put_symbols(const Code& lengths, const Code& distances) {
        for (const Token token : tokens_) {
            if (token.length == 0) {
                lengths.put(writer_, token.value);
                continue;
            }
            const int length = length_symbol(token.length), distance = distance_symbol(token.value);
            const Range length_range = kLengths[length - kEndSymbol - 1], distance_range = kDistances[distance];
            lengths.put(writer_, length);
            writer_.put(uint32_t{token.length} - length_range.first, length_range.extra);
            distances.put(writer_, distance);
            writer_.put(uint32_t{token.value} - distance_range.first, distance_range.extra);
        }
        lengths.put(writer_, kEndSymbol);
    }

    // Blocks that are not packed hold at most kStored bytes each (3.2.4).
    static constexpr size_t kStored = 65535;
    void copy(size_t end, bool last) {
        for (size_t at = block_; at < end;) {
            const size_t count = std::min(end - at, kStored);
            writer_.put(last && at + count == end, 3);
            writer_.align();
            writer_.put(static_cast<uint32_t>(count | (~count & 0xFFFF) << 16), 32);
            out_.insert(out_.end(), in_.data + at, in_.data + at + count);
            at += count;
        }
    }

    // How a block says which code it uses: the lengths of all codes in a row, with repeats made short, in a small code of
    // their own (3.2.7).
    class Description {
    public:
        Description(const Code& lengths, const Code& distances) {
            while (length_count_ > 257 && lengths.lengths[length_count_ - 1] == 0) --length_count_;
            while (distance_count_ > 1 && distances.lengths[distance_count_ - 1] == 0) --distance_count_;
            std::vector<uint8_t> all(lengths.lengths, lengths.lengths + length_count_);
            all.insert(all.end(), distances.lengths, distances.lengths + distance_count_);
            for (size_t at = 0; at < all.size();) {
                size_t end = at + 1;
                while (end < all.size() && all[end] == all[at]) ++end;
                add_run(all[at], static_cast<uint32_t>(end - at));
                at = end;
            }
            uint32_t counts[kOrderCount] = {};
            for (const Part part : parts_) ++counts[part.symbol];
            best_lengths(counts, kOrderCount, 7, code_.lengths);
            number_codes(code_.lengths, kOrderCount, code_.bits);
            while (order_count_ > 4 && code_.lengths[kOrder[order_count_ - 1]] == 0) --order_count_;
        }

        size_t size() const {
            size_t bits = 5 + 5 + 4 + 3 * static_cast<size_t>(order_count_);
            for (const Part part : parts_) bits += static_cast<size_t>(code_.lengths[part.symbol] + part.bits);
            return bits;
        }

        void put(BitWriter& out) const {
            out.put(static_cast<uint32_t>(length_count_ - 257), 5);
            out.put(static_cast<uint32_t>(distance_count_ - 1), 5);
            out.put(static_cast<uint32_t>(order_count_ - 4), 4);
            for (int i = 0; i < order_count_; ++i) out.put(code_.lengths[kOrder[i]], 3);
            for (const Part part : parts_) {
                code_.put(out, part.symbol);
                out.put(part.extra, part.bits);
            }
        }

    private:
        struct Part {
            uint8_t symbol, bits;
            uint32_t extra;
        };

        void add_run(uint8_t length, uint32_t times) {
            if (length > 0) {
                parts_.push_back({length, 0, 0});
                --times;
            }
            while (times >= 3) {
                const uint32_t part = std::min<uint32_t>(times, length > 0 ? 6u : 138u);
                if (length > 0) parts_.push_back({16, 2, part - 3});
                else if (part <= 10) parts_.push_back({17, 3, part - 3});
                else parts_.push_back({18, 7, part - 11});
                times -= part;
            }
            for (; times > 0; --times) parts_.push_back({length, 0, 0});
        }

        int length_count_ = kLengthSymbols, distance_count_ = kDistanceSymbols, order_count_ = kOrderCount;
        std::vector<Part> parts_;
        Code code_;
    };

    Bytes in_;
    bool quick_;
    std::vector<uint8_t> out_;
    BitWriter writer_;
    std::vector<uint32_t> newest_, older_;
    size_t block_ = 0;  // where the block begins that is being collected
    std::vector<Token> tokens_;
    uint32_t length_counts_[288] = {}, distance_counts_[32] = {};  // how often each symbol occurs in it
};

}  // namespace

std::vector<uint8_t> zip(Bytes in, Packing packing) { return Packer(in, packing).run(); }

}  // namespace beyond
