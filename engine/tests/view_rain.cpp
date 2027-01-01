// The rain of the HD-2D view: view/rain.h, view/rings.h and what it meets, view/cover.h.
#include <algorithm>
#include <cmath>

#include "system_checks.h"
#include "view/cover.h"
#include "view/made_pictures.h"
#include "view/rain.h"
#include "view/rings.h"
#include "view/storm.h"
#include "view/wind.h"

using namespace beyond;

namespace {

Cover::On ground = Cover::kEarth;
bool is_level = true;

// The same everywhere, but nothing in the west.
Cover cover(const void*, float x, float y) {
    if (x < 20) return {};
    Cover place{ground, x, y, 0};
    place.level = is_level;
    return place;
}

Rain::Sky sky_at(float time) {
    Rain::Sky sky;
    sky.wide = 256;
    sky.high = 224;
    sky.time = time;
    sky.wind = 1.7f;
    sky.cover = &cover;
    return sky;
}

bool is_near(float x, float y, const Cover& place) { return std::fabs(x - place.x) < 1 && std::fabs(y - place.y) < 1; }

void test_landing() {
    Rain rain;
    rain.allow(40, 1);
    int landed = 0, lost = 0, early = 0, in_the_west = 0;
    std::vector<Rain::Drop> before;
    for (int step = 0; step < 400; step++) {
        before = rain.drops();
        rain.step(sky_at(static_cast<float>(step)));
        for (const Rain::Drop& drop : rain.drops()) in_the_west += drop.place.x < 20;
        // Whatever begins now begins where a drop was one step above the ground.
        const auto came_down = [&](float x, float y) {
            return std::any_of(before.begin(), before.end(), [&](const Rain::Drop& drop) { return drop.left > 0 && drop.left <= 1 && is_near(x, y, drop.place); });
        };
        for (const Rain::Trace& trace : rain.traces()) {
            if (trace.age > 0) continue;
            landed++;
            lost += !came_down(trace.x, trace.y);
        }
        for (const Rain::Bead& bead : rain.beads()) early += bead.age == 0 && !came_down(bead.x, bead.y);
    }
    check(landed > 1000, "drops leave something where they land");
    check_same(lost, 0, "so many times something splashed without a drop");
    check_same(early, 0, "so many times water jumped up without a drop");
    check_same(in_the_west, 0, "so many drops fell where there is nothing");
}

void test_curtains() {
    Rain rain;
    rain.allow(60, 1);
    size_t most = 0, least = 100000;
    for (int step = 0; step < 1500; step++) {
        rain.step(sky_at(static_cast<float>(step)));
        if (step < 60) continue;
        most = std::max(most, rain.drops().size());
        least = std::min(least, rain.drops().size());
    }
    check(most > 2 * least, "it pours with the gusts, and rains less between them");
    check(most < 1500, "there are not too many drops");
    float lowest = 1, highest = 0;
    for (int step = 0; step < 6000; step++) {
        const float now = Wind::downpour(128, 100, static_cast<float>(step));
        lowest = std::min(lowest, now);
        highest = std::max(highest, now);
    }
    check(lowest > 0.15f && lowest < 0.3f && highest > 0.85f && highest <= 1, "it never stops, and never pours more than it can");
}

void test_bodies() {
    // Somebody stands in the middle. Nothing splashes on the ground that they hide, but on their head and shoulders.
    std::vector<Rain::Body> bodies(1);
    bodies[0].x = 128;
    bodies[0].foot = 120;
    bodies[0].y = 120;
    bodies[0].half = 7;
    bodies[0].tall = 21;
    Rain rain;
    rain.allow(60, 1);
    int sprays = 0, behind = 0;
    for (int step = 0; step < 2000; step++) {
        Rain::Sky sky = sky_at(static_cast<float>(step));
        sky.bodies = &bodies;
        rain.step(sky);
        for (const Rain::Trace& trace : rain.traces()) {
            if (trace.age > 0) continue;
            if (trace.kind == Rain::Trace::kSpray) sprays++;
            else behind += std::fabs(trace.x - 128) < 7 && trace.y < 119 && trace.y > 100;
        }
    }
    check(sprays > 20, "who stands in the rain gets wet");
    check_same(behind, 0, "so many drops hit the ground behind them");
}

void test_water() {
    // Every drop on water opens a wave of its own, none is wider than there is room, and somebody else can take the large ones.
    ground = Cover::kPuddle;
    int waves = 0, columns = 0, wide = 0;
    for (const bool shared : {false, true}) {
        Rain rain;
        rain.allow(40, 1);
        for (int step = 0; step < 300; step++) {
            Rain::Sky sky = sky_at(static_cast<float>(step));
            sky.draws_rings = shared;
            rain.step(sky);
            for (const Rain::Trace& trace : rain.traces()) {
                if (trace.age > 0) continue;
                waves += trace.kind == Rain::Trace::kWave;
                wide += trace.kind == Rain::Trace::kWave && trace.size > Cover().space;
                columns += shared && trace.kind == Rain::Trace::kColumn;
            }
        }
    }
    ground = Cover::kEarth;
    check(waves > 5000, "drops open waves on water");
    check_same(wide, 0, "so many are wider than the puddle");
    check_same(columns, 0, "so many large drops fell where somebody else draws their rings");
}

void test_walls() {
    // A ring needs level ground. On a wall water runs down.
    int counts[2][2] = {};
    for (const bool level : {false, true}) {
        is_level = level;
        ground = Cover::kStone;
        Rain rain;
        rain.allow(40, 1);
        for (int step = 0; step < 300; step++) {
            rain.step(sky_at(static_cast<float>(step)));
            for (const Rain::Trace& trace : rain.traces()) {
                if (trace.age > 0) continue;
                counts[level][0] += trace.kind == Rain::Trace::kRing || trace.kind == Rain::Trace::kWave;
                counts[level][1] += trace.kind == Rain::Trace::kRun;
            }
        }
    }
    is_level = true;
    ground = Cover::kEarth;
    check(counts[1][0] > 300 && counts[1][1] == 0, "drops open rings on level stone");
    check(counts[0][0] == 0 && counts[0][1] > 300, "they run down on upright stone, and open none");
}

// And no further than to its foot.
void test_feet() {
    constexpr float kHigh = 12;
    const auto wall = [](const void*, float x, float y) {
        Cover place{Cover::kStone, x, y, kHigh};
        place.level = false;
        place.foot = 0;
        return place;
    };
    Rain rain;
    rain.allow(40, 1);
    int runs = 0, deep = 0;
    for (int step = 0; step < 300; step++) {
        Rain::Sky sky = sky_at(static_cast<float>(step));
        sky.cover = wall;
        rain.step(sky);
        for (const Rain::Trace& trace : rain.traces()) {
            if (trace.kind != Rain::Trace::kRun) continue;
            runs++;
            deep += trace.z - static_cast<float>(trace.age) * Rain::kRuns < 0;
        }
    }
    check(runs > 1000, "water runs down a low wall, too: " + std::to_string(runs));
    check_same(deep, 0, "it runs on below the ground");
}

// What the flat picture shows behind a tower is on its side here, and the way from there to the eye goes through it.
void test_towers() {
    const TiltedCamera::Way eye{128, 400, 300};
    for (const bool is_round : {true, false}) {
        const Props::Raised body{128, 100, 14, 8, 60, is_round};
        const auto met = [&](float x, float y, float z) {
            Cover place{Cover::kEarth, x, y, z};
            meet(body, eye, place);
            return place;
        };
        const double deep = is_round ? body.wide : body.deep;
        const Cover behind = met(128, 80, 10), beside = met(150, 100, 0), before = met(128, 130, 0), above = met(128, 100, 60);
        check(!behind.level && behind.on == Cover::kStone && std::fabs(behind.y - (body.y + deep)) < 0.1 && behind.z > 10 && behind.z < body.high,
              "a drop behind it meets its side");
        check(beside.level && beside.x == 150 && before.level && before.y == 130 && above.x == 128, "one beside it, before it or on its top does not");
        check(above.level != is_round, "there is no room for a ring on top of a tower");
        const Cover high = met(128, 90, 55);
        check(!high.level && std::fabs(high.z - body.high) < 0.1 && high.y < body.y + deep, "a little below its top it meets that");
    }
}

// A shower of the village comes and goes softly, and what drips from a roof falls as deep as it is high.
void test_showers() {
    int landed[3] = {};
    for (int i = 0; i < 3; i++) {
        Rain rain;
        rain.allow(40, 1);
        for (int step = 0; step < 1200; step++) {
            Rain::Sky sky = sky_at(static_cast<float>(step));
            sky.much = static_cast<float>(i) * 0.5f;
            rain.step(sky);
            for (const Rain::Trace& trace : rain.traces()) landed[i] += trace.age <= 0;
        }
    }
    check(landed[0] == 0 && landed[1] > landed[2] / 3 && landed[1] < landed[2] * 2 / 3, "half of a shower is half of the rain: " + std::to_string(landed[1]) + " of " + std::to_string(landed[2]));

    Rain rain;
    rain.allow(40, 1);
    for (int step = 0; step < 100; step++) rain.step(sky_at(static_cast<float>(step)));
    const size_t before = rain.drops().size();
    for (int step = 100; step < 160; step++) {
        Rain::Sky sky = sky_at(static_cast<float>(step));
        sky.much = 0;
        rain.step(sky);
    }
    check(before > 0 && rain.drops().empty(), "when it stops what is in the air still lands, and nothing after it");

    for (int step = 160; step < 260; step++) {
        Rain::Sky sky = sky_at(static_cast<float>(step));
        sky.much = 0;
        if (step == 200) rain.drip(100, 120, 30, 4, Cover::kPuddle, 0.5f);
        rain.step(sky);
        for (const Rain::Trace& trace : rain.traces()) landed[0] += trace.age <= 0 && is_near(trace.x, trace.y, {Cover::kPuddle, 100, 120, 4}) && trace.z == 4;
    }
    check(landed[0] > 0 && rain.beads().empty(), "a drop from the eaves lands on what is below them");
}

// A gust shakes the water out of the crowns, and they go on dripping while the wind rests after it.
void test_crowns() {
    constexpr int kLonger = 110;  // than that no gust is remembered
    int rests = 0, drips = 0, too_soon = 0, too_long = 0;
    float most = 0, first = 0, last = 0;
    for (int step = 200; step < 6000; step++) {
        const float time = static_cast<float>(step), now = Wind::gust(100, 100, time), shaken = Storm::shaken_at(100, 100, time);
        float before = 0;
        for (int ago = 1; ago <= kLonger; ago++) before = std::max(before, Wind::gust(100, 100, time - static_cast<float>(ago)));
        too_soon += now >= before && shaken > 0;
        too_long += before < 0.02f && shaken > 0.02f;
        most = std::max(most, shaken);
        if (now > 0.02f || Wind::gust(100, 100, time - 1) <= 0.02f) continue;
        // The wind has just gone to rest.
        rests++;
        drips += shaken > 0.1f;
        first += shaken;
        last += Storm::shaken_at(100, 100, time + 70);
    }
    check_same(too_soon, 0, "so often one drips while its gust still grows");
    check_same(too_long, 0, "so often one drips long after it");
    check(most > 0.5f && most <= 1, "a strong gust shakes off much of what they hold: " + std::to_string(most));
    check(rests > 2 && drips == rests, "they drip on when the wind rests: " + std::to_string(drips) + " of " + std::to_string(rests));
    check(last < first * 0.6f, "and less and less: " + std::to_string(last) + " after " + std::to_string(first));
}

void test_hearing() {
    // Same drops in the same gust. Only where the listener stands changes.
    Rain rain;
    Rain::Sky sky = sky_at(200);
    for (int i = 0; i < 12; i++) {
        const float row = 90 + static_cast<float>(i);
        rain.aim(sky, {Cover::kLeaves, 0, row, 0}, 6, 1);
        rain.aim(sky, {Cover::kGrass, 120, row, 0}, 6, 1);
        rain.aim(sky, {Cover::kEarth, 240, row, 0}, 6, 1);
    }
    const auto wood = Storm::listen(rain, 0, 96, 200);
    const auto verge = Storm::listen(rain, 120, 96, 200);
    const auto path = Storm::listen(rain, 240, 96, 200);
    check(wood.leaves > path.leaves && wood.leaves > verge.leaves, "branches nearby carry more of the rain");
    check(verge.grass > wood.grass && verge.grass > path.grass, "the fine spray is strongest in the grass");
    check(path.ground > verge.ground && path.ground > wood.ground, "the heavier drops reach open ground");
    Rain far;
    far.aim(sky, {Cover::kLeaves, 73, 96, 0}, 6, 1);
    const auto distant = Storm::listen(far, 0, 96, 200);
    check(distant.leaves == Storm::listen(Rain{}, 0, 96, 200).leaves, "a drop beyond earshot adds no rustle");
    check(wood.leaves > distant.leaves && wood.ground < distant.ground, "nearby leaves shelter the ground in the same gust");
    float most = 0, least = 2, shower = 0;
    for (int step = 0; step < 720; step++) {
        const auto heard = Storm::listen(rain, 0, 96, static_cast<float>(step));
        shower = std::max(shower, Storm::listen(rain, 0, 96, static_cast<float>(step), false).leaves);
        least = std::min(least, heard.leaves);
        most = std::max(most, heard.leaves);
    }
    check(least > 0 && most > least + 0.3f && most < 2, "a gust changes the rustle even for somebody standing still");
    check(most > shower + 0.1f, "a village shower has less wind than the storm in the forest");
    const auto inside = Storm::under_roof();
    check(inside.trees == 1 && inside.leaves < 0.3f && inside.grass < 0.2f && inside.ground < 0.2f, "a roof keeps the distant trees and softens drops close by");
    check_same(static_cast<int>(rain.drops().size()), 36, "listening leaves every drop in place");
}

void test_rings() {
    const Pixels noise = make_noise();
    Rings rings;
    check(!rings.ready() && !rings.is_puddle(100, 100), "without the shader's picture there are no rings");
    rings.read(&noise);
    check(rings.ready(), "with it there are");
    int wet = 0;
    constexpr int kSide = 400;
    for (int y = 0; y < kSide; y += 4) {
        for (int x = 0; x < kSide; x += 4) wet += rings.is_puddle(static_cast<float>(x), static_cast<float>(y));
    }
    const double part = wet / (kSide * kSide / 16.0);
    check(part > 0.08 && part < 0.6, "a part of a path is under water: " + std::to_string(part));
    // The puddles of the village have no grid in their outlines, but where so much has collected there is as much water.
    int storm = 0, shower = 0;
    for (int y = 0; y < 2400; y += 12) {
        for (int x = 0; x < 2400; x += 12) storm += rings.water_at(static_cast<float>(x), static_cast<float>(y)) > 0.6f, shower += rings.pool_at(static_cast<float>(x), static_cast<float>(y)) > 0.6f;
    }
    check(shower > storm * 0.75 && shower < storm * 1.25, "a shower leaves as many puddles there: " + std::to_string(shower) + " beside " + std::to_string(storm));
    bool fits = true;
    for (int i = 0; i < 400; i++) {
        const float x = static_cast<float>(i * 7 % kSide), y = static_cast<float>(i * 13 % kSide), space = rings.space_at(x, y), sky = rings.sky_at(x, y, 500);
        fits = fits && (space == 0 || (rings.is_puddle(x - space, y) && rings.is_puddle(x + space, y))) && sky >= 0 && sky <= 1;
    }
    check(fits, "a wave ends before the bank");

    // A drop that is sent to a ring arrives when it opens, and each ring is asked for once.
    Rain rain;
    int sent = 0;
    bool in_time = true;
    std::vector<Rectangle> asked;
    for (int step = 0; step < 200; step++) {
        const Rectangle room{40, 40, 200, 160};
        rings.each_due(room, static_cast<float>(step), [&](float x, float y, float left, float number) {
            sent++;
            in_time = in_time && left > 0 && left < 26 && number >= 0 && number < 1 && x > room.left - 14 && y > room.top - 14 && x < room.right + 14 && y < room.bottom + 14;
            const float opens = static_cast<float>(step) + left;
            for (const Rectangle& other : asked) in_time = in_time && !(std::fabs(other.left - x) < 0.01f && std::fabs(other.top - y) < 0.01f && std::fabs(other.right - opens) < 1);
            asked.push_back({x, y, opens, 0});
        });
    }
    check(sent > 100, "rings open all the time");
    check(in_time, "each of them is known once, and early enough for a drop to fall there");
}

}  // namespace

int main() {
    test_landing();
    test_curtains();
    test_bodies();
    test_water();
    test_walls();
    test_feet();
    test_towers();
    test_showers();
    test_crowns();
    test_hearing();
    test_rings();
    return result();
}
