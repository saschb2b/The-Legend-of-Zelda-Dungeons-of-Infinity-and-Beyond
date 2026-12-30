// One thread mixes like a sound device while the other one starts, changes and stops thousands of voices like a game.
// The sound thread must not allocate memory. Build it with -fsanitize=thread to find out whether both ever touch the same
// data at once, and with -DBEYOND_CHECKS=ON for wrong memory.
//
//   test_sound_threads [LIST]     with the game's sounds as well. tests/sound_compare.py writes the list
#include <algorithm>
#include <atomic>
#include <memory>
#include <thread>

#include "core/base64.h"
#include "sound/mixer.h"
#include "sound_tone.h"
#include "sound_tools.h"

#if defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
#define SANITIZER
#endif
#endif
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define SANITIZER
#endif

namespace {

thread_local bool is_sound_thread = false;
std::atomic<int> allocations{0};  // of the sound thread

}  // namespace

#if defined(__GLIBC__) && !defined(SANITIZER)
constexpr bool kCounts = true;
extern "C" void* __libc_malloc(size_t);
extern "C" void* __libc_calloc(size_t, size_t);
extern "C" void* __libc_realloc(void*, size_t);
extern "C" void __libc_free(void*);
extern "C" void* malloc(size_t size) { return allocations += is_sound_thread, __libc_malloc(size); }
extern "C" void* calloc(size_t count, size_t size) { return allocations += is_sound_thread, __libc_calloc(count, size); }
extern "C" void* realloc(void* old, size_t size) { return allocations += is_sound_thread, __libc_realloc(old, size); }
extern "C" void free(void* old) { allocations += is_sound_thread, __libc_free(old); }
#else
constexpr bool kCounts = false;
#endif

using namespace beyond;

