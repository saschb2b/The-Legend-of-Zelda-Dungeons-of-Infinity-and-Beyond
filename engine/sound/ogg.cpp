#include "sound/ogg.h"

#include <cstring>

namespace beyond {

bool OggPage::read(Bytes file, size_t place) {
    constexpr size_t kHeader = 27;
    if (!file.has(place, kHeader) || memcmp(file.data + place, "OggS", 5) != 0) return false;  // the fifth byte is version 0
    const int count = file.u8(place + 26);
    size_t size = kHeader + size_t(count);
    if (!file.has(place, size)) return false;
    for (int i = 0; i < count; i++) size += file.data[place + kHeader + size_t(i)];
    if (!file.has(place, size)) return false;
    begin = place;
    end = place + size;
    sizes = place + kHeader;
    pieces = count;
    goes_on = file.u8(place + 5) & 1;
    position = file.i64(place + 6);
    return true;
}

int OggPage::packets(Bytes file) const {
    int count = 0;
    for (int i = 0; i < pieces; i++) count += file.data[sizes + size_t(i)] < 255;
    return count;
}

void OggPackets::start(Bytes file, size_t place) {
    file_ = file;
    page_ = {};
    page_.end = place;
    piece_ = 0;
}

bool OggPackets::next(uint8_t* packet, size_t& size) {
    size = 0;
    bool begun = false;
    for (;;) {
        if (piece_ == page_.pieces) {
            if (!page_.read(file_, page_.end)) return false;
            piece_ = 0;
            data_ = page_.sizes + size_t(page_.pieces);
            if (begun && !page_.goes_on) size = 0;  // the end of a packet is missing, drop what is there
            if (!begun && page_.goes_on) {          // the beginning is missing, drop the rest
                while (piece_ < page_.pieces) {
                    const uint8_t piece = file_.data[page_.sizes + size_t(piece_++)];
                    data_ += piece;
                    if (piece < 255) break;
                }
            }
            continue;
        }
        const size_t piece = file_.data[page_.sizes + size_t(piece_++)];
        if (size + piece > kLargest) return false;
        memcpy(packet + size, file_.data + data_, piece);
        data_ += piece;
        size += piece;
        begun = true;
        if (piece < 255) return true;
    }
}

const char* read_vorbis_file(Bytes bytes, VorbisFile& file, std::vector<uint8_t>& setup) {
    std::vector<uint8_t> packet(OggPackets::kLargest);
    size_t size = 0;
    OggPackets packets;
    packets.start(bytes, 0);
    // Three packets come before the sound. Each begins with its kind and the word vorbis.
    auto next_header = [&](uint8_t kind) {
        return packets.next(packet.data(), size) && size >= 7 && packet[0] == kind && memcmp(&packet[1], "vorbis", 6) == 0;
    };
    if (!next_header(1) || size != 30) return "it is no Ogg Vorbis file";
    const Bytes facts{packet.data(), size};
    file.bytes = bytes;
    file.channels = facts.u8(11);
    if (facts.u32(7) != 0 || file.channels < 1 || file.channels > 2) return "it has more than two channels or a newer format";
    if (facts.u32(12) < 1000 || facts.u32(12) > 400000) return "its rate makes no sense";
    file.rate = facts.i32(12);
    setup = {facts.u8(11), facts.u8(28)};  // channels, sizes of the blocks

    if (!next_header(3) || !next_header(5)) return "a header is missing";
    setup.insert(setup.end(), packet.begin(), packet.begin() + ptrdiff_t(size));

    // The sound begins in a page of its own. Where the last page ends, the file ends.
    file.sound = packets.page().end;
    file.frames = 0;
    OggPage page;
    for (size_t place = file.sound; page.read(bytes, place); place = page.end)
        if (page.position > file.frames) file.frames = page.position;
    if (file.frames == 0 || file.frames > INT32_MAX) return "it has no sound, or far too much";
    return nullptr;
}

bool has_good_headers(const VorbisFile& file) {
    constexpr size_t kPlace = 22;  // where the checksum stands in a page. It counts as 0 for itself
    OggPage page;
    for (size_t at = 0; at < file.sound; at = page.end) {
        if (!page.read(file.bytes, at)) return false;
        uint32_t sum = 0;
        for (size_t i = at; i < page.end; i++) {
            if (i < at + kPlace || i >= at + kPlace + 4) sum ^= uint32_t(file.bytes.data[i]) << 24;
            for (int bit = 0; bit < 8; bit++) sum = sum << 1 ^ (sum >> 31) * 0x04c11db7;
        }
        if (sum != file.bytes.u32(at + kPlace)) return false;
    }
    return true;
}

}  // namespace beyond
