// Packed bytes: core/unzip.cpp and core/unzip_stream.cpp. Both have to come to the same, and what zip() has made has to come back.
#include "core/unzip_stream.h"
#include "core/zip.h"
#include "tests/fuzz/input.h"

namespace beyond {

namespace {

// As a stream of a ZIP file, in pieces. False if it has no good end.
bool unzip_in_pieces(Bytes packed, size_t piece, std::vector<uint8_t>& out) {
    UnzipStream stream(packed.size);
    for (size_t at = 0; at <= packed.size && !stream.damaged(); at += piece) {
        Bytes now = packed.part(at, piece);
        for (Bytes got = stream.next(now); got.size > 0; got = stream.next(now)) out.insert(out.end(), got.data, got.data + got.size);
    }
    return stream.ended();
}

// The same with what zlib puts around it: two bytes before it, and behind it the checksum of what has come out.
std::vector<uint8_t> with_zlib(Bytes packed, const std::vector<uint8_t>& out) {
    std::vector<uint8_t> whole = {0x78, 0x9C};
    if (packed.size > 0) whole.insert(whole.end(), packed.data, packed.data + packed.size);
    uint32_t low = 1, high = 0;
    for (const uint8_t byte : out) low = (low + byte) % 65521, high = (high + low) % 65521;
    for (const uint32_t part : {high >> 8, high, low >> 8, low}) whole.push_back(static_cast<uint8_t>(part));
    return whole;
}

}  // namespace

void fuzz_unzip(Bytes file) {
    constexpr size_t kMost = 32 << 20, kMostOfOne = 1032;  // of what comes out, of all bytes and of one
    Pieces in(file);
    const int what = in.byte() % 8;
    const size_t piece = 1 + in.byte();
    const Bytes packed = in.rest();
    if (packed.size * kMostOfOne > kMost) return;
    std::vector<uint8_t> out, once, known;
    if (what % 4 == 0) {
        const std::vector<uint8_t> made = zip(packed, what == 0 ? Packing::kSmall : Packing::kQuick);
        must(unzip(view(made), out, packed.size) && out.size() == packed.size, "what was zipped comes back");
        must(packed.size == 0 || memcmp(out.data(), packed.data, packed.size) == 0, "and is as it was");
        return;
    }
    const bool ended = unzip_in_pieces(packed, piece, out);
    const std::vector<uint8_t> whole = with_zlib(packed, out);
    const bool good = unzip(view(whole), once);
    if (ended) must(good && once == out, "both ways to unpack come to the same");
    if (!good) return;
    must(unzip(view(whole), known, once.size()) && known == once, "it is the same with a known size");
    must(!unzip(view(whole), known, once.size() + 1), "a larger size is refused");
    if (once.empty()) return;
    must(!unzip(view(whole), known, once.size() - 1), "and a smaller one");
    must(!unzip_at_most(view(whole), known, once.size() - 1), "and too much");
}

}  // namespace beyond
