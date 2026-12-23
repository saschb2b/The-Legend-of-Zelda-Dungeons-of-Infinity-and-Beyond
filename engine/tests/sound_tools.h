// What the tests of sound/ share: sound files made of tones, and the list of the game's sounds from sound_compare.py.
#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include "files.h"

namespace beyond {

// 16 bit samples of a tone.
inline std::vector<int16_t> tone(double hertz, int frames, double loudness, int rate = 44100) {
    const double turn = 6.283185307179586 * hertz / rate;
    std::vector<int16_t> samples;
    for (int i = 0; i < frames; i++) samples.push_back(int16_t(std::lround(32767 * loudness * std::sin(turn * i))));
    return samples;
}

// A WAV file with 16 bit samples, those of the channels in turns.
inline std::vector<uint8_t> wav_file(const std::vector<int16_t>& samples, int channels = 1, int rate = 44100) {
    std::vector<uint8_t> file;
    auto number = [&](uint32_t value, int bytes) {
        for (int i = 0; i < bytes; i++) file.push_back(uint8_t(value >> (8 * i)));
    };
    auto word = [&](const char* text) { file.insert(file.end(), text, text + 4); };
    const uint32_t size = uint32_t(samples.size() * 2);
    word("RIFF"), number(36 + size, 4), word("WAVE");
    word("fmt "), number(16, 4), number(1, 2), number(uint32_t(channels), 2), number(uint32_t(rate), 4);
    number(uint32_t(rate * channels * 2), 4), number(uint32_t(channels * 2), 2), number(16, 2);
    word("data"), number(size, 4);
    for (int16_t sample : samples) number(uint16_t(sample), 2);
    return file;
}

// One of the game's sounds.
struct GameSound {
    std::string name;
    std::vector<uint8_t> file;
    std::string truth;  // where the same sound lies as ffmpeg decodes it, 32 bit floats, the channels in turns
    int channels = 0, rate = 0, frames = 0, group = 0;
    double volume = 1;
};

// Reads the list, a line for each sound: name, file, truth, channels, rate, frames, volume, group. Empty without a list.
inline std::vector<GameSound> read_sounds(const char* path) {
    std::vector<GameSound> sounds;
    const std::vector<uint8_t> bytes = path ? read_file(path) : std::vector<uint8_t>();
    std::istringstream lines(std::string(bytes.begin(), bytes.end()));
    GameSound sound;
    for (std::string file; lines >> sound.name >> file >> sound.truth;) {
        lines >> sound.channels >> sound.rate >> sound.frames >> sound.volume >> sound.group;
        sound.file = read_file(file);
        sounds.push_back(sound);
    }
    return sounds;
}

inline std::vector<float> read_floats(const std::string& path) {
    const std::vector<uint8_t> bytes = read_file(path);
    std::vector<float> floats(bytes.size() / sizeof(float));
    if (!floats.empty()) memcpy(floats.data(), bytes.data(), floats.size() * sizeof(float));
    return floats;
}

}  // namespace beyond
