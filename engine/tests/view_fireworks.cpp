// The fireworks at New Year (view/fireworks.h): the evening, the first ten minutes of the year, their sparks, their light and what one hears, and where
// they open over the village (view/over_roofs.h).
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>

#include "system_checks.h"
#include "view/fireworks.h"
#include "view/over_roofs.h"

using namespace beyond;

namespace {

constexpr int kParts = 1200;  // an evening of an hour and a half

std::vector<Fireworks::Burst> whole_evening() {
    std::vector<Fireworks::Burst> all;
    for (int part = 0; part < kParts; part++) {
        for (const Fireworks::Burst& burst : Fireworks::plan(part)) all.push_back(burst);
    }
    return all;
}

// Whoever is sensitive to them never sees more than three flashes in a second, of which one can be lightning.
void test_flashes(const std::vector<Fireworks::Burst>& all) {
    std::set<int64_t> opens;
    for (const Fireworks::Burst& burst : all) opens.insert(burst.opens);
    int most = 0;
    for (const int64_t from : opens) most = std::max(most, static_cast<int>(std::count_if(opens.begin(), opens.end(), [&](int64_t at) { return at >= from && at < from + 60; })));
    check(most == 2, "two of them open within a second at most, and there are " + std::to_string(most));
    int together = 0;
    for (const int64_t at : opens) together = std::max(together, static_cast<int>(std::count_if(all.begin(), all.end(), [&](const auto& burst) { return burst.opens == at; })));
    check(together == 3, "and three at once");
}

void test_evening(const std::vector<Fireworks::Burst>& all) {
    const double seconds = kParts * Fireworks::kPart / 60.0, each = seconds / static_cast<double>(all.size());
    check(each > 3 && each < 5, "one every few seconds: " + std::to_string(each));
    int shapes = 0, kinds[Fireworks::kKinds] = {};
    double longest = 0;
    std::set<int> numbers;
    for (size_t i = 0; i < all.size(); i++) {
        kinds[all[i].kind]++;
        shapes += all[i].kind == Fireworks::kTriangles || all[i].kind == Fireworks::kHeart;
        numbers.insert(all[i].number);
        if (i > 0) longest = std::max(longest, static_cast<double>(all[i].opens - all[i - 1].opens) / 60);
        check(std::fabs(all[i].aside) <= 1 && all[i].high >= 0 && all[i].high <= 1, "each has a place in the sky");
    }
    check(numbers.size() == all.size(), "no two have the same number");
    check(shapes * 55 < seconds && shapes * 60 > seconds, "a large shape once in a minute");
    check(std::all_of(std::begin(kinds), std::end(kinds), [](int many) { return many > 20; }), "every kind comes again and again");
    check(longest > 7 && longest < 15, "there are pauses: " + std::to_string(longest));
    check(all.front().opens == 565 && all[1].opens == 704, "the first ones open with the theme of the title and at its strong beat");
}

void test_seen() {
    Fireworks sky;
    sky.update(300, true);
    check(sky.bursts().empty(), "nothing before the theme begins");
    sky.update(565 - 30, true);
    check(sky.bursts().size() == 1 && sky.bursts()[0].age == -30 && sky.light().red == 0, "a rocket rises without a light on the land");
    sky.update(565 + 12, true);
    check(sky.light().red > 0.5f && sky.light().red <= 1, "then its light is there");
    sky.look_back(0.25f);
    check(sky.bursts()[0].age == 11.75f, "between two steps its sparks are on their way");
    sky.look_back(0);
    check(sky.bursts()[0].age == 12, "and then where the newer one has them");
    sky.update(565 + 12, false);
    check(sky.bursts().empty() && sky.light().red == 0, "and on any other day there is nothing");
    // In no step more than a small part of it comes, so it is a wave and no flash.
    float last = 0, most = 0, brightest = 0;
    for (int time = 500; time < 40000; time++) {
        sky.update(time, true);
        const Colour light = sky.light();
        const float now = std::max({light.red, light.green, light.blue});
        most = std::max(most, now - last);
        brightest = std::max(brightest, now);
        last = now;
        check(sky.bursts().size() <= 5, "never many at once");
    }
    check(most < 0.25f && brightest <= 1, "light comes softly: " + std::to_string(most));
}

void test_sparks() {
    for (int kind = 0; kind < Fireworks::kKinds; kind++) {
        Fireworks::Burst burst;
        burst.kind = static_cast<Fireworks::Kind>(kind);
        burst.number = 11 * kind + 5;
        for (const bool is_plain : {false, true}) {
            const int count = Fireworks::sparks(burst.kind, is_plain);
            float far = 0, low = 0, left = 0;
            for (int i = 0; i < count; i++) {
                const Fireworks::Spark spark = Fireworks::spark(burst, i, count);
                const Fireworks::Place begins = Fireworks::place(burst, spark, 0), opened = Fireworks::place(burst, spark, 40);
                check(begins.x == 0 && begins.y == 0 && begins.z == 0, "all begin in one place");
                far = std::max(far, std::hypot(opened.x, opened.y, opened.z));
                low += (Fireworks::place(burst, spark, 120).z - Fireworks::place(burst, spark, 60).z) / static_cast<float>(count);
                burst.age = 20;
                left += Fireworks::shine(burst, spark);
                check(Fireworks::shine(burst, spark) <= 1, "none is brighter than it can be");
                burst.age = static_cast<float>(Fireworks::life(burst.kind));
                check(Fireworks::shine(burst, spark) == 0 && Fireworks::cracks(burst, spark) == 0, "and in the end all have gone out");
            }
            check(far > 0.75f && far < 1.35f, "it is as large as it says: " + std::to_string(kind) + " " + std::to_string(far));
            check(low < -0.05f, "and sinks");
            check(left > 5, "after a while most of them still shine");
        }
        check(Fireworks::life(burst.kind) <= Fireworks::kLongest, "none lives longer than the longest");
    }
    check(Fireworks::below(-Fireworks::kRises) == 1 && Fireworks::below(0) == 0 && Fireworks::below(-20) < Fireworks::below(-40), "a rocket rises");
}

// Whether each is heard once, after it was seen, whatever pictures the program leaves out.
void test_sound(const std::vector<Fireworks::Burst>& all) {
    const size_t many = 60;
    const int64_t end = all[many].opens;
    int expected = 0;
    for (const Fireworks::Burst& burst : all) {
        if (burst.opens + Fireworks::delay(burst) <= end) expected++;
    }
    for (const int step : {1, 3}) {
        Fireworks::Ear ear;
        Fireworks::Sound sound;
        int booms = 0, crackles = 0;
        for (int64_t time = 0; time <= end + 9; time += step) {
            while (ear.hear(time, sound)) {
                (sound.which == Fireworks::Sound::kCrackling ? crackles : booms)++;
                check(sound.loud > 0.5f && sound.loud <= 1 && sound.pitch > 0.9f && sound.pitch < 1.1f, "as loud and as high as it should be");
            }
        }
        check(std::abs(booms - expected) <= 1 && crackles > 0, "every one is heard once: " + std::to_string(booms) + " of " + std::to_string(expected));
    }
    Fireworks::Ear ear;
    Fireworks::Sound sound;
    ear.hear(400, sound);
    check(!ear.hear(565 + 200, sound), "nobody hears what came while nobody listened");
    check(Fireworks::delay(all[0]) >= 100 && Fireworks::delay(all[0]) < 115, "light is faster");
    Fireworks::Ear below;
    int64_t heard = 0;
    for (int64_t time = 500; time < 700 && !heard; time++) {
        if (below.hear(time, sound, true)) heard = time;
    }
    check(heard == all[0].opens + Fireworks::delay(all[0], true) && heard > 565 + 15 && heard < 565 + 30, "also in the village, where they are near: " + std::to_string(heard));
}

// --- At midnight -----------------------------------------------------------------------------------------------------

constexpr int64_t kYear = 9000, kAll = Fireworks::kMidnight;  // The year begins at this step
Fireworks::Clock clock_at(int64_t time) { return {time, time < kYear ? -1 : time - kYear}; }
// All that open from a while before midnight until a while after the ten minutes, if the year begins there.
std::vector<Fireworks::Burst> night_of(int64_t year) { return Fireworks::opening({year + kAll + 3000, kAll + 3000}, year - 3000, year + kAll + 3000); }

int64_t between(const std::vector<Fireworks::Burst>& all, int64_t from, int64_t to) {
    return std::count_if(all.begin(), all.end(), [&](const Fireworks::Burst& burst) { return burst.opens >= from && burst.opens < to; });
}

// Whenever the year begins: the same limits as for the evening, also where that becomes midnight and comes back, and it swells and sinks.
void test_every_midnight() {
    int64_t begins = 0, soon = 0, late = 0, ends = 0;
    for (int64_t year = 4000; year < 4000 + 12 * Fireworks::kPart; year += 41) {
        const std::vector<Fireworks::Burst> all = night_of(year);
        for (size_t i = 0; i < all.size(); i++) {
            size_t end = i;
            while (end < all.size() && all[end].opens < all[i].opens + 60) end++;
            const bool is_one = all[end - 1].opens == all[i].opens;
            check(end - i <= (is_one ? 3 : 2), "two open within a second at most, or three at once: " + std::to_string(end - i));
        }
        const auto first = std::find_if(all.begin(), all.end(), [&](const auto& burst) { return burst.is_of_midnight(); });
        const int64_t rises = first->opens - Fireworks::kRises - year;
        check(first->number == Fireworks::kOfMidnight && first->kind == Fireworks::kWillow && rises >= 0 && rises < 70, "the year begins with a golden willow: " + std::to_string(rises));
        check((first + 1)->opens >= first->opens + 60, "which is alone");
        begins += between(all, year, year + 300);
        soon += between(all, year + 600, year + 900);
        late += between(all, year + kAll - 900, year + kAll - 600);
        ends += between(all, year + kAll - 300, year + kAll);
    }
    check(3 * begins < 2 * soon && 3 * ends < 2 * late, "more and more in the first ten seconds, and fewer in the last ones: " + std::to_string(begins) + " " + std::to_string(soon) + " " + std::to_string(late) + " " + std::to_string(ends));
}

void test_midnight() {
    const std::vector<Fireworks::Burst> all = night_of(kYear);
    double longest = 0;
    int shapes[2] = {};
    std::set<int> numbers;
    for (size_t i = 0; i < all.size(); i++) {
        const int64_t since = all[i].opens - Fireworks::kRises - kYear;
        check(all[i].is_of_midnight() == (since >= 0 && since < kAll), "for ten minutes, and before and after them it is the evening");
        check(std::fabs(all[i].aside) <= 1 && all[i].high >= 0 && all[i].high <= 1, "each has a place in the sky");
        numbers.insert(all[i].number);
        if (since < 600 || since > kAll - 600) continue;
        longest = std::max(longest, static_cast<double>(all[i].opens - all[i - 1].opens) / 60);
        if (all[i].kind == Fireworks::kTriangles) shapes[0]++;
        if (all[i].kind == Fireworks::kHeart) shapes[1]++;
    }
    check(longest < 2, "there are no pauses: " + std::to_string(longest));
    check(shapes[0] >= 20 && shapes[1] >= 20, "triangles and hearts in turn: " + std::to_string(shapes[0]) + " and " + std::to_string(shapes[1]));
    check(numbers.size() == all.size(), "no two have the same number");
    const double more = static_cast<double>(between(all, kYear, kYear + kAll)) / static_cast<double>(between(whole_evening(), kYear, kYear + kAll));
    check(more > 3 && more < 5, "several times as many as otherwise: " + std::to_string(more));
}

// Step by step from the evening through midnight and back.
void test_seen_at_midnight() {
    Fireworks sky;
    std::map<int, Fireworks::Burst> before;
    float last = 0, most = 0, brightest = 0;
    size_t at_once = 0;
    for (int64_t time = kYear - 900; time < kYear + kAll + 900; time++) {
        sky.update(clock_at(time), true);
        std::map<int, Fireworks::Burst> now;
        int lit = 0;
        for (const Fireworks::Burst& burst : sky.bursts()) {
            now[burst.number] = burst;
            lit += burst.is_lamp && Fireworks::glow(burst) > 0.22f;
            const auto found = before.find(burst.number);
            check(before.empty() || (found == before.end() ? burst.age == -Fireworks::kRises : burst.age == found->second.age + 1), "none comes on its way");
        }
        for (const auto& [number, burst] : before) check(now.count(number) || burst.age + 1 >= static_cast<float>(Fireworks::life(burst.kind)), "and none goes");
        check(lit <= 2, "two lamps at most");
        at_once = std::max(at_once, sky.bursts().size());
        const float light = std::max({sky.light().red, sky.light().green, sky.light().blue});
        most = std::max(most, light - last);
        brightest = std::max(brightest, light);
        last = light;
        before = std::move(now);
    }
    check(at_once > 4 && at_once <= 8, "several at once, and never too many: " + std::to_string(at_once));
    check(most < 0.25f && brightest <= 1, "light comes softly: " + std::to_string(most));
}

void test_sound_at_midnight() {
    const int64_t from = kYear - 1200, end = kYear + 6000;
    std::vector<Fireworks::Burst> all = Fireworks::opening({end, end - kYear}, from, end);
    for (const bool is_near : {false, true}) {
        const auto expected = std::count_if(all.begin(), all.end(), [&](const auto& burst) { return burst.opens + Fireworks::delay(burst, is_near) <= end; });
        Fireworks::Ear ear;
        Fireworks::Sound sound;
        int booms = 0;
        float loudest = 0;
        for (int64_t time = from; time <= end; time++) {
            while (ear.hear(clock_at(time), sound, is_near)) {
                booms += sound.which != Fireworks::Sound::kCrackling;
                if (time > kYear + 300) loudest = std::max(loudest, sound.loud);
            }
        }
        check(std::abs(booms - static_cast<int>(expected)) <= 1, "every one is heard once: " + std::to_string(booms) + " of " + std::to_string(expected));
        check(loudest > 0.4f && loudest <= 0.6f, "where there are many each is softer: " + std::to_string(loudest));
    }
}

// --- Over the village -----------------------------------------------------------------------------------------------

constexpr float kLand = -22, kWide = 256, kHigh = 224;

// The player stands in the middle of the picture. `is_water` says it for places in that.
template <typename Is>
OverRoofs::Seen village_with(Is&& is_water) {
    OverRoofs::Seen seen{{}, kLand, {kWide, kHigh}, true, 1000 + kWide / 2, 2000 + kHigh / 2};
    seen.camera.x = 1000;
    seen.camera.y = 2000;
    seen.camera.aim(1);
    for (float y = 0; y < kHigh; y += Pools::kCell) {
        for (float x = 0; x < kWide; x += Pools::kCell) {
            if (is_water(x, y)) seen.water.set(x, y, Pools::kAlways);
        }
    }
    return seen;
}
TiltedCamera::Point seen_at(const OverRoofs::Seen& seen, const OverRoofs::Opened& opened, float z) {
    return seen.camera.project(static_cast<double>(opened.x), static_cast<double>(opened.y), static_cast<double>(z));
}

void test_places(const std::vector<Fireworks::Burst>& all) {
    const size_t many = std::min<size_t>(all.size(), 400);
    const OverRoofs::Seen dry = village_with([](float, float) { return false; }), river = village_with([](float x, float) { return x > 200; });
    int in_water = 0, inside = 0, west = 0;
    std::set<std::pair<int, int>> places;
    for (size_t i = 0; i < many; i++) {
        const OverRoofs::Opened opened = OverRoofs::find_place(all[i], dry, {}), beside = OverRoofs::find_place(all[i], river, {});
        const TiltedCamera::Point at = seen_at(dry, opened, opened.z), player = dry.camera.project(dry.x, dry.y, static_cast<double>(kLand));
        const TiltedCamera::Point below = seen_at(river, beside, 2 * beside.ground - beside.z);
        check(at.x > 0 && at.y > 0 && at.x < static_cast<double>(kWide) && at.y < static_cast<double>(kHigh), "its middle is in the picture");
        check(std::hypot(at.x - player.x, at.y - player.y) > 0.75 * static_cast<double>(opened.radius), "and not over the player");
        check(opened.z - kLand >= 60 && opened.radius > 20 && opened.radius < 60, "over the roofs, and not too large");
        inside += at.x > 30 && at.y > 30 && at.x < static_cast<double>(kWide) - 30 && at.y < static_cast<double>(kHigh) - 30;
        west += at.x < static_cast<double>(kWide) / 2;
        in_water += below.x > 200 && below.y > 0 && below.y < static_cast<double>(kHigh);
        places.insert({static_cast<int>(at.x / 24), static_cast<int>(at.y / 24)});
        check(OverRoofs::find_place(all[i], dry, {}).x == opened.x, "always the same for the same one");
    }
    check(inside * 10 > static_cast<int>(many) * 8, "most of them are whole: " + std::to_string(inside));
    check(west * 3 > static_cast<int>(many) && west * 3 < static_cast<int>(many) * 2, "on both sides: " + std::to_string(west));
    check(places.size() > 12, "and in many places: " + std::to_string(places.size()));
    check(in_water * 2 > static_cast<int>(many) && in_water * 20 < static_cast<int>(many) * 19, "a river shows more than half of them, and not all: " + std::to_string(in_water));
}

// The first one of the year is whole in the picture, in its upper half, and not only where water is.
void test_first_over_village() {
    const std::vector<Fireworks::Burst> all = night_of(kYear);
    const auto first = std::find_if(all.begin(), all.end(), [](const auto& burst) { return burst.is_of_midnight(); });
    const OverRoofs::Seen seen = village_with([](float, float y) { return y > 150; });
    const OverRoofs::Opened opened = OverRoofs::find_place(*first, seen, {});
    const TiltedCamera::Point at = seen_at(seen, opened, opened.z);
    const double radius = 0.8 * static_cast<double>(opened.radius) * at.size;
    check(at.x > radius && at.x < static_cast<double>(kWide) - radius && at.y > radius && at.y < static_cast<double>(kHigh) / 2, "the first one of the year is whole: " + std::to_string(at.x) + " " + std::to_string(at.y));
}

// The lamps of the evening are strong. Together those of one second never make much of the snow lighter, but the darker ones may open low over it.
void test_glare(const std::vector<Fireworks::Burst>& all) {
    const OverRoofs::Seen seen = village_with([](float, float) { return false; });
    std::vector<OverRoofs::Opened> opened;
    float most = 0;
    size_t low = 0;
    for (const Fireworks::Burst& burst : all) {
        opened.push_back(OverRoofs::find_place(burst, seen, opened));
        if (opened.size() > 3) opened.erase(opened.begin());
        float glares = 0;
        for (const OverRoofs::Opened& one : opened) glares += burst.opens - one.opens < 60 ? one.glare : 0;
        most = std::max(most, glares);
        low += opened.back().z - kLand < 90;
    }
    check(most > 0.2f && most < 0.55f, "never much of the snow gets lighter at once: " + std::to_string(most));
    check(low * 10 > all.size(), "and some are low over it: " + std::to_string(low) + " of " + std::to_string(all.size()));
}

// No more than two lamps at a time throw their light on the village, and each keeps its place. `is_midnight` for the time when many of them are none.
void test_lamps_over_village(bool is_midnight) {
    const OverRoofs::Seen seen = village_with([](float, float) { return false; });
    Fireworks sky;
    OverRoofs roofs;
    int bright = 0, dark = 0;
    float last_x = 0;
    int last = -1;
    for (int time = 400; time < 40000; time++) {
        sky.update({time, is_midnight ? time + 1000 : -1}, true);
        if (roofs.wants(sky.bursts())) roofs.add(sky.bursts(), seen);
        check(!roofs.wants(sky.bursts()), "every one has a place");
        int lit = 0;
        for (const Fireworks::Burst& burst : sky.bursts()) {
            const OverRoofs::Opened* const opened = roofs.find(burst.number);
            check(opened != nullptr, "that can be found");
            if (!opened) continue;
            lit += opened->is_lamp && Fireworks::glow(burst) > 0.22f;
            if (burst.age == 1) (opened->is_lamp ? bright : dark)++;
            if (last == burst.number) check(last_x == opened->x, "and stays there");
            last = burst.number;
            last_x = opened->x;
        }
        check(lit <= 2, "two lamps at most");
    }
    if (is_midnight) check(2 * bright > dark && bright < 2 * dark, "one of two has its own light: " + std::to_string(bright) + " and " + std::to_string(dark));
    else check(bright > 6 * dark && dark > 0, "nearly every one has its own light: " + std::to_string(bright) + " and " + std::to_string(dark));
    sky.update(40000, false);
    check(!roofs.wants(sky.bursts()) && roofs.is_empty(), "and in the end nothing is left");
    const OverRoofs::Opened opened{1, 0, 100, 100, 80, kLand, 42, true};
    const Fireworks::Place begins = OverRoofs::light_of(opened, -10), later = OverRoofs::light_of(opened, 100);
    check(begins.x == 100 && begins.z == 80 && later.z < 60 && later.z > kLand + 25 && later.x < begins.x, "its light sinks and drifts");
}

}  // namespace

int main() {
    const std::vector<Fireworks::Burst> all = whole_evening();
    test_flashes(all);
    test_evening(all);
    test_seen();
    test_sparks();
    test_sound(all);
    test_every_midnight();
    test_midnight();
    test_seen_at_midnight();
    test_sound_at_midnight();
    test_places(all);
    test_places(night_of(kYear));
    test_first_over_village();
    test_glare(all);
    for (const bool is_midnight : {false, true}) test_lamps_over_village(is_midnight);
    return result();
}
