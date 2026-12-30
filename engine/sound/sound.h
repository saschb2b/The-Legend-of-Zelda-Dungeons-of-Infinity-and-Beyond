// A sound of the game: what its file says, and its samples.
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include "core/bytes.h"
#include "sound/glide.h"
#include "sound/ogg.h"

namespace beyond {

class VorbisStream;

// WAV files play from the bytes of their file. Ogg Vorbis files play through a VorbisStream, but the first time that a short
// one is used the sound thread also decodes it into `samples` when it has time, and from then on it plays from there.
struct Sound {
    Bytes file;               // for the first order that takes it to another memory
    int channels = 0;
    int rate = 0;             // frames a second
    int64_t frames = 0;       // its length, 0 if the file cannot be played
    int group = 0;
    VorbisFile vorbis;        // only for Ogg Vorbis files, else without bytes

    // 16 bit samples, first all of the left channel, then all of the right one. A sample is worth `unit` for each step.
    const int16_t* samples = nullptr;
    float unit = 0;
    std::unique_ptr<int16_t[]> memory;
    std::atomic<bool> has_samples{false};

    // Only for the game's thread.
    Glide gain;               // begins with the volume from the game file
    float pitch = 1;
    int setup = -1;           // which streams can play it, for Ogg Vorbis files
    bool wants_samples = false;

    std::atomic<bool> echoes{false};  // it comes back where there is an echo (echo.h)

    // Only for the sound thread.
    Glide heard_gain;
    std::atomic<bool>* released = nullptr;  // local music only, after the last sample of the fade
    VorbisStream* decoder = nullptr;  // makes the samples
    Sound* next_to_decode = nullptr;

    int64_t position(int64_t frame) const { return vorbis.intro ? vorbis.position(frame) : frame % frames; }
    double seconds() const { return rate ? double(frames) / rate : 0; }
    bool is_short() const { return frames <= int64_t(rate) * 6; }  // up to a megabyte of samples
};

// Fills in a sound from its file, which has to stay where it is. Returns what is wrong with it, or nullptr.
// For an Ogg Vorbis file `setup` gets what read_vorbis_file says, else it becomes empty.
const char* read_sound(Bytes file, Sound& sound, std::vector<uint8_t>& setup, bool local = false);

// The menu only reads a prefix. A song still needs a full check when it starts.
constexpr size_t kMusicHeader = 4096;
bool music_header(Bytes file);

// How samples are kept that come out of an Ogg Vorbis file: with room for some that are louder than 1.
constexpr float kKeptFull = 16384;

}  // namespace beyond
