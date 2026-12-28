// What glows in the upper storey of a floor (view/storey_glow.h): when it beats, that nothing jumps, and how much of its light every corner of the stone beside it has.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "system_checks.h"
#include "view/matter.h"
#include "view/paint_box.h"
#include "view/solids.h"
#include "view/storey_glow.h"
#include "view/storey_mason.h"
#include "view/wood_grain.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

constexpr int kPeriod = 400;

// A swell every 400 steps that needs one for each row, smaller while somebody fights. When the boss is gone it is out after 100.
StoreyGlow::Beat beat_of(const StoreyGlow::Clock& clock) {
    const float gone = static_cast<float>(std::max(clock.boss_gone, 0)) / 100;
    return {static_cast<float>(clock.steps % kPeriod) / kPeriod, 1.0f / kPeriod, 0.25f * std::max(1 - gone, 0.0f), 0.75f * clock.calm};
}
constexpr StoreyGlow::Habit kHabit{{0.8f, 0.2f, 0.1f}, beat_of};

float light_at(const StoreyGlow& glow, double row) { return glow.beat(kHabit).at(row); }

void check_a_swell() {
    StoreyGlow glow;
    glow.update({11}, 0);
    float least = 9, most = 0, jump = 0, last = light_at(glow, 0), best_south = 0;
    int north = 0, south = 0;
    for (int step = 1; step <= kPeriod; step++) {
        glow.update({11}, 1);
        const float now = light_at(glow, 0), there = light_at(glow, 150);
        if (now > most) north = step;
        if (there > best_south) best_south = there, south = step;
        least = std::min(least, now), most = std::max(most, now), jump = std::max(jump, std::fabs(now - last)), last = now;
    }
    check(std::fabs(least - 0.25f) < 0.001f && std::fabs(most - 1) < 0.001f, "some of it is always there, and all of it in the middle of a swell");
    check(jump < 0.03f, "it comes and goes softly");
    check(std::abs((south - north + kPeriod) % kPeriod - 150) < 3, "it runs to the south");
    StoreyGlow slow;
    slow.update({11}, 0);
    for (int step = 0; step < 100; step++) glow.update({11}, 1);
    for (int step = 0; step < 125; step++) slow.update({11}, 4);
    check(std::fabs(light_at(glow, 30) - light_at(slow, 30)) < 0.0001f, "however many pictures there are in a second");
}

void check_a_fight() {
    StoreyGlow glow;
    float last = 0, jump = 0, most = 0;
    for (int step = 0; step < 60; step++) glow.update({11}, 1), last = light_at(glow, 0);
    for (int step = 0; step < 1500; step++) {
        glow.update({11, false}, 1);
        const float now = light_at(glow, 0);
        jump = std::max(jump, std::fabs(now - last)), last = now;
        if (step > 80) most = std::max(most, now);
    }
    check(jump < 0.04f && std::fabs(most - 0.25f) < 0.001f, "while somebody fights it goes to rest and stays there");
    most = 0;
    for (int step = 0; step < kPeriod + 80; step++) glow.update({11}, 1), most = std::max(most, light_at(glow, 0));
    check(most > 0.99f, "after that it beats as before");
}

void check_the_boss() {
    StoreyGlow glow;
    for (int step = 0; step < 90; step++) glow.update({11, true, true}, 1);
    float most = 0;
    for (int step = 0; step < 900; step++) glow.update({11, true, true}, 1), most = std::max(most, light_at(glow, 0));
    check(std::fabs(most - 0.25f) < 0.001f, "where he lives nothing swells, and he is not dead because he sleeps");
    for (int step = 0; step < 200; step++) glow.update({11, false, true}, 1);
    check(light_at(glow, 0) > 0.24f, "nor while he fights");
    for (int step = 0; step < 101; step++) glow.update({11, true, true}, 1);
    check(light_at(glow, 0) < 0.001f, "once he is not awake any more the floor knows it");
    glow.update({11}, 200);
    check(glow.beat(kHabit).rest == 0, "in its other rooms as well");
    glow.update({12}, 1);
    check(glow.beat(kHabit).rest > 0.2f, "and the next floor begins anew");
}

