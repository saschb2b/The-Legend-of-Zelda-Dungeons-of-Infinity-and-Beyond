// Packing and unpacking bytes as a zlib stream (RFC 1950 and 1951), the form that PNG files and the game's save file use.
#pragma once

#include <cstdint>
#include <vector>

#include "core/bytes.h"

namespace beyond {

// Unpacks a stream into `out`, whose old content is dropped, so `in` must lie elsewhere. What follows the stream in `in`
// does not matter.
// If the unpacked size is known, giving it saves time, and the stream must have exactly that size.
// False if the stream is damaged or cut off. `out` is empty then.
constexpr size_t kUnknownSize = SIZE_MAX;
bool unzip(Bytes in, std::vector<uint8_t>& out, size_t size = kUnknownSize);
// Of a stream that somebody else has made, who may say anything: false as well as soon as more than `most` bytes come out. A thousandth of
// them can be enough to make so many.
bool unzip_at_most(Bytes in, std::vector<uint8_t>& out, size_t most);

// Whether the result has to be small or soon there. kQuick takes about a third of the time and makes pictures 5 to 40 % larger.
enum class Packing { kSmall, kQuick };

// Packs less than 2 GB, usually about as small as zlib does. unzip and every other zlib reader give the bytes back.
std::vector<uint8_t> zip(Bytes in, Packing packing = Packing::kSmall);

// The checksum that ZIP and PNG files use, CRC-32. For data that comes in pieces, `before` is the checksum of all pieces so far.
uint32_t crc32(Bytes in, uint32_t before = 0);

}  // namespace beyond
