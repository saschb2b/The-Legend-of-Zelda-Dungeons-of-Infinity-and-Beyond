// The light that falls into a room from outside (view/openings.h), and how far every place is from the next wall (view/wall_map.h).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

#include "system_checks.h"
#include "view/openings.h"
#include "view/wall_map.h"

using namespace beyond;

namespace {

constexpr Opening::Kind kAll[] = {Opening::kArch, Opening::kBars, Opening::kGrate, Opening::kLeaves, Opening::kGlass, Opening::kPointed, Opening::kSquare};
constexpr float kAcross = 0.30f, kDown = 0.48f, kWalls = 40;

void test_patches() {
    const Rectangle small{0, 0, 256, 224}, long_one{512, 224, 768, 672}, wide{0, 0, 512, 224};
    bool inside = true, some = true, even = true;
    for (const Opening::Kind kind : kAll) {
        for (const Rectangle& room : {small, long_one, wide}) {
            const std::vector<Opening> all = openings_of(room, kind, kAcross, kDown, 0.5f, 1);
            some = some && all.size() > 1 && all[0].kind == Opening::kPool;
            float left = room.right, right = room.left;
            for (const Opening& one : all) {
                if (one.kind == Opening::kPool) continue;
                const float last = one.x + one.slant * one.length;
                inside = inside && std::min(one.x, last) - one.half > room.left + kWalls - 12 && std::max(one.x, last) + one.half < room.right - kWalls + 12;
                inside = inside && one.y >= room.top + kWalls && one.y + one.length < room.bottom - 8;
                left = std::min(left, one.x);
                right = std::max(right, last);
            }
            even = even && std::fabs((left + right) / 2 - (room.left + room.right) / 2) < 1;
        }
    }
    check(some, "every kind of window has patches of light in every size of room");
    check(inside, "they lie on the floor");
    check(even, "and in its middle from left to right");
    check(openings_of(small, Opening::kArch, kAcross, kDown, 0.5f, 0).size() == 1, "without windows there is only the light in the middle");
    check(openings_of(small, Opening::kPool, kAcross, kDown, 0, 1).empty(), "and without that nothing");
}

void test_arrives() {
    const Rectangle room{0, 0, 256, 224};
    const std::vector<Opening> pool = openings_of(room, Opening::kPool, kAcross, kDown, 0.5f, 0), windows = openings_of(room, Opening::kPointed, kAcross, kDown, 0.4f, 0.8f);
    check(light_through(pool, 128, 118) == 0.5f && light_through(pool, 128, -100) == 0, "the middle of the room has the most light, and there is none far away");
    float most = 0, steepest = 0;
    bool whole = true;
    for (float y = 0; y < 224; y += 1) {
        float last = light_through(windows, 0, y);
        for (float x = 0; x < 256; x += 0.5f) {
            const float here = light_through(windows, x, y);
            whole = whole && here >= 0 && here <= 1;
            steepest = std::max(steepest, std::fabs(here - last));
            most = std::max(most, here);
            last = here;
        }
    }
    check(whole && most > 0.7f, "a window lets most of the light in, and never more than there is");
    check(steepest < 0.25f, "who walks into its light gets it bit by bit");
}

void test_distances() {
    constexpr int kWidth = 40, kHeight = 30;
    std::mt19937 chance(7);
    float worst = 0;
    for (int turn = 0; turn < 20; turn++) {
        std::vector<uint8_t> marked(kWidth * kHeight);
        for (int i = 0; i <= turn * 3; i++) marked[chance() % marked.size()] = 1;
        const std::vector<float> far = distances(marked, kWidth, kHeight);
        for (int i = 0; i < kWidth * kHeight; i++) {
            float least = 1e9f;
            for (int j = 0; j < kWidth * kHeight; j++) {
                if (marked[static_cast<size_t>(j)]) least = std::min(least, std::hypot(static_cast<float>(i % kWidth - j % kWidth), static_cast<float>(i / kWidth - j / kWidth)));
            }
            worst = std::max(worst, std::fabs(least - far[static_cast<size_t>(i)]));
        }
    }
    check(worst < 0.3f, "every cell knows how far it is to the next marked one");
}

}  // namespace

int main() {
    test_patches();
    test_arrives();
    test_distances();
    return result();
}
