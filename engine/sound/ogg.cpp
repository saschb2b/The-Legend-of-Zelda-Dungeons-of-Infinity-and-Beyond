#include "sound/ogg.h"

#include <array>
#include <cstring>
#include <string_view>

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

namespace {

// An Ogg page counts its own checksum as four zero bytes.
constexpr std::array<uint32_t, 256> checksums() {
    std::array<uint32_t, 256> table{};
    for (uint32_t i = 0; i < table.size(); ++i) {
        uint32_t sum = i << 24;
        for (int bit = 0; bit < 8; ++bit) sum = sum << 1 ^ (sum >> 31) * 0x04c11db7;
        table[i] = sum;
    }
    return table;
}

bool intact(Bytes bytes, const OggPage& page) {
    static constexpr auto table = checksums();
    uint32_t sum = 0;
    const size_t field = page.begin + 22;
    for (size_t i = page.begin; i < page.end; ++i) {
        const uint32_t byte = i < field || i >= field + 4 ? bytes.data[i] : 0;
        sum = sum << 8 ^ table[(sum >> 24) ^ byte];
    }
    return sum == bytes.u32(field);
}

// Vorbis comments count bytes, loop marks count samples per channel. Ignore malformed marks.
// A very short loop could require decoding several packets for every single sample.
void loop_marks(VorbisFile& file) {
    OggPackets packets;
    packets.start(file.bytes, 0);
    std::vector<uint8_t> data(OggPackets::kLargest);
    size_t size = 0;
    if (!packets.next(data.data(), size) || !packets.next(data.data(), size)) return;
    const Bytes comments{data.data(), size};
    if (!comments.has(11, comments.u32(7))) return;
    size_t at = 11 + size_t(comments.u32(7));  // after the encoder's name
    const uint32_t count = comments.u32(at);
    at += 4;
    int64_t start = 0, length = -1;
    for (uint32_t i = 0; i < count; ++i) {
        const size_t bytes = comments.u32(at);
        at += 4;
        if (!comments.has(at, bytes)) return;
        const std::string_view mark(reinterpret_cast<const char*>(data.data() + at), bytes);
        at += bytes;
        const auto begins = [&](std::string_view key) {
            if (mark.size() <= key.size()) return false;
            for (size_t j = 0; j < key.size(); ++j) {
                const char c = mark[j];
                if ((c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c) != key[j]) return false;
            }
            return true;
        };
        const bool first = begins("LOOPSTART=");
        if (!first && !begins("LOOPLENGTH=")) continue;
        int64_t value = 0;
        for (char c : mark.substr(mark.find('=') + 1)) {
            if (c < '0' || c > '9') return;
            value = value * 10 + (c - '0');
            if (value > file.frames) return;
        }
        (first ? start : length) = value;
    }
    if (length < 0) length = file.frames - start;
    if (length < 1024 || start + length > file.frames) return;
    file.intro = start;
    file.frames = start + length;
}

}  // namespace

bool has_good_headers(const VorbisFile& file) {
    OggPage page;
    for (size_t at = 0; at < file.sound; at = page.end)
        if (!page.read(file.bytes, at) || !intact(file.bytes, page)) return false;
    return true;
}

bool valid_music(VorbisFile& file) {
    const Bytes bytes = file.bytes;
    OggPage page;
    uint32_t sequence = 0;
    int64_t last = 0;
    for (size_t at = 0; at < bytes.size; at = page.end) {
        if (!page.read(bytes, at) || !intact(bytes, page)) return false;
        if (bytes.u32(at + 14) != bytes.u32(14) || bytes.u32(at + 18) != sequence++) return false;
        if (bool(bytes.u8(at + 5) & 4) != (page.end == bytes.size)) return false;
        if (page.position == -1) continue;
        if (page.position < last || page.position > file.frames) return false;
        last = page.position;
    }
    if (page.position != file.frames) return false;
    loop_marks(file);
    return true;
}

}  // namespace beyond