int main(int count, char** arguments) {
    Failures failures;
    const std::vector<uint8_t> ogg = from_base64(kToneFile);
    const std::vector<uint8_t> blip = wav_file(tone(700, 1000, 0.4)), wide = wav_file(tone(300, 6000, 0.4), 2, 32000);
    const std::vector<GameSound> game = read_sounds(count > 1 ? arguments[1] : nullptr);
    std::vector<Bytes> files{view(blip), view(wide), view(ogg)};
    for (const GameSound& sound : game) files.push_back(view(sound.file));
    // The same file under many numbers, so that something is always decoded for the first time.
    while (files.size() < 600) files.push_back(view(ogg));

    auto mixer = std::make_unique<Mixer>(48000);
    for (size_t i = 0; i < files.size(); i++) mixer->load(int(i), files[i], 0.8, int(i % 3));
    const int own = int(files.size());  // the sound of one voice that has to play all the time, whatever happens to others
    mixer->load(own, view(ogg), 0.1, 3);

    std::atomic<bool> done{false};
    std::atomic<int64_t> mixed{0};
    std::atomic<float> loudest{0};
    std::thread device([&] {
        is_sound_thread = true;
        void* volatile something = malloc(50);  // the watch has to see this
        free(something);
        const bool watched = allocations.exchange(0) == 2;
        static float stereo[2 * 1000];
        static int16_t whole[2 * 1000];
        TestDice dice{99};
        while (!done) {
            const int frames = int(1 + dice.below(1000));
            if (dice.below(3)) mixer->mix(stereo, frames);
            else mixer->mix(whole, frames);
            for (int i = 0; i < 2 * frames; i++)
                if (!(std::fabs(stereo[i]) <= loudest)) loudest = std::fabs(stereo[i]);
            mixed += frames;
            if (dice.below(4) == 0) std::this_thread::yield();
        }
        is_sound_thread = false;
        failures.check(watched || !kCounts, "nobody watches the memory");
    });

    TestDice dice;
    int lasting = mixer->play(own, 9, true), highest = lasting;
    std::vector<int> voices{1000000};
    for (int i = 0; i < 60000; i++) {
        const int voice = voices[voices.size() - 1 - dice.below(std::min<size_t>(voices.size(), 60))];
        const int what = dice.below(8) ? voice : int(dice.below(files.size()));
        switch (dice.below(14)) {
            case 0: case 1: case 2: case 3: {
                const int sound = int(dice.below(files.size()));
                const double priority = double(dice.below(3)), start = dice.below(3) ? 0 : 0.05;
                const bool loops = dice.below(4) == 0;
                const int64_t before = mixed;
                const int begun = mixer->play(sound, priority, loops, 0.1, start);
                if (begun < 0) break;
                failures.check(begun > highest, "a new voice has an old number");
                voices.push_back(highest = begun);
                // It may have ended already, if the device was that fast. Its last call is perhaps not counted yet.
                const bool plays = mixer->is_playing(begun);
                const double passed = double(mixed - before + 1100) / 48000;
                failures.check(plays || (!loops && passed > mixer->length(sound) - start), "a new voice does not play");
                break;
            }
            case 4: case 5:
                mixer->stop(what);
                failures.check(!mixer->is_playing(what), "a voice plays after its stop");
                break;
            case 6: mixer->pause(what); break;
            case 7: mixer->resume(what); break;
            case 8: mixer->set_gain(what, double(dice.below(10)) / 10, double(dice.below(100))); break;
            case 9: mixer->set_position(what, double(dice.below(100)) / 100); break;
            case 10: mixer->set_pitch(voice, 0.5 + double(dice.below(100)) / 60); break;
            case 11: failures.check(mixer->position(what) >= 0 && mixer->gain(what) >= 0, "a voice is nowhere"); break;
            case 12: dice.below(20) ? mixer->wake() : mixer->sleep(); break;
            case 13: mixer->set_group_gain(int(dice.below(3)), double(dice.below(10)) / 10, 20); break;
        }
        failures.check(mixer->is_playing(lasting), "a voice ends that nobody has stopped");
        if (dice.below(1000) == 0) mixer->stop_all(), lasting = mixer->play(own, 9, true);
        if (i % 20) continue;
        const int64_t before = mixed;  // now and then the device has to come, however slow it is
        while (mixed == before) std::this_thread::yield();
    }

    // Reload while the device is still taking the previous song's fade. Destruction belongs to this thread too.
    mixer->wake();
    mixer->stop_all();
    for (int i = 0; i < 20; ++i) {
        const int64_t before = mixed;
        while (mixed < before + 2000) std::this_thread::yield();
        const int voice = mixer->play_music(i % 2 ? wide : ogg, 2);
        failures.check(voice >= Mixer::kFirstVoice, "a local song did not start");
        const int64_t playing = mixed;
        while (mixed < playing + 1000) std::this_thread::yield();
        mixer->stop(voice);
    }

    // Afterwards everything still works: voices last as long as their sound, half a second, and then they end.
    mixer->wake();
    mixer->stop_all();
    lasting = mixer->play(own, 9, true);
    voices.clear();
    const int64_t start = mixed;
    for (int i = 0; i < 100; i++) voices.push_back(mixer->play(2, 1, false));
    int64_t passed = 0;
    for (size_t left = voices.size(); left > 0 && passed < 48000 * 20; std::this_thread::yield()) {
        left = size_t(std::count_if(voices.begin(), voices.end(), [&](int voice) { return mixer->is_playing(voice); }));
        passed = mixed - start;
        failures.check(left == voices.size() || double(passed + 1100) / 48000 > mixer->length(2), "a voice ends too early");
    }
    failures.check(passed < 48000 * 20 && mixer->is_playing(lasting), "the wrong voices end");
    done = true;
    device.join();

    failures.check(loudest <= 1, "too loud, " + std::to_string(loudest));
    failures.check(allocations == 0, "the sound thread allocates memory, " + std::to_string(allocations) + " times");
    printf("%d voices during %.0f seconds of sound, %s, %d failures\n", highest - 399999, double(mixed) / 48000,
           kCounts ? "memory was watched" : "memory was not watched", failures.count);
    return failures.count ? 1 : 0;
}
