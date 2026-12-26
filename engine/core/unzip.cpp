// Unpacking zlib streams that are there as a whole.
#include <algorithm>
#include <memory>

#include "core/inflate.h"
#include "core/zip.h"

namespace beyond {
namespace {

using namespace deflate;

class Unpacker {
public:
    Unpacker(Bytes in, std::vector<uint8_t>& out, size_t size, size_t most) : out_(out), wanted_(size), most_(std::min(size, most)) { in_.in = in; }

    bool run() {
        in_.refill();
        const uint32_t method = in_.take(8), flags = in_.take(8);
        if ((method & 15) != 8 || method >> 4 > 7 || (method << 8 | flags) % 31 != 0 || flags & 0x20) return false;

        // The best that a stream can do is to repeat 258 bytes with 2 bits. Without this look, a damaged picture could ask
        // for any amount of memory.
        if (wanted_ != kUnknownSize && wanted_ / 1032 > in_.in.size) return false;
        out_.clear();
        out_.resize((wanted_ != kUnknownSize ? wanted_ : 4 * in_.in.size) + BlockCodes::kSlack);
        for (bool last = false; !last;) {
            in_.refill();
            last = in_.take(1) != 0;
            const uint32_t kind = in_.take(2);
            const bool good = kind == 0 ? copy_block() : (kind == 1 ? codes_.use_fixed() : kind == 2 && codes_.read(in_)) && read_block();
            if (!good || size_ > most_) return false;
        }
        if (wanted_ != kUnknownSize && wanted_ != size_) return false;
        out_.resize(size_);

        in_.align();
        uint32_t sum = 0;
        for (size_t i = 0; i < 4; ++i) sum = sum << 8 | in_.in.u8(in_.at + i);
        return in_.in.has(in_.at, 4) && sum == adler32({out_.data(), out_.size()});
    }

private:
    // Makes sure that `count` more bytes and the slack fit. False if that is more than the caller wants.
    bool make_room(size_t count) {
        if (size_ > most_ || count > most_ - size_) return false;
        const size_t needed = size_ + count + BlockCodes::kSlack;
        if (needed > out_.size()) out_.resize(needed + std::min(out_.size(), most_ - size_ - count));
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

    // All symbols of a block. Almost all of the time goes here.
    bool read_block() {
        while (true) {
            uint8_t* to = out_.data() + size_;
            const BlockCodes::Stop why = codes_.unpack(in_, false, out_.data(), to, out_.data() + out_.size() - BlockCodes::kSlack);
            size_ = static_cast<size_t>(to - out_.data());
            if (why == BlockCodes::Stop::kEndOfBlock) return true;
            if (why != BlockCodes::Stop::kFull || !make_room(0)) return false;
        }
    }

    BitReader in_;
    std::vector<uint8_t>& out_;  // `size_` bytes are done, the rest is room
    size_t size_ = 0;
    size_t wanted_, most_;
    BlockCodes codes_;
};

}  // namespace

static bool unzip(Bytes in, std::vector<uint8_t>& out, size_t size, size_t most) {
    const auto unpacker = std::make_unique<Unpacker>(in, out, size, most);  // too large for the stack of a browser
    if (unpacker->run()) return true;
    out.clear();
    return false;
}

bool unzip(Bytes in, std::vector<uint8_t>& out, size_t size) { return unzip(in, out, size, size); }
bool unzip_at_most(Bytes in, std::vector<uint8_t>& out, size_t most) { return unzip(in, out, kUnknownSize, most); }

}  // namespace beyond
