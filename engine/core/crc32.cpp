// The checksum CRC-32, as ZIP and PNG files use it (annex D of the PNG specification).
#include <array>

#include "core/zip.h"

namespace beyond {
namespace {

// Table 0 takes one byte to the next state. Table n does the same for a byte that has n more bytes behind it. So 16 bytes need
// 16 looks into tables, but only one step, and the processor can do the looks side by side.
constexpr size_t kStep = 16;
using Tables = std::array<std::array<uint32_t, 256>, kStep>;

constexpr Tables make_tables() {
    Tables tables{};
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t value = i;
        for (int bit = 0; bit < 8; ++bit) value = value >> 1 ^ (value & 1 ? 0xEDB88320u : 0);
        tables[0][i] = value;
    }
    for (size_t n = 1; n < kStep; ++n) {
        for (size_t i = 0; i < 256; ++i) tables[n][i] = tables[0][tables[n - 1][i] & 255] ^ tables[n - 1][i] >> 8;
    }
    return tables;
}
constexpr Tables kTables = make_tables();

}  // namespace

uint32_t crc32(Bytes in, uint32_t before) {
    uint32_t value = ~before;
    const uint8_t* at = in.data;
    size_t left = in.size;
    for (; left >= kStep; left -= kStep, at += kStep) {
        uint32_t parts[4];
        for (size_t i = 0; i < 4; ++i) copy_little<uint32_t>(&parts[i], at + 4 * i);
        parts[0] ^= value;
        value = 0;
        // The first part needs the step before, so it goes last: the others can be looked up while that is not ready yet.
        for (size_t i = 4; i-- > 0;) {
            const size_t last = 15 - 4 * i;
            value ^= kTables[last][parts[i] & 255] ^ kTables[last - 1][parts[i] >> 8 & 255] ^ kTables[last - 2][parts[i] >> 16 & 255] ^
                     kTables[last - 3][parts[i] >> 24];
        }
    }
    for (; left > 0; --left) value = kTables[0][(value ^ *at++) & 255] ^ value >> 8;
    return ~value;
}

}  // namespace beyond
