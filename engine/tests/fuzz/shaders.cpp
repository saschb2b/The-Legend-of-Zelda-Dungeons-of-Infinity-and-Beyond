// shaders.bin, with the translated shaders of the last start: draw/kept_programs.cpp.
#include "draw/kept_programs.h"

#include "tests/fuzz/input.h"

namespace beyond {

namespace {

constexpr uint64_t kPrograms = 7;

// Every byte of what is in there.
void look_at_programs(const KeptPrograms& kept) {
    for (uint64_t key = 0; key < kPrograms; key++) {
        const KeptPrograms::Program program = kept.find(key);
        const std::vector<uint8_t> code(program.code.data, program.code.data + program.code.size);
        must(code.size() == program.code.size, "a program has all of its bytes");
    }
}

}  // namespace

void fuzz_shaders(Bytes file) {
    KeptPrograms kept, next;
    kept.open({file.data, file.data + file.size}, "driver 1.0");
    look_at_programs(kept);
    // A file that is right, and the same with one byte changed.
    Pieces in(file);
    const uint32_t at = in.number(), change = in.byte();
    for (uint64_t key = 0; in.left() > 0 && key < 20; key++) {
        const uint32_t format = in.number();
        const size_t size = in.byte();
        kept.add(key % kPrograms, format, in.bytes(size));
    }
    std::vector<uint8_t> wrong = kept.take();
    if (!wrong.empty()) wrong[at % wrong.size()] ^= static_cast<uint8_t>(change);
    next.open(std::move(wrong), "driver 1.0");
    look_at_programs(next);
}

}  // namespace beyond
