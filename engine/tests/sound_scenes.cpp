// Plays scenes with the game's sounds like the game does, for a device with 48000 frames a second, and writes them as WAV
// files to listen to. Every scene is also added up a second time as simply as possible, frame by frame from what ffmpeg
// decoded. A click, a wrong pitch, a wrong gain or an overflow would be a difference between both.
//
//   test_sound_scenes LIST FOLDER     tests/sound_compare.py writes the list
#include <algorithm>
#include <memory>

#include "sound/link.h"
#include "sound/mixer.h"
#include "sound_tools.h"

using namespace beyond;

namespace {

constexpr int kRate = 48000;
constexpr int kFade = 220;  // frames at 44100 a second, in which a voice goes away or comes back
constexpr int64_t kNever = INT64_MAX / 2;
constexpr double kPi = 3.141592653589793;

Failures failures;
bool capture = false;  // --orders: compare with the worklet in tests/platforms/speaker.mjs

struct Truth {
    GameSound file;
    std::vector<float> samples;  // the channels in turns
    double at(int64_t frame, int side) const { return samples[size_t(frame * file.channels + side % file.channels)]; }
};

// One voice of the simple sum. Times count in frames of the mixer from the beginning of the scene.
struct Simple {
    const Truth* sound;
    int64_t begin, frame;  // from when on, and with which frame of the sound
    bool loops, fades_in;
    double gain;
    int64_t end = kNever;                    // it fades out from then on
    int64_t change = kNever, way = 1;        // when the gain begins to change, and for how long
    double next = 0;
};

class Scene {
public:
    explicit Scene(const std::vector<Truth>& sounds) : sounds_(sounds) {
        for (size_t i = 0; i < sounds.size(); i++) {
            const GameSound& sound = sounds[i].file;
            mixer_.load(int(i), view(sound.file), sound.volume, sound.group);
        }
        // The time of the mixer is the position of a silent voice of the longest sound.
        int longest = 0;
        for (size_t i = 0; i < sounds.size(); i++)
            if (mixer_.length(int(i)) > mixer_.length(longest)) longest = int(i);
        clock_ = mixer_.play(longest, 100, false, 0);
    }

    int play(int sound, bool loops, double gain, double start = 0) {
        const int voice = mixer_.play(sound, 1, loops, gain, start);
        const int64_t frame = std::llround(start * 44100);
        const Truth& truth = sounds_[size_t(sound)];
        simple_.push_back({&truth, time(), frame, loops, frame > 0, gain * truth.file.volume});
        voices_.push_back(voice);
        if (frame == 0) return int(voices_.size()) - 1;
        // In the middle of an Ogg file it takes some time to find the place. After that the position tells when it began.
        const int64_t before = time();
        wait(0.2);
        const int64_t passed = std::llround(mixer_.position(voice) * 44100) - frame, all = simple_.back().sound->file.frames;
        simple_.back().begin = time() - (passed + all) % all;
        failures.check(simple_.back().begin - before < 44100 * 0.12, "a voice starts late");
        return int(voices_.size()) - 1;
    }
    void stop(int voice) {
        mixer_.stop(voices_[size_t(voice)]);
        simple_[size_t(voice)].end = time();
    }
    void pause(int voice) {
        mixer_.pause(voices_[size_t(voice)]);
        simple_[size_t(voice)].end = time();
    }
    int resume(int voice) {  // it goes on where it was silent
        mixer_.resume(voices_[size_t(voice)]);
        Simple rest = simple_[size_t(voice)];
        rest.frame += rest.end + kFade - rest.begin;
        rest.begin = time();
        rest.end = kNever;
        rest.fades_in = true;
        simple_.push_back(rest);
        voices_.push_back(voices_[size_t(voice)]);
        return int(voices_.size()) - 1;
    }
    void set_gain(int voice, double gain, double milliseconds) {
        mixer_.set_gain(voices_[size_t(voice)], gain, milliseconds);
        Simple& simple = simple_[size_t(voice)];
        simple.change = time();
        simple.way = std::max<int64_t>(int64_t(milliseconds * 44.1), simple.begin < time() ? kFade : 1);
        simple.next = gain * simple.sound->file.volume;
    }
    void wait(double seconds) {
        for (int i = 0; i < seconds * 100; i++) {
            if (capture) {
                const Bytes message = link_.take(mixer_, true);
                const uint32_t size = uint32_t(message.size);
                append(&size, sizeof(size));
                if (size) append(message.data, size);
            }
            heard_.resize(heard_.size() + 2 * 480);
            float* stereo = &heard_[heard_.size() - 2 * 480];
            mixer_.mix(stereo, 480);
            if (capture) {
                append(stereo, 2 * 480 * sizeof(float));
                SoundLink::Reports reports;
                SoundLink::report(mixer_, reports);
                append(reports.data(), sizeof(reports));
            }
        }
    }