void check_floors_without() {
    StoreyGlow glow;
    for (int step = 0; step < 300; step++) glow.update({1, step < 100}, 1);
    const StoreyGlow::Beat beat = glow.beat({});
    check(beat.at(0) == 1 && beat.at(77) == 1, "without a beat it is alike at any time and everywhere");
}

// So much light has a place as it is near to one point, if it looks there.
double near_to(const Vector& point, const Vector& at, const Vector& facing) {
    const Vector way = point - at;
    return std::max(1 - length(way) / 20, 0.0) * (dot(way, facing) > 0 ? 1 : 0.5);
}

void check_the_stone() {
    constexpr int kRock = 10;  // rough: with its light smooth stone would lose the word for that (wall_paint)
    const BuiltHall hall(make_hall(0, false));
    const StoreySite site(*hall.relief.walls, {}, kRock);
    for (const UpperStorey::Run& run : site.runs) {
        std::vector<Corner> corners;
        const StoreyMason mason(site, run, corners, {});
        const double middle = mason.right_of((run.from + run.to) / 2);
        const Vector point{middle + 4, 6, 20};
        const auto plate = [&](const StoreyMason::Paint& paint, double from) { mason.at(1).surface(4, 1, paint, [&](double across, double below) { return Vector{middle + from + 16 * across, 1, 26 - 12 * below}; }); };
        plate(mason.stone(3), -8);
        const std::vector<Corner> plain = corners;
        mason.lit(0, [&](const Vector& at, const Vector& facing) { return near_to(point, at, facing); });
        double wrong = 0;
        int told = 0;
        for (size_t i = 0; i < corners.size(); i++) {
            const Corner &corner = corners[i], &before = plain[i], bare = WoodGrain::without(corner);
            const double along = mason.right_of(static_cast<double>(mason.is_north() ? corner.x : corner.y)), up = static_cast<double>(corner.z) - site.walls.base() - site.walls.high();
            bool cut = true;
            told += WoodGrain::is_told(corner) && (corner.colour >> 24 & kBeats);
            wrong = std::max(wrong, std::fabs(WoodGrain::place_of(corner, cut).along / 60 - near_to(point, {along, 1, up}, {0, 1, 0})));
            check(!cut && corner.x == before.x && corner.y == before.y && corner.z == before.z && (corner.colour & 0xffffff) == (before.colour & 0xffffff), "nothing else of it changes");
            const double column = static_cast<double>(bare.u) - std::floor(static_cast<double>(before.u) / PaintBox::kField) * PaintBox::kField;
            check(is_lit_from_above(static_cast<double>(before.u)) && column == 1.5 && std::floor(bare.v) == std::floor(before.v), "nor its colour, and it is still the wall's own stone (own_stone in stone_shaders.h)");
        }
        check(told == static_cast<int>(corners.size()) && wrong < 0.01, "every corner has as much of the light as gets there");
        const size_t first = corners.size();
        plate(mason.stone(3), 60);
        mason.lit(first, [&](const Vector& at, const Vector& facing) { return near_to(point, at, facing); });
        check(std::none_of(corners.begin() + static_cast<std::ptrdiff_t>(first), corners.end(), [](const Corner& corner) { return WoodGrain::is_told(corner) || (corner.colour >> 24 & kBeats); }), "further away stone stays as it is");
        const size_t shining = corners.size();
        plate(StoreyMason::glow(PaintBox::kGarnet, 0.5), 0);
        const uint32_t colour = corners[shining].colour;
        check((colour >> 24 & 31) == Matter::kFire && (colour >> 24 & kBeats) && std::abs(static_cast<int>(colour >> 16 & 255) - 118) < 12, "what glows with a number has that in its corners");
        const size_t steady = corners.size();
        plate(StoreyMason::steady_glow(PaintBox::kIce, 0.5), 0);
        check((corners[steady].colour >> 24) == (Matter::kFire | kBeats | kSteady) && (corners[steady].colour >> 16 & 255) == (colour >> 16 & 255), "and what does not beat has it as well");
        const size_t old = corners.size();
        plate(StoreyMason::glow(PaintBox::kGarnet), 0);
        check(!(corners[old].colour >> 24 & kBeats), "and what has none is alike at any time");
    }
}

}  // namespace

int main() {
    check_a_swell();
    check_a_fight();
    check_the_boss();
    check_floors_without();
    check_the_stone();
    return result();
}
