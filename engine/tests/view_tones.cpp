// The colours of the areas (view/tones.h): what is lighter stays lighter, what tells things apart still does, and some things keep their own.
#include <algorithm>
#include <cmath>

#include "system_checks.h"
#include "view/tones.h"

using namespace beyond;

namespace {

constexpr int kAreas = 14;
constexpr Colour kDrawn[] = {{1, 1, 1},          {0.5f, 0.5f, 0.5f},    {0.8f, 0.2f, 0.2f}, {0.2f, 0.7f, 0.3f}, {0.3f, 0.3f, 0.9f},
                             {0.9f, 0.7f, 0.2f}, {0.42f, 0.26f, 0.14f}, {0.3f, 0.6f, 0.6f}, {0.6f, 0.3f, 0.7f}, {0.1f, 0.1f, 0.15f}};

float grey_of(const Colour& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; }
float apart(const Colour& a, const Colour& b) { return std::max({std::fabs(a.red - b.red), std::fabs(a.green - b.green), std::fabs(a.blue - b.blue)}); }

template <typename Function>
void for_all_tones(Function use) {
    for (int floor = 1; floor < kAreas; floor++) use(tone_of(floor));
    use(tone_of_a_house());
}

void test_plain() {
    bool same = true;
    for (const Colour& colour : kDrawn) {
        for (int matter = 0; matter < Matter::kKinds; matter++) same = same && apart(toned(plain_tone(), colour, static_cast<Matter::Kind>(matter)), colour) == 0;
    }
    check(same, "the night before the castle keeps all colours");
}

void test_own_colours() {
    bool same = true;
    for_all_tones([&](const Tone& tone) {
        for (const Colour& colour : kDrawn) {
            for (const Matter::Kind matter : {Matter::kFigure, Matter::kArmour, Matter::kSlime, Matter::kFire, Matter::kGlass, Matter::kCrystal}) {
                same = same && apart(toned(tone, colour, matter), colour) < 0.001f;
            }
        }
    });
    check(same, "so do figures, flames, glass and crystals in every area");
}

void test_order() {
    bool rises = true, holds = true, calm = true;
    for_all_tones([&](const Tone& tone) {
        for (const Colour& colour : kDrawn) {
            float last = -1;
            for (int step = 1; step <= 20; step++) {
                const Colour now = toned(tone, colour * (static_cast<float>(step) / 20));
                rises = rises && grey_of(now) > last;
                last = grey_of(now);
            }
            // What is not pale keeps its hue however dark it is, so a shadow in a drawing is still one of the same thing.
            holds = holds && apart(toned(tone, colour * 0.2f) * 2, toned(tone, colour * 0.4f)) < 0.01f;
            const Colour full = toned(tone, colour);
            calm = calm && std::max({full.red, full.green, full.blue}) < 1.1f && std::min({full.red, full.green, full.blue}) >= -0.001f;
        }
    });
    check(rises, "what is lighter stays lighter");
    check(holds, "a darker one of the same colour stays the same colour");
    check(calm, "nothing gets lighter than white, nor darker than black");
}

void test_told_apart() {
    bool apart_from = true, quieter = true;
    for_all_tones([&](const Tone& tone) {
        const Colour red = toned(tone, {0.8f, 0.15f, 0.15f}), green = toned(tone, {0.15f, 0.7f, 0.15f}), blue = toned(tone, {0.2f, 0.25f, 0.9f}), yellow = toned(tone, {0.9f, 0.75f, 0.15f});
        for (const Colour& other : {green, blue, yellow}) apart_from = apart_from && apart(red, other) > 0.2f;
        apart_from = apart_from && apart(green, blue) > 0.2f && apart(green, yellow) > 0.12f && apart(blue, yellow) > 0.2f;
        const auto full = [](const Colour& one) { return std::max({one.red, one.green, one.blue}) - std::min({one.red, one.green, one.blue}); };
        quieter = quieter && full(blue) < 0.7f && full(green) < 0.55f;
    });
    check(apart_from, "red, green, blue and yellow are told apart in every area");
    check(quieter, "but loud paint is quieter there");
}

}  // namespace

int main() {
    test_plain();
    test_own_colours();
    test_order();
    test_told_apart();
    return result();
}
