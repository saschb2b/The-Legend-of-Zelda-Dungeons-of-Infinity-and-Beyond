// The checksum SHA-256 (FIPS 180-4). Two files with the same one are the same file.
#pragma once

#include <cstdint>
#include <string>

#include "core/bytes.h"

namespace beyond {

class Sha256 {
public:
    // The data may come in pieces of any size.
    void add(Bytes in);
    // The checksum of everything so far, as 64 letters like `sha256sum` prints them. Nothing can be added afterwards.
    std::string finish();

private:
    void add_blocks(const uint8_t* at, size_t count);

    uint32_t state_[8] = {0x6A09E667, 0xBB67AE85, 0x3C6EF372, 0xA54FF53A, 0x510E527F, 0x9B05688C, 0x1F83D9AB, 0x5BE0CD19};
    uint8_t rest_[64] = {};  // the last bytes, until there are 64 of them
    uint64_t size_ = 0;      // of everything so far
};

}  // namespace beyond
