#include "core/unzip_stream.h"

#include "core/inflate.h"

namespace beyond {

using namespace deflate;

struct UnzipStream::Work {
    static constexpr size_t kInput = 32 * 1024, kPiece = 64 * 1024;
    enum State { kBlock, kStored, kPacked, kEnded, kDamaged };  // what comes next

    explicit Work(uint64_t packed_size) : to_come(packed_size) { in.in = {input, 0}; }

    // Fills up `input`. False if there was nothing to take or no room.
    bool take(Bytes& from) {
        if (from.size == 0 || to_come == 0) return false;
        if (in.in.size == kInput) {
            const size_t used = in.at - static_cast<size_t>(in.filled >> 3);  // align() may go back as far as that
            in.in.size -= used;
            memmove(input, input + used, in.in.size);
            in.at -= used;
        }
        const size_t most = std::min(from.size, kInput - in.in.size);
        const size_t count = to_come < most ? static_cast<size_t>(to_come) : most;
        memcpy(input + in.in.size, from.data, count);
        in.in.size += count;
        to_come -= count;
        from = from.part(count, from.size);
        return count > 0;
    }

    // Does the next part of the work: the beginning of a block, or as much of its contents as there is input and room for.
    // False if nothing can be done before one of them is there.
    bool step() {
        const State before = state;
        const size_t size_before = size;
        if (state == kBlock) begin_block();
        else if (state == kStored) copy_block();
        else if (state == kPacked) read_block();
        return state != before || size != size_before;
    }

    void begin_block() {
        if (to_come > 0 && in.in.size - in.at < BlockCodes::kLargestDescription) return;
        in.refill();
        last = in.take(1) != 0;
        const uint32_t kind = in.take(2);
        if (kind == 0) {  // not packed (3.2.4)
            in.align();
            stored = in.in.u16(in.at);
            state = in.in.has(in.at, 4) && in.in.u16(in.at + 2) == (stored ^ 0xFFFF) ? kStored : kDamaged;
            in.at += 4;
        } else {
            state = (kind == 1 ? codes.use_fixed() : kind == 2 && codes.read(in)) ? kPacked : kDamaged;
        }
    }

    void copy_block() {
        const size_t there = in.in.size - in.at, count = std::min({stored, there, kWindow + kPiece - std::min(size, kWindow + kPiece)});
        memcpy(output + size, input + in.at, count);
        in.at += count;
        size += count;
        stored -= count;
        if (stored == 0) end_block();
        else if (count == there && to_come == 0) state = kDamaged;
    }

    void read_block() {
        uint8_t* to = output + size;
        const BlockCodes::Stop why = codes.unpack(in, to_come > 0, output, to, output + kWindow + kPiece);
        size = static_cast<size_t>(to - output);
        if (why == BlockCodes::Stop::kEndOfBlock) end_block();
        if (why == BlockCodes::Stop::kDamaged || (why == BlockCodes::Stop::kNoInput && to_come == 0)) state = kDamaged;
    }

    void end_block() {
        state = kBlock;
        if (!last) return;
        in.align();
        state = in.at == in.in.size && to_come == 0 ? kEnded : kDamaged;
    }

    State state = kBlock;
    uint64_t to_come;   // packed bytes that take() has not seen yet
    bool last = false;  // whether it is in the last block
    size_t stored = 0;  // bytes that are missing of a block that is not packed
    BitReader in;       // reads the part of `input` that is filled
    BlockCodes codes;
    size_t size = 0;    // of what is in `output`: the last 32 KB of earlier pieces, which later data may repeat, then a new piece
    uint8_t input[kInput];
    uint8_t output[kWindow + kPiece + BlockCodes::kSlack];
};

UnzipStream::UnzipStream(uint64_t packed_size) : work_(std::make_unique<Work>(packed_size)) {}
UnzipStream::~UnzipStream() = default;

Bytes UnzipStream::next(Bytes& in) {
    Work& work = *work_;
    if (work.size > kWindow) {
        memmove(work.output, work.output + work.size - kWindow, kWindow);
        work.size = kWindow;
    }
    const size_t begin = work.size;
    while (!ended() && !damaged()) {
        const bool fed = work.take(in);
        if (!work.step() && !fed) break;
    }
    return {work.output + begin, work.size - begin};
}

bool UnzipStream::ended() const { return work_->state == Work::kEnded; }
bool UnzipStream::damaged() const { return work_->state == Work::kDamaged; }

}  // namespace beyond