    // Compares both sums. `most` is the largest difference that is right, `click` the largest jump of the difference.
    void finish(const std::string& name, const std::string& folder, double most, double click) {
        if (capture) {
            failures.check(write_file(folder + "/" + name + ".orders", orders_), "writing orders");
            return;
        }
        std::vector<int16_t> whole(heard_.size());
        for (size_t i = 0; i < whole.size(); i++) whole[i] = int16_t(std::lround(heard_[i] * 32767));
        write_file(folder + "/" + name + ".wav", wav_file(whole, 2, kRate));

        const std::vector<double> right = expected();
        double largest = 0, jump = 0, squares = 0, all = 0, peak = 0, before[2] = {};
        size_t where = 0;
        for (size_t i = 0; i < heard_.size(); i++) {
            const double difference = heard_[i] - right[i];
            if (std::fabs(difference) > largest) largest = std::fabs(difference), where = i / 2;
            jump = std::max(jump, std::fabs(difference - before[i % 2]));
            before[i % 2] = difference;
            squares += difference * difference;
            all += right[i] * right[i];
            peak = std::max(peak, std::fabs(double(heard_[i])));
        }
        const double quiet = 10 * std::log10((squares + 1e-20) / (all + 1e-20));
        printf("%-10s %5.1f s, peak %.3f, difference %.5f at %.2f s, %.0f dB below the sound, jumps %.5f\n", name.c_str(),
               double(heard_.size()) / 2 / kRate, peak, largest, double(where) / kRate, -quiet, jump);
        failures.check(peak <= 1 && peak > 0.1, name + " is too loud or silent");
        failures.check(largest < most, name + " differs");
        failures.check(jump < click, name + " clicks");
    }

private:
    int64_t time() { return std::llround(mixer_.position(clock_) * 44100); }

    // The jump between two frames of a sound that is steeper than the 8 frames before and behind it. -1 is before the sound,
    // `frames` behind it, where everything is silent if it does not loop.
    static double hidden(const Simple& voice, int64_t next, int side) {
        const int64_t frames = voice.sound->file.frames;
        auto at = [&](int64_t frame) {
            if (voice.loops && next > 0) return voice.sound->at((frame + frames) % frames, side);
            return frame < 0 || frame >= frames ? 0 : voice.sound->at(frame, side);
        };
        double steep = 0;
        for (int i = 1; i < 8; i++) {
            steep = std::max(steep, std::fabs(at(next - i) - at(next - i - 1)));
            steep = std::max(steep, std::fabs(at(next + i) - at(next + i - 1)));
        }
        const double jump = at(next - 1) - at(next);
        return std::copysign(std::max(std::fabs(jump) - steep, 0.0), jump);
    }

    void add(const Simple& voice, std::vector<double>& sum) const {
        const int64_t frames = voice.sound->file.frames, count = int64_t(sum.size() / 2);
        double ease[2] = {};
        int64_t eased = INT64_MIN / 2;
        for (int64_t time = voice.begin, frame = voice.frame; time < count; time++, frame++) {
            const double out = 1 - double(std::max<int64_t>(time - voice.end, 0)) / kFade;
            if (out <= 0) break;
            const double in = voice.fades_in ? std::min(1.0, double(time - voice.begin) / kFade) : 1;
            const double way = std::clamp(double(time - voice.change) / double(voice.way), 0.0, 1.0);
            const double gain = (voice.gain + (voice.next - voice.gain) * (time < voice.change ? 0 : way)) * in * out;
            const bool ends = !voice.loops && frame == frames;
            if (frame == 0 || ends || (voice.loops && frame % frames == 0)) {
                for (int side = 0; side < 2; side++) ease[side] = hidden(voice, frame, side) * gain;
                eased = time;
            }
            for (int side = 0; side < 2; side++) {
                double& to = sum[size_t(2 * time + side)];
                if (time - eased < 128) to += ease[side] * (1 - double(time - eased) / 128);
                if (voice.loops || frame < frames) to += voice.sound->at(frame % frames, side) * gain;
            }
            if (!voice.loops && frame > frames + 128) break;
        }
    }

