#include "sound/sound.h"

#include <cstring>

namespace beyond {

namespace {

// All WAV files of the game have 16 bit samples and one channel. Two channels work as well.
const char* read_wav(Bytes file, Sound& sound, bool local, bool header) {
    if (!file.has(0, 12) || memcmp(file.data + 8, "WAVE", 4) != 0) return "it is no WAV file";
    const bool partial = header && file.size == kMusicHeader && file.u32(4) > file.size - 8;
    if (local && !partial && file.u32(4) != file.size - 8) return "a WAV file is incomplete";
    Bytes data;
    for (size_t at = 12; file.has(at, 8);) {
        const size_t size = file.u32(at + 4);
        const Bytes part = file.part(at + 8, size);  // shorter if the file is cut off
        if (memcmp(file.data + at, "fmt ", 4) == 0) {
            if (part.u16(0) != 1 || part.u16(14) != 16) return "it is a WAV file without plain 16 bit samples";
            sound.channels = part.u16(2);
            sound.rate = part.i32(4);
        } else if (memcmp(file.data + at, "data", 4) == 0) {
            data = part;
        }
        if (part.size < size) {
            if (local && !partial) return "a WAV chunk is incomplete";
            break;
        }
        at += 8 + size + (size & 1);
    }
    if (sound.channels < 1 || sound.channels > 2) return "it does not have one or two channels";
    if (sound.rate < 1000 || sound.rate > 400000) return "its rate makes no sense";
    if (partial) return nullptr;  // the samples may follow a long comment
    const size_t channels = size_t(sound.channels), frames = data.size / 2 / channels;
    if (local && data.size % (2 * channels)) return "a WAV frame is incomplete";
    if (frames == 0 || frames > INT32_MAX) return "it has no sound, or far too much";
    if (header) return nullptr;
    sound.frames = int64_t(frames);
    sound.unit = 1.0f / 32768;
    if (kLittleEndian && channels == 1 && reinterpret_cast<uintptr_t>(data.data) % alignof(int16_t) == 0) {
        sound.samples = reinterpret_cast<const int16_t*>(data.data);
    } else {
        sound.memory.reset(new int16_t[channels * frames]);
        for (size_t c = 0; c < channels; c++)
            for (size_t i = 0; i < frames; i++) sound.memory[c * frames + i] = data.i16(2 * (i * channels + c));
        sound.samples = sound.memory.get();
    }
    sound.has_samples = true;
    return nullptr;
}

}  // namespace

bool music_header(Bytes file) {
    if (file.has(0, 4) && memcmp(file.data, "RIFF", 4) == 0) {
        Sound sound;
        return !read_wav(file, sound, true, true);
    }
    // A Vorbis stream begins with its identification packet alone on the first Ogg page.
    OggPage page;
    if (!page.read(file, 0) || page.pieces != 1 || file.u8(page.sizes) != 30 || !file.has(page.end, 27)) return false;
    const Bytes facts = file.part(page.sizes + 1, 30);
    return memcmp(facts.data, "\x01vorbis", 7) == 0 && facts.u32(7) == 0 && facts.u8(11) >= 1 && facts.u8(11) <= 2 &&
           facts.u32(12) >= 1000 && facts.u32(12) <= 400000 && memcmp(file.data + page.end, "OggS", 5) == 0;
}

const char* read_sound(Bytes file, Sound& sound, std::vector<uint8_t>& setup, bool local) {
    setup.clear();
    if (file.has(0, 4) && memcmp(file.data, "RIFF", 4) == 0) return read_wav(file, sound, local, false);
    if (const char* wrong = read_vorbis_file(file, sound.vorbis, setup)) return wrong;
    sound.channels = sound.vorbis.channels;
    sound.rate = sound.vorbis.rate;
    sound.frames = sound.vorbis.frames;
    sound.unit = 1 / kKeptFull;
    return nullptr;
}

}  // namespace beyond
