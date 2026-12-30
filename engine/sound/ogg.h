// Ogg files with one Vorbis stream (RFC 3533, Vorbis I specification): what their headers say, and their packets.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/bytes.h"

namespace beyond {

// A page of an Ogg file: a header, the sizes of its pieces, then the pieces. A packet is cut into pieces of 255 bytes and one
// shorter piece, which may be empty. So a packet ends with the first piece below 255, and it may go on in the next page.
struct OggPage {
    size_t begin = 0, end = 0;  // where it lies in the file
    size_t sizes = 0;           // where the sizes of its pieces stand, one byte each. The pieces follow
    int pieces = 0;
    bool goes_on = false;       // it begins with the rest of a packet
    int64_t position = -1;      // how many frames are complete with the last packet that ends in this page, -1 if none ends

    // Reads the page that begins at `place`. False if no whole page is there.
    bool read(Bytes file, size_t place);

    // How many packets end in it.
    int packets(Bytes file) const;
};

// Takes the packets out of the pages, one after the other.
class OggPackets {
public:
    static constexpr size_t kLargest = 255 * 255 - 1;

    // Goes to the first packet that begins in the page at `place`.
    void start(Bytes file, size_t place);

    // Copies the next packet to `packet`, which has room for kLargest bytes. False when there is none.
    bool next(uint8_t* packet, size_t& size);

    // The page in which the last packet ended.
    const OggPage& page() const { return page_; }

private:
    Bytes file_;
    OggPage page_;
    int piece_ = 0;     // the next one in the page
    size_t data_ = 0;   // where it begins in the file
};

// What the headers of a Vorbis file say. The bytes belong to somebody else.
struct VorbisFile {
    Bytes bytes;
    int channels = 0;    // 1 or 2
    int rate = 0;        // frames a second
    int64_t frames = 0;  // its length
    int64_t intro = 0;    // frames heard only once in a local song
    size_t sound = 0;    // where the pages with sound begin

    int64_t position(int64_t frame) const { return frame < frames ? frame : intro + (frame - frames) % (frames - intro); }
};

// Reads the headers and finds the length. Returns what is wrong with the file, or nullptr.
// `setup` becomes a copy of all that a decoder depends on: one decoder can play every file with the same setup.
const char* read_vorbis_file(Bytes bytes, VorbisFile& file, std::vector<uint8_t>& setup);

// Whether the headers have the checksums that stand in their pages. stb_vorbis can hang for minutes in damaged ones.
bool has_good_headers(const VorbisFile& file);

// Checks every page of a local song, including the end of its stream.
bool valid_music(VorbisFile& file);

}  // namespace beyond
