// What comes back from the walls (sound/echo.h): once, at the right moment, softer and duller, only of the sounds that shall, and without it nothing is different.
#include <algorithm>
#include <cmath>
#include <deque>

#include "sound/mixer.h"
#include "sound_tone.h"
#include "sound_tools.h"

using namespace beyond;

namespace {

Failures failures;
void check(bool good, const std::string& what) { failures.check(good, what); }

constexpr double kLater = 0.16;
constexpr int kDelay = static_cast<int>(kLater * kMixRate), kLong = 2000;  // frames of the echo's way, and of the tone

// A tone that begins at once, and what is heard of it on the left
struct Place {
    std::deque<std::vector<uint8_t>> files;
    Mixer mixer{kMixRate};
    int add(double hertz) {
        files.push_back(wav_file(tone(hertz, kLong, 0.5)));
        mixer.load(static_cast<int>(files.size()) - 1, view(files.back()), 1, 0);
        return static_cast<int>(files.size()) - 1;
    }
    std::vector<float> hear(int frames, int at_once) {
        std::vector<float> stereo(static_cast<size_t>(2 * at_once)), left;
        while (static_cast<int>(left.size()) < frames) {
            mixer.mix(stereo.data(), at_once);
            for (int i = 0; i < at_once; i++) left.push_back(stereo[static_cast<size_t>(2 * i)]);
        }
        return left;
    }
};

double loudest(const std::vector<float>& sound, int from, int until) {
    double most = 0;
    for (int i = from; i < until; i++) most = std::max(most, std::fabs(static_cast<double>(sound[static_cast<size_t>(i)])));
    return most;
}

std::vector<float> play(double hertz, double seconds, bool echoes, int at_once = 480) {
    Place place;
    const int sound = place.add(hertz);
    place.mixer.set_echo(seconds, 0.5);
    place.mixer.set_echoes(sound, echoes);
    place.mixer.play(sound, 1, false);
    return place.hear(20000, at_once);
}

}  // namespace

int main() {
    const std::vector<float> plain = play(400, 0, true), other = play(400, kLater, false), back = play(400, kLater, true), high = play(4000, kLater, true);
    check(plain == other, "a sound that has none is the same where there is an echo");
    check(std::equal(plain.begin(), plain.begin() + kDelay - 10, back.begin()), "until the echo comes nothing is different");
    check(loudest(plain, 0, kLong) > 0.45 && loudest(plain, kLong + 200, 20000) == 0, "without it a tone is over when it is over");
    check(loudest(back, kLong + 200, kDelay - 10) == 0, "between the two it is quiet");
    const double low = loudest(back, kDelay, kDelay + kLong), hiss = loudest(high, kDelay, kDelay + kLong);
    check(low > 0.12 && low < 0.24, "it comes back, and softer: " + std::to_string(low));
    check(hiss < low / 3, "stone keeps the high tones: " + std::to_string(hiss));
    check(loudest(back, kDelay + kLong + 1500, 20000) == 0, "it comes only once");
    const std::vector<float> pieces = play(400, kLater, true, 97);
    double most = 0;
    for (size_t i = 0; i < 20000; i++) most = std::max(most, std::fabs(static_cast<double>(pieces[i] - back[i])));
    check(most < 1e-5, "it does not matter how many frames a device takes at once: " + std::to_string(most));

    // Where the way becomes longer or the echo ends, what is already under way still comes, and at its own time.
    Place place;
    const int sound = place.add(400);
    place.mixer.set_echo(kLater, 0.5), place.mixer.set_echoes(sound, true);
    place.mixer.play(sound, 1, false);
    std::vector<float> heard = place.hear(4800, 480);
    place.mixer.set_echo(0, 0);
    place.mixer.play(sound, 1, false);
    const std::vector<float> rest = place.hear(15200, 480);
    heard.insert(heard.end(), rest.begin(), rest.end());
    check(loudest(heard, kDelay, kDelay + kLong) > 0.12 && loudest(heard, kDelay + kLong + 1500, 20000) == 0, "after its end only what is under way still comes");
    std::printf("%d wrong\n", failures.count);
    return failures.count > 0;
}
