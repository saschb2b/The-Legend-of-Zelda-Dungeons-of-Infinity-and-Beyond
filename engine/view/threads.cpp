#include "view/threads.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/chance.h"

namespace beyond {

namespace {

constexpr double kRound = 6.283185307179586;
constexpr int kMostStrands = 80;
constexpr double kWidest = 9;  // pixels: a fall that is wider is made of some beside each other
// Sand sets off slowly and gets faster with every step. Dust is as fast as the air lets it be after a few.
constexpr double kSlides = 0.30, kPulls = 0.05, kSinks = 0.90, kHolds = 7;
constexpr double kOpens = 9, kEnds = 0.35;  // steps in which a strand gets thicker, and the part of its time in which it gets thinner

double soft(double from, double to, double at) {
    const double part = std::clamp((at - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

Vector between(const Vector& from, const Vector& to, double part) { return from + (to - from) * part; }

// The part of its way that something has come after so many steps.
double come(const Thread& thread, double steps) {
    const double all = thread.steps();
    if (steps >= all) return 1;
    if (steps <= 0) return 0;
    if (thread.of == Thread::kSand) return steps * (kSlides + kPulls * steps / 2) / (all * (kSlides + kPulls * all / 2));
    const auto sunk = [](double after) { return after - kHolds * (1 - std::exp(-after / kHolds)); };
    return thread.of == Thread::kDust ? sunk(steps) / sunk(all) : steps / all;
}

// How far the air moves it to the side on its way. The end of a veil of dust never hangs quite still.
double carried(const Thread& thread, int number, double part, double time) {
    if (thread.of != Thread::kDust) return thread.drifts * part * part;
    return part * part * (thread.drifts + 0.9 * std::sin(time * 0.021 + kRound * own_of(thread, number, 1)) + 0.4 * std::sin(time * 0.053 + kRound * own_of(thread, number, 2)));
}

// So many steps ago the strand has begun at its place. None of them begins at the same moment as the next.
double since_of(const Thread& thread, int number, double along) {
    const double since = thread.since[0] + (thread.since[1] - thread.since[0]) * along;
    return since >= Thread::kAlways / 2 ? Thread::kAlways : since - (thread.falls ? 0 : 14) * own_of(thread, number, 4);
}

double along_of(const Thread& thread, int number) {
    const int many = strands_of(thread);
    return many < 2 ? 0.5 : (number + 0.5 + (thread.falls ? 0.0 : 0.7 * (own_of(thread, number, 6) - 0.5))) / many;
}

}  // namespace

double own_of(const Thread& thread, int number, int which) { return chance(thread.seed + 64 * thread.of, number, which); }

double there_of(const Thread& thread, int number) { return std::clamp((thread.much - 0.8 * own_of(thread, number, 5)) / 0.2, 0.0, 1.0); }

// All of it runs for the first third. Then less and less comes: one strand after the other is gone until the first one, or one place of a fall after the other.
double flow_of(const Thread& thread, int number, double since) {
    if (since <= 0) return 0;
    const double opens = soft(0, kOpens, since);
    if (thread.lasts <= 0) return opens;
    if (thread.falls) return opens * std::clamp(1.5 * (1 - since / thread.lasts), 0.0, 1.0);
    const double until = thread.lasts * (number == 0 ? 1 : 0.4 + 0.6 * own_of(thread, number, 3));
    return opens * (1 - soft(until * (1 - kEnds), until, since));
}

Thread Thread::down(Of of, const Vector& from, const Vector& to, uint8_t seed) {
    static constexpr Colour kUsual[] = {{0.72f, 0.69f, 0.63f}, {0.66f, 0.58f, 0.38f}, {0.86f, 0.94f, 1.06f}, {0.34f, 0.42f, 0.15f}};
    constexpr double kAbove = 3, kBelow = 1;  // so wide it is
    Thread thread;
    thread.of = of;
    for (int side = 0; side < 2; side++) {
        thread.from[side] = from + Vector{(side - 0.5) * kAbove, 0, 0};
        thread.to[side] = to + Vector{(side - 0.5) * kBelow, 0, 0};
    }
    thread.lasts = of == kDust ? 120 : of == kLeaves ? 1 : 0;
    thread.apart = 2.4;
    thread.colour = kUsual[of];
    thread.seed = seed;
    return thread;
}

double Thread::steps() const {
    const double far = std::max((length(to[0] - from[0]) + length(to[1] - from[1])) / 2, 1.0);
    switch (of) {
        case kSand: return (std::sqrt(kSlides * kSlides + 2 * kPulls * far) - kSlides) / kPulls;
        case kDust: return far / kSinks + kHolds;
        case kFlakes: return far / 0.17;
        case kLeaves: return far / 0.21;
    }
    return far;
}

Particle leaf_of(const Thread& thread, int number, double age) {
    constexpr double kSwing = 84, kWide = 7.5, kDips = 1.7;  // It is highest at the end of each swing
    // Of a leaf the seed says only which side it begins with. With these that is the upper one, so it lies as it lands after so many whole turns.
    constexpr uint8_t kUpper[] = {6, 13, 19, 25, 38, 44, 50, 63};
    const double falls = thread.steps(), along = own_of(thread, number, 30), turns = kRound * own_of(thread, number, 32);
    const Vector from = between(thread.from[0], thread.from[1], along), to = between(thread.to[0], thread.to[1], along);
    const auto swings = [&](double after) { return kRound * std::min(after, falls) / kSwing + turns; };
    const auto place = [&](double after) {
        const double part = std::min(after / falls, 1.0), swing = swings(after), still = std::min(4 * (1 - part), 1.0) * std::min(6 * part, 1.0);
        return between(from, to, part) + Vector{thread.drifts * part + kWide * std::sin(swing) * still, 1.5 * std::cos(swing * 0.5) * still, kDips * (std::cos(2 * swing) - 1) * still + 0.4};
    };
    const Vector at = place(age), came = at - place(std::max(age - 1, 0.0));
    const double wanted = 0.045 + 0.03 * own_of(thread, number, 35);
    Particle leaf;
    leaf.shape = Particle::kLeaf;
    leaf.depth = thread.depth;
    leaf.goes = true;
    leaf.x = static_cast<float>(at.x), leaf.y = static_cast<float>(at.y), leaf.z = static_cast<float>(at.z);
    leaf.came_x = static_cast<float>(came.x), leaf.came_y = static_cast<float>(came.y), leaf.came_z = static_cast<float>(came.z);
    leaf.age = static_cast<int>(age);
    leaf.life = static_cast<int>(falls + Thread::kLies);
    leaf.opens = 24;
    leaf.fades = static_cast<float>(90 / (falls + Thread::kLies));
    leaf.size = static_cast<float>(1.6 + 0.7 * own_of(thread, number, 33));
    leaf.seed = kUpper[static_cast<size_t>(own_of(thread, number, 34) * std::size(kUpper)) % std::size(kUpper)];
    leaf.turn = static_cast<float>(turns + 0.62 * std::cos(swings(age)));
    leaf.rests = age >= falls;
    leaf.flips = leaf.rests ? 0.0f : static_cast<float>(kRound * std::max(std::round(wanted * falls / kRound), 1.0) / falls);
    leaf.shades = 0.3f;
    leaf.under = static_cast<float>(to.z);
    return leaf;
}

double Thread::ends() const {
    if (lasts <= 0) return 2 * kAlways;
    return lasts + (of == kFlakes ? 1.25 * steps() : steps() + (of == kLeaves ? kLies : kSettles));
}

int strands_of(const Thread& thread) {
    if (thread.of != Thread::kDust && thread.of != Thread::kSand) return 0;
    const double wide = length(thread.from[1] - thread.from[0]);
    return std::clamp(static_cast<int>(thread.falls ? std::ceil(wide / kWidest - 0.01) : std::round(wide / std::max(thread.apart, 1.0))), 1, kMostStrands);
}

bool find_strand(const Thread& thread, int number, double time, ThreadStrand& strand) {
    const double along = along_of(thread, number), since = since_of(thread, number, along), all = thread.steps(), there = there_of(thread, number);
    const double until = thread.lasts > 0 && since < Thread::kAlways / 2 ? std::max(since - thread.lasts, 0.0) : 0;  // its last grains have come so far
    const bool is_dust = thread.of == Thread::kDust;
    const Vector from = between(thread.from[0], thread.from[1], along), to = between(thread.to[0], thread.to[1], along);
    strand.end = to;
    strand.end.x += carried(thread, number, 1, time);
    strand.since = since;
    strand.seed = (thread.seed * 7 + number * 13) % 64;
    if (since <= 0 || until >= all || there <= 0) return false;
    const double first = until, last = std::min(since, all), thick = thread.falls ? length(thread.from[1] - thread.from[0]) / (2 * strands_of(thread)) : 0.30 + 0.32 * own_of(thread, number, 15);
    for (int i = 0; i < ThreadStrand::kPlaces; i++) {
        ThreadStrand::Place& place = strand.places[i];
        place.left = first + (last - first) * i / (ThreadStrand::kPlaces - 1);
        place.part = come(thread, place.left);
        place.at = between(from, to, place.part);
        place.at.x += carried(thread, number, place.part, time);
        place.much = there * flow_of(thread, number, since - place.left);
        place.half = is_dust ? 0.5 + 0.4 * thick + 1.5 * place.part : thick;
    }
    return true;
}

std::vector<ThreadPlace> falls_along(const Thread& whole, double begins, double ends, const std::vector<ClosedPart>& closed) {
    std::vector<ThreadPlace> falls;
    const double long_ = length(whole.from[1] - whole.from[0]);
    double at = 2 + 8 * own_of(whole, 0, 40);
    for (int i = 1; at < long_ - 3 && i < 200; i++) {
        const double wide = 3 + 6 * own_of(whole, i, 41), next = at + wide + 6 + 12 * own_of(whole, i, 42) * own_of(whole, i, 43);
        const ClosedPart here{at / long_, std::min((at + wide) / long_, 1.0)};
        at = next;
        if (std::any_of(closed.begin(), closed.end(), [&](const ClosedPart& other) { return here.from < other.to && here.to > other.from; })) continue;
        ThreadPlace place;
        place.when = ThreadPlace::kInWave;
        place.thread = whole;
        place.thread.falls = true;
        place.thread.seed = static_cast<uint8_t>(whole.seed + i * 5);
        const double sides[2] = {here.from, here.to};
        for (int side = 0; side < 2; side++) {
            place.thread.from[side] = between(whole.from[0], whole.from[1], sides[side]);
            place.thread.to[side] = between(whole.to[0], whole.to[1], sides[side]);
            place.along[side] = begins + (ends - begins) * sides[side];
        }
        falls.push_back(place);
    }
    return falls;
}

float SandWave::sunlight(double part) {
    const double age = part * kLasts;
    return static_cast<float>(1 - soft(kSwells, kSwells + 60, age) * (1 - soft(kSwells + kCrosses, kSwells + kCrosses + 60, age)) / 3);
}

double SandWave::rises(double part, double place) {
    const double now = since(part, place);
    return soft(-kSwells, 0, now) * (1 - soft(20, kRuns, now));
}

}  // namespace beyond
