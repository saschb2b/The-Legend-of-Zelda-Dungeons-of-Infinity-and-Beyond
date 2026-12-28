// Where something polished shows a lamp, and how a spark comes and goes there (view/gleam.h).
#include <algorithm>
#include <cmath>

#include "system_checks.h"
#include "view/gleam.h"

using namespace beyond;

namespace {

float length(const Gleam::Way& way) { return std::sqrt(way.across * way.across + way.down * way.down + way.ahead * way.ahead); }

void test_place() {
    const Gleam::Way before = Gleam::mirrored({0, 0, 1});
    check(std::fabs(before.across) < 0.001f && std::fabs(before.down) < 0.001f && before.ahead > 0.999f, "a light behind the eye is seen in the middle");
    const float half = std::sqrt(0.5f);
    const Gleam::Way beside = Gleam::mirrored({1, 0, 0});
    check(std::fabs(beside.across - half) < 0.001f && std::fabs(beside.ahead - half) < 0.001f, "one at its right side is seen half way there");
    bool is_whole = true, is_on_its_side = true, is_seen = true;
    for (int i = 0; i < 360; i += 5) {
        for (float ahead = -1; ahead <= 1; ahead += 0.1f) {
            const float turn = static_cast<float>(i) / 57.29578f, wide = std::sqrt(std::max(1 - ahead * ahead, 0.0f));
            const Gleam::Way lamp{wide * std::cos(turn), wide * std::sin(turn), ahead}, place = Gleam::mirrored(lamp);
            is_whole = is_whole && std::fabs(length(place) - 1) < 0.001f;
            is_on_its_side = is_on_its_side && place.across * lamp.across + place.down * lamp.down >= 0;
            is_seen = is_seen && place.ahead > 0;
        }
    }
    check(is_whole, "every place is on the round");
    check(is_on_its_side, "and on the side of its lamp");
    check(is_seen, "and the eye sees it, also when the lamp stands behind the thing");
    check(std::fabs(length(Gleam::kDrawn) - 1) < 0.005f, "the place that the game draws is on the round, too");
}

void test_time() {
    check(Gleam::bright(0) <= 0 && Gleam::bright(1) <= 0 && Gleam::rays(0) <= 0, "it begins and ends as nothing");
    float most = 0, longest = 0, leap = 0;
    int opens = -1;
    for (int step = 1; step <= Gleam::kLasts; step++) {
        const float part = static_cast<float>(step) / Gleam::kLasts, before = static_cast<float>(step - 1) / Gleam::kLasts;
        most = std::max(most, Gleam::bright(part));
        longest = std::max(longest, Gleam::rays(part));
        if (opens < 0 && Gleam::bright(part) > 0.95f) opens = step;
        if (step > 6) leap = std::max(leap, std::fabs(Gleam::bright(part) - Gleam::bright(before)));
        check(Gleam::rays(part) <= 1 && Gleam::bright(part) <= 1, "it never has more than all of it");
        if (step <= 2) check(Gleam::bright(part) > Gleam::rays(part), "first the light swells, then its rays run out");
    }
    check(most > 0.95f && longest > 0.95f, "once it has all of it");
    check(opens >= 3 && opens <= 5, "after some four steps");
    check(leap < 0.2f, "and it goes softly");
}

void test_beats() {
    int large = 0, small = 0, none = 0;
    bool is_varied = false, is_small_after = true;
    float last = 0;
    for (int64_t number = 0; number < 500; number++) {
        const Gleam::Beat beat = Gleam::beat(number, 100123), again = Gleam::beat(number, 100123);
        check(std::fabs(beat.size - again.size) < 0.0001f && std::fabs(beat.turn - again.turn) < 0.0001f, "the same beat is the same spark in every picture");
        check(beat.size >= 0 && beat.size <= 1 && std::fabs(beat.turn) < 0.38f, "no spark is larger than the largest, and all are only a little turned");
        if (beat.size > 0.8f) {
            large++;
            is_varied = is_varied || std::fabs(beat.size - last) > 0.03f;
            last = beat.size;
            is_small_after = is_small_after && Gleam::beat(number + 1, 100123).size < 0.6f;
        } else if (beat.size > 0) {
            small++;
        } else {
            none++;
        }
    }
    check(large == 100, "in five beats there is one large spark");
    check(small >= 130 && small <= 170, "and one or two small ones");
    check(none > 200, "and then it rests");
    check(is_varied && is_small_after, "no two are alike, and a small one follows a large one");
    int differ = 0;
    for (int64_t number = 0; number < 50; number++) differ += std::fabs(Gleam::beat(number, 7).turn - Gleam::beat(number, 8).turn) > 0.01f;
    check(differ > 15, "two things beside each other do not flash alike");
}

}  // namespace

int main() {
    test_place();
    test_time();
    test_beats();
    return result();
}
