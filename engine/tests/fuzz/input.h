// What these programs share: numbers and texts out of the bytes that they are given.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "core/bytes.h"
#include "tests/files.h"
#include "tests/fuzz/programs.h"

namespace beyond {

inline std::string_view text_of(Bytes bytes) { return {reinterpret_cast<const char*>(bytes.data), bytes.size}; }

class Pieces {
public:
    explicit Pieces(Bytes all) : rest_(all) {}

    size_t left() const { return rest_.size; }
    // 0 if there is nothing left.
    uint8_t byte() { return bytes(1).u8(0); }
    uint32_t number() {
        uint32_t number = 0;
        for (int i = 0; i < 4; i++) number |= uint32_t{byte()} << (8 * i);
        return number;
    }
    // So many bytes, or as many as there are.
    Bytes bytes(size_t count) {
        const Bytes part = rest_.part(0, count);
        rest_ = rest_.part(part.size, rest_.size);
        return part;
    }
    std::string_view text(size_t count) { return text_of(bytes(count)); }
    Bytes rest() { return bytes(rest_.size); }

private:
    Bytes rest_;
};

// Ends the program if a rule does not hold.
inline void must(bool good, const char* rule) {
    if (good) return;
    fprintf(stderr, "WRONG: %s\n", rule);
    abort();
}

}  // namespace beyond
