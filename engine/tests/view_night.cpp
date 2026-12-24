// The night in front of the castle: the moon behind travelling clouds, and lightning (view/night.h).
#include <algorithm>
#include <cmath>
#include <vector>

#include "system_checks.h"
#include "view/night.h"

using namespace beyond;

namespace {

constexpr int kRound = 100000;  // pictures until the time begins anew
constexpr int kSecond = 60;

void test_clouds() {
    float highest = -9, lowest = 9, quickest = 0, last = Night::sky(0);
    for (int step = 1; step <= kRound; step++) {
        const float now = Night::sky(static_cast<float>(step % kRound));
        quickest = std::max(quickest, std::fabs(now - last));
        highest = std::max(highest, now);
        lowest = std::min(lowest, now);
        last = now;
    }
    check(highest > 0.3f && lowest < -1.6f, "the clouds open and close");
    check(quickest < 0.01f, "that goes slowly, also where the time begins anew");
}

void test_moon() {
    float brightest = 0, darkest = 1, quickest = 0, steepest = 0;
    int hidden = 0, open = 0, count = 0;
    for (int step = 0; step < kRound; step += 50) {
        const float time = static_cast<float>(step), sky = Night::sky(time), next = static_cast<float>((step + 1) % kRound), sky_then = Night::sky(next);
        for (float y = 0; y < 512; y += 64) {
            for (float x = 0; x < 256; x += 32) {
                const float here = Night::moon(x, y, time, sky);
                brightest = std::max(brightest, here);
                darkest = std::min(darkest, here);
                quickest = std::max(quickest, std::fabs(Night::moon(x, y, next, sky_then) - here));
                steepest = std::max(steepest, std::fabs(Night::moon(x + 1, y, time, sky) - here));
                hidden += here < 0.1f;
                open += here > 0.9f;
                count++;
            }
        }
    }
    check(darkest == 0 && brightest == 1, "the moon is hidden here and shines there");
    check(open * 8 > count && hidden * 5 > count, "both often enough that one sees it change");
    check(quickest < 0.05f, "no shadow of a cloud jumps");
    check(steepest < 0.06f, "none has a hard edge");
}

// What one sees around a stroke that lasts so many steps.
std::vector<Night> strike(Night& night, int before, int lasts, int after) {
    std::vector<Night> seen;
    const auto note = [&](int wait, bool strikes) {
        night.update(wait, strikes);
        seen.push_back(night);
    };
    for (int wait = before; wait > 0; wait--) note(wait, false);
    for (int step = 0; step < lasts; step++) note(before, true);
    for (int step = 0; step < after; step++) note(1000 - step, false);
    return seen;
}

void test_lightning() {
    constexpr int kBefore = 90, kLasts = 2, kEnd = kBefore + kLasts, kAfter = 5 * kSecond;
    Night night;
    const std::vector<Night> seen = strike(night, kBefore, kLasts, kAfter);
    const auto at = [&](int step) -> const Night& { return seen[static_cast<std::size_t>(step)]; };
    bool as_long = true, calm = true, warns = false, brightest = true, adapts = true, hidden = true;
    float flares = 0;
    int gone = 0, darkest = 0;
    for (int step = 0; step < static_cast<int>(seen.size()); step++) {
        const Night& now = at(step);
        as_long = as_long && now.strikes() == (step >= kBefore && step < kEnd);
        if (step < kBefore - 40) calm = calm && now.glow() == 0 && now.eye() == 1 && now.calm() == 1;
        if (step < kBefore) warns = warns || now.glow() > 0.5f;
        if (step < kEnd) continue;
        brightest = brightest && now.flash() < 0.6f;
        if (step > kEnd) flares = std::max(flares, now.flash() - at(step - 1).flash());
        if (now.flash() > 0) gone = step + 1 - kEnd;
        if (now.eye() < at(kEnd + darkest).eye()) darkest = step - kEnd;
        if (step > kEnd + kSecond / 2) adapts = adapts && now.eye() >= at(step - 1).eye() && now.calm() >= at(step - 1).calm();
        hidden = hidden && (now.flash() == 0 || now.calm() == 0);
    }
    check(as_long, "it strikes as long as the game has its stroke, not a step more");
    check(calm && warns, "it flickers behind the clouds shortly before");
    check(at(kBefore - 1).glow() < 0.15f && at(kBefore - 1).flash() == 0, "and is dark again when it comes");
    check(brightest && gone > kSecond / 4 && gone < kSecond / 2, "then it is much weaker, and gone after a third of a second");
    check(flares > 0.05f && flares < 0.20f, "it flares up once more, but only a little");
    check(at(kEnd + 10).glow() > 0.35f && at(kEnd + 20).glow() > at(kEnd + 20).flash() + 0.15f, "the clouds keep it longer");
    check(hidden && at(kEnd + gone).calm() < 0.01f, "the moon is not there before it is gone, so nobody sees the shadows turn");
    check(darkest > kSecond / 5 && darkest < kSecond / 2 && at(kEnd + darkest).eye() < 0.8f, "one is blinded when it is gone");
    check(adapts && at(kEnd + 3 * kSecond / 2).eye() > 0.95f && seen.back().eye() > 0.999f, "and gets used to the dark within a second");
    check(seen.back().glow() < 0.001f && seen.back().calm() == 1, "nothing is left of it");
    check(seen.back().strokes() == 1, "it counts as one");
    check(strike(night, 30, 1, 1).back().strokes() == 2, "and the next one as another");

    // Two shortly after each other: the second is as bright as the first one.
    Night twice;
    strike(twice, 0, 1, 4);
    twice.update(50, true);
    check(twice.flash() == 1 && twice.eye() == 1 && twice.strokes() == 2, "one that follows at once is as bright");
    twice.clear();
    check(twice.flash() == 0 && twice.glow() == 0 && twice.eye() == 1 && twice.strokes() == 0, "elsewhere there is none");

    // The game is not waiting for one.
    Night quiet;
    for (int step = 0; step < kSecond; step++) quiet.update(-1, false);
    check(quiet.glow() == 0 && quiet.flash() == 0, "without a stroke to come nothing flickers");
}

// A slow computer that draws every third step sees the same light in it.
void test_slow_pictures() {
    Night every, third;
    every.update(-1, true);
    third.update(-1, true);
    bool same = true;
    for (int step = 0; step < 2 * kSecond; step += 3) {
        for (int i = 0; i < 3; i++) every.update(-1, false);
        third.update(-1, false, 3);
        same = same && every.flash() == third.flash() && every.glow() == third.glow() && every.eye() == third.eye() && every.calm() == third.calm();
    }
    check(same && third.calm() == 1, "with fewer pictures the light of a stroke is gone as soon");
}

// What one sees of it through the windows of the castle.
void test_far_lightning() {
    constexpr int kAll = 100000;  // the shaders count the time up to this
    int strokes = 0, dark = 0;
    float fastest = 0, most = 0, least = 1;
    for (int step = 1; step <= kAll; step++) {
        const float now = Night::far(static_cast<float>(step % kAll)), before = Night::far(static_cast<float>(step - 1));
        fastest = std::max(fastest, std::fabs(now - before));
        most = std::max(most, now);
        least = std::min(least, now);
        dark += now == 0;
        strokes += now > 0 && before == 0;
    }
    check(least == 0 && most > 0.95f && most <= 1, "it goes from nothing to all of it");
    check(fastest < 0.05f, "it swells and fades, also where the time begins again: nothing flickers");
    check(strokes > kAll / (kSecond * 60) && strokes < 3 * kAll / (kSecond * 60), "about twice a minute");
    check(dark > kAll * 8 / 10, "and most of the time there is none");
}

}  // namespace

int main() {
    test_clouds();
    test_moon();
    test_lightning();
    test_slow_pictures();
    test_far_lightning();
    return result();
}