    // The simple sum at the rate of the device, through a long filter, with loud places bent.
    std::vector<double> expected() const {
        std::vector<double> sum((heard_.size() / 2 * 44100 / kRate + 200) * 2);
        for (const Simple& voice : simple_) add(voice, sum);
        constexpr int kSide = 64, kUp = 160, kDown = 147;
        std::vector<double> weights(kUp * 2 * kSide);
        for (int place = 0; place < kUp; place++)
            for (int i = 0; i < 2 * kSide; i++) {
                const double x = i - kSide + 1 - double(place) / kUp;
                const double window = 0.5 + 0.5 * std::cos(kPi * x / kSide);
                weights[size_t(place * 2 * kSide + i)] = (x == 0 ? 1 : std::sin(kPi * x) / (kPi * x)) * window;
            }
        std::vector<double> made(heard_.size());
        for (int64_t i = 0; i < int64_t(made.size() / 2); i++)
            for (int64_t side = 0; side < 2; side++) {
                double value = 0;
                for (int64_t k = 0; k < 2 * kSide; k++) {
                    const int64_t frame = i * kDown / kUp + k - kSide + 1;
                    if (frame >= 0) value += sum[size_t(2 * frame + side)] * weights[size_t(i * kDown % kUp * 2 * kSide + k)];
                }
                const double size = std::fabs(value), over = std::max(size - 0.8, 0.0);
                made[size_t(2 * i + side)] = std::copysign(std::min(size, 0.8) + over / (1 + over / 0.2), value);
            }
        return made;
    }

    void append(const void* data, size_t size) {
        const auto* bytes = static_cast<const uint8_t*>(data);
        orders_.insert(orders_.end(), bytes, bytes + size);
    }
    SoundLink link_;
    std::vector<uint8_t> orders_;
    const std::vector<Truth>& sounds_;
    Mixer mixer_{kRate};
    int clock_ = 0;
    std::vector<int> voices_;      // numbers of the mixer
    std::vector<Simple> simple_;   // the same voices
    std::vector<float> heard_;
};

}  // namespace

int main(int count, char** arguments) {
    if (count < 3) {
        printf("no list of the game's sounds, nothing to play\n");
        return 0;
    }
    const std::string folder = arguments[2];
    capture = count > 3 && std::string(arguments[3]) == "--orders";
    std::vector<Truth> sounds;
    std::vector<int> effects, music;
    for (GameSound& file : read_sounds(arguments[1])) {
        Truth sound{file, {}};
        if (!capture) {
            sound.samples = read_floats(file.truth);
            sound.samples.resize(size_t(file.frames * file.channels));
        }
        (file.group == 2 ? music : effects).push_back(int(sounds.size()));
        sounds.push_back(std::move(sound));
    }
    auto number = [&](const char* name) {
        for (size_t i = 0; i < sounds.size(); i++)
            if (sounds[i].file.name == name) return int(i);
        failures.check(false, std::string("there is no ") + name);
        return 0;
    };

    {  // Every effect over music, first as they are decoded, then from their samples.
        Scene scene(sounds);
        scene.play(number("Music_Dungeon1_Main"), true, 0.4);
        for (int round = 0; round < 2; round++)
            for (int effect : effects) {
                const int voice = scene.play(effect, false, 0.4);
                scene.wait(0.05);
                if (sounds[size_t(effect)].file.frames > 44100 * 5) scene.stop(voice);
            }
        scene.wait(1);
        scene.finish("effects", folder, 0.02, 0.01);
    }
    {  // The end and the beginning of every loop.
        Scene scene(sounds);
        for (int piece : music) {
            const int voice = scene.play(piece, true, 0.7, std::max(0.0, sounds[size_t(piece)].file.frames / 44100.0 - 0.4));
            scene.wait(0.8);
            scene.stop(voice);
            scene.wait(0.05);
        }
        scene.finish("loops", folder, 0.02, 0.01);
    }
    {  // What the game does with music.
        Scene scene(sounds);
        int voice = scene.play(number("Music_Title_Main"), true, 1);
        scene.set_gain(voice, 0, 0);
        scene.wait(0.05);
        scene.stop(voice);
        voice = scene.play(number("Music_Village_Main"), true, 0.8, 3);
        scene.wait(1);
        scene.set_gain(voice, 0.2, 700);
        scene.wait(1);
        scene.pause(voice);
        scene.wait(0.5);
        voice = scene.resume(voice);
        scene.wait(1);
        const int other = scene.play(number("Music_Boss_Main"), true, 0.5);
        scene.stop(voice);
        scene.wait(1.5);
        scene.set_gain(other, 0, 1000);
        scene.wait(1.2);
        scene.finish("music", folder, 0.02, 0.01);
    }
    {  // Far too much at once.
        Scene scene(sounds);
        for (int i = 0; i < 100; i++) scene.play(effects[size_t(i)], false, 1);
        scene.wait(2);
        scene.finish("loud", folder, 0.02, 0.03);
    }
    printf("%d failures\n", failures.count);
    return failures.count ? 1 : 0;
}
