// --film-sound: what is heard from the first step on, for a program that adds it to a film. It takes the place of the sound device, and what the
// player hears of a step comes with this step, however long that took.
#pragma once

#include <cstdio>
#include <string>

#include "sound/mixer.h"

namespace beyond {

class Soundtrack {
public:
    static constexpr int kRate = 48000;  // frames a second, each of two numbers with 16 bits: left and right

    Soundtrack() = default;
    ~Soundtrack() { stop(); }
    Soundtrack(const Soundtrack&) = delete;
    Soundtrack& operator=(const Soundtrack&) = delete;

    // Begins the file. False with a reason if it cannot be written.
    bool start(const std::string& path, Mixer& mixer, std::string& error);
    bool is_on() const { return file_ != nullptr; }
    // In place of Mixer::advance. The track ends with a message if it cannot be written.
    void add(Mixer& mixer, double seconds);
    void stop();

private:
    FILE* file_ = nullptr;
    double owed_ = 0;  // part of a frame
};

}  // namespace beyond
