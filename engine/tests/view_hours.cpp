// The hours of the village and its weather (view/hours.h).
#include <algorithm>
#include <cmath>
#include <cstring>

#include "system_checks.h"
#include "view/hour_rooms.h"
#include "view/hours.h"

using namespace beyond;

namespace {

constexpr double kStep = 1.0 / (6 * 60 * 60);  // so much of an hour goes by in a step of the game
constexpr int kVillage = 6;
constexpr Slant kFall{0.52f, 0.30f, 0.06f};

float apart(const Colour& a, const Colour& b) { return std::max({std::fabs(a.red - b.red), std::fabs(a.green - b.green), std::fabs(a.blue - b.blue)}); }
bool is_same(const Mood& a, const Mood& b) { return std::memcmp(&a, &b, sizeof a) == 0; }

void test_noon() {
    const Hour noon = hour_at(12), next = hour_at(36);
    check(is_same(at_hour(mood_of(kVillage), noon), mood_of(kVillage)) && at_hour(kFall, noon) == kFall, "at noon nothing changes, to the last bit");
    check(is_same(at_hour(mood_of_the_winter(), hour_at(12, 0, true)), mood_of_the_winter()), "and in winter nothing either");
    check(is_same(at_hour(mood_of(kVillage), next), mood_of(kVillage)) && next.wet == 0, "nor on the next day");
    check(noon.wet == 0 && noon.rain == 0 && noon.dark == 0 && noon.mist == 0 && noon.stars == 0, "it is dry and bright then");
    check(noon.sun.much == 1 && noon.moon.much == 0 && noon.sun.way[2] > 0.8f, "and the sun stands high");
    check(low_sun(noon) == 0 && low_sun(hour_at(10)) == 0 && low_sun(hour_at(15)) == 0 && low_sun(hour_at(12, 0, true)) == 0, "in winter high enough");
}

// Nothing may ever jump, whatever the clock of the adventure does in a step.
void test_flow() {
    for (const bool winter : {false, true}) {
        float light = 0, slant = 0, sky = 0, wet = 0, way = 0;
        Hour last = hour_at(0, -14, winter);
        Mood mood = at_hour(mood_of(kVillage), last);
        Slant fall = at_hour(kFall, last);
        constexpr int kSteps = 20;  // a third of a second
        for (double hours = 0; hours < 49; hours += kSteps * kStep) {
            const Hour now = hour_at(hours, -14, winter);
            const Mood then = at_hour(mood_of(kVillage), now);
            const Slant falls = at_hour(kFall, now);
            light = std::max({light, apart(mood.ambient, then.ambient), apart(mood.key, then.key), apart(mood.haze, then.haze), std::fabs(mood.exposure - then.exposure)});
            slant = std::max({slant, std::fabs(fall.across - falls.across), std::fabs(fall.down - falls.down)});
            sky = std::max({sky, apart(last.zenith, now.zenith), apart(last.horizon, now.horizon), apart(last.glow, now.glow), std::fabs(last.dark - now.dark), std::fabs(last.stars - now.stars)});
            wet = std::max({wet, std::fabs(last.wet - now.wet), std::fabs(last.rain - now.rain)});
            if (now.sun.way[2] > 0) way = std::max(way, std::fabs(last.sun.way[0] - now.sun.way[0]));
            check(std::hypot(falls.across, falls.down) < 1.61f && falls.down > 0.1f, "shadows fall towards us and never through the whole village");
            last = now, mood = then, fall = falls;
        }
        check(light < 0.006f, "no light jumps: " + std::to_string(light));
        check(slant < 0.0025f, "no shadow does: " + std::to_string(slant));
        check(sky < 0.004f && way < 0.003f, "nor the sky: " + std::to_string(sky) + ", " + std::to_string(way));
        check(wet < 0.03f, "and rain comes and goes in some seconds: " + std::to_string(wet));
    }
}

void test_day() {
    const Hour dawn = hour_at(5.25), morning = hour_at(7), evening = hour_at(18), blue = hour_at(20.25), night = hour_at(24);
    check(morning.sun.way[0] > 0.8f && evening.sun.way[0] < -0.8f, "the sun comes up on the right and goes down on the left");
    check(at_hour(kFall, morning).across < -1 && at_hour(kFall, evening).across > 1, "and long shadows lie on the other side");
    check(low_sun(morning) > 0.6f && low_sun(evening) > 0.7f && low_sun(night) == 1, "for that it stands low");
    check(dawn.sun.much == 0 && dawn.moon.much == 0 && dawn.mist > 0.7f, "first light has neither, and mist");
    check(night.moon.much == 1 && night.sun.much == 0 && night.stars == 1 && night.dark == 1, "at night there are the moon and the stars");
    check(blue.sun.much == 0 && blue.dark > 0.5f && blue.dark < 1, "in the blue hour lamps burn already");
    const auto of = [](const Hour& hour) { return at_hour(mood_of(kVillage), hour); };
    check(of(morning).key.red > 2 * of(morning).key.blue && of(night).key.blue > 2 * of(night).key.red, "one of them is golden and the other one blue");
    for (double hours = 0; hours < 48; hours += 0.05) {
        for (const Hour::Orb& orb : {hour_at(hours).sun, hour_at(hours).moon}) {
            check(std::fabs(std::sqrt(orb.way[0] * orb.way[0] + orb.way[1] * orb.way[1] + orb.way[2] * orb.way[2]) - 1) < 0.001f, "the way to it is 1 long");
            check(orb.much == 0 || orb.way[2] > -0.02f, "nothing shines from below the hills");
        }
    }
}

void test_weather() {
    check(hour_at(3).wet == 1 && hour_at(6.5).wet > 0.8f && hour_at(8).wet > 0.2f && hour_at(8).wet < 0.7f && hour_at(10).wet == 0, "the storm of the night dries in the morning");
    check(hour_at(23.9).wet == 0 && hour_at(27).wet == 0 && hour_at(3, 0, true).wet == 0, "later nights are dry, and snow is never wet");
    check(hour_at(14.2, -14).rain == 1 && hour_at(13.5, -14).rain == 0 && hour_at(14.8, -14).rain == 0, "a test has a shower when it wants one");
    check(hour_at(14.8, -14).wet > 0.5f && hour_at(16, -14).wet == 0, "which leaves everything wet for a while");
    check(grey_of(hour_at(14.2, -14)) == 1 && grey_of(hour_at(12, -14)) == 0 && grey_of(hour_at(14.2)) == 0, "and its clouds are all of the sky");
    int with = 0, showers = 0;
    double early = 24, rains = 0, all = 0;
    constexpr int kAdventures = 4000;
    for (int i = 0; i < kAdventures; i++) {
        const double number = 3.9e9 + i * 977.0;
        bool any = false, last = false;
        for (double hours = 0; hours < 20; hours += 0.05) {
            const Hour now = hour_at(hours, number);
            const bool falls = now.rain > 0;
            if (falls && !last) showers++;
            if (falls) early = std::min(early, hours);
            any = any || falls;
            last = falls;
            rains += falls ? 1 : 0;
            all++;
        }
        with += any ? 1 : 0;
    }
    check(with > kAdventures * 30 / 100 && with < kAdventures * 40 / 100, "every third adventure has showers: " + std::to_string(with));
    check(early > 6.3, "none before the sun has risen: " + std::to_string(early));
    check(showers > 4 * with && showers < 8 * with, "and there they come again and again: " + std::to_string(static_cast<double>(showers) / with));
    check(rains / all < 0.09, "but never for long");
}

// Who lives behind a window lights a lamp in the evening, goes to bed and gets up again, each at another time.
void test_windows() {
    constexpr int kWindows = 200;
    const auto lit = [](double hours, double number = 0) {
        float all = 0;
        for (int i = 0; i < kWindows; i++) all += light_behind_window(hour_at(hours, number), (static_cast<float>(i) + 0.5f) / kWindows);
        return all / kWindows;
    };
    check(lit(12) == 0 && lit(8) == 0 && lit(18.5) == 0, "nobody needs a lamp by day");
    check(lit(19.5) > 0.2f && lit(19.5) < 0.6f && lit(21) == 1, "one after the other lights one in the evening");
    check(lit(25.5) > 0.35f && lit(25.5) < 0.5f && lit(27.5) == lit(25.5), "and some are awake at night");
    check(lit(29.7) > lit(27.5) && lit(30.3) < 0.5f && lit(31.1) == 0, "many get up before the sun does");
    check(lit(14.2, -14) > 0.3f && lit(14.2, -14) < 0.6f && lit(16, -14) == 0, "in a shower every second one is lit, too");
    float jump = 0;
    for (double hours = 0; hours < 48; hours += 60 * kStep) {
        for (const float sleeps : {0.0f, 0.31f, 0.77f, 1.0f}) jump = std::max(jump, std::fabs(light_behind_window(hour_at(hours), sleeps) - light_behind_window(hour_at(hours + kStep), sleeps)));
        check(light_behind_window(hour_at(hours), 2) == 0, "nobody lives behind black glass");
    }
    check(jump < 0.03f, "it takes a second to light one: " + std::to_string(jump));
}

void test_puddles() {
    check(puddles_from(hour_at(12)) > 1, "a dry day has none");
    check(puddles_from(hour_at(3)) < puddles_from(hour_at(7)) && puddles_from(hour_at(7)) < 0.78f, "they get smaller while the sun dries them");
    check(puddles_from(hour_at(9.58)) > 1 && puddles_from(hour_at(21.02)) > 1, "none of them comes or goes at once");
}

// What one looks for is a little lighter than what is around it, whenever that is dark.
void test_things() {
    const auto bright = [](double hours, bool in_house, double number = 0, bool grown = false) {
        const OnThings light = light_on_things(hour_at(hours, number), in_house, grown);
        return light.above.green + light.everywhere;
    };
    check(bright(12, false) == 0 && bright(12, true) == 0 && bright(10, false) == 0 && bright(15, true) == 0, "at noon it has no light of its own");
    check(bright(0, false) > 0.2f && bright(18, false) > 0.1f && bright(14.2, false, -14) > 0.2f, "at night, in long shadows and in a shower it has");
    check(bright(0, true) > 0 && bright(0, true) < bright(0, false), "and in a house less than outside");
    for (const double hours : {0.0, 18.0, 14.2}) check(bright(hours, false, -14, true) > 0.1f && bright(hours, false, -14, true) < bright(hours, false, -14), "leaves have some of it, but less");
    float jump = 0;
    for (double hours = 0; hours < 25; hours += 20 * kStep) {
        for (const bool in_house : {false, true}) jump = std::max(jump, std::fabs(bright(hours, in_house, -14) - bright(hours + 20 * kStep, in_house, -14)));
    }
    check(jump < 0.008f, "which comes and goes slowly: " + std::to_string(jump));

    const auto edge = [](double hours, bool in_house = false, bool grown = false) { return light_on_things(hour_at(hours, -14), in_house, grown); };
    const auto none = [](const OnThings& on) { return on.lighter == 0 && on.more == 0; };
    check(none(edge(12)) && none(edge(10)) && none(edge(18, true)) && none(edge(18, false, true)), "neither at noon nor in a house has anything a light edge, and leaves never");
    for (const double hours : {0.0, 5.25, 18.0, 14.2}) check(edge(hours).lighter > 0.2f && edge(hours).lighter < 0.35f, "whenever it is dark around them things have one");
    check(edge(18).more > 0.5f && edge(7).more > 0.5f && edge(0).more == 0, "and more of their own colour in a red sun, but not at night");
    jump = 0;
    for (double hours = 0; hours < 25; hours += 20 * kStep) {
        const OnThings now = edge(hours), next = edge(hours + 20 * kStep);
        jump = std::max({jump, std::fabs(now.lighter - next.lighter), std::fabs(now.more - next.more)});
    }
    check(jump < 0.008f, "it comes and goes as slowly: " + std::to_string(jump));
}

// Who steps out of a house has the light of the hour before the lens, and at night the lamps behind him are brighter.
void test_passage() {
    const auto mist = [](double hours, double number = 0) { return mist_beside_noon(hour_at(hours, number)); };
    check(outshines(hour_at(12)) == 1 && outshines(hour_at(0)) == 0 && outshines(hour_at(14.2, -14)) < 0.6f, "by day it is brighter outside than in a house, at night darker");
    const Colour noon = mist(12), night = mist(0), evening = mist(18.5), rain = mist(14.2, -14);
    check(noon.red == 1 && noon.green == 1 && noon.blue == 1, "at noon the mist of a passage is as it was, to the last bit");
    check(night.blue < 0.6f && night.red < 0.5f * night.blue, "at night it is dark blue");
    check(evening.red > 1 && evening.blue < 0.9f, "in the evening golden");
    check(rain.red < 0.8f && rain.blue > rain.red, "and grey in a shower");
    float jump = 0;
    for (double hours = 0; hours < 25; hours += 20 * kStep) {
        jump = std::max({jump, apart(mist(hours, -14), mist(hours + 20 * kStep, -14)), std::fabs(outshines(hour_at(hours, -14)) - outshines(hour_at(hours + 20 * kStep, -14)))});
    }
    check(jump < 0.02f, "and nothing of it jumps: " + std::to_string(jump));
}

// In the morning it comes through the windows in the east, and later through those in the west.
void test_sun_inside() {
    const SunInside noon = sun_inside(hour_at(12)), morning = sun_inside(hour_at(8)), evening = sun_inside(hour_at(18));
    check(!noon.east && noon.stands == 1 && noon.much == 1 && noon.across == 1 && noon.down == 1, "at noon it falls as it always did, to the last bit");
    check(morning.east && morning.much > 0.9f && !evening.east && evening.much > 0.9f, "it goes around the house");
    check(evening.across > noon.across && evening.down < noon.down, "and reaches further into it while it goes down");
    float light = 0, slant = 0, both = 0;
    for (double hours = 0; hours < 25; hours += 20 * kStep) {
        const SunInside now = sun_inside(hour_at(hours, -14)), next = sun_inside(hour_at(hours + 20 * kStep, -14));
        light = std::max({light, std::fabs(now.much - next.much), std::fabs(now.stands - next.stands)});
        slant = std::max({slant, std::fabs(now.across - next.across), std::fabs(now.down - next.down)});
        if (now.east != next.east) both = std::max({both, now.stands, next.stands});
    }
    check(light < 0.01f && slant < 0.001f, "it wanders slowly: " + std::to_string(light) + ", " + std::to_string(slant));
    check(both < 0.001f, "nobody sees how the windows change: " + std::to_string(both));
    check(sun_inside(hour_at(3)).much == 0 && sun_inside(hour_at(22)).much == 0, "at night there is none");
}

// The light in the houses comes through their windows, and at night from their lamps.
void test_rooms() {
    const Mood house = mood_of_a_house(), evening = mood_of_a_house_in_the_evening();
    const Glass panes{{1.42f, 1.00f, 0.52f}, {1.12f, 0.70f, 0.46f}, {0.62f, 0.64f, 0.86f}, {0.36f, 0.42f, 0.68f}};
    const auto in = [&](double hours, double number = 0) { return mood_inside(house, evening, hour_at(hours, number)); };
    check(is_same(in(12), house), "at noon a house is as it was, to the last bit");
    const Glass noon = glass_at(panes, hour_at(12)), night = glass_at(panes, hour_at(0)), morning = glass_at(panes, hour_at(7)), rain = glass_at(panes, hour_at(14.2, -14));
    check(std::memcmp(&noon, &panes, sizeof noon) == 0, "and so is the sky in its windows");
    check(night.low.blue > 2 * night.low.red && night.low.blue < 0.5f && morning.low.red > morning.low.blue, "it is dark blue at night and golden in the morning");
    check(rain.low.blue > rain.low.red && rain.low.red < noon.low.red, "and grey in a shower");
    check(in(24).panes < 0.002f && in(24).panes > 0 && in(24).beam_strength == 0, "at night nothing falls in");
    check(in(24).room.red > house.room.red && in(24).ambient.red < house.ambient.red, "and there is a lamp in the room");
    check(in(7).sun.red > in(7).sun.blue && in(14.2, -14).panes < 0.4f * house.panes, "the light on the floor is that of the hour");
    float jump = 0;
    for (double hours = 0; hours < 25; hours += 20 * kStep) {
        const Glass now = glass_at(panes, hour_at(hours, -14)), next = glass_at(panes, hour_at(hours + 20 * kStep, -14));
        const Mood mood = in(hours, -14), then = in(hours + 20 * kStep, -14);
        jump = std::max({jump, apart(now.low, next.low), apart(now.high_aside, next.high_aside), apart(mood.sun, then.sun), apart(mood.ambient, then.ambient), apart(mood.room, then.room)});
    }
    check(jump < 0.02f, "and nothing of it jumps: " + std::to_string(jump));
}

}  // namespace

int main() {
    test_noon();
    test_flow();
    test_day();
    test_weather();
    test_windows();
    test_puddles();
    test_things();
    test_passage();
    test_sun_inside();
    test_rooms();
    return result();
}
