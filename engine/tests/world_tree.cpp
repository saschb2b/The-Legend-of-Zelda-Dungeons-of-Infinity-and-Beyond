// The search tree for collisions: does it find what looking at every box finds, whatever goes in and out? Then how long questions
// and movements take in a room like the largest ones of the game. It needs neither the game nor the recordings.
//
//     test_world_tree [SEED]
//
// The order of its answers is not tested here. That is what `probe/hits`, `language/instances`, `walk/*`, `tour/*`, `tour12/*` and the
// pictures with leaves do. Only that a tree which was made like another one answers in the same order, now and after everything
// that happens to both of them.
#include <algorithm>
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

// --- Once more -------------------------------------------------------------------------------------------------------

bool is_same(const SearchTree& a, const SearchTree& b) {
    const auto equal = [](const SearchTree::Told& x, const SearchTree::Told& y) {
        return x.level == y.level && x.number == y.number && x.left == y.left && x.top == y.top && x.right == y.right && x.bottom == y.bottom;
    };
    const std::vector<SearchTree::Told> one = a.told(), other = b.told();
    return std::equal(one.begin(), one.end(), other.begin(), other.end(), equal);
}

std::vector<int> order(const SearchTree& tree, const Box& area) {
    std::vector<int> found;
    tree.visit(area, [&](int number) {
        found.push_back(number);
        return false;
    });
    return found;
}

void test_making_like(Random& dice, int kind) {
    constexpr int kThings = 300;
    SearchTree tree, other;
    size_t most = 0;
    for (int round = 0; round < 6000; round++) {
        const auto thing = static_cast<int>(dice.below(kThings));
        const Box box = any_box(dice, kind);
        // A few are left again and again, as when the next floor begins
        const bool empties = round % 1500 > 1000;
        const bool goes_in = !tree.holds(thing) && dice.below(empties ? 20 : 2) == 0;
        tree.remove(thing);
        if (goes_in) tree.insert(thing, box);
        if (round % 50 == 0) check(other.make_like(tree.told()), "what a tree has told is no tree");
        else other.remove(thing);
        if (round % 50 && goes_in) other.insert(thing, box);
        most = std::max(most, tree.told().size());
        const Box area = any_box(dice, kind == kPoints || kind == kNoNumbers ? kAnywhere : kind);
        check(is_same(tree, other) && order(tree, area) == order(other, area), "a tree made like another one is another one");
    }
    printf("%-32s made again with up to %zu entries\n", names[kind], most);
}

void test_nonsense(Random& dice) {
    const auto is_none = [](const std::vector<SearchTree::Told>& told, const char* what) {
        SearchTree tree;
        tree.insert(3, {0, 0, 1, 1});
        check(!tree.make_like(told), what);
        check(tree.told().empty() && !tree.holds(3), "it is not empty after nonsense");
        tree.insert(3, {0, 0, 1, 1});
        check(order(tree, {0, 0, 9, 9}) == std::vector<int>{3}, "it is of no use after nonsense");
    };
    const auto leaf = [](int number) { return SearchTree::Told{0, number, 0, 0, 5, 5}; };
    const auto above = [](int level) { return SearchTree::Told{level, -1, 0, 0, 0, 0}; };
    is_none({leaf(1), leaf(1)}, "one thing twice");
    is_none({leaf(-1)}, "a thing without a number");
    is_none({{0, 1, 5, 0, 0, 5}}, "a box that ends before it begins");
    is_none({leaf(1), leaf(2), leaf(3), leaf(4), leaf(5), leaf(6), leaf(7)}, "seven in one node");
    is_none({above(1), leaf(1), leaf(2)}, "a single node below the root");
    is_none({above(1), leaf(1), leaf(2), above(1), leaf(3)}, "a node with a single entry");
    is_none({above(1), above(1)}, "nodes with nothing in them");
    is_none({above(2), leaf(1), leaf(2), above(2), leaf(3), leaf(4)}, "a level is missing");
    is_none({leaf(1), above(1), leaf(2), leaf(3)}, "a node beside a thing");
    is_none({above(-1)}, "a level below the leaves");
    is_none({above(1000000)}, "a tree without an end");
    SearchTree tree;
    check(tree.make_like({}) && tree.told().empty(), "an empty one");
    for (int round = 0; round < 20000; round++) {
        std::vector<SearchTree::Told> told;
        for (int64_t n = dice.below(12); n > 0; n--) told.push_back(dice.below(3) ? leaf(static_cast<int>(dice.below(30))) : above(static_cast<int>(dice.below(4))));
        SearchTree any;
        if (any.make_like(told)) check(any.told().size() == told.size(), "it is not like that");
        any.insert(40, {0, 0, 1, 1});
        any.remove(40);
    }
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
    for (int kind = 0; kind < kKinds; kind++) test_making_like(dice, kind);
    test_nonsense(dice);
    test_stopping();
    measure(dice);
    printf("%s\n", mistakes ? "There are mistakes" : "everything is right");
    return mistakes > 0;
}
