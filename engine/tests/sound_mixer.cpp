// Tries the mixer with tones: numbers, times, gains, pitches and rates, and that nothing ever clicks. Needs no files.
#include <algorithm>
#include <memory>

#include "core/base64.h"
#include "sound/mixer.h"
#include "sound_tone.h"
#include "sound_tools.h"

using namespace beyond;

namespace {

Failures failures;

constexpr double kStep = 1.0 / 60;

void check(bool good, const std::string& what) { failures.check(good, what); }

void near(double value, double right, double most, const std::string& what) {
    check(std::fabs(value - right) <= most, what + " is " + std::to_string(value) + ", not " + std::to_string(right));
}

// A mixer whose sounds all come from here. It has them until the end, as the mixer needs.
struct Sounds {
    std::deque<std::vector<uint8_t>> files;
    Mixer mixer;

    explicit Sounds(int rate = kMixRate) : mixer(rate) {}
    int add(std::vector<uint8_t> file, double volume = 1, int group = 0) {
        files.push_back(std::move(file));
        mixer.load(int(files.size()) - 1, view(files.back()), volume, group);
        return int(files.size()) - 1;
    }
    // What comes out in the next frames, only the left side.
    std::vector<float> left(int frames, int at_once = 480) {
        std::vector<float> stereo(size_t(2 * at_once)), left;
        for (int count; frames > 0; frames -= count) {
            count = std::min(at_once, frames);
            mixer.mix(stereo.data(), count);
            for (int i = 0; i < count; i++) left.push_back(stereo[size_t(2 * i)]);
        }
        return left;
    }
};

// How much a sound differs from a pure tone that slowly changes its loudness: 0 for one that does not, the height of the jump
// for one that jumps.
double roughness(const std::vector<float>& sound, double hertz, int rate = kMixRate) {
    const double both = 2 * std::cos(6.283185307179586 * hertz / rate);
    double most = 0;
    for (size_t i = 2; i < sound.size(); i++) most = std::max(most, std::fabs(sound[i] - both * sound[i - 1] + sound[i - 2]));
    return most;
}

// How loud a tone is in a sound, and how loud everything else, both as the height of a wave.
struct Tone {
    double loudness, rest;
};
Tone measure(const std::vector<float>& sound, size_t from, double hertz, int rate) {
    const double turn = 6.283185307179586 * hertz / rate;
    const size_t count = size_t(std::floor(double(sound.size() - from) * hertz / rate) * rate / hertz);  // whole waves
    double sine = 0, cosine = 0;
    for (size_t i = 0; i < count; i++) {
        sine += sound[from + i] * std::sin(turn * double(i)) * 2 / double(count);
        cosine += sound[from + i] * std::cos(turn * double(i)) * 2 / double(count);
    }
    double squares = 0;
    for (size_t i = 0; i < count; i++) {
        const double rest = sound[from + i] - sine * std::sin(turn * double(i)) - cosine * std::cos(turn * double(i));
        squares += rest * rest;
    }
    return {std::hypot(sine, cosine), std::sqrt(2 * squares / double(count))};
}

double loudest(const std::vector<float>& sound) {
    double most = 0;
    for (float sample : sound) most = std::max(most, double(std::fabs(sample)));
    return most;
}

void try_numbers() {
    Sounds sounds;
    Mixer& mixer = sounds.mixer;
    check(mixer.play(0, 1, false) == -1, "a sound that does not exist plays");
    const int tone_one = sounds.add(wav_file(tone(441, 4410, 0.5)));
    const int tone_two = sounds.add(wav_file(tone(441, 4410, 0.5), 2));
    std::vector<uint8_t> file = wav_file({1, 2, 3});
    file.erase(file.begin() + 12, file.begin() + 36);  // the part that tells the format
    const int broken = sounds.add(file);
    const int empty = sounds.add({});
    check(mixer.play(broken, 1, false) == -1 && mixer.play(empty, 1, true) == -1, "a broken sound plays");
    check(mixer.play(-4, 1, false) == -1 && mixer.play(4, 1, false) == -1, "a wrong number plays");
    near(mixer.length(tone_one), 0.1, 1e-12, "length");
    near(mixer.length(tone_two), 0.05, 1e-12, "length in two channels");

    const int a = mixer.play(tone_one, 1, false), b = mixer.play(tone_one, 1, false), c = mixer.play(tone_two, 1, true);
    check(a == 400000 && b == 400001 && c == 400002, "voices do not count up from 400000");
    near(mixer.length(c), 0.05, 1e-12, "length of a voice");
    mixer.stop(a);
    check(!mixer.is_playing(a) && mixer.is_playing(b) && mixer.is_playing(tone_one), "stopping one voice");
    check(mixer.play(tone_one, 1, false) == 400003, "a voice gets the number of another one");
    mixer.stop(tone_one);
    check(!mixer.is_playing(b) && !mixer.is_playing(tone_one) && mixer.is_playing(tone_two), "stopping a sound");
    mixer.stop_all();
    check(!mixer.is_playing(tone_two) && !mixer.is_playing(c), "stopping all");
    for (int nobody : {a, 399999, -1, -4, 1000000}) {
        mixer.stop(nobody), mixer.pause(nobody), mixer.resume(nobody), mixer.set_gain(nobody, 1), mixer.set_pitch(nobody, 1);
        mixer.set_position(nobody, 0);
        check(mixer.gain(nobody) == 0 && mixer.position(nobody) == 0 && mixer.length(nobody) == 0, "nobody has a gain");
    }
}

// The time of voices when it runs with the steps of the game.
void try_steps() {
    Sounds sounds;
    Mixer& mixer = sounds.mixer;
    const int sound = sounds.add(wav_file(tone(441, 4410, 0.5)));  // 6 steps
    auto steps = [&](int voice) {
        int count = 0;
        for (; mixer.is_playing(voice) && count < 1000; count++) mixer.advance(kStep);
        return count;
    };
    check(steps(mixer.play(sound, 1, false)) == 6, "a voice of 6 steps");
    check(steps(mixer.play(sound, 1, false, 0)) == 6, "a silent voice of 6 steps");
    check(steps(mixer.play(sound, 1, false, 1, 0.05)) == 3, "a voice that starts in the middle");
    check(steps(mixer.play(sound, 1, false, 1, 7)) == 1, "a voice that starts behind its end");
    check(steps(mixer.play(sound, 1, false, 1, 0, 2)) == 3, "a voice of double speed");
    check(steps(mixer.play(sound, 1, false, 1, 0, 0.5)) == 12, "a voice of half speed");
    check(steps(mixer.play(sound, 1, true)) == 1000, "a voice that loops");
    mixer.stop_all();

    const int voice = mixer.play(sound, 1, false);
    mixer.advance(2 * kStep);
    near(mixer.position(voice), 2 * kStep, 1e-9, "position");
    mixer.pause(voice);
    for (int i = 0; i < 100; i++) mixer.advance(kStep);
    check(mixer.is_playing(voice), "a voice that is paused does not play");
    near(mixer.position(voice), 2 * kStep, 1e-9, "position while paused");
    mixer.resume(sound);
    check(steps(voice) == 4, "a voice after its pause");

    const int other = mixer.play(sound, 1, true);
    mixer.set_position(other, 0.09);
    near(mixer.position(other), 0.09, 1e-9, "position after a jump, at once");
    mixer.advance(kStep);
    near(mixer.position(other), 0.09 + kStep - 0.1, 1e-9, "position in the second round");
    mixer.set_pitch(other, 0.5);
    mixer.advance(kStep);
    near(mixer.position(other), 0.09 + 1.5 * kStep - 0.1, 1e-4, "position at another pitch");
    mixer.set_pitch(sound, 4);
    mixer.advance(kStep);
    near(mixer.position(other), 0.09 + 3.5 * kStep - 0.1, 1e-4, "position with the pitch of the sound");
    check(mixer.pitch(other) == 0.5 && mixer.pitch(sound) == 4, "pitches");
}

void try_room() {
    Sounds sounds;
    Mixer& mixer = sounds.mixer;
    const int sound = sounds.add(wav_file(tone(441, 44100, 0.5)));
    std::vector<int> voices;
    for (int i = 0; i < kVoices; i++) voices.push_back(mixer.play(sound, i == 70 ? 3 : i == 50 || i == 40 ? 4 : 5, true));
    check(mixer.play(sound, 2, true) == -1, "a voice that is less important than all others plays");
    auto gone = [&](int priority, int which) {
        const int voice = mixer.play(sound, priority, true);
        check(mixer.is_playing(voice), "there is no room for a voice");
        int wrong = 0;
        for (int i = 0; i < kVoices; i++) wrong += mixer.is_playing(voices[size_t(i)]) == (i == which);
        check(wrong == 0, "the wrong voice makes room");
        voices[size_t(which)] = voice;
    };
    gone(5, 70);
    gone(9, 40);
    gone(9, 50);
    gone(5, 0);
    gone(5, 1);
    mixer.stop(voices[90]);
    const int last = mixer.play(sound, 1, true);
    check(mixer.is_playing(last), "a free place is not used");
    check(mixer.play(sound, 0, true) == -1 && mixer.play(sound, 1, true) > last && !mixer.is_playing(last), "the last place");
}

void try_gains() {
    Sounds sounds;
    Mixer& mixer = sounds.mixer;
    const int sound = sounds.add(wav_file(tone(441, 44100, 0.5)), 0.7, 2);
    near(mixer.gain(sound), 0.7, 1e-6, "volume of a sound");
    check(mixer.master_gain() == 1 && mixer.group_gain(2) == 1 && mixer.group_gain(77) == 0, "gains at the start");
    const int voice = mixer.play(sound, 1, true, 0.5);
    near(mixer.gain(voice), 0.5, 1e-6, "gain of a voice");
    mixer.set_gain(voice, 1, 100);
    near(mixer.gain(voice), 0.5, 1e-6, "gain at the beginning of its way");
    for (int i = 0; i < 3; i++) mixer.advance(kStep);
    near(mixer.gain(voice), 0.75, 1e-6, "gain half way");
    mixer.set_gain(voice, 0, 50);
    for (int i = 0; i < 2; i++) mixer.advance(kStep);
    near(mixer.gain(voice), 0.25, 1e-6, "gain on its way back");
    mixer.advance(kStep);
    check(mixer.gain(voice) == 0, "gain at its end is not 0");
    // A way that is ordered anew in every step gets slower and slower.
    mixer.set_gain(sound, 1);
    for (int i = 0; i < 6; i++) {
        mixer.set_gain(sound, 0, 100);
        mixer.advance(kStep);
    }
    near(mixer.gain(sound), std::pow(5.0 / 6, 6), 1e-5, "gain that begins its way in every step");
    mixer.set_group_gain(2, 0.25, 100), mixer.set_master_gain(3), mixer.set_group_gain(77, 1), mixer.set_group_gain(-1, 1);
    mixer.advance(kStep);
    near(mixer.group_gain(2), 1 - 0.75 / 6, 1e-6, "gain of a group");
    near(mixer.master_gain(), 3, 1e-6, "gain of the master");
    mixer.set_gain(voice, -1);
    check(mixer.gain(voice) == 0, "a gain below 0");
}

// A voice that sounds only where the friend is: a script is told the same, but nobody hears it.
void try_far() {
    Sounds sounds;
    Mixer& mixer = sounds.mixer;
    const int sound = sounds.add(wav_file(tone(441, 44100, 0.5)));
    const int far = mixer.play(sound, 1, true, 0.5);
    mixer.set_heard(far, false);
    mixer.set_gain(far, 1, 100);
    sounds.left(3000);
    near(mixer.gain(far), 0.5 + 0.5 * 3000 / 4410, 1e-6, "gain of a voice that is far away, on its way");
    sounds.left(3000);
    check(mixer.gain(far) == 1 && mixer.is_playing(far), "a voice that is far away does not go on");
    check(loudest(sounds.left(3000)) == 0, "a voice that is far away is heard");
    mixer.set_heard(far, true, 100);
    near(measure(sounds.left(2205), 2000, 441, kMixRate).loudness, 0.24, 0.02, "loudness half way");
    sounds.left(3000);
    near(measure(sounds.left(4410), 0, 441, kMixRate).loudness, 0.5, 0.003, "loudness of a voice that is near again");
    mixer.set_heard(far, false), mixer.stop(far), sounds.left(3000);
    mixer.play(sound, 1, true);
    check(loudest(sounds.left(3000)) > 0.49, "a new voice in the place of one that was far away is not heard");
}

// What comes out is what went in, times the gains.
void try_sums() {
    Sounds sounds;
    Mixer& mixer = sounds.mixer;
    std::vector<int16_t> one = tone(300, 5000, 0.3), two = tone(500, 5000, 0.4), both;
    for (size_t i = 0; i < one.size(); i++) both.push_back(two[i]), both.push_back(one[i]);
    const int left = sounds.add(wav_file(one), 0.5, 1), right = sounds.add(wav_file(both, 2), 0.8, 2);
    mixer.set_group_gain(1, 0.5), mixer.set_master_gain(0.5);
    mixer.play(left, 1, false, 0.7);
    mixer.play(right, 1, false);
    std::vector<float> stereo(2 * 6000);
    for (int i = 0; i < 6000; i += 500) mixer.mix(&stereo[size_t(2 * i)], 500);
    double most = 0;
    for (size_t i = 0; i < 6000; i++)
        for (size_t c = 0; c < 2; c++) {
            const double first = i < 5000 ? one[i] / 32768.0 * 0.5 * 0.5 * 0.5 * 0.7 : 0;
            const double second = i < 5000 ? both[2 * i + c] / 32768.0 * 0.8 * 0.5 : 0;
            if (i < 5000 || i > 5000 + kEase) most = std::max(most, std::fabs(stereo[2 * i + c] - first - second));
        }
    near(most, 0, 1e-6, "difference between a sum and the right one");

    // Whole numbers are the same, whatever the size of the pieces.
    Sounds other;
    const int again = other.add(wav_file(both, 2), 0.8, 2);
    other.mixer.set_master_gain(0.5);
    mixer.play(right, 1, true);
    other.mixer.play(again, 1, true);
    std::vector<int16_t> whole(2 * 6000);
    for (int i = 0; i < 6000; i += 1000) mixer.mix(&stereo[size_t(2 * i)], 1000), other.mixer.mix(&whole[size_t(2 * i)], 1000);
    int differ = 0;
    for (size_t i = 0; i < whole.size(); i++) differ += whole[i] != std::lround(stereo[i] * 32767);
    check(differ == 0, std::to_string(differ) + " whole numbers differ from the floats");
}

// Everything that a game can do in the middle of a loud tone.
void try_clicks(const std::vector<uint8_t>& file, const std::string& kind) {
    constexpr double kTone = 441, kSmooth = 0.012;  // of a tone that is half as loud as possible
    Sounds sounds;
    Mixer& mixer = sounds.mixer;
    const int sound = sounds.add(file);
    std::vector<float> heard(2);
    auto smooth = [&](const char* what, bool silent = false, int frames = 3000) {
        heard.erase(heard.begin(), heard.end() - 2);  // the jump could come right after what was heard before
        for (float sample : sounds.left(frames)) heard.push_back(sample);
        const double most = roughness(heard, kTone);
        check(most < kSmooth, kind + ": " + what + " clicks, " + std::to_string(most));
        const double end = loudest({heard.end() - 200, heard.end()});
        check(silent ? end == 0 : end > 0.1, kind + ": after " + what + " the tone is " + std::to_string(end));
    };
    int voice = mixer.play(sound, 1, true, 1, 0.0105);  // begins near the top of a wave
    smooth("a start in the middle");
    smooth("the way from round to round", false, 60000);
    mixer.pause(voice);
    smooth("a pause", true);
    mixer.resume(voice);
    smooth("the end of a pause");
    mixer.set_position(voice, 0.2331);
    smooth("a jump");
    mixer.set_gain(voice, 0.3);
    smooth("a lower gain");
    mixer.set_gain(voice, 0);
    smooth("silence", true);
    mixer.set_master_gain(0.9), mixer.set_gain(voice, 1);
    smooth("the end of silence");
    mixer.set_gain(sound, 0.6, 30);
    smooth("a slow change");
    mixer.set_heard(voice, false);
    smooth("the way to where only the friend is", true);
    mixer.set_heard(voice, true);
    smooth("the way back");
    mixer.set_pitch(voice, 1.0001);
    smooth("another pitch");
    mixer.set_pitch(voice, 1);
    smooth("the old pitch");
    mixer.sleep();
    smooth("sleep", true);
    const double before = mixer.position(voice);
    sounds.left(3000);
    check(mixer.position(voice) == before && mixer.is_playing(voice), kind + ": time does not stand still during sleep");
    mixer.wake();
    smooth("waking up");
    mixer.stop(voice);
    smooth("a stop", true);
    mixer.play(sound, 1, true, 1, 0.0105);
    smooth("a new voice", false, 777);
    mixer.stop(sound), mixer.play(sound, 1, true, 1, 0.0031);
    smooth("a stop and a start");
    for (int i = 0; i < 200; i++) mixer.stop(mixer.play(sound, 1, true, 1, 0.0031));
    smooth("voices that stop before they are heard");
    mixer.stop_all();
    smooth("the end of all", true);
}

// Sounds that begin and end at the top of a wave, once and in a loop whose end does not fit to its beginning.
void try_edges() {
    std::vector<int16_t> samples = tone(441, 5000, 0.5);
    samples.erase(samples.begin(), samples.begin() + 25);
    samples.resize(4501);
    for (int rate : {44100, 48000}) {
        Sounds sounds(rate);
        const int sound = sounds.add(wav_file(samples));
        for (bool loops : {false, true}) {
            sounds.mixer.play(sound, 1, loops);
            std::vector<float> heard(2);
            for (float sample : sounds.left(12000)) heard.push_back(sample);
            const double most = roughness(heard, 441, rate);
            check(most < 0.03, std::string("a loud ") + (loops ? "loop" : "end") + " clicks, " + std::to_string(most));
            check((loudest({heard.end() - 200, heard.end()}) == 0) == !loops, "a loud sound does not end");
        }
    }
}

// The left channel stays on the left side, at any rate and pitch.
void try_sides() {
    std::vector<int16_t> left_only;
    for (int16_t sample : tone(441, 22000, 0.5)) left_only.push_back(sample), left_only.push_back(0);
    for (int rate : {44100, 48000})
        for (double pitch : {1.0, 1.3}) {
            Sounds sounds(rate);
            sounds.mixer.play(sounds.add(wav_file(left_only, 2)), 1, true, 1, 0, pitch);
            std::vector<float> stereo(2 * 5000);
            sounds.mixer.mix(stereo.data(), 5000);
            double left = 0, right = 0;
            for (size_t i = 0; i < stereo.size(); i += 2) left += std::fabs(stereo[i]), right += std::fabs(stereo[i + 1]);
            check(left > 1000 && right == 0, "the sides are mixed up");
        }
}

// What is heard from a place beside him: the ear that is away from it hears less, and the other one no more than before.
void try_places() {
    constexpr int kFrames = 5000;
    const std::vector<uint8_t> file = wav_file(tone(441, 22000, 0.5));
    const auto loudness = [&](double side) {
        Sounds sounds;
        sounds.mixer.play(sounds.add(file), 1, true, 1, 0, 1, side);
        std::vector<float> stereo(2 * kFrames);
        sounds.mixer.mix(stereo.data(), kFrames);
        double left = 0, right = 0;
        for (size_t i = 0; i < stereo.size(); i += 2) left += std::fabs(stereo[i]), right += std::fabs(stereo[i + 1]);
        return std::pair(left, right);
    };
    const auto [left, right] = loudness(0);
    check(left > 1000 && left == right, "the middle is not in the middle");
    for (double side : {-1.0, -0.5, 0.25, 1.0}) {
        const auto [here, there] = loudness(side);
        near(here / left, side > 0 ? 1 - side : 1, 1e-3, "the left ear");
        near(there / right, side < 0 ? 1 + side : 1, 1e-3, "the right ear");
    }
    check(loudness(-7) == loudness(-1), "further than the side");
}

// Wherever a stream jumps to, it goes on as if it had come there by itself.
void try_jumps(const std::vector<uint8_t>& ogg) {
    VorbisFile file;
    std::vector<uint8_t> setup;
    check(read_vorbis_file(view(ogg), file, setup) == nullptr && file.frames == 22000, "the tone cannot be read");
    const auto stream = VorbisStream::make(file);
    stream->play(file);
    std::vector<float> straight(3 * 22000), piece(500);
    float* row[1] = {straight.data()};
    stream->read(0, 3 * 22000, row);
    check(std::equal(straight.begin(), straight.begin() + 22000, straight.begin() + 22000), "the second round is another one");
    int wrong = 0;
    TestDice dice;
    for (int i = 0; i < 2000; i++) {
        const int frame = int(dice.below(3 * 22000 - 500)), count = int(1 + dice.below(500));
        while (!stream->find(frame)) {}
        row[0] = piece.data();
        stream->read(frame, count, row);
        for (int k = 0; k < count; k++) wrong += std::fabs(piece[size_t(k)] - straight[size_t(frame + k)]) > 1e-6;
    }
    check(wrong == 0, std::to_string(wrong) + " frames are wrong after jumps");
}

// A device can have any rate. `rest` is what the file has besides the tone.
void try_rates(const std::vector<uint8_t>& file, const std::string& kind, double rest) {
    for (int rate : {8000, 11025, 16000, 22050, 32000, 44100, 48000, 88200, 96000, 192000}) {
        Sounds sounds(rate);
        const int sound = sounds.add(file);
        const int voice = sounds.mixer.play(sound, 1, true);
        std::vector<float> heard = sounds.left(rate, rate / 100);
        const Tone found = measure(heard, size_t(rate / 5), 441, rate);
        near(found.loudness, 0.5, 0.003, kind + " at " + std::to_string(rate) + ": the tone");
        near(found.rest, rest, 0.0005, kind + " at " + std::to_string(rate) + ": the rest");
        near(sounds.mixer.position(voice), std::fmod(1.0, 22000.0 / 44100), 0.002, "position at another rate");
    }
    // A sound can also have another rate or pitch than the mixer.
    for (double pitch : {0.25, 0.7, 1.0, 1.5, 2.0, 7.3}) {
        Sounds sounds(48000);
        const int sound = sounds.add(file);
        sounds.mixer.play(sound, 1, true, 1, 0, pitch);
        const Tone found = measure(sounds.left(48000), 9600, 441 * pitch, 48000);
        near(found.loudness, 0.5, pitch > 2 ? 0.05 : 0.004, kind + " with pitch " + std::to_string(pitch) + ": the tone");
        near(found.rest, rest, pitch > 2 ? 0.05 : 0.0005, kind + " with pitch " + std::to_string(pitch) + ": the rest");
    }
}

void try_loud_sums() {
    Sounds sounds;
    const int sound = sounds.add(wav_file(tone(441, 22000, 1)));
    for (int i = 0; i < 100; i++) sounds.mixer.play(sound, 1, true, 1, i * 0.00037);
    const std::vector<float> heard = sounds.left(44100);
    check(loudest(heard) <= 1, "a loud sum goes up to " + std::to_string(loudest(heard)));
    sounds.mixer.stop_all();
    sounds.left(1000);
    sounds.mixer.play(sound, 1, true, 0.79);
    near(measure(sounds.left(44100), 0, 441, kMixRate).rest, 0, 1e-4, "change of a sum that is not too loud");
    // More than the queue holds, and at the end all of it was done.
    for (int i = 0; i < 5000; i++) sounds.mixer.set_gain(sound, i % 2), sounds.mixer.play(sound, 1, true);
    sounds.mixer.stop_all();
    const int voice = sounds.mixer.play(sound, 1, true, 0.5);
    for (int i = 0; i < 50; i++) sounds.left(100), check(sounds.mixer.is_playing(voice), "a voice was lost");
    near(measure(sounds.left(44100), 0, 441, kMixRate).loudness, 0.5, 0.001, "loudness after thousands of orders");
}

// Replace the encoder comment of our tone with two loop marks, keeping the rest of the packets.
std::vector<uint8_t> with_loop(std::vector<uint8_t> file) {
    OggPage page;
    if (!page.read(view(file), 0) || !page.read(view(file), page.end)) return {};
    const size_t start = page.sizes + size_t(page.pieces);
    std::vector<uint8_t> tags{3, 'v', 'o', 'r', 'b', 'i', 's', 0, 0, 0, 0, 2, 0, 0, 0};
    for (const std::string mark : {"loopstart=9111", "LOOPLENGTH=6300"}) {
        tags.insert(tags.end(), {uint8_t(mark.size()), 0, 0, 0});
        tags.insert(tags.end(), mark.begin(), mark.end());
    }
    tags.push_back(1);
    file.erase(file.begin() + ptrdiff_t(start), file.begin() + ptrdiff_t(start + file[page.sizes]));
    file.insert(file.begin() + ptrdiff_t(start), tags.begin(), tags.end());
    file[page.sizes] = uint8_t(tags.size());
    if (!page.read(view(file), page.begin)) return {};
    uint32_t sum = 0;
    for (size_t i = page.begin; i < page.end; ++i) {
        if (i < page.begin + 22 || i >= page.begin + 26) sum ^= uint32_t(file[i]) << 24;
        for (int bit = 0; bit < 8; ++bit) sum = sum << 1 ^ (sum >> 31) * 0x04c11db7;
    }
    memcpy(file.data() + page.begin + 22, &sum, sizeof sum);
    return file;
}

// A song belongs to the player. Its bytes and decoder must outlive a stop that has not reached the sound thread yet.
void try_music(const std::vector<uint8_t>& ogg, const std::vector<uint8_t>& wav) {
    Sounds sounds;
    Mixer& mixer = sounds.mixer;
    check(music_header(view(wav).part(0, kMusicHeader)), "a WAV header was refused");
    check(music_header(view(ogg).part(0, kMusicHeader)), "a Vorbis header was refused");
    check(!music_header(view(ogg).part(0, 58)) && !music_header(view(wav).part(0, 24)), "a broken music header was accepted");
    auto unsupported = wav;
    unsupported[34] = 24;
    check(!music_header(view(unsupported)), "a 24-bit WAV was offered");
    const int first = mixer.play_music(wav, 2);
    check(first >= Mixer::kFirstVoice && mixer.is_playing(first), "music has no voice");
    near(mixer.length(first), 22000.0 / kMixRate, 1e-6, "length of local music");
    mixer.set_group_gain(2, 0.5);
    near(measure(sounds.left(44100), 1000, 441, kMixRate).loudness, 0.1875, 0.001, "the song loops at the music group's gain");
    mixer.pause(first);
    sounds.left(500);
    const double paused = mixer.position(first);
    sounds.left(400);
    near(mixer.position(first), paused, 1e-6, "paused music moved");
    mixer.resume(first);
    mixer.set_gain(first, 0);
    sounds.left(600);
    check(loudest(sounds.left(200)) == 0, "music did not mute");
    check(mixer.play_music({}, 2) == -1, "an empty song played");
    auto cut = wav;
    cut.pop_back();
    check(mixer.play_music(cut, 2) == -1, "an incomplete WAV played");
    cut = ogg;
    cut.pop_back();
    check(mixer.play_music(cut, 2) == -1, "an incomplete Ogg played");
    check(mixer.is_playing(first), "a bad file stopped the music");
    mixer.stop(first);
    const int second = mixer.play_music(ogg, 2);
    check(second > first && !mixer.is_playing(first), "a second song did not replace the first");
    check(mixer.play_music(wav, 2) == -1, "an unconsumed stop gave the bytes back");
    near(measure(sounds.left(44100), 1000, 441, kMixRate).loudness, 0.1875, 0.012, "looping Ogg music");
    mixer.stop_all();
    sounds.left(500);
    check(!mixer.is_playing(second) && loudest(sounds.left(200)) == 0, "the old song is still playing");
    const int marked = mixer.play_music(with_loop(ogg), 2);
    check(marked > second, "could not play music with loop marks");
    const auto heard = sounds.left(44100);
    near(measure(heard, 1000, 441, kMixRate).rest, 0, 0.012, "the loop marks broke the wave");
    near(measure(heard, 1000, 441, kMixRate).loudness, 0.1875, 0.012, "a marked loop went silent");
    near(mixer.position(marked), 12600.0 / kMixRate, 0.001, "a marked loop went back to the intro");
    mixer.stop(marked);
    mixer.advance(0);
    for (int i = 0; i < 12; ++i) {
        const int voice = mixer.play_music(i % 2 ? ogg : wav, 2);
        check(voice > second, "could not reload the music");
        mixer.advance(2);
        check(mixer.is_playing(voice), "the music ended without a device");
        mixer.stop(voice);
        mixer.advance(0);
    }
}

// Files with wrong bytes play something, or they are refused. Nothing may break, best seen with -DBEYOND_CHECKS=ON.
void try_damage(const std::vector<uint8_t>& ogg, const std::vector<uint8_t>& wav) {
    constexpr size_t kSound = 3513;  // where the headers of the Ogg file end
    int refused = 0;
    for (uint32_t round = 1; round <= 400; round++) {
        TestDice dice{round * 2654435761u};
        std::vector<uint8_t> file = round > 300 ? wav : ogg;
        const size_t from = round > 300 || round % 10 == 0 ? 0 : kSound, to = round > 300 ? 44 : file.size();
        for (size_t i = dice.below(5); i > 0; i--) file[from + dice.below(to - from)] = uint8_t(dice.roll());
        if (round % 5 == 0) file.resize(dice.below(file.size()));
        Sounds sounds;
        const int voice = sounds.mixer.play(sounds.add(file), 1, true);
        refused += voice < 0;
        for (int i = 0; i < 5; i++) {
            check(loudest(sounds.left(6000)) <= 1, "a damaged file is too loud");
            sounds.mixer.set_position(voice, double(dice.below(100)) / 200);
        }
    }
    check(refused > 50 && refused < 200, std::to_string(refused) + " of 400 damaged files are refused");
}

// Values that make no sense, in any order. Nothing may break, and the same calls give the same sound.
std::vector<float> play_anything(uint32_t seed, const std::vector<uint8_t>& ogg) {
    Sounds sounds(48000);
    Mixer& mixer = sounds.mixer;
    std::vector<int16_t> noise(2 * 777);
    TestDice dice{seed};
    for (int16_t& sample : noise) sample = int16_t(dice.roll());
    for (auto& file : {wav_file(noise, 2, 32000), ogg, wav_file({12345}), wav_file(tone(50, 9999, 1))}) sounds.add(file);
    std::vector<int> voices{0, 1, 2, 3};
    std::vector<float> heard;
    auto value = [&] {
        const double odd[] = {0, -1, 1, 0.5, 1e-300, 1e300, NAN, INFINITY, -INFINITY, 0.001, 50, 3.7};
        return dice.below(3) ? double(dice.below(1000)) / 500 : odd[dice.below(12)];
    };
    for (int i = 0; i < 3000; i++) {
        const int what = voices[voices.size() - 1 - dice.below(std::min<size_t>(voices.size(), 40))];
        switch (dice.below(12)) {
            case 0: case 1: {
                const int sound = int(dice.below(5));
                voices.push_back(mixer.play(sound, value(), dice.below(2), value(), value(), value(), value()));
                break;
            }
            case 2: mixer.stop(what); break;
            case 3: mixer.pause(what); break;
            case 4: mixer.resume(what); break;
            case 5: mixer.set_gain(what, value(), value() * 20); break;
            case 6: mixer.set_pitch(what, value()); break;
            case 7: mixer.set_position(what, value()); break;
            case 8: dice.below(4) ? mixer.set_master_gain(value()) : mixer.set_group_gain(0, value(), value()); break;
            case 9: dice.below(4) ? mixer.wake() : mixer.sleep(); break;
            case 10: mixer.advance(value() / 100); break;
            default: break;
        }
        if (dice.below(300) == 0) mixer.stop_all();
        for (float sample : sounds.left(int(dice.below(500)))) heard.push_back(sample);
        heard.push_back(float(mixer.gain(what) + mixer.pitch(what) + mixer.position(what) + mixer.is_playing(what)));
        if (!(mixer.position(what) >= 0 && mixer.position(what) < 1)) check(false, "a voice is nowhere");
    }
    return heard;
}

void try_anything(const std::vector<uint8_t>& ogg) {
    for (uint32_t seed = 1; seed <= 10; seed++) {
        const std::vector<float> heard = play_anything(seed, ogg);
        for (float sample : heard)
            if (!std::isfinite(sample)) check(false, "something is no number");
        check(heard == play_anything(seed, ogg), "the same calls give another sound");
    }
}

}  // namespace

int main() {
    const std::vector<uint8_t> ogg = from_base64(kToneFile), wav = wav_file(tone(441, 22000, 0.5));
    try_numbers();
    try_steps();
    try_room();
    try_gains();
    try_far();
    try_sums();
    try_clicks(wav, "WAV");
    try_clicks(ogg, "Ogg");
    try_edges();
    try_sides();
    try_places();
    try_jumps(ogg);
    try_rates(wav, "WAV", 0);
    try_rates(ogg, "Ogg", 0.0088);
    try_loud_sums();
    try_music(ogg, wav);
    printf("the next messages belong to files that are damaged on purpose\n");
    fflush(stdout);
    try_damage(ogg, wav);
    try_anything(ogg);
    printf("%d failures\n", failures.count);
    return failures.count ? 1 : 0;
}
