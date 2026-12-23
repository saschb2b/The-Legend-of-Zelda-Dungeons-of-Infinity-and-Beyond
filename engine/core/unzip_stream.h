// Unpacks data while it is still arriving, as it stands in ZIP files (RFC 1951, "deflate", without what a zlib stream has around it).
#pragma once

#include <cstdint>
#include <memory>

#include "core/bytes.h"

namespace beyond {

// Takes 170 KB of memory, however much goes through it.
class UnzipStream {
public:
    // So many bytes of packed data will come.
    explicit UnzipStream(uint64_t packed_size);
    ~UnzipStream();

    // Takes the next packed bytes from the beginning of `in` and shortens it by them. It never takes more than belong to the data.
    // Gives unpacked bytes, 64 KB or a little more at a time, which stay until the next call. If it gives none, it has taken all
    // that it can use, and either needs more or is at its end.
    Bytes next(Bytes& in);

    // Whether everything is unpacked and nothing is left over.
    bool ended() const;
    // Whether the data make no sense. Then nothing more comes.
    bool damaged() const;

private:
    struct Work;
    std::unique_ptr<Work> work_;
};

}  // namespace beyond
