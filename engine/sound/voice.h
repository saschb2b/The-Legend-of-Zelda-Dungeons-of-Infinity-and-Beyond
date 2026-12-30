// A sound that plays, as the sound thread sees it: where it is, how loud, and how its frames get into the sum.
//
// Nothing clicks. When the gain changes, it moves for at least kFade frames from silent to full. Where the wave itself jumps,
// at a loud first or last sample or where a loop does not fit together, the jump is spread over kEase frames (samples.h).
// What is not steeper than the wave around it is no jump: a loop that fits together is not changed at all.
#pragma once

#include <cstdint>

#include "sound/glide.h"
#include "sound/samples.h"
#include "sound/sound.h"

namespace beyond {

struct Voice {
    static constexpr uint64_t kOneFrame = uint64_t(1) << 32;
    static constexpr int kFade = 220;              // 5 milliseconds
    static constexpr int kBeyond = kFade + kEase;  // so far add_to and fade_out write into the sum behind what they are told

    Sound* sound = nullptr;          // null while the place is free
    VorbisStream* stream = nullptr;  // for a sound without samples
    uint32_t serial = 0;             // see SoundOrder
    bool loops = false;
    bool paused = false;
    Glide volume;                    // its own gain, one of five that are multiplied
    Glide share;                     // how much of it is heard here, see Mixer::set_heard
    float parts[2] = {1, 1};         // so much of it is on the left, and on the right

    // The frame of the sound that comes next, and a fraction of 1 / 2^32 frames. It counts on in every round of a loop.
    int64_t frame = 0;
    uint32_t fraction = 0;
    uint64_t step = kOneFrame;       // from one frame of the mixer to the next

    // Goes on from another frame.
    void go_to(int64_t other);

    // Adds its next frames to the sum while its gain moves towards `target`. False if the sound has ended.
    bool add_to(float* left, float* right, int frames, float target);

    // Adds its next kFade frames while they fade to silence, for a stop or a pause. False if the sound has ended.
    bool fade_out(float* left, float* right);

    // Lets time pass without a sound, at most kMostToSkip frames at once. False if the sound has ended.
    static constexpr int64_t kMostToSkip = 1 << 22;
    bool skip(int64_t frames);

    void give_back_stream();

private:
    bool play(float* left, float* right, int frames, float slope);
    void join(const float* const* rows, int count, float* left, float* right);
    void remember(const float* const* rows, int count);
    void silence();
    int next_piece(int frames) const;
    void make(int count, float* const* rows) const;
    void read(int64_t first, int count, float* const* rows) const;
    int64_t round_end() const { return frame - sound->position(frame) + sound->frames; }
    void move(int64_t frames);

    static constexpr int kPiece = 256;     // frames that are made at once
    static constexpr int kSource = 1024;   // frames of the sound that they may take
    static constexpr int kLast = 8;        // so many frames show how steep the wave is

    float gain_ = 0;                // of the next frame
    float last_[2][kLast] = {};     // the frames before it, left and right, without the gain
    bool joint_ = true;             // the next frame does not continue the last one
    bool unheard_ = true;           // since the start
};

}  // namespace beyond
