// Plays the game's sounds. GameMaker's functions audio_* map almost one to one to what is here.
//
// Everything belongs to the game's thread except mix(), which the sound device calls from its own thread. Neither thread
// ever waits for the other one. Without a device the program calls advance() after every step in place of mix(), then the
// voices' time runs with the steps and every run gives the same answers.
//
// `what` is the number of a sound or the number that play() gave to a voice. A sound stands for all of its voices.
// Something that does not exist, or a voice that has ended, is ignored. To ask for it gives 0 or false.
#pragma once

#include <algorithm>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

#include "core/bytes.h"
#if defined(__EMSCRIPTEN__)
#include "sound/link.h"
#endif
#include "sound/output.h"
#include "sound/sound.h"
#include "sound/vorbis_stream.h"

namespace beyond {

class Mixer {
public:
    static constexpr int kFirstVoice = 400000;  // voices count up from here, and no number comes twice

    // The device plays so many frames a second.
    explicit Mixer(int device_rate = 48000) : output_(device_rate) {}
    void set_device_rate(int device_rate) { output_.set_rate(device_rate); }  // only while no device calls mix()

#if defined(__EMSCRIPTEN__)
    // Called by SoundDevice only on a page with a running worklet.
    void open_worklet();
    bool send_orders();
#endif

    // Gives a sound its file (WAV or Ogg Vorbis), once for each number from 0 on. The bytes have to stay as long as the
    // mixer. If the file cannot be played, that goes to the log, and play() refuses the sound.
    void load(int sound, Bytes file, double volume, int group);

    // Starts a voice. `gain` and `pitch` are multiplied with those of the sound, `start` is in seconds.
    // Of 128 voices one with the lowest priority has to stop, the oldest of them. Gives the voice's number, or -1 if there is
    // no such sound or all voices are more important.
    // `side`: from the left (-1) over the middle to the right (1), where the other ear hears nothing of it.
    int play(int sound, double priority, bool loops, double gain = 1, double start = 0, double pitch = 1, double side = 0);
    // Local music has a voice but no asset number. Only the game thread owns and frees its bytes.
    static constexpr size_t kMusicLimit = 16 * 1024 * 1024;
    int play_music(std::vector<uint8_t> file, int group);

    void stop(int what);
    void stop_all();
    void pause(int what);
    void resume(int what);
    bool is_playing(int what);  // also while it is paused
    // Which number the next voice gets. A game that has come from another device knows the numbers of voices that play there, and no voice of here may have one of them.
    int next_voice() const { return next_voice_; }
    void begin_voices_at(int number) { next_voice_ = std::max(next_voice_, number); }

    double length(int what);  // in seconds
    double position(int voice);
    void set_position(int voice, double seconds);

    // A voice is as loud as its own gain, its sound's, its group's and the master's gain together. The gain of a sound begins
    // with its volume. With `milliseconds` a gain goes to the new value in a straight line from where it is, also while a
    // voice is paused.
    double gain(int what);
    void set_gain(int what, double gain, double milliseconds = 0);
    // Two who play on a device each: what sounds where only the friend is goes on here, but nobody hears it. gain() does not tell, because a script has to be told the same on both devices.
    void set_heard(int voice, bool heard, double milliseconds = 0);
    double group_gain(int group);
    void set_group_gain(int group, double gain, double milliseconds = 0);
    double master_gain();
    void set_master_gain(double gain, double milliseconds = 0);

    // 2 is an octave higher and twice as fast. The pitches of a voice and of its sound are multiplied, and stay within
    // 1/256 and 256.
    double pitch(int what);
    void set_pitch(int what, double pitch);

    // In a large empty place the sounds that echo come back from the walls, once and so many seconds later (echo.h). With 0 seconds none does.
    void set_echo(double seconds, double gain);
    void set_echoes(int sound, bool echoes);

    // While the program is in the background: silence, and time stands still. All voices go on afterwards.
    void sleep() { output_.asleep.store(true, std::memory_order_relaxed); }
    void wake() { output_.asleep.store(false, std::memory_order_relaxed); }

    // The next frames for the device, left and right in turns, within -1 to 1 or as 16 bit numbers.
    void mix(float* stereo, int frames) { output_.mix(stereo, frames); }
    void mix(int16_t* stereo, int frames) { output_.mix(stereo, frames); }
    // Lets time pass without a device. Never while a device calls mix().
    void advance(double seconds);

private:
    friend class SoundLink;
    // What the game's thread knows about a voice. The sound thread has its Voice in the same place.
    struct Booking {
        int number = 0;       // 0 while the place is free
        uint32_t serial = 0;  // see SoundOrder
        int sound = 0;
        const Sound* source = nullptr;
        double priority = 0;
        int64_t start = 0;    // the frame where it began or jumped to
        Glide gain;
        float pitch = 1;
        bool heard = true;
    };

    // The decoders for all files with the same setup.
    struct Decoders {
        std::vector<uint8_t> setup;
        std::vector<std::unique_ptr<VorbisStream>> streams;  // for voices
        std::unique_ptr<VorbisStream> ahead;                 // makes the samples of short sounds
    };

    Sound* sound(int number);
    int find_decoders(const std::vector<uint8_t>& setup, const VorbisFile& file);
    VorbisStream* take_stream(const Sound& sound);
    void prepare_samples(Sound& sound);

    struct Music {
        std::vector<uint8_t> bytes;
        Sound sound;
        std::unique_ptr<VorbisStream> stream;
        std::atomic<bool> released{false};
    };
    int begin_voice(Sound* source, int number, double priority, bool loops, double gain, double start, double pitch, double side, VorbisStream* music);
    bool plays(int slot);
    bool is_meant(int slot, int what);
    int make_room(double priority);
    void stop_slot(int slot);
    uint64_t step(const Booking& booking) const;

    int64_t now();
    void change(Glide& known, Glide* heard, double gain, double milliseconds);
    void send_gain(Glide* glide, double gain, double milliseconds);
    void send(const SoundOrder& order);
    void send(SoundOrder::Kind kind, int slot);
    void send_waiting();

#if defined(__3DS__)
    size_t sample_bytes_left_ = 2 * 1024 * 1024;
#endif
    std::deque<Sound> sounds_;  // they never move
    std::vector<Decoders> decoders_;
    std::unique_ptr<Music> music_[2];  // the current song and one whose stop may still be in the queue
    Booking bookings_[kVoices];
    Glide groups_[SoundOutput::kGroups], master_;
    int next_voice_ = kFirstVoice;
    uint32_t next_serial_ = 1;
    int64_t time_ = 0;          // in frames of the mixer
    double owed_ = 0;           // part of a frame that advance() still has to let pass
    std::deque<SoundOrder> waiting_;  // for room in the queue, if the game does very much at once
    SoundOutput output_;
#if defined(__EMSCRIPTEN__)
    std::unique_ptr<SoundLink> worklet_;
    SoundLink::Reports reports_;
#endif
};

}  // namespace beyond
