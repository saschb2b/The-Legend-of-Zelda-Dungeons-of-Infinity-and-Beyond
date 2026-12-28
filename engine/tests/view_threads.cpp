// Threads of dust and sand that run down somewhere (view/threads.h), and the wave in which the sand on a ledge gets loose.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/sand_cone.h"
#include "view/threads.h"

using namespace beyond;

namespace {

constexpr double kTime = 12345;

Thread made(Thread::Of of) {
    Thread thread;
    thread.of = of;
    thread.from[0] = {100, 40, 30};
    thread.from[1] = {160, 40, 30};
    thread.to[0] = {100, 46, 0};
    thread.to[1] = {160, 46, 0};
    thread.seed = 5;
    return thread;
}

Thread begun(Thread thread, double since, double lasts = 0) {
    thread.since[0] = thread.since[1] = since;
    thread.lasts = lasts;
    return thread;
}

bool is_near(const Vector& a, const Vector& b, double far = 1e-6) { return length(a - b) <= far; }

// How much of all of it is in the air
double sum_of(const Thread& thread) {
    double sum = 0;
    for (int i = 0; i < strands_of(thread); i++) {
        ThreadStrand strand;
        if (!find_strand(thread, i, kTime, strand)) continue;
        for (const ThreadStrand::Place& place : strand.places) sum += place.much * (strand.places[ThreadStrand::kPlaces - 1].left - strand.places[0].left);
    }
    return sum;
}

void test_way(Thread::Of of) {
    const Thread thread = made(of);
    const int many = strands_of(thread);
    check(many >= 6 && many <= 12, "a line has some strands beside each other");
    for (int i = 0; i < many; i++) {
        ThreadStrand strand;
        check(find_strand(thread, i, kTime, strand), "what always runs is there");
        const ThreadStrand::Place &first = strand.places[0], &last = strand.places[ThreadStrand::kPlaces - 1];
        check(first.part == 0 && first.at.z == 30 && first.at.y == 40 && first.at.x > 99 && first.at.x < 161, "it begins on the one line");
        check(last.part == 1 && std::fabs(last.at.z) < 1e-9 && is_near(last.at, strand.end), "and lands on the other");
        check(std::fabs(last.left - thread.steps()) < 1e-9 && first.left == 0, "after as many steps as it needs");
        for (int k = 1; k < ThreadStrand::kPlaces; k++) {
            check(strand.places[k].at.z < strand.places[k - 1].at.z && strand.places[k].left > strand.places[k - 1].left, "from above to below");
            check(strand.places[k].much > 0.5 || strand.places[k].much == strand.places[k - 1].much, "and all of it is there");
        }
        if (of == Thread::kSand) check(strand.places[1].part < 0.20 && strand.places[3].part > 0.5, "sand gets faster and faster");
        if (of == Thread::kDust) check(std::fabs(strand.places[2].part - 0.5) < 0.12 && last.half > 1.5 * first.half, "dust does not, and it gets wider");
    }
}

// Its head comes down step for step, and nothing of it is anywhere before it has begun or after it is over.
void test_times(Thread::Of of) {
    constexpr double kLasts = 120;
    const Thread thread = made(of);
    ThreadStrand strand;
    bool is_there = false, jumps = false, ends = false;
    double before[16] = {}, most = 0;
    for (double since = -30; since < 400; since++) {
        const Thread now = begun(thread, since, kLasts);
        for (int i = 0; i < strands_of(now); i++) {
            const bool is = find_strand(now, i, kTime, strand);
            is_there = is_there || (is && since <= 0);
            const double head = is ? strand.places[ThreadStrand::kPlaces - 1].part : 0;
            jumps = jumps || (since < kLasts && head > before[i] + 0.09);
            before[i] = head;
            ends = ends || (is && since > now.ends());
            check(!is || (strand.places[0].left >= 0 && strand.places[ThreadStrand::kPlaces - 1].left <= now.steps() + 1e-9), "it is nowhere but on its way");
        }
        most = std::max(most, sum_of(now));
    }
    check(!is_there, "nothing is there before it begins");
    check(!jumps, "its head comes down step for step");
    check(!ends && sum_of(begun(thread, 300, kLasts)) == 0, "nor when it is over");
    check(most > 0 && sum_of(begun(thread, kLasts, kLasts)) < 0.55 * most, "it gets thin before it ends");
    double last = 1e9;
    bool grows = false;
    for (double since = 95; since < 200; since++) {
        const double sum = sum_of(begun(thread, since, kLasts));
        grows = grows || sum > last + 1;
        last = sum;
    }
    check(!grows, "and less and less is there");
}

// What a floor asks for has an end if it comes only now and then, and one sees it.
void test_usual() {
    for (const Thread::Of of : {Thread::kDust, Thread::kSand, Thread::kFlakes, Thread::kLeaves}) {
        const Thread thread = Thread::down(of, {10, 20, 34}, {10, 24, 0}, 3);
        check(is_near((thread.from[0] + thread.from[1]) * 0.5, {10, 20, 34}) && is_near((thread.to[0] + thread.to[1]) * 0.5, {10, 24, 0}), "it goes from the one place to the other");
        check(thread.colour.red > 0.1f && thread.colour.green > 0.1f && thread.colour.blue > 0.1f, "it has a colour");
        const bool has_end = of == Thread::kDust || of == Thread::kLeaves;
        check((thread.ends() < 1000) == has_end && thread.ends() > thread.steps(), "dust and a leaf are over some time");
        check(strands_of(thread) == (of == Thread::kDust || of == Thread::kSand ? 1 : 0), "and it is one thread");
    }
    // Whoever sees one thread of dust sees it for as long as it lasts, whichever that is.
    bool runs = true, is_over = true;
    for (int seed = 0; seed < 64; seed++) {
        const Thread thread = Thread::down(Thread::kDust, {10, 20, 34}, {10, 24, 0}, static_cast<uint8_t>(seed));
        runs = runs && flow_of(thread, 0, 0.6 * thread.lasts) > 0.95 && flow_of(thread, 0, 0.8 * thread.lasts) > 0.4;
        is_over = is_over && flow_of(thread, 0, thread.lasts) == 0;
    }
    check(runs && is_over, "a thread of dust runs for all of its time");
}

void test_much() {
    Thread thread = made(Thread::kSand);
    const double all = sum_of(thread);
    thread.much = 0.5;
    const double half = sum_of(thread);
    thread.much = 0;
    check(half > 0.2 * all && half < 0.8 * all && sum_of(thread) == 0, "a part of it is some of its strands");
    thread.much = 1;
    thread.from[1] = thread.from[0];
    thread.to[1] = thread.to[0];
    check(strands_of(thread) == 1, "from a point one strand runs");
    thread.from[1].x += 5000;
    check(strands_of(thread) <= 80, "and there is an end to it on the longest line");
    check(strands_of(made(Thread::kLeaves)) == 0 && strands_of(made(Thread::kFlakes)) == 0, "leaves and flakes are single");
    // Nobody keeps anything, so the same moment always shows the same.
    ThreadStrand one, other;
    check(find_strand(begun(made(Thread::kDust), 40, 90), 3, kTime, one) && find_strand(begun(made(Thread::kDust), 70, 90), 3, kTime + 30, other) &&
              find_strand(begun(made(Thread::kDust), 40, 90), 3, kTime, other) && is_near(one.end, other.end) && is_near(one.places[2].at, other.places[2].at), "all of it follows from the clock");
}

// It sails down without a jump, and then it lies as it has landed, with its green side up.
void test_leaf() {
    double farthest = 0, most = 0;
    bool lies = true, sails = true;
    for (int seed = 0; seed < 64; seed++) {
        const Thread thread = Thread::down(Thread::kLeaves, {10, 20, 64}, {30, 30, 0}, static_cast<uint8_t>(seed));
        const double falls = thread.steps();
        Particle before = leaf_of(thread, 0, 0);
        bool shows_below = false;
        for (double age = 1; age < falls + 30; age++) {
            const Particle leaf = leaf_of(thread, 0, age);
            farthest = std::max(farthest, static_cast<double>(std::hypot(std::hypot(leaf.x - before.x, leaf.y - before.y), leaf.z - before.z)));
            most = std::max(most, static_cast<double>(std::fabs(leaf.over() - before.over())));
            shows_below = shows_below || leaf.over() < -0.9f;
            lies = lies && (!leaf.rests || (leaf.over() > 0.9f && std::fabs(leaf.z - 0.4f) < 1e-4f && leaf.x > 29 && leaf.x < 31));
            before = leaf;
        }
        sails = sails && shows_below && before.rests;
    }
    check(farthest < 1.2 && most < 0.1, "a leaf neither jumps nor turns over at once");
    check(sails, "one sees both sides of it on its way");
    check(lies, "and it lies on its lower side where it has landed");
}

void test_wave() {
    const auto sun = [](double age) { return SandWave::sunlight(SandWave::part(age)); };
    check(sun(-1) == 1 && sun(0) == 1 && sun(350) == 1 && sun(900) == 1, "the wave leaves no dust in the light");
    check(sun(110) == 2.0f / 3 && sun(290) == sun(110) && sun(80) > sun(110) && sun(320) < 1, "for three seconds a third of the sun stays outside");
    check(SandWave::part(-1) == 0 && SandWave::part(0) == 0 && SandWave::part(SandWave::kLasts) == 1 && SandWave::part(9999) == 1, "a wave has a beginning and an end");
    bool is_still = true, one_after_the_other = true;
    for (double place = 0; place <= 1; place += 0.05) {
        is_still = is_still && SandWave::rises(0, place) == 0 && SandWave::rises(1, place) == 0 && SandWave::since(0, place) < 0;
        // The last grain that sets off has landed long before.
        is_still = is_still && SandWave::since(1, place) > SandWave::kRuns + 40;
        one_after_the_other = one_after_the_other && std::fabs(SandWave::since(0.5, place) - SandWave::since(0.5, 0) + place * SandWave::kCrosses) < 1e-9;
    }
    check(is_still, "at both of them all lies still");
    check(one_after_the_other && SandWave::kCrosses == 240, "from one end to the other in four seconds");
    for (const double place : {0.0, 0.3, 1.0}) {
        double highest = 0, when = 0;
        for (double part = 0; part <= 1; part += 0.001) {
            if (SandWave::rises(part, place) > highest) highest = SandWave::rises(part, place), when = SandWave::since(part, place);
        }
        check(highest > 0.98 && std::fabs(when) < 21, "it is highest where it begins to run");
    }
    // What the shader works out is the same.
    const auto has = [](double number) { return std::string(kSandWave).find(std::to_string(static_cast<int>(number)) + ".0") != std::string::npos; };
    check(has(SandWave::kLasts) && has(SandWave::kSwells) && has(SandWave::kCrosses) && has(SandWave::kRuns) && has(20), "the shader has the same numbers");
}

// Falls lie side by side along their wall, and none of them over a door.
void test_falls() {
    Thread whole = made(Thread::kSand);
    whole.from[1].x = whole.to[1].x = 400;
    const std::vector<ThreadPlace> all = falls_along(whole, 0.1, 0.9, {}), some = falls_along(whole, 0.1, 0.9, {{0.4, 0.6}});
    check(all.size() >= 15 && all.size() <= 34 && some.size() < all.size() && some.size() > all.size() / 2, "a long wall has many falls");
    bool are_apart = true, are_wide = true, in_order = true, are_free = true;
    for (size_t i = 0; i < all.size(); i++) {
        const Thread& fall = all[i].thread;
        const double wide = fall.from[1].x - fall.from[0].x;
        are_wide = are_wide && wide >= 2.9 && wide <= 9.1 && strands_of(fall) == 1 && fall.falls;
        in_order = in_order && all[i].when == ThreadPlace::kInWave && all[i].along[0] >= 0.1 && all[i].along[1] <= 0.9 && all[i].along[0] < all[i].along[1];
        if (i > 0) are_apart = are_apart && fall.from[0].x - all[i - 1].thread.from[1].x >= 5.9 && fall.from[0].x - all[i - 1].thread.from[1].x <= 18.1;
    }
    for (const ThreadPlace& place : some) are_free = are_free && (place.thread.from[1].x <= 100 + 0.4 * 300 + 1e-6 || place.thread.from[0].x >= 100 + 0.6 * 300 - 1e-6);
    check(are_wide && are_apart, "3 to 9 wide, and 6 to 18 from one to the next");
    check(in_order, "one after the other in the wave");
    check(are_free, "none comes down over a door");
}

// A cone leans against its wall, and nothing of it is inside that or below the floor.
void test_cone() {
    for (const double lean : {0.0, 0.25}) {
        SandCone cone;
        cone.x = 50;
        cone.lean = lean;
        cone.high = lean > 0 ? 3.6 : 8;
        cone.half = lean > 0 ? 3 : 0;
        cone.seed = 3;
        bool is_outside = true, is_steep = true, is_closed = true;
        double west = 1e9, east = -1e9, south = 0, highest = 0;
        for (int i = 0; i <= 40; i++) {
            for (int k = 0; k <= 20; k++) {
                const Vector at = cone.at(i / 40.0, k / 20.0);
                is_outside = is_outside && at.z >= 0 && at.y >= -lean * at.z - 0.25;
                west = std::min(west, at.x), east = std::max(east, at.x), south = std::max(south, at.y), highest = std::max(highest, at.z);
            }
            const Vector top = cone.at(i / 40.0, 0.3), below = cone.at(i / 40.0, 0.9);
            const double steep = (top.z - below.z) / std::max(std::hypot(top.x - below.x, top.y - below.y), 1e-6);
            if (std::fabs(i / 20.0 - 1) < 0.5) is_steep = is_steep && steep > 0.55 && steep < 0.78 && cone.at(i / 40.0, 1).z == 0;
            is_closed = is_closed && is_near(cone.at(0, i / 40.0), cone.at(1, i / 40.0));
        }
        check(is_closed, "and it is closed behind its tip");
        check(is_outside, "a cone is before its wall and over the floor");
        check(is_steep, "as steep as dry sand, and it comes down to the floor");
        check(highest < cone.high && highest > 0.9 * cone.high - 0.1 && std::fabs((west + east) / 2 - 50) < 1.5 && east - west > 1.8 * (cone.wide() + cone.half) && south > cone.wide() * 0.9, "it has its tip in its middle");
    }
}

}  // namespace

int main() {
    for (const Thread::Of of : {Thread::kSand, Thread::kDust}) {
        test_way(of);
        test_times(of);
    }
    test_usual();
    test_much();
    test_leaf();
    test_wave();
    test_falls();
    test_cone();
    return result();
}
