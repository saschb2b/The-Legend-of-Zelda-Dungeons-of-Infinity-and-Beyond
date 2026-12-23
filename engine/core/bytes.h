// Reading numbers from a piece of memory, for example a part of a file.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace beyond {

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "Bytes copies little-endian numbers as they are");

// A view of bytes that somebody else owns and must keep. Numbers are little-endian and may begin at any place.
// Whatever does not fully lie within the bytes reads as 0, so a wrong place never touches other memory.
struct Bytes {
    const uint8_t* data = nullptr;
    size_t size = 0;

    // Whether `count` bytes from `at` on are all there.
    bool has(size_t at, size_t count) const { return at <= size && count <= size - at; }

    uint8_t u8(size_t at) const { return read<uint8_t>(at); }
    uint16_t u16(size_t at) const { return read<uint16_t>(at); }
    int16_t i16(size_t at) const { return read<int16_t>(at); }
    uint32_t u32(size_t at) const { return read<uint32_t>(at); }
    int32_t i32(size_t at) const { return read<int32_t>(at); }
    int64_t i64(size_t at) const { return read<int64_t>(at); }
    float f32(size_t at) const { return read<float>(at); }
    double f64(size_t at) const { return read<double>(at); }

    // `count` bytes from `at` on, or as many of them as there are.
    Bytes part(size_t at, size_t count) const {
        if (at >= size) return {};
        return {data + at, count < size - at ? count : size - at};
    }

private:
    template <typename Number>
    Number read(size_t at) const {
        Number number = 0;
        if (has(at, sizeof number)) memcpy(&number, data + at, sizeof number);
        return number;
    }
};

}  // namespace beyond
