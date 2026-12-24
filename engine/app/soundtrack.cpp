#include "app/soundtrack.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/log.h"
#include "system/real_files.h"

namespace beyond {

bool Soundtrack::start(const std::string& path, Mixer& mixer, std::string& error) {
    file_ = open_to_write(path, error);
    if (!file_) {
        error = "the sound of the film, " + path + ", cannot be written: " + error;
        return false;
    }
    mixer.set_device_rate(kRate);
    owed_ = 0;
    return true;
}

void Soundtrack::add(Mixer& mixer, double seconds) {
    constexpr int kAtOnce = 1024;
    int16_t stereo[2 * kAtOnce];
    owed_ += seconds * kRate;
    int left = static_cast<int>(std::lround(owed_));
    owed_ -= left;
    while (file_ && left > 0) {
        const int frames = std::min(left, kAtOnce);
        mixer.mix(stereo, frames);
        left -= frames;
        const size_t count = 2 * static_cast<size_t>(frames);
        if (fwrite(stereo, sizeof(int16_t), count, file_) == count) continue;
        log_line("beyond: the film is silent from here on, because writing failed: %s", strerror(errno));
        stop();
    }
}

void Soundtrack::stop() {
    if (file_ && fclose(file_) != 0) log_line("beyond: the end of the film's sound is missing: %s", strerror(errno));
    file_ = nullptr;
}

}  // namespace beyond
