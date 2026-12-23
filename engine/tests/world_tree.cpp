// The search tree for collisions: does it find what looking at every box finds, whatever goes in and out? Then how long questions
// and movements take in a room like the largest ones of the game. It needs neither the game nor the recordings.
//
//     test_world_tree [SEED]
//
// The order of its answers is not tested here. That is what `probe/hits`, `language/instances`, `walk/*`, `tour/*`, `tour12/*` and the
// pictures with leaves do.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <limits>
#include <vector>

#include "core/random.h"
#include "world/tree.h"

using namespace beyond;

namespace {

int mistakes = 0;

void check(bool right, const char* what) {
    if (right) return;
    if (mistakes++ < 20) printf("WRONG: %s\n", what);
}

// --- Finding ---------------------------------------------------------------------------------------------------------

enum Kind { kWalls, kAnywhere, kOnePlace, kPoints, kHuge, kNoNumbers, kKinds };
const char* const names[kKinds] = {"walls side by side", "anywhere", "all at a few places", "without a size", "of all sizes", "with sides that are no numbers"};

Box any_box(Random& dice, int kind) {
    const auto number = [&](int count) { return static_cast<float>(dice.below(count)); };
    switch (kind) {
        case kWalls: {
            const float x = 16 * number(30), y = 16 * number(30);
            return {x, y, x + 16, y + 16};
        }
        case kOnePlace: {
            const float x = number(3) / 3;
            return {x, x, x + 10, x + 10};
        }
        case kPoints: {
            const float x = number(500), y = number(500);
            return {x, y, x, y};
        }
        case kNoNumbers:
            if (dice.below(4) == 0) {
                constexpr float kNone = std::numeric_limits<float>::quiet_NaN(), kEndless = std::numeric_limits<float>::infinity();
                return dice.below(2) ? Box{kNone, kNone, kNone, kNone} : Box{-kEndless, 0, kEndless, number(9)};
            }
            break;
        default: break;
    }
    const float longest = kind == kHuge ? 1000 : 40;
    const float x = static_cast<float>(dice.real()) * 500 - 50, y = static_cast<float>(dice.real()) * 500 - 50;
    return {x, y, x + static_cast<float>(dice.real()) * longest, y + static_cast<float>(dice.real()) * longest};
}

// The tree only knows whole numbers.
Box rounded(const Box& box) { return {std::rint(box.left), std::rint(box.top), std::rint(box.right), std::rint(box.bottom)}; }

bool reach(const Box& a, const Box& b) { return !(a.left > b.right || a.right < b.left || a.top > b.bottom || a.bottom < b.top); }

void test_finding(Random& dice, int kind) {
    constexpr int kThings = 400;
    SearchTree tree;
    std::vector<Box> boxes(kThings);
    std::vector<bool> inside(kThings);
    size_t found = 0;
    for (int round = 0; round < 60000; round++) {
        // Now it fills, now it empties, so that it grows and shrinks by whole levels.
        const auto thing = static_cast<size_t>(dice.below(kThings));
        const bool fills = round / 5000 % 2 == 0;
        if (inside[thing] || !fills) {
            tree.remove(static_cast<int>(thing));  // also one that is not there
            inside[thing] = false;
        }
        if (fills || dice.below(3) == 0) {
            if (inside[thing]) continue;
            boxes[thing] = any_box(dice, kind);
            tree.insert(static_cast<int>(thing), boxes[thing]);
            inside[thing] = boxes[thing].left == boxes[thing].left;
        }
        check(tree.holds(static_cast<int>(thing)) == inside[thing], "what it holds");
        if (round % 10) continue;
        const Box area = any_box(dice, kind == kPoints || kind == kNoNumbers ? kAnywhere : kind);
        std::vector<bool> met(kThings);
        tree.visit(area, [&](int number) {
            check(!met[static_cast<size_t>(number)], "one thing twice");
            met[static_cast<size_t>(number)] = true;
            found++;
            return false;
        });
        for (size_t n = 0; n < kThings; n++) {
            check(met[n] == (inside[n] && reach(rounded(boxes[n]), rounded(area))), "what lies in an area");
            check(met[n] || !inside[n] || !reach(boxes[n], area), "rounding has lost something");
        }
    }
    for (int n = 0; n < kThings; n++) tree.remove(n);
    check(!tree.visit({-1e9f, -1e9f, 1e9f, 1e9f}, [](int) { return true; }), "something is left in an empty tree");
    printf("%-32s %zu hits\n", names[kind], found);
}

void test_stopping() {
    SearchTree tree;
    for (int n = 0; n < 100; n++) tree.insert(n, {static_cast<float>(n), 0, static_cast<float>(n + 1), 1});
    int calls = 0;
    check(tree.visit({0, 0, 100, 1}, [&](int) { return ++calls == 7; }), "it says that somebody has stopped it");
    check(calls == 7, "it goes on after the seventh");
    check(!tree.visit({-5, 0, -4, 1}, [&](int) { return true; }), "nothing lies there");
    tree.clear();
    check(!tree.holds(3) && !tree.visit({0, 0, 100, 1}, [&](int) { return true; }), "it is empty after `clear`");
}

// --- Speed -----------------------------------------------------------------------------------------------------------

double now() {
    timespec time;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &time);
    return static_cast<double>(time.tv_sec) + 1e-9 * static_cast<double>(time.tv_nsec);
}

