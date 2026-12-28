// The cold air that wells out of a large chest (view/chest_cold.h), and what becomes of it on the floor (view/fog_flow.h).
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/chest_cold.h"
#include "view/chest_motion.h"
#include "view/fog_flow.h"

using namespace beyond;

namespace {

constexpr float kMiddle = 128, kFront = 100, kGone = 0.03f;  // the last one: as in GroundFog::step
constexpr Rectangle kPart{40, 50, 216, 176};

const ChestKind& large() { return *std::find_if(kChestTable, kChestTable + kChestKinds, [](const ChestKind& kind) { return kind.wide > 20; }); }

FogFlow::Ground floor_around(const void*, float x, float y) {
    FogFlow::Ground ground;
    if (std::fabs(x - kMiddle) < static_cast<float>(large().wide) / 2 && y < kFront && y > kFront - static_cast<float>(large().deep)) ground.open = 0;
    return ground;
}

void check_when() {
    const double open = open_of(large());
    float before = 0, most = 0, jumps = 0;
    bool is_early = false;
    for (int since = 0; since <= 2 * kColdEnds; since++) {
        for (const ChestKind& kind : kChestTable) {
            const float much = cold_from(kind, since, kMiddle, kFront).much;
            if (&kind != &large() && much != 0) check(false, std::string(kind.sprite) + ": none comes out of a small one or of a present");
        }
        const float much = cold_from(large(), since, kMiddle, kFront).much;
        is_early |= much > 0 && pose_of(large(), since).lid <= 0;
        jumps = std::max(jumps, std::fabs(much - before));
        most = std::max(most, much);
        before = much;
        if (since >= kColdEnds && much != 0) check(false, "after " + std::to_string(since) + " steps no more comes");
    }
    check(!is_early, "none comes while the lid is shut");
    check(cold_from(large(), 0, kMiddle, kFront).much == 0 && most > 0.5f && most < 1, "it comes: " + std::to_string(most));
    check(jumps < 0.15f, "it begins and ends slowly, by " + std::to_string(jumps) + " in a step");
    check(pose_of(large(), kColdEnds / 2).lid > 0.9 * open && cold_from(large(), kColdEnds / 2, kMiddle, kFront).much > 0.25f, "it still wells when the lid is at rest");
}

void check_where() {
    const Pour cold = cold_from(large(), kColdEnds / 3, kMiddle, kFront);
    const ChestMouth mouth = mouth_of(large());
    check(cold.x == kMiddle && cold.y > kFront && cold.y < kFront + 1 && cold.across == 0 && cold.down > 0, "it runs to the front, from right before it");
    check(cold.wide < static_cast<float>(large().wide) / 2 && cold.wide > 10 && std::fabs(cold.high - static_cast<float>(mouth.high)) < 0.01f, "over the rim, from inside of its walls");
    check(cold.deep > 6 && cold.deep < static_cast<float>(large().deep), "and it lies in the box behind that");
    check(cold.spares > 3.2f && cold.spares < cold.wide / 2, "the lock stays free, and there is room beside it");
    check(cold.light.blue > cold.light.green && cold.light.green > cold.light.red && cold.light.blue < 1.5f * cold.light.red, "its light is that of cold air, nearly white");
    check(cold_from(large(), kColdEnds - 1, kMiddle, kFront).light.blue == cold.light.blue, "and stays in what lies on the floor when hardly any more comes");
}

// What was in there goes up out of the box in about a second, and nothing lies before it on its way.
void check_find() {
    constexpr float kHalf = 8;  // of a thing
    check(cold_from(large(), 20, kMiddle, kFront).clears > kHalf && cold_from(large(), 34, kMiddle, kFront).clears > kHalf, "the middle of the box is free while something rises there");
    check(cold_from(large(), 70, kMiddle, kFront).clears == 0, "and then it lies there as well");
}

// As GroundFog::step does it
void check_floor() {
    FogFlow flow;
    flow.open(4, 2);
    flow.go_inside(true);
    FogFlow::Source source;
    float under = 0, widest = 0, most = 0;
    int dry = 0;
    for (int since = 0; since < 900 && !dry; since++) {
        source.pour = cold_from(large(), since, kMiddle, kFront);
        source.gone += 0.05f;
        std::vector<FogFlow::Source> sources;
        if (source.pour.much > 0) sources.push_back(source);
        flow.go_on(since + 1, kPart, nullptr, &floor_around, {}, sources);
        under = std::max(under, flow.at(kMiddle, kFront - 7).much);
        most = std::max(most, flow.thickest());
        for (float aside = 0; aside < 88; aside += 4) {
            if (std::min(flow.at(kMiddle - aside, kFront + 10).much, flow.at(kMiddle + aside, kFront + 10).much) > 0.10f) widest = std::max(widest, aside);
        }
        if (since > kColdEnds && flow.thickest() < kGone) dry = since;
    }
    check(under == 0, "none of it lies under the chest");
    check(most > 0.5f && most <= FogFlow::kMost, "on the floor it lies as thick as in the forest at most: " + std::to_string(most));
    check(widest > 20 && widest < 72, "it spreads to both sides, " + std::to_string(widest) + " pixels");
    check(dry > 200 && dry < 480, "and it is gone some seconds after the lid is at rest: after " + std::to_string(dry) + " steps");
}

}  // namespace

int main() {
    check_when();
    check_where();
    check_find();
    check_floor();
    return result();
}
