// Files with sounds: audiogroupN.dat (data/load.cpp), Ogg pages and Vorbis (sound/ogg.cpp, sound/vorbis_stream.cpp).
#include "data/game.h"
#include "sound/ogg.h"
#include "sound/vorbis_stream.h"
#include "tests/fuzz/input.h"

namespace beyond {

namespace {

// Gives the pages the right checksums, so that damaged contents get through.
void mend(std::vector<uint8_t>& file) {
    for (size_t at = 0; at + 27 < file.size();) {
        OggPage page;
        if (!page.read(view(file), at)) break;
        memset(&file[at + 22], 0, 4);
        uint32_t sum = 0;
        for (size_t i = page.begin; i < page.end; i++) {
            sum ^= uint32_t{file[i]} << 24;
            for (int bit = 0; bit < 8; bit++) sum = (sum << 1) ^ (sum & 0x80000000u ? 0x04C11DB7u : 0);
        }
        for (size_t i = 0; i < 4; i++) file[at + 22 + i] = static_cast<uint8_t>(sum >> 8 * i);
        at = page.end;
    }
}

void read_group(Bytes file) {
    std::vector<Bytes> sounds;
    std::string error;
    if (!read_audio_group(file, sounds, error)) return;
    for (const Bytes& sound : sounds) {
        must(sound.size == 0 || (sound.data >= file.data && sound.data + sound.size <= file.data + file.size), "a sound lies in its file");
    }
}

void play(Bytes bytes) {
    constexpr int kPiece = 4096;
    VorbisFile file;
    std::vector<uint8_t> setup;
    if (read_vorbis_file(bytes, file, setup) || !has_good_headers(file)) return;  // the first one says what is wrong
    const std::unique_ptr<VorbisStream> stream = VorbisStream::make(file);
    if (!stream) return;
    stream->play(file);
    std::vector<float> left(kPiece), right(kPiece);
    float* const rows[] = {left.data(), right.data()};
    for (int64_t at = 0; at < 10 * kPiece; at += kPiece) stream->read(at, kPiece, rows);
    for (int i = 0; i < 50 && !stream->find(file.frames / 2); i++) {
    }
}

}  // namespace

void fuzz_sounds(Bytes all) {
    Pieces in(all);
    const int what = in.byte() % 4;
    if (what == 0) return read_group(in.rest());
    const Bytes rest = in.rest();
    std::vector<uint8_t> file(rest.data, rest.data + rest.size);
    if (what != 1) mend(file);
    play(view(file));
}

}  // namespace beyond
