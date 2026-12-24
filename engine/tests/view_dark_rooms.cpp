// Dark rooms (view/dark_rooms.h): what one finds there in the flat view is found in this one, too, whatever colour the area gives it. The light
// beside a lamp is warm everywhere, and further out stones have the hues of the game in it.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "system_checks.h"
#include "view/dark_rooms.h"
#include "view/tones.h"

using namespace beyond;

namespace {

constexpr int kAreas = 14;
// What the drawings of floors, walls and things have
constexpr Colour kDrawn[] = {{0.5f, 0.5f, 0.5f}, {0.42f, 0.26f, 0.14f}, {0.30f, 0.34f, 0.55f}, {0.20f, 0.35f, 0.20f}, {0.60f, 0.45f, 0.30f}, {0.35f, 0.25f, 0.45f}, {0.72f, 0.72f, 0.65f}};
constexpr Colour kFlame{1.00f, 0.62f, 0.30f};  // of every lamp, about

float grey_of(const Colour& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; }

// A drawn colour where the lamps of a dark room are so bright. The game's own light is in the flat picture and the same on both sides.
Colour seen(int floor, const Colour& drawn, float bright) {
    const Mood& mood = mood_of(floor);
    const Tone tone = tone_of(floor);
    const InTheDark dark = in_the_dark(0, bright);
    const Colour light = in_a_dark_room(mood.ambient) * dark.air + dark.of_lamps(kFlame * (bright / grey_of(kFlame)));
    const Colour much = limited(light, mood.exposure), colour = warmed(tone, toned(tone, drawn), much);
    return {colour.red * much.red, colour.green * much.green, colour.blue * much.blue};
}

void test_not_darker() {
    constexpr float kLeast = 0.80f, kPale = 0.6f, kLeastOfPale = 0.72f;  // what is pale steps back in every room, so that it does not glow
    bool found = true;
    for (int floor = 1; floor < kAreas; floor++) {
        for (const Colour& drawn : kDrawn) {
            for (int step = 0; step <= 24; step++) {
                const float bright = static_cast<float>(step) / 20, part = grey_of(seen(floor, drawn, bright)) / grey_of(drawn);
                if (part >= (grey_of(drawn) < kPale ? kLeast : kLeastOfPale)) continue;
                printf("floor %d: of %.2f %.2f %.2f only %.2f is left where lamps are %.2f bright\n", floor, drawn.red, drawn.green, drawn.blue, part, bright);
                found = false;
                break;
            }
        }
    }
    check(found, "nothing in a dark room is much darker than in the flat view");
}

// Whoever comes closer to a lamp finds no dark ring around it. The game's own light, which grows a lot on that way, is not in these numbers.
void test_no_ring() {
    constexpr float kLess = 0.84f;
    bool rises = true;
    for (int floor = 1; floor < kAreas; floor++) {
        float most = 0;
        for (int step = 0; step <= 60; step++) {
            const float now = grey_of(seen(floor, {0.5f, 0.5f, 0.5f}, static_cast<float>(step) / 50));
            rises = rises && now >= most * kLess;
            most = std::max(most, now);
        }
    }
    check(rises, "nothing takes the light back towards a lamp");
}

void test_warm() {
    constexpr Colour kStone{0.5f, 0.5f, 0.5f};
    bool warm = true, own = true;
    for (int floor = 1; floor < kAreas; floor++) {
        const Colour near = seen(floor, kStone, 2), far = seen(floor, kStone, 0), stone = toned(tone_of(floor), kStone), air = mood_of(floor).ambient;
        warm = warm && near.red > near.green * 1.1f && near.green > near.blue * 1.1f;
        const float hue = stone.red * air.red / (stone.blue * air.blue), here = far.red / far.blue;
        own = own && (hue > 1 ? here > 0.95f && here < hue * 1.05f : here < 1.05f && here > hue * 0.95f);
    }
    check(warm, "grey stone beside a lamp is warm on every floor");
    check(own, "and has the hue of the area further out");
}

}  // namespace

int main() {
    test_not_darker();
    test_no_ring();
    test_warm();
    return result();
}
