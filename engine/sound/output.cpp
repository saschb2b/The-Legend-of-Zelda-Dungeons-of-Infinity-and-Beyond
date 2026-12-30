#include "sound/output.h"

#include <algorithm>
#include <cstring>

#include "sound/samples.h"
#include "sound/vorbis_stream.h"

namespace beyond {

namespace {

constexpr int kAhead = 8;  // so many times faster than they play, short sounds are decoded

}  // namespace

void SoundOutput::set_rate(int device_rate) {
    const int rate = std::clamp(device_rate, RateChanger::kLowest, RateChanger::kHighest);
    changer_ = RateChanger(rate);
    block_ = std::min(rate * kBlock / kMixRate, kBlock);
    held_ = changer_.lead();
    std::fill(left_, left_ + kRoom, 0.0f);
    std::fill(right_, right_ + kRoom, 0.0f);
}

void SoundOutput::mix(float* stereo, int frames) {
    take_orders(awake_ > 0);
    const int64_t before = time_;
    const float goal = asleep.load(std::memory_order_relaxed) ? 0.0f : 1.0f;
    for (int done = 0, count; done < frames; done += count) {
        count = std::min(block_, frames - done);
        make(stereo + 2 * done, count, goal);
    }
    decode_ahead(kAhead * (time_ - before));
    tell();
}

void SoundOutput::mix(int16_t* stereo, int frames) {
    float made[2 * kBlock];
    for (int done = 0, count; done < frames; done += count) {
        count = std::min(kBlock, frames - done);
        mix(made, count);
        pack(made, 2 * count, 32767, stereo + 2 * done);
    }
}

void SoundOutput::advance(int64_t frames) {
    take_orders(false);
    if (asleep.load(std::memory_order_relaxed)) frames = 0;
    while (frames > 0) {
        const int64_t count = std::min<int64_t>(frames, Voice::kMostToSkip);
        for (Voice& voice : voices_)
            if (voice.sound && !voice.paused && !voice.skip(count)) end(voice);
        time_ += count;
        frames -= count;
    }
    tell();
}

// If somebody hears the voices, one that stops or jumps fades out first, into the frames that come next.
void SoundOutput::take_orders(bool heard) {
    for (SoundOrder order; orders.pop(order);) {
        Voice& voice = voices_[order.slot];
        const bool fades = heard && voice.sound && !voice.paused;
        switch (order.kind) {
            case SoundOrder::kStart:
                start(order);
                break;
            case SoundOrder::kStop:
                if (fades) voice.fade_out(left_ + held_, right_ + held_);
                end(voice);
                break;
            case SoundOrder::kPause:
                if (fades && !voice.fade_out(left_ + held_, right_ + held_)) end(voice);
                voice.paused = true;
                break;
            case SoundOrder::kResume:
                voice.paused = false;
                break;
            case SoundOrder::kMove:
                if (fades) voice.fade_out(left_ + held_, right_ + held_);
                voice.serial = order.serial;
                voice.go_to(order.frame);
                if (!voice.sound) end(voice);  // it ended before the order came
                break;
            case SoundOrder::kStep:
                voice.step = order.step;
                break;
            case SoundOrder::kGain:
                order.glide->go(order.gain, order.frames, time_);
                break;
            case SoundOrder::kDecode:
                decode(order);
                break;
        }
    }
}

void SoundOutput::start(const SoundOrder& order) {
    Voice& voice = voices_[order.slot];
    voice = Voice();
    voice.sound = order.sound;
    voice.stream = order.stream;
    voice.serial = order.serial;
    voice.loops = order.loops;
    voice.step = order.step;
    voice.volume = {order.gain, order.gain, 0, 0};
    voice.parts[0] = 1 - std::max(order.side, 0.0f), voice.parts[1] = 1 + std::min(order.side, 0.0f);
    voice.go_to(order.frame);
}

void SoundOutput::end(Voice& voice) {
    voice.give_back_stream();
    if (voice.sound && voice.sound->released) voice.sound->released->store(true, std::memory_order_release);
    voice.sound = nullptr;
    reports_[&voice - voices_].ended.store(voice.serial, std::memory_order_release);
}

// Makes the next `count` frames for the device, at most block_. All of them move towards the gain `goal`.
void SoundOutput::make(float* stereo, int count, float goal) {
    if (awake_ == 0 && goal == 0) {
        std::fill(stereo, stereo + 2 * count, 0.0f);
        return;
    }
    add_voices(changer_.needs(count) - held_);
    const int used = changer_.run(left_, right_, count, stereo);
    held_ -= used;
    for (float* sum : {left_, right_}) {
        memmove(sum, sum + used, size_t(kRoom - used) * sizeof(float));
        std::fill(sum + kRoom - used, sum + kRoom, 0.0f);
    }
    const float most = float(count) / Voice::kFade;
    const float next = std::clamp(goal, awake_ - most, awake_ + most);
    limit(stereo, 2 * count, awake_, (next - awake_) / float(2 * count));
    awake_ = next;
}

void SoundOutput::add_voices(int count) {
    if (count <= 0) return;
    time_ += count;
    const float master = master_.at(time_);
    const int delay = echo_delay.load(std::memory_order_relaxed);
    for (Voice& voice : voices_) {
        if (!voice.sound || voice.paused) continue;
        const Glide &sound = voice.sound->heard_gain, &group = groups_[voice.sound->group];
        const float gain = voice.volume.at(time_) * voice.share.at(time_) * sound.at(time_) * group.at(time_) * master;
        const bool comes_back = delay > count && voice.sound->echoes.load(std::memory_order_relaxed);
        if (!(comes_back ? add_twice(voice, count, gain, delay) : voice.add_to(left_ + held_, right_ + held_, count, gain))) end(voice);
    }
    echo_.hear(left_ + held_, right_ + held_, count);
    held_ += count;
}

// It is made alone, so that the walls have it as well.
bool SoundOutput::add_twice(Voice& voice, int count, float gain, int delay) {
    constexpr int kAll = kBlock + 2 * RateChanger::kMostTaps + Voice::kBeyond;
    static_assert(kAll <= Echo::kAtOnce, "the echo takes all of it");
    float alone[2][kAll] = {};
    const int all = std::min(count + Voice::kBeyond, kAll);
    const bool goes_on = voice.add_to(alone[0], alone[1], count, gain);
    add(alone[0], all, 1, 0, left_ + held_);
    add(alone[1], all, 1, 0, right_ + held_);
    echo_.send(alone[0], alone[1], all, delay, echo_gain.load(std::memory_order_relaxed));
    return goes_on;
}

void SoundOutput::decode(const SoundOrder& order) {
    order.sound->decoder = order.stream;
    if (first_) last_->next_to_decode = order.sound;
    else first_ = order.sound;
    last_ = order.sound;
}

// Makes samples for the first sounds of the list, about as many frames as it is told.
void SoundOutput::decode_ahead(int64_t frames) {
    float rows[2][kBlock];
    float* const to[2] = {rows[0], rows[1]};
    for (; first_ && frames > 0; frames -= kBlock) {
        Sound& sound = *first_;
        if (decoded_ == 0) sound.decoder->play(sound.vorbis);
        const int count = int(std::min<int64_t>(kBlock, sound.frames - decoded_));
        sound.decoder->read(decoded_, count, to);
        int16_t* const kept = sound.memory.get() + decoded_;
        for (int c = 0; c < sound.channels; c++) pack(rows[c], count, kKeptFull, kept + c * sound.frames);
        decoded_ += count;
        if (decoded_ < sound.frames) continue;
        sound.has_samples.store(true, std::memory_order_release);
        first_ = sound.next_to_decode;
        decoded_ = 0;
    }
}

void SoundOutput::tell() {
    for (int slot = 0; slot < kVoices; slot++) {
        const Voice& voice = voices_[slot];
        if (!voice.sound) continue;
        // In this order, so that the game's thread never takes an old place for one of the new voice.
        reports_[slot].frame.store(uint32_t(voice.sound->position(voice.frame)), std::memory_order_relaxed);
        reports_[slot].begun.store(voice.serial, std::memory_order_release);
    }
    passed_.store(uint32_t(time_), std::memory_order_release);
}

}  // namespace beyond
