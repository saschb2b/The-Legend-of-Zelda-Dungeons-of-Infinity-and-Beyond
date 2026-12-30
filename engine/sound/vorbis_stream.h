// Decodes Ogg Vorbis files bit by bit while they play, with third_party/stb_vorbis.c (version 1.25, public domain).
//
// To open a file stb_vorbis unpacks the tables in its headers. That takes half a millisecond on a PC and close to ten on a
// handheld, too long for a game that starts sounds all the time. But the game's files come from one encoder and have the
// same headers, one set for mono and one for stereo. So a stream is made once for a setup (see read_vorbis_file) and then
// plays any file with that setup: it takes the packets out of the file itself and gives stb_vorbis one after the other.
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>

#include "sound/ogg.h"

struct stb_vorbis;

namespace beyond {

class VorbisStream {
public:
    // Allocates all the memory a stream ever needs, about a quarter of a megabyte. nullptr if the headers are damaged.
    static std::unique_ptr<VorbisStream> make(const VorbisFile& file, bool local = false);
    ~VorbisStream();

    // Plays this file from now on. It has to stay where it is and to have the setup that the stream was made for.
    void play(const VorbisFile& file);

    // Locate the two packets at a local song's loop point once, on the game thread.
    bool prepare_music();

    // Frames count on when the file starts over: the first frame of the second round is file.frames.
    // Goes to a frame. After a jump that takes a few calls, each short enough for the sound thread. False: not there yet.
    bool find(int64_t frame);
    // Copies `count` frames from `first` on to one row for each channel. `first` is where the last call ended, up to
    // kKept frames before that, or a frame that find() has reached.
    static constexpr int kKept = 4;
    void read(int64_t first, int count, float* const* rows);

    // For the mixer: it is in use. The game's thread sets this, the sound thread takes it away.
    std::atomic<bool> taken{false};

private:
    VorbisStream() = default;
    float at(int channel, int64_t frame) const;
    void go_on();
    void jump(int64_t frame, OggPackets* previous = nullptr);
    void start(size_t place);
    int decode(size_t size, int64_t position = 0);
    void reset();

    static constexpr size_t kPageHeader = 27;            // of an Ogg page, without the sizes of its pieces
    static constexpr size_t kBefore = kPageHeader + 255;

    std::unique_ptr<char[]> storage_;  // fixed budget for a user-supplied decoder
    stb_vorbis* decoder_ = nullptr;
    const VorbisFile* file_ = nullptr;
    OggPackets packets_;
    OggPackets repeat_;
    int skip_ = 0;  // frames to skip in the first block after the intro
    float* loop_rows_[2] = {};
    float** ready_ = nullptr;         // rows with the frames from begin_ to end_, null for silence. They belong to decoder_
    int64_t begin_ = 0, end_ = 0;
    int64_t round_end_ = 0;           // where the file ends in this round
    int64_t goal_ = 0;                // the frame of the last jump
    bool continues_ = false;          // the next packet follows on the last one
    float kept_[2][kKept] = {};       // the frames before begin_
    uint8_t page_[kBefore + OggPackets::kLargest];  // a page made for one packet, which begins at kBefore
};

}  // namespace beyond
