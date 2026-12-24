// The rain of the HD-2D view: view/rain.h and view/rings.h.
#include <algorithm>
#include <cmath>

#include "system_checks.h"
#include "view/made_pictures.h"
#include "view/rain.h"
#include "view/rings.h"
#include "view/wind.h"

using namespace beyond;

namespace {

Cover::On ground = Cover::kEarth;

// The same everywhere, but nothing in the west.
Cover cover(const void*, float x, float y) {
    if (x < 20) return {};
    return {ground, x, y, 0};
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
    test_rings();
    return result();
}
