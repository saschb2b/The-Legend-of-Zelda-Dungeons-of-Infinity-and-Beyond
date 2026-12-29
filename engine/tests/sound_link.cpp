// The same orders on this side of the message port and the other, including a change before a
// sound's first start and a step with more orders than fit in the ring at once.
#include "sound/link.h"
#include "sound/mixer.h"
#include "sound_tools.h"

using namespace beyond;

int main() {
    Failures failures;
    const auto file = wav_file(tone(329, 5000, 0.6));
    Mixer game, speaker;
    SoundLink page, worklet;
    game.load(5, view(file), 0.75, 2);
    const auto play = [&](int blocks) {
        const Bytes message = page.take(game, true);
        if (message.size) worklet.give(speaker, message);
        for (int i = 0; i < blocks; ++i) {
            float here[256], there[256];
            game.mix(here, 128);
            speaker.mix(there, 128);
            failures.check(!memcmp(here, there, sizeof(here)), "different stereo samples");
            SoundLink::Reports a, b;
            SoundLink::report(game, a);
            SoundLink::report(speaker, b);
            failures.check(a == b, "different reports");
        }
        return message.size;
    };
    game.set_gain(5, 0.5, 70);
    game.set_echoes(5, true);
    game.set_echo(0.06, 0.4);
    failures.check(play(4) < file.size(), "a gain sent the file");
    const int first = game.play(5, 1, true, 0.4, 0, 1.1, -0.5);
    failures.check(play(50) >= file.size(), "the first start did not send the file");
    failures.check(play(1) == 0, "an empty step sent a message");
    game.pause(first);
    game.set_pitch(first, 1.5);
    game.set_heard(first, false, 4);
    game.set_gain(first, 0.7);
    game.set_group_gain(2, 0.6, 30);
    game.set_master_gain(0.7, 100);
    game.set_echoes(5, false);
    play(3);
    game.set_position(first, 0.05);
    game.resume(first);
    game.set_heard(first, true, 10);
    const int next = game.play(5, 1, false);
    failures.check(play(20) < file.size(), "a second start sent the file again");
    game.sleep();
    play(5);
    game.wake();
    for (int i = 0; i < 1300; ++i) game.set_gain(5, 0.5 + 0.1 * (i % 3));
    worklet.give(speaker, page.take(game));
    game.set_gain(5, 0.5);  // the last of the 1300 changes, all at the same instant
    play(40);
    failures.check(!game.is_playing(next), "the second voice did not end");
    game.stop(first);
    play(5);
    // A real page receives the reports instead of mixing locally. If the device goes away, SDL
    // resumes the loop at the last position, including a pause that began on the other side.
    const int loop = game.play(5, 1, true);
    worklet.give(speaker, page.take(game));
    float stereo[256];
    SoundLink::Reports reports;
    speaker.mix(stereo, 128);
    SoundLink::report(speaker, reports);
    SoundLink::receive(game, reports);
    failures.check(game.position(loop) > 0, "no position came back");
    game.pause(loop);
    worklet.give(speaker, page.take(game));
    speaker.mix(stereo, 128);
    SoundLink::report(speaker, reports);
    SoundLink::receive(game, reports);
    const double paused = game.position(loop);
    page.return_to_device(game);
    game.mix(stereo, 128);
    failures.check(game.position(loop) == paused, "a paused voice moved when the device changed");
    game.resume(loop);
    for (int i = 0; i < 50; ++i) game.mix(stereo, 128);
    failures.check(game.is_playing(loop) && game.position(loop) != paused, "the loop did not resume");
    printf("%d failures\n", failures.count);
    return failures.count ? 1 : 0;
}
