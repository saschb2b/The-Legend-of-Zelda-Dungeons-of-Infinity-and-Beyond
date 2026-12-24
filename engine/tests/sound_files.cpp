// Decodes every sound of the game and compares length and samples with what ffmpeg makes of them: from beginning to end,
// in a loop, after jumps, and through the mixer. tests/sound_compare.py writes the list that this needs.
//
//   test_sound_files LIST
#include <algorithm>
#include <memory>

#include "sound/mixer.h"
#include "sound_tools.h"

using namespace beyond;

namespace {

Failures failures;

struct Rows {
    std::vector<float> left, right;
    explicit Rows(int count) : left(size_t(count)), right(size_t(count)) {}
    float* const* at(int frame) {
        rows_[0] = left.data() + frame;
        rows_[1] = right.data() + frame;
        return rows_;
    }

private:
    float* rows_[2] = {};
};

// The largest difference between `count` frames in rows and the truth from `first` on, which starts over at its end.
double difference(Rows& rows, int count, const std::vector<float>& truth, int channels, int64_t first) {
    const int64_t frames = int64_t(truth.size()) / channels;
    double most = 0;
    for (int i = 0; i < count; i++)
        for (int c = 0; c < channels; c++) {
            const float mine = (c ? rows.right : rows.left)[size_t(i)];
            most = std::max(most, double(std::fabs(mine - truth[size_t((first + i) % frames * channels + c)])));
        }
    return most;
}

// A stream has to give the same as the truth, whatever the size of the pieces and wherever it jumps to.
double compare_stream(const Sound& sound, const std::vector<float>& truth, TestDice& dice) {
    const auto stream = VorbisStream::make(sound.vorbis);
    if (!failures.check(stream != nullptr, "opening the decoder")) return 1;
    stream->play(sound.vorbis);
    double most = 0;
    Rows rows(3000);
    for (int64_t frame = 0; frame < 2 * sound.frames + 5000;) {
        const int count = int(1 + dice.below(3000));
        stream->read(frame, count, rows.at(0));
        most = std::max(most, difference(rows, count, truth, sound.channels, frame));
        frame += count - int(dice.below(size_t(std::min(count, VorbisStream::kKept)) + 1));
    }
    for (int i = 0; i < 40; i++) {
        const int64_t frame = int64_t(dice.below(size_t(sound.frames * 3)));
        int calls = 1;
        while (!stream->find(frame) && calls < 200) calls++;
        failures.check(calls <= 20, "a jump takes " + std::to_string(calls) + " calls");
        const int count = int(1 + dice.below(3000));
        stream->read(frame, count, rows.at(0));
        most = std::max(most, difference(rows, count, truth, sound.channels, frame));
    }
    return most;
}

// The largest difference between a voice in the mixer and the truth. Its ends are left out: there the mixer hides jumps.
double compare_voice(Mixer& mixer, int number, const GameSound& sound, const std::vector<float>& truth) {
    const int frames = sound.frames;
    const int voice = mixer.play(number, 1, false, 0.5);
    std::vector<float> stereo(size_t(frames + 2000) * 2);
    double most = 0;
    int ended = -1;
    for (int frame = 0; frame < frames + 2000;) {
        const int count = std::min(441, frames + 2000 - frame);
        mixer.mix(&stereo[size_t(frame) * 2], count);
        frame += count;
        if (ended < 0 && !mixer.is_playing(voice)) ended = frame;
    }
    failures.check(ended >= frames && ended < frames + 441, sound.name + " ends at " + std::to_string(ended));
    for (int i = kEase; i < frames + 2000; i++)
        for (int c = 0; c < 2; c++) {
            const double right = i < frames ? truth[size_t(i * sound.channels + (sound.channels == 2 ? c : 0))] * 0.5 : 0;
            if (i < frames || i >= frames + kEase) most = std::max(most, std::fabs(stereo[size_t(i * 2 + c)] - right));
        }
    return most;
}

}  // namespace

int main(int count, char** arguments) {
    const std::vector<GameSound> sounds = read_sounds(count > 1 ? arguments[1] : nullptr);
    if (sounds.empty()) printf("no list of the game's sounds, nothing to compare\n");
    Mixer mixer(kMixRate);
    TestDice dice;
    double streams = 0, voices = 0;
    for (size_t i = 0; i < sounds.size(); i++) {
        const GameSound& expected = sounds[i];
        const std::vector<float> truth = read_floats(expected.truth);
        Sound sound;
        std::vector<uint8_t> setup;
        const char* wrong = read_sound(view(expected.file), sound, setup);
        if (!failures.check(!wrong, expected.name + ": " + (wrong ? wrong : ""))) continue;
        const bool same = sound.channels == expected.channels && sound.rate == expected.rate;
        failures.check(same, expected.name + " has another format");
        failures.check(sound.frames == expected.frames, expected.name + " has " + std::to_string(sound.frames) + " frames");
        if (!setup.empty()) {
            const double stream = compare_stream(sound, truth, dice);
            failures.check(stream < 1e-4, expected.name + " differs by " + std::to_string(stream));
            streams = std::max(streams, stream);
        }
        mixer.load(int(i), view(expected.file), 1, 0);
        const double seconds = double(expected.frames) / expected.rate;
        failures.check(std::fabs(mixer.length(int(i)) - seconds) < 1e-9, expected.name + " has a wrong length");
        const bool short_one = !setup.empty() && sound.is_short();
        for (int round = 0; round < (short_one ? 2 : 1); round++) {  // the second time from its samples
            const double voice = compare_voice(mixer, int(i), expected, truth);
            failures.check(voice < 1e-4, expected.name + " differs by " + std::to_string(voice) + " in the mixer");
            voices = std::max(voices, voice);
        }
    }
    printf("%zu sounds, largest difference %.7f as a stream, %.7f in the mixer\n", sounds.size(), streams, voices);
    printf("%d failures\n", failures.count);
    return failures.count ? 1 : 0;
}
