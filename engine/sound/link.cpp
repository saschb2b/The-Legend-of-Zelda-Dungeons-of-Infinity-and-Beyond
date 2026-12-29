#include "sound/link.h"

#include "sound/mixer.h"

namespace beyond {

namespace {

// The two builds agree on the sizes, also when the sender is a native test on a 64-bit machine.
struct Order {
    int64_t frame, frames;
    uint64_t step;
    uint32_t serial, size;
    int kind, slot, loops, target, group;
    float gain, side, volume;
};
static_assert(sizeof(Order) == 64);

constexpr int kShare = kVoices, kGroup = kShare + kVoices, kMaster = kGroup + SoundOutput::kGroups;
constexpr int kSound = kMaster + 1;
constexpr int kEchoes = SoundOrder::kDecode + 1;

Glide* glide(SoundOutput& out, int index) {
    if (index < kShare) return out.voice_gain(index);
    if (index < kGroup) return out.voice_share(index - kShare);
    if (index < kMaster) return out.group_gain(index - kGroup);
    return out.master_gain();
}

template <class T>
void append(std::vector<uint8_t>& bytes, const T& value) {
    const auto* start = reinterpret_cast<const uint8_t*>(&value);
    bytes.insert(bytes.end(), start, start + sizeof(value));
}

template <class T>
T read(Bytes& bytes) {
    T value;
    memcpy(&value, bytes.data, sizeof(value));
    bytes = bytes.part(sizeof(value), bytes.size);
    return value;
}

}  // namespace

void SoundLink::put(Mixer& mixer, const SoundOrder& order) {
    // Streams are local to the receiver. Its first start prepares the samples there too.
    if (order.kind == SoundOrder::kDecode) return;
    Start& start = starts_[order.slot];
    if (order.kind == SoundOrder::kStart) start = {order.loops, false, order.side};
    if (order.kind == SoundOrder::kPause || order.kind == SoundOrder::kResume) start.paused = order.kind == SoundOrder::kPause;
    Order sent{order.frame, order.frames, order.step, order.serial, 0, order.kind, order.slot, order.loops, 0, 0, order.gain, order.side, 0};
    if (order.glide) {
        while (sent.target < kSound && glide(mixer.output_, sent.target) != order.glide) ++sent.target;
    }
    Bytes file;
    if (order.sound || sent.target == kSound) {
        size_t number = 0;
        for (const Sound& sound : mixer.sounds_) {
            if (&sound == order.sound || &sound.heard_gain == order.glide) {
                sent.target = kSound + int(number);
                sent.volume = sound.heard_gain.to;
                if (order.sound && !sent_[number].file) {
                    sent_[number].file = true;
                    sent.group = sound.group;
                    file = sound.file;
                    sent.size = uint32_t(file.size);
                }
                break;
            }
            ++number;
        }
    }
    append(message_, sent);
    if (file.size) message_.insert(message_.end(), file.data, file.data + file.size);
}

Bytes SoundLink::take(Mixer& mixer, bool copy) {
    SoundOutput& out = mixer.output_;
    const State state{out.asleep.load(), out.echo_delay.load(), out.echo_gain.load()};
    message_.clear();
    append(message_, state);
    sent_.resize(mixer.sounds_.size());
    std::vector<SoundOrder> kept;
    do {
        mixer.send_waiting();
        for (SoundOrder order; out.orders.pop(order);) {
            put(mixer, order);
            if (copy) kept.push_back(order);
        }
    } while (!mixer.waiting_.empty());
    for (const SoundOrder& order : kept) mixer.send(order);
    for (size_t i = 0; i < sent_.size(); ++i) {
        if (!sent_[i].file || sent_[i].echoes == mixer.sounds_[i].echoes.load()) continue;
        Order change{};
        change.kind = kEchoes;
        change.target = kSound + int(i);
        sent_[i].echoes = !sent_[i].echoes;
        change.loops = sent_[i].echoes;
        append(message_, change);
    }
    if (message_.size() == sizeof(state) && state.asleep == last_.asleep && state.delay == last_.delay && state.gain == last_.gain) return {};
    last_ = state;
    return {message_.data(), message_.size()};
}

// Only after the last report and before SDL starts. The old device's filters and echo tail go with it.
void SoundLink::return_to_device(Mixer& mixer) {
    SoundOutput& out = mixer.output_;
    out.time_ = mixer.now();
    out.master_ = mixer.master_;
    std::copy_n(mixer.groups_, SoundOutput::kGroups, out.groups_);
    for (Sound& sound : mixer.sounds_) sound.heard_gain = sound.gain;
    for (int slot = 0; slot < kVoices; ++slot) {
        if (!mixer.plays(slot)) continue;
        const auto& booking = mixer.bookings_[slot];
        const Report& report = out.report(slot);
        Sound& sound = mixer.sounds_[size_t(booking.sound)];
        SoundOrder order;
        order.kind = SoundOrder::kStart;
        order.slot = slot;
        order.sound = &sound;
        order.serial = booking.serial;
        order.frame = report.begun == booking.serial ? int64_t(report.frame.load()) : booking.start;
        order.loops = starts_[slot].loops;
        order.side = starts_[slot].side;
        order.step = mixer.step(booking);
        order.gain = booking.gain.at(out.time_);
        if (!sound.has_samples) order.stream = mixer.take_stream(sound);
        mixer.send(order);
        if (order.stream) mixer.prepare_samples(sound);
        if (starts_[slot].paused) mixer.send(SoundOrder::kPause, slot);
        if (!booking.heard) mixer.send_gain(out.voice_share(slot), 0, 0);
        const int64_t left = booking.gain.start + booking.gain.frames - out.time_;
        if (left > 0) mixer.send_gain(out.voice_gain(slot), booking.gain.to, double(left) * 1000 / kMixRate);
    }
}

// Only take messages from our own page, built with this very module (offline.js).
void SoundLink::give(Mixer& mixer, Bytes bytes) {
    SoundOutput& out = mixer.output_;
    const State state = read<State>(bytes);
    out.asleep = state.asleep != 0;
    out.echo_delay = state.delay;
    out.echo_gain = state.gain;
    while (bytes.size) {
        const Order sent = read<Order>(bytes);
        SoundOrder order;
        order.slot = sent.slot;
        order.serial = sent.serial;
        order.frame = sent.frame;
        order.frames = sent.frames;
        order.step = sent.step;
        order.loops = sent.loops != 0;
        order.gain = sent.gain;
        order.side = sent.side;
        if (sent.target >= kSound) {
            const size_t number = size_t(sent.target - kSound);
            while (mixer.sounds_.size() <= number) mixer.sounds_.emplace_back();
            Sound& sound = mixer.sounds_[number];
            if (sent.kind == kEchoes) {
                sound.echoes = order.loops;
                continue;
            }
            if (files_.size() <= number) files_.resize(number + 1);
            if (!files_[number].known) {
                sound.heard_gain = {sent.volume, sent.volume, 0, 0};
                files_[number].known = true;
            }
            if (sent.size) {
                auto& file = files_[number].bytes;
                file.assign(bytes.data, bytes.data + sent.size);
                bytes = bytes.part(sent.size, bytes.size);
                sound.group = sent.group;
                std::vector<uint8_t> setup;
                read_sound({file.data(), file.size()}, sound, setup);
                if (!setup.empty()) sound.setup = mixer.find_decoders(setup, sound.vorbis);
            }
            if (sent.kind == SoundOrder::kGain) order.glide = &sound.heard_gain;
            else {
                order.sound = &sound;
                if (!sound.has_samples) order.stream = mixer.take_stream(sound);
            }
        } else if (sent.kind == SoundOrder::kGain) order.glide = glide(out, sent.target);
        order.kind = SoundOrder::Kind(sent.kind);
        mixer.send(order);
        if (order.stream) mixer.prepare_samples(*order.sound);
        // Several steps can arrive together. Make room without advancing time or losing fades.
        if (!mixer.waiting_.empty()) {
            out.mix(static_cast<float*>(nullptr), 0);
            mixer.send_waiting();
        }
    }
}

void SoundLink::report(const Mixer& mixer, Reports& reports) {
    reports[0] = mixer.output_.time();
    size_t i = 1;
    for (const Report& voice : mixer.output_.reports_) {
        reports[i++] = voice.begun;
        reports[i++] = voice.frame;
        reports[i++] = voice.ended;
    }
}

void SoundLink::receive(Mixer& mixer, const Reports& reports) {
    mixer.output_.passed_ = reports[0];
    size_t i = 1;
    for (Report& voice : mixer.output_.reports_) {
        voice.begun = reports[i++];
        voice.frame = reports[i++];
        voice.ended = reports[i++];
    }
}

}  // namespace beyond