// 1,500 walls of 16 x 16 pixels in a room of 2048 x 2048, in rows and columns like the walls of rooms, and 100 that walk around.
void measure(Random& dice) {
    constexpr int kWallCount = 1500, kWalkers = 100, kRounds = 3000;
    std::vector<Box> boxes;
    while (boxes.size() < kWallCount) {
        const bool across = dice.below(2);
        float x = 16 * static_cast<float>(dice.below(100)), y = 16 * static_cast<float>(dice.below(100));
        for (int64_t length = 8 + dice.below(20); length > 0 && boxes.size() < kWallCount; length--) {
            boxes.push_back({x, y, x + 16, y + 16});
            (across ? x : y) += 16;
        }
    }
    double before = now();
    SearchTree tree;
    for (int n = 0; n < kWallCount; n++) tree.insert(n, boxes[static_cast<size_t>(n)]);
    printf("putting %d walls in: %.2f ms\n", kWallCount, (now() - before) * 1e3);

    std::vector<Box> walkers;
    for (int n = 0; n < kWalkers; n++) {
        const float x = static_cast<float>(dice.real()) * 1800, y = static_cast<float>(dice.real()) * 1800;
        walkers.push_back({x, y, x + 14, y + 14});
        tree.insert(kWallCount + n, walkers.back());
    }
    before = now();
    for (int round = 0; round < kRounds; round++) {
        for (int n = 0; n < kWalkers; n++) {
            Box& box = walkers[static_cast<size_t>(n)];
            const float step = round / 50 % 2 ? -1.25f : 1.25f;
            box.left += step, box.right += step;
            tree.remove(kWallCount + n);
            tree.insert(kWallCount + n, box);
        }
    }
    printf("one that has moved: %.3f us\n", (now() - before) * 1e6 / (kRounds * kWalkers));
    size_t near = 0;
    before = now();
    for (int round = 0; round < kRounds; round++) {
        for (const Box& box : walkers) {
            tree.visit(box, [&](int) {
                near++;
                return false;
            });
        }
    }
    printf("a question: %.3f us, %.1f boxes are near\n", (now() - before) * 1e6 / (kRounds * kWalkers), static_cast<double>(near) / (kRounds * kWalkers));
}

}  // namespace

int main(int count, char** arguments) {
    Random dice(count > 1 ? static_cast<uint32_t>(std::atoi(arguments[1])) : 1);
    for (int kind = 0; kind < kKinds; kind++) test_finding(dice, kind);
    test_stopping();
    measure(dice);
    printf("%s\n", mistakes ? "There are mistakes" : "everything is right");
    return mistakes > 0;
}
