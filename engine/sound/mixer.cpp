#include "sound/mixer.h"

#include <cmath>
#include <utility>
#ifdef BEYOND_SOUND_PROBE
#include <emscripten.h>
EM_JS(int, sound_probe, (int number), { return Module["soundProbe"] ? Module["soundProbe"](number) : 0; });
#endif

#include "core/log.h"

namespace beyond {

namespace {

// Scripts can come with anything. What is not a number becomes the lowest value.
double within(double value, double lowest, double highest) {
    if (!(value > lowest)) return lowest;
    return value < highest ? value : highest;
}

float to_gain(double gain) { return float(within(gain, 0, 1000)); }
int64_t to_frames(double milliseconds) { return int64_t(within(milliseconds, 0, 1e9) * kMixRate / 1000); }

constexpr double kLowestPitch = 1.0 / 256, kHighestPitch = 256;
float to_pitch(double pitch) { return float(within(pitch, kLowestPitch, kHighestPitch)); }

int64_t to_frame(const Sound& sound, double seconds) {
    return int64_t(within(std::round(seconds * sound.rate), 0, double(sound.frames - 1)));
}

Glide fixed(float gain) { return {gain, gain, 0, 0}; }

}  // namespace

// --- Sounds ----------------------------------------------------------------------------------------------------------

Sound* Mixer::sound(int number) { return number >= 0 && size_t(number) < sounds_.size() ? &sounds_[size_t(number)] : nullptr; }

void Mixer::load(int number, Bytes file, double volume, int group) {
    while (sounds_.size() <= size_t(number)) sounds_.emplace_back();
    Sound& sound = sounds_[size_t(number)];
    sound.file = file;
    sound.group = int(within(group, 0, SoundOutput::kGroups - 1));
    sound.gain = sound.heard_gain = fixed(to_gain(volume));

    std::vector<uint8_t> setup;
    const char* wrong = read_sound(file, sound, setup);
    if (!wrong && !setup.empty()) {
        sound.setup = find_decoders(setup, sound.vorbis);
        if (sound.setup < 0) wrong = "its headers are damaged";
    }
    if (!wrong) return;
    sound.frames = 0;
    log_line("sound %d cannot be played: %s", number, wrong);
}

// To make a stream takes a few milliseconds on a handheld. This makes those that are enough for one piece of music and one
// sound that is heard for the first time. More of them are only made when they are needed.
int Mixer::find_decoders(const std::vector<uint8_t>& setup, const VorbisFile& file) {
    for (size_t i = 0; i < decoders_.size(); i++)
        if (decoders_[i].setup == setup) return int(i);
    auto ahead = has_good_headers(file) ? VorbisStream::make(file) : nullptr;
    if (!ahead) return -1;
    Decoders& decoders = decoders_.emplace_back();
    decoders.setup = setup;
    decoders.ahead = std::move(ahead);
    for (int i = 0; i < 2; i++) decoders.streams.push_back(VorbisStream::make(file));
    return int(decoders_.size() - 1);
}

VorbisStream* Mixer::take_stream(const Sound& sound) {
    auto& streams = decoders_[size_t(sound.setup)].streams;
    VorbisStream* stream = nullptr;
    for (const auto& one : streams)
        if (!one->taken.load(std::memory_order_acquire)) stream = one.get();
    if (!stream) stream = streams.emplace_back(VorbisStream::make(sound.vorbis)).get();
    stream->taken.store(true, std::memory_order_relaxed);
    stream->play(sound.vorbis);
    return stream;
}

// Lets the sound thread decode a short sound for all voices to come.
void Mixer::prepare_samples(Sound& sound) {
    if (sound.wants_samples || !sound.is_short()) return;
#if defined(__3DS__)
    // Keep room for the floor and its pictures. The remaining sounds use the ordinary streaming path.
    const size_t bytes = size_t(sound.channels) * size_t(sound.frames) * sizeof(int16_t);
    if (bytes > sample_bytes_left_) return;
    sample_bytes_left_ -= bytes;
#endif
    sound.wants_samples = true;
    // With zeros, so that the system really gives the memory now and not when the sound thread writes to it.
    sound.memory.reset(new int16_t[size_t(sound.channels) * size_t(sound.frames)]());
    sound.samples = sound.memory.get();
    SoundOrder order;
    order.kind = SoundOrder::kDecode;
    order.sound = &sound;
    order.stream = decoders_[size_t(sound.setup)].ahead.get();
    send(order);
}

// --- Voices ----------------------------------------------------------------------------------------------------------

// Whether a voice is in this place. If it has ended the place becomes free.
bool Mixer::plays(int slot) {
    Booking& booking = bookings_[slot];
    if (booking.number && output_.report(slot).ended.load(std::memory_order_acquire) == booking.serial) booking.number = 0;
    return booking.number != 0;
}

bool Mixer::is_meant(int slot, int what) {
    const Booking& booking = bookings_[slot];
    return (what < kFirstVoice ? booking.sound : booking.number) == what && plays(slot);
}

// Finds a place for a new voice, -1 if there is none.
int Mixer::make_room(double priority) {
    int least = 0;
    for (int slot = 0; slot < kVoices; slot++) {
        if (!plays(slot)) return slot;
        const Booking &one = bookings_[slot], &other = bookings_[least];
        if (one.priority < other.priority || (one.priority == other.priority && one.number < other.number)) least = slot;
    }
    if (bookings_[least].priority > priority) return -1;
    stop_slot(least);
    return least;
}

int Mixer::play(int number, double priority, bool loops, double gain, double start, double pitch, double side) {
    Sound* sound = this->sound(number);
    if (!sound || sound->frames == 0) return -1;
    return begin_voice(sound, number, priority, loops, gain, start, pitch, side, nullptr);
}

int Mixer::play_music(std::vector<uint8_t> file, int group) {
#if defined(__EMSCRIPTEN__)
    if (worklet_) return -1;  // local files do not cross the browser's message port
#endif
    if (file.empty() || file.size() > kMusicLimit || group < 0 || group >= SoundOutput::kGroups) return -1;
    for (auto& place : music_) {
        if (place && !place->released.load(std::memory_order_acquire)) continue;
        place.reset();
        auto song = std::make_unique<Music>();
        song->bytes = std::move(file);
        Sound& track = song->sound;
        track.released = &song->released;
        track.group = group;
        track.gain = track.heard_gain = fixed(0.75f);
        std::vector<uint8_t> setup;
        if (read_sound({song->bytes.data(), song->bytes.size()}, track, setup, true)) return -1;
        if (track.vorbis.bytes.size) {
            if (!valid_music(track.vorbis)) return -1;
            song->stream = VorbisStream::make(track.vorbis, true);
            if (!song->stream) return -1;
            track.frames = track.vorbis.frames;
            song->stream->play(track.vorbis);
            if (!song->stream->prepare_music()) return -1;
        } else if (track.memory) {
            std::vector<uint8_t>().swap(song->bytes);  // the WAV already has its own deinterleaved samples
        }
        const int voice = begin_voice(&track, next_voice_, 1, true, 1, 0, 1, 0, song->stream.get());
        if (voice >= 0) place = std::move(song);
        return voice;
    }
    return -1;
}

int Mixer::begin_voice(Sound* sound, int number, double priority, bool loops, double gain, double start, double pitch, double side, VorbisStream* music) {
    const int slot = make_room(priority);
    if (slot < 0) return -1;

    Booking& booking = bookings_[slot];
    booking.number = next_voice_++;
    booking.serial = next_serial_++;
    booking.sound = number;
    booking.source = sound;
    booking.priority = priority;
    booking.start = to_frame(*sound, start);
    booking.gain = fixed(to_gain(gain));
    booking.pitch = to_pitch(pitch);
    booking.heard = true;

    SoundOrder order;
    order.kind = SoundOrder::kStart;
    order.slot = slot;
    order.serial = booking.serial;
    order.sound = sound;
    bool stream = !sound->has_samples.load(std::memory_order_acquire);
#if defined(__EMSCRIPTEN__)
    if (worklet_) stream = false;  // the stream belongs to the memory where the voice plays
#endif
    if (stream) order.stream = music ? music : take_stream(*sound);
    order.loops = loops;
    order.frame = booking.start;
    order.step = step(booking);
    order.gain = booking.gain.to;
    order.side = static_cast<float>(within(side, -1, 1));
    send(order);
    if (order.stream && !music) prepare_samples(*sound);
#ifdef BEYOND_SOUND_PROBE
    if (sound_probe(number)) set_heard(booking.number, false);
#endif
    return booking.number;
}

void Mixer::stop_slot(int slot) {
    bookings_[slot].number = 0;
    send(SoundOrder::kStop, slot);
}

void Mixer::stop(int what) {
    for (int slot = 0; slot < kVoices; slot++)
        if (is_meant(slot, what)) stop_slot(slot);
}

void Mixer::stop_all() {
    for (int slot = 0; slot < kVoices; slot++)
        if (plays(slot)) stop_slot(slot);
    set_echo(0, 0);
}

void Mixer::pause(int what) {
    for (int slot = 0; slot < kVoices; slot++)
        if (is_meant(slot, what)) send(SoundOrder::kPause, slot);
}

void Mixer::resume(int what) {
    for (int slot = 0; slot < kVoices; slot++)
        if (is_meant(slot, what)) send(SoundOrder::kResume, slot);
}

bool Mixer::is_playing(int what) {
    send_waiting();
    for (int slot = 0; slot < kVoices; slot++)
        if (is_meant(slot, what)) return true;
    return false;
}

double Mixer::length(int what) {
    if (const Sound* sound = this->sound(what)) return sound->seconds();
    for (int slot = 0; slot < kVoices; slot++)
        if (is_meant(slot, what)) return bookings_[slot].source->seconds();
    return 0;
}

double Mixer::position(int voice) {
    for (int slot = 0; slot < kVoices; slot++) {
        if (!is_meant(slot, voice)) continue;
        const Booking& booking = bookings_[slot];
        const Report& report = output_.report(slot);
        const bool known = report.begun.load(std::memory_order_acquire) == booking.serial;
        const int64_t frame = known ? report.frame.load(std::memory_order_relaxed) : booking.start;
        return double(frame) / booking.source->rate;
    }
    return 0;
}

void Mixer::set_position(int voice, double seconds) {
    for (int slot = 0; slot < kVoices; slot++) {
        if (!is_meant(slot, voice)) continue;
        Booking& booking = bookings_[slot];
        booking.serial = next_serial_++;
        booking.start = to_frame(*booking.source, seconds);
        SoundOrder order;
        order.kind = SoundOrder::kMove;
        order.slot = slot;
        order.serial = booking.serial;
        order.frame = booking.start;
        send(order);
    }
}

double Mixer::pitch(int what) {
    if (const Sound* sound = this->sound(what)) return sound->pitch;
    for (int slot = 0; slot < kVoices; slot++)
        if (is_meant(slot, what)) return bookings_[slot].pitch;
    return 0;
}

void Mixer::set_pitch(int what, double pitch) {
    if (Sound* sound = this->sound(what)) sound->pitch = to_pitch(pitch);
    for (int slot = 0; slot < kVoices; slot++) {
        if (!is_meant(slot, what)) continue;
        if (what >= kFirstVoice) bookings_[slot].pitch = to_pitch(pitch);
        SoundOrder order;
        order.kind = SoundOrder::kStep;
        order.slot = slot;
        order.step = step(bookings_[slot]);
        send(order);
    }
}

// How far a voice gets in its sound with each frame of the mixer.
uint64_t Mixer::step(const Booking& booking) const {
    const Sound& sound = *booking.source;
    const double speed = double(sound.rate) / kMixRate * sound.pitch * booking.pitch;
    return uint64_t(within(speed, kLowestPitch, kHighestPitch) * double(Voice::kOneFrame));
}

// --- Gains -----------------------------------------------------------------------------------------------------------

double Mixer::gain(int what) {
    if (const Sound* sound = this->sound(what)) return sound->gain.at(now());
    for (int slot = 0; slot < kVoices; slot++)
        if (is_meant(slot, what)) return bookings_[slot].gain.at(now());
    return 0;
}

void Mixer::set_gain(int what, double gain, double milliseconds) {
    if (Sound* sound = this->sound(what)) return change(sound->gain, &sound->heard_gain, gain, milliseconds);
    for (int slot = 0; slot < kVoices; slot++)
        if (is_meant(slot, what)) change(bookings_[slot].gain, output_.voice_gain(slot), gain, milliseconds);
}

void Mixer::set_heard(int voice, bool heard, double milliseconds) {
    for (int slot = 0; slot < kVoices; slot++) {
        if (bookings_[slot].heard == heard || !is_meant(slot, voice)) continue;
        bookings_[slot].heard = heard;
        send_gain(output_.voice_share(slot), heard ? 1 : 0, milliseconds);
    }
}

double Mixer::group_gain(int group) { return group >= 0 && group < SoundOutput::kGroups ? groups_[group].at(now()) : 0; }

void Mixer::set_group_gain(int group, double gain, double milliseconds) {
    if (group >= 0 && group < SoundOutput::kGroups) change(groups_[group], output_.group_gain(group), gain, milliseconds);
}

double Mixer::master_gain() { return master_.at(now()); }

void Mixer::set_master_gain(double gain, double milliseconds) { change(master_, output_.master_gain(), gain, milliseconds); }

void Mixer::set_echo(double seconds, double gain) {
    output_.echo_gain.store(float(within(gain, 0, 1)), std::memory_order_relaxed);
    output_.echo_delay.store(int(within(seconds * kMixRate, 0, Echo::kLatest)), std::memory_order_relaxed);
}

void Mixer::set_echoes(int sound, bool echoes) {
    if (Sound* one = this->sound(sound)) one->echoes.store(echoes, std::memory_order_relaxed);
}

// Changes a gain here, for whoever asks, and there, where it is heard.
void Mixer::change(Glide& known, Glide* heard, double gain, double milliseconds) {
    known.go(to_gain(gain), to_frames(milliseconds), now());
    send_gain(heard, gain, milliseconds);
}

void Mixer::send_gain(Glide* glide, double gain, double milliseconds) {
    SoundOrder order;
    order.kind = SoundOrder::kGain;
    order.glide = glide;
    order.gain = to_gain(gain);
    order.frames = to_frames(milliseconds);
    send(order);
}

// --- Time and orders -------------------------------------------------------------------------------------------------

int64_t Mixer::now() {
    time_ += uint32_t(output_.time() - uint32_t(time_));
    return time_;
}

void Mixer::advance(double seconds) {
    while (!waiting_.empty()) {
        output_.advance(0);
        send_waiting();
    }
    owed_ += within(seconds, 0, 1e6) * kMixRate;
    const int64_t frames = std::llround(owed_);
    owed_ -= double(frames);
    output_.advance(frames);
}

void Mixer::send(const SoundOrder& order) {
    send_waiting();
    if (!waiting_.empty() || !output_.orders.push(order)) waiting_.push_back(order);
}

void Mixer::send(SoundOrder::Kind kind, int slot) {
    SoundOrder order;
    order.kind = kind;
    order.slot = slot;
    send(order);
}

void Mixer::send_waiting() {
    while (!waiting_.empty() && output_.orders.push(waiting_.front())) waiting_.pop_front();
}

}  // namespace beyond
