// How long loading takes, and how much of a core the mixer needs for a device that plays 48000 frames a second and asks for
// 480 of them at once.
//
//   test_sound_speed [LIST]     with the game's sounds, else with tones. tests/sound_compare.py writes the list
#include <algorithm>
#include <ctime>
#include <memory>

#include "core/base64.h"
#include "sound/mixer.h"
#include "sound_tone.h"
#include "sound_tools.h"

using namespace beyond;

namespace {

constexpr int kFrames = 480;

// Seconds of work of this thread, so that other programs hardly disturb.
double now() {
    timespec time;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time);
    return double(time.tv_sec) + 1e-9 * double(time.tv_nsec);
}

// Mixes 10 seconds of sound, `rounds` times. Says how much of a core the fastest round took, and its slowest call.
void measure(const char* what, Mixer& mixer, int rounds = 7) {
    static int16_t stereo[2 * kFrames];
    double best = 1e9, slowest = 0;
    for (int round = 0; round < rounds; round++) {
        double all = 0, longest = 0;
        for (int i = 0; i < 1000; i++) {
            const double before = now();
            mixer.mix(stereo, kFrames);
            const double took = now() - before;
            all += took;
            longest = std::max(longest, took);
        }
        if (all < best) best = all, slowest = longest;
    }
    printf("%-46s %6.3f %% of a core, slowest call %6.1f us\n", what, best * 10, slowest * 1e6);
}

}  // namespace

int main(int count, char** arguments) {
    std::vector<GameSound> sounds = read_sounds(count > 1 ? arguments[1] : nullptr);
    if (sounds.empty()) {
        GameSound sound;
        for (int i = 0; i < 40; i++) {
            sound.file = i % 2 ? wav_file(tone(200 + 20 * i, 30000, 0.1)) : from_base64(kToneFile);
            sound.group = i ? 1 : 2;
            sound.channels = 1;
            sounds.push_back(sound);
        }
    }
    auto mixer = std::make_unique<Mixer>(48000);
    const double start = now();
    int number = 0;
    for (const GameSound& sound : sounds) mixer->load(number++, view(sound.file), sound.volume, sound.group);
    printf("%-46s %6.3f ms\n", "loading all sounds", (now() - start) * 1e3);
    std::vector<int> effects;
    int music = -1;
    for (int i = 0; i < int(sounds.size()); i++) {
        const GameSound& sound = sounds[size_t(i)];
        if (sound.group != 2 && mixer->length(i) < 6) effects.push_back(i);
        if (sound.group == 2 && (music < 0 || (sound.channels == 2 && mixer->length(i) > mixer->length(music)))) music = i;
    }
    auto play = [&](int voices, int first) {
        for (int i = 0; i < voices; i++) mixer->play(effects[size_t(first + i) % effects.size()], 1, true, 0.2);
    };

    measure("nothing", *mixer);
    play(20, 0);
    measure("20 effects, the first 10 seconds", *mixer, 1);
    measure("20 effects", *mixer);
    mixer->play(music, 1, true, 0.5);
    measure("20 effects and one piece of music", *mixer);
    mixer->stop_all();
    mixer->play(music, 1, true, 0.5);
    measure("one piece of music", *mixer);
    mixer->set_master_gain(0);
    measure("the same, silent", *mixer);
    mixer->set_master_gain(1);
    mixer->stop_all();
    play(kVoices, 0);
    measure("128 effects, the first 10 seconds", *mixer, 1);
    measure("128 effects", *mixer);
    mixer->set_pitch(effects[0], 1.1);
    for (int effect : effects) mixer->set_pitch(effect, 1.1);
    measure("128 effects with another pitch", *mixer);
    return 0;
}
