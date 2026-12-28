#include "sound/voice.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "sound/vorbis_stream.h"

namespace beyond {

void Voice::go_to(int64_t other) {
    frame = other;
    fraction = 0;
    silence();
    unheard_ = true;
}

// Nothing was heard before the next frame.
void Voice::silence() {
    gain_ = 0;
    memset(last_, 0, sizeof last_);
    joint_ = true;
}

bool Voice::add_to(float* left, float* right, int frames, float target) {
    if (stream && sound->has_samples.load(std::memory_order_relaxed)) give_back_stream();
    if (unheard_ && frame == 0) gain_ = target;  // a sound that starts at its beginning keeps its attack
    unheard_ = false;
    if (gain_ == 0 && target == 0) return skip(frames);
    if (stream && !stream->find(frame)) {  // the voice waits for the stream
        gain_ = 0;
        return true;
    }
    const float most = float(frames) / kFade;
    const float next = std::clamp(target, gain_ - most, gain_ + most);
    const bool goes_on = play(left, right, frames, (next - gain_) / float(frames));
    gain_ = next;
    return goes_on;
}

bool Voice::fade_out(float* left, float* right) {
    const bool goes_on = gain_ == 0 || play(left, right, kFade, -gain_ / kFade);
    silence();
    return goes_on;
}

bool Voice::skip(int64_t frames) {
    silence();
    unheard_ = false;
    move(frames);
    return loops || frame < sound->frames;
}

void Voice::give_back_stream() {
    if (stream) stream->taken.store(false, std::memory_order_release);
    stream = nullptr;
}

bool Voice::play(float* left, float* right, int frames, float slope) {
    float made[2][kPiece];
    float* const rows[2] = {made[0], made[1]};
    const float* const sides[2] = {made[0], made[sound->channels - 1]};
    for (int done = 0; done < frames;) {
        const int count = next_piece(frames - done);
        make(count, rows);
        if (joint_) join(sides, count, left + done, right + done);
        joint_ = false;
        add(sides[0], count, gain_ * parts[0], slope * parts[0], left + done);
        add(sides[1], count, gain_ * parts[1], slope * parts[1], right + done);
        remember(sides, count);
        gain_ += slope * float(count);
        done += count;

        const int64_t end = round_end();
        move(count);
        if (frame < end) continue;
        joint_ = true;
        if (loops) continue;
        const float nothing[kLast] = {};
        const float* const silent[2] = {nothing, nothing};
        join(silent, kLast, left + done, right + done);
        return false;
    }
    return true;
}

// Hides the jump from the last frames to the next ones, if it is steeper than the wave before and behind it.
void Voice::join(const float* const* rows, int count, float* left, float* right) {
    for (int side = 0; side < 2; side++) {
        const float *last = last_[side], *next = rows[side];
        float steep = 0;
        for (int i = 1; i < kLast; i++) steep = std::max(steep, std::fabs(last[i] - last[i - 1]));
        for (int i = 1; i < std::min(count, kLast); i++) steep = std::max(steep, std::fabs(next[i] - next[i - 1]));
        const float jump = last[kLast - 1] - next[0];
        ease(std::copysign(std::max(std::fabs(jump) - steep, 0.0f), jump) * gain_ * parts[side], side ? right : left);
    }
}

void Voice::remember(const float* const* rows, int count) {
    const int kept = std::max(kLast - count, 0), fresh = kLast - kept;
    for (int side = 0; side < 2; side++) {
        memmove(last_[side], last_[side] + fresh, size_t(kept) * sizeof(float));
        memcpy(last_[side] + kept, rows[side] + count - fresh, size_t(fresh) * sizeof(float));
    }
}

// How many of the next frames can be made at once: not beyond the end of this round, and not from too much of the sound.
int Voice::next_piece(int frames) const {
    const uint64_t left = (uint64_t(round_end() - frame) << 32) - fraction;
    const uint64_t source = (uint64_t(kSource - 4) << 32) - fraction;
    const uint64_t most = std::min((left + step - 1) / step, source / step + 1);
    return int(std::min(most, uint64_t(std::min(frames, kPiece))));
}

void Voice::move(int64_t frames) {
    const uint64_t way = fraction + step * uint64_t(frames);
    frame += int64_t(way >> 32);
    fraction = uint32_t(way);
}

// The next `count` frames at the rate of the mixer.
void Voice::make(int count, float* const* rows) const {
    if (step == kOneFrame && fraction == 0) return read(frame, count, rows);
    float source[2][kSource];
    float* const from[2] = {source[0], source[1]};
    read(frame - 1, int((fraction + step * uint64_t(count - 1)) >> 32) + 4, from);
    for (int c = 0; c < sound->channels; c++) interpolate(source[c], fraction, step, count, rows[c]);
}

// Frames of the sound from `first` on, silence before its start and, if it does not loop, behind its end.
void Voice::read(int64_t first, int count, float* const* rows) const {
    const int64_t length = sound->frames;
    int at = int(std::clamp<int64_t>(-first, 0, count));
    const int end = loops ? count : int(std::clamp<int64_t>(length - first, at, count));
    for (int c = 0; c < sound->channels; c++) {
        std::fill(rows[c], rows[c] + at, 0.0f);
        std::fill(rows[c] + end, rows[c] + count, 0.0f);
    }
    if (stream) {
        float* const from[2] = {rows[0] + at, rows[1] + at};
        return stream->read(first + at, end - at, from);
    }
    while (at < end) {
        const int64_t place = (first + at) % length;
        const int here = int(std::min<int64_t>(end - at, length - place));
        for (int c = 0; c < sound->channels; c++) unpack(sound->samples + c * length + place, here, sound->unit, rows[c] + at);
        at += here;
    }
}

}  // namespace beyond
