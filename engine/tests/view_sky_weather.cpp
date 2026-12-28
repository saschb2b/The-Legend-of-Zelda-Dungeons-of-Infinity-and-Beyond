// The sky takes its weather from the same adventure and hour as the ground, even with no graphics or game running.
#include <cmath>

#include "system_checks.h"
#include "view/sky_stars.h"
#include "view/sky_weather.h"

using namespace beyond;

int main() {
    const auto at = [](double hour) { return sky_weather(hour_at(hour, -13), {}, false, 0); };
    const SkyWeather dawn = at(5.5), noon = at(13), late = at(18.75), night = at(1);
    check(dawn.sun.x > 0 && dawn.sun.up < 0 && dawn.twilight > 0.8f && dawn.stars > 0, "first colour is in the east under the last stars");
    check(late.sun.x < 0 && late.sun.up > 0 && late.evening > 0.8f, "the evening sun is still above the west");
    check(night.moon.up > 0 && night.stars > 0.9f && night.day == 0, "the moon and the stars are out");
    check(noon.day == 1 && noon.stars == 0 && noon.twilight == 0, "no stars by day");
    check(at(12.85).cover > 0 && at(12.85).rain == 0 && at(12.85).clearing == 0, "the clouds come first");
    check(at(13.2).rain == 1 && at(13.2).clearing == 0, "a shower");
    check(at(13.75).clearing > 0 && at(13.75).rain == 0, "the sky opens over wet ground");
    check(sky_weather(hour_at(13.2, 0, true), {}, false, 0).snow == 1, "winter has its own cloud cover");
    check(sky_weather(hour_at(12), {}, false, 0).cover == 0, "another adventure has no shower");
    unsigned kinds = 0;
    int cloudy = 0;
    for (int run = 1; run <= 128; ++run) {
        const auto first = sky_weather(hour_at(9, run), {}, false, 1);
        const auto later = sky_weather(hour_at(21, run), {}, false, 3600);
        check(first.kind == later.kind, "the same kind all day");
        const auto evening = sky_weather(hour_at(18.5, run), {}, false, 0);
        const bool patches = first.kind == SkyWeather::kFlakes || first.kind == SkyWeather::kRolls;
        check((first.flakes > 0) == patches && (evening.flakes > 0) == patches, "only two kinds have a layer of flakes");
        const auto clear = sky_weather(hour_at(21, run), {}, false, 0);
        const auto midnight = sky_weather(hour_at(24, run), {}, false, 0);
        if (!clear.cover && !midnight.cover) check(clear.clouds == midnight.clouds, "the same night on either side of midnight");
        if (sky_weather(hour_at(1, run), {}, false, 0).clouds > 0) ++cloudy;
        kinds |= 1u << first.kind;
    }
    check(cloudy >= 16 && cloudy <= 48, "about one night in four has clouds");
    check(kinds == 255, "all eight kinds occur");
    const auto still = [](double hour, float time) { return sky_weather(hour_at(hour, 0), {}, false, time); };
    check(still(12, 0).towers > still(9, 0).towers && still(9, 0).towers > still(6, 0).towers, "towers grow through the morning");
    check(still(6, 0).mist > still(12, 0).mist, "mist lifts");
    check(still(12, 3600).age - still(12, 0).age > 0.5f, "a different generation in under two minutes");
    const auto midnight = still(24, 0), before = still(23.99999, 0);
    check(std::abs(before.heaps - midnight.heaps) < 0.001f && std::abs(before.veil - midnight.veil) < 0.001f, "no jump as the date changes");
    for (bool forest : {false, true}) {
        const SkyWeather start = sky_weather(hour_at(0), {}, forest, 0);
        const SkyWeather end = sky_weather(hour_at(0), {}, forest, 100000);
        check(std::abs(end.age - start.age - 16) < 0.00001f, "the same families at the wrap");
        check(end.near_turn == std::round(end.near_turn) && end.far_turn == std::round(end.far_turn) && end.wisps == std::round(end.wisps), "the clock wraps by whole turns");
        check(end.near_turn > end.far_turn, "near clouds pass faster");
    }
    const auto turn = [](double hour) { return SkyStars::motion(hour_at(hour), 0); };
    const auto south = turn(0), west = turn(6), next = turn(24);
    check(south.cosine == 1 && south.sine == 0 && west.sine > 0.999f && std::abs(west.cosine) < 0.001f, "a quarter turn in six hours");
    check(next.cosine == south.cosine && next.sine == south.sine, "the star field returns at midnight");
    int count = 0, last = -30000;
    bool falling = false;
    const auto hour = hour_at(23, 41);
    for (int step = 0; step < 100000; ++step) {
        const auto at = SkyStars::motion(hour, static_cast<float>(step));
        if (at.falling > 0 && !falling) {
            check(step - last >= 15000, "several minutes between streaks");
            check(std::abs(at.south * at.south + at.east * at.east - 1) < 0.001f && at.height > 0.2f, "the start is above the hills");
            last = step;
            ++count;
        }
        if (at.falling == 0 && falling) check(step - last <= 36, "a streak lasts at most six tenths of a second");
        falling = at.falling > 0;
    }
    check(count == 4 && !falling, "four brief chances before the clock wraps");
    return result();
}
