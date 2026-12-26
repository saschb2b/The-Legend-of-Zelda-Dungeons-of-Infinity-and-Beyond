#include "view/fireworks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

#include "view/chance.h"

namespace beyond {

namespace {

constexpr float kTurn = 6.2831853f;

float smooth(float from, float to, float x) {
    const float part = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}
float mix(float from, float to, float part) { return from + (to - from) * part; }

// --- The evening -----------------------------------------------------------------------------------------------------

enum Which { kIsOther, kWhen, kWhere, kHigh, kKind, kColours, kSize, kTurned, kLean, kDelay, kPitch, kSpark, kSparkToo, kFlicker, kComes };
float chance_of(int number, Which which) { return static_cast<float>(chance(number, which, 811)); }

// What one part of it has. The first two go with the four bars of the title's theme.
enum Scene : uint8_t { kNothing, kOne, kTwo, kRow, kGreat, kRise, kShape };
constexpr Scene kEvening[] = {kGreat, kRise, kOne, kShape, kOne, kNothing, kTwo, kOne, kNothing, kOne, kRow, kNothing};
constexpr int kScenes = static_cast<int>(std::size(kEvening));

// At midnight every part has one of these. What is above 0 opens on the one side, what is below on the other. Large ones that open side by side would light
// all of the land, so only one of them does.
struct Planned {
    float beat;
    Fireworks::Kind kind;
    float aside, high, size;
    bool is_lamp;
};
constexpr int kMostAtMidnight = 8;  // in one part
constexpr Planned kWillows[] = {{0, Fireworks::kWillow, -0.40f, 0.80f, 1.45f, true}, {0, Fireworks::kWillow, 0.50f, 0.90f, 1.25f, false},
    {2, Fireworks::kBall, 0.85f, 0.35f, 1.00f, false}, {3, Fireworks::kCrackle, -0.85f, 0.25f, 0.85f, true}, {4, Fireworks::kRing, 0.20f, 0.60f, 1.05f, false},
    {5, Fireworks::kGoldenRain, -0.30f, 0.90f, 1.05f, true}, {7, Fireworks::kBall, -0.75f, 0.60f, 1.10f, true}};
constexpr Planned kShown[] = {{1, Fireworks::kTriangles, 0.45f, 0.48f, 1.25f, true}, {3, Fireworks::kBall, -0.80f, 0.75f, 1.05f, true},
    {3, Fireworks::kCrackle, -0.10f, 0.25f, 0.85f, false}, {5, Fireworks::kRing, -0.55f, 0.45f, 1.00f, true}, {6, Fireworks::kGoldenRain, -0.20f, 0.90f, 1.05f, false},
    {7, Fireworks::kCrackle, 0.80f, 0.30f, 0.90f, true}};
constexpr Planned kAcross[] = {{0, Fireworks::kBall, -0.95f, 0.45f, 0.90f, true}, {1, Fireworks::kGoldenRain, -0.30f, 0.90f, 0.95f, false},
    {2, Fireworks::kBall, 0.30f, 0.45f, 0.90f, true}, {3, Fireworks::kGoldenRain, 0.95f, 0.90f, 0.95f, false}, {4, Fireworks::kWillow, -0.35f, 0.85f, 1.40f, true},
    {5, Fireworks::kBall, 0.55f, 0.55f, 1.10f, false}};
constexpr Planned kTogether[] = {{0, Fireworks::kWillow, 0.35f, 0.85f, 1.40f, true}, {1, Fireworks::kCrackle, -0.65f, 0.40f, 0.85f, false},
    {2, Fireworks::kRing, -0.20f, 0.55f, 1.00f, false}, {4, Fireworks::kBall, -0.85f, 0.75f, 1.00f, true}, {4, Fireworks::kCrackle, -0.10f, 0.25f, 0.85f, false},
    {4, Fireworks::kBall, 0.90f, 0.85f, 1.00f, false}, {6, Fireworks::kGoldenRain, 0.30f, 0.90f, 1.05f, true}};
struct Part {
    const Planned* first;
    size_t many;
};
constexpr Part kAtMidnight[] = {{kWillows, std::size(kWillows)}, {kShown, std::size(kShown)}, {kAcross, std::size(kAcross)},
    {kWillows, std::size(kWillows)}, {kShown, std::size(kShown)}, {kTogether, std::size(kTogether)}};

// Those of the game's rupees and of its magic.
constexpr Colour kGold{1.0f, 0.60f, 0.13f}, kPale{1.0f, 0.80f, 0.42f}, kGreen{0.18f, 1.0f, 0.26f}, kBlue{0.16f, 0.42f, 1.0f}, kRed{1.0f, 0.15f, 0.10f},
    kViolet{0.62f, 0.20f, 1.0f}, kIce{0.32f, 0.84f, 1.0f}, kPink{1.0f, 0.28f, 0.55f}, kWhite{0.86f, 0.92f, 1.0f};
struct Pair {
    Colour first, second;
};
constexpr Pair kFirst{kGold, kPale};  // of an evening
constexpr Pair kPairs[] = {{kGreen, kGold}, {kBlue, kIce}, {kRed, kGold}, {kViolet, kWhite}, {kGold, kRed}, {kIce, kViolet}, {kPink, kWhite}, {kGreen, kWhite}, {kBlue, kGold}};

Pair colours_of(Fireworks::Kind kind, int number) {
    switch (kind) {
        case Fireworks::kWillow: return chance_of(number, kColours) < 0.7f ? Pair{kGold, kPale} : Pair{kPale, kIce};
        case Fireworks::kGoldenRain: return {kGold, kPale};
        case Fireworks::kTriangles: return {kGold, kPale};
        case Fireworks::kHeart: return {kRed, kPink};
        default: return kPairs[std::min(static_cast<size_t>(chance_of(number, kColours) * std::size(kPairs)), std::size(kPairs) - 1)];
    }
}

Fireworks::Kind kind_of(int number) {
    constexpr struct {
        Fireworks::Kind kind;
        float until;
    } kOften[] = {{Fireworks::kBall, 0.34f}, {Fireworks::kRing, 0.48f}, {Fireworks::kWillow, 0.66f}, {Fireworks::kGoldenRain, 0.80f}, {Fireworks::kCrackle, 1.1f}};
    const float drawn = chance_of(number, kKind);
    return std::find_if(std::begin(kOften), std::end(kOften), [&](const auto& one) { return drawn < one.until; })->kind;
}

}  // namespace

std::vector<Fireworks::Burst> Fireworks::plan(int64_t part) {
    constexpr int kMost = 4;  // in one part
    std::vector<Burst> bursts;
    if (part < 0) return bursts;
    bursts.reserve(kMost);
    const int first = static_cast<int>(part % 0x1000000) * kMost, round = static_cast<int>(part / kScenes % 0x10000);
    const float drawn = chance_of(first, kWhen), west = chance_of(first, kWhere) < 0.5f ? -1.0f : 1.0f;
    // At a beat of this part. Without anything else it is on one side or the other, not too close to the middle.
    const auto add = [&](float beat, Kind kind, float aside, float high, float size, const Pair* own = nullptr) {
        const int number = first + static_cast<int>(bursts.size());
        const Pair colours = own ? *own : colours_of(kind, number);
        bursts.push_back({number, kBegins + part * kPart + std::lround(beat * kBeat), kind, aside, high, size, colours.first, colours.second, 0});
    };
    const auto any = [&](float beat, float side, float size) {
        const int number = first + static_cast<int>(bursts.size());
        add(beat, kind_of(number), side * (0.15f + 0.75f * chance_of(number, kIsOther)), 0.15f + 0.85f * chance_of(number, kHigh), size * (0.90f + 0.25f * chance_of(number, kSize)));
    };
    Scene scene = kEvening[part % kScenes];
    if (scene == kOne && drawn > 0.92f) scene = kTwo;
    switch (scene) {
        case kNothing: break;
        case kOne: any(std::floor(1 + 6 * drawn), west, 1); break;
        case kTwo:
            any(std::floor(1 + 3 * drawn), west, 0.9f);
            any(std::floor(1 + 3 * drawn) + 2, -west, 0.9f);
            break;
        case kRow:  // from one side to the other, at one beat after the other
            for (int i = 0; i < 3; i++) add(2.0f + static_cast<float>(i), i == 1 ? kGoldenRain : kBall, west * (0.7f - 0.75f * static_cast<float>(i)), i == 1 ? 0.9f : 0.45f, 0.78f);
            break;
        case kGreat:
            add(0, kWillow, -0.42f, 0.80f, 1.35f, &kFirst);
            add(4, kBall, 0.68f, 0.62f, 1.05f);
            break;
        case kRise:
            add(0, kRing, -0.30f, 0.45f, 0.95f);
            add(4, kCrackle, 0.20f, 0.30f, 0.70f);
            add(4, kBall, -0.72f, 0.75f, 0.75f);
            add(4, kBall, 0.86f, 0.90f, 0.75f);
            break;
        case kShape: add(3, round % 2 ? kHeart : kTriangles, west * 0.45f, 0.48f, 1.05f); break;
    }
    return bursts;
}

std::vector<Fireworks::Burst> Fireworks::plan_of_midnight(int64_t part) {
    std::vector<Burst> bursts;
    if (part < 0) return bursts;
    const int first = kOfMidnight + 1 + static_cast<int>(part % 0x1000000) * kMostAtMidnight;
    const float side = chance_of(first, kWhere) < 0.5f ? -1.0f : 1.0f;
    const Part& planned = kAtMidnight[part % static_cast<int64_t>(std::size(kAtMidnight))];
    const bool is_heart = part / 3 % 2 != 0;
    for (size_t i = 0; i < planned.many; i++) {
        const Planned& one = planned.first[i];
        const int number = first + static_cast<int>(i);
        const Kind kind = one.kind == kTriangles && is_heart ? kHeart : one.kind;
        const Pair colours = colours_of(kind, number);
        bursts.push_back({number, kBegins + part * kPart + std::lround(one.beat * kBeat), kind, side * one.aside, one.high, one.size, colours.first, colours.second, 0, one.is_lamp});
    }
    return bursts;
}

std::vector<Fireworks::Burst> Fireworks::opening(const Clock& clock, int64_t from, int64_t last) {
    constexpr float kFew = 0.4f, kSwells = 600;
    constexpr int kSecond = 60;
    const auto part_at = [](int64_t at) { return at < kBegins ? -1 : (at - kBegins) / kPart; };
    // When its rocket starts decides whether it is one of midnight or of the evening. So none comes or goes on its way.
    const int64_t midnight = clock.time - clock.new_year;
    const auto since = [&](const Burst& burst) { return burst.opens - kRises - midnight; };
    std::vector<Burst> all;
    const auto add = [&](const Burst& burst) {
        if (burst.opens > from && burst.opens <= last) all.push_back(burst);
    };
    // The year begins with one alone, at the next beat or, where another has just opened, at the one after that.
    int64_t alone = 0;
    if (clock.new_year >= 0 && midnight + kRises > kBegins) {
        const auto at = [](double beat) { return kBegins + std::lround(beat * static_cast<double>(kBeat)); };
        const double next = std::ceil(static_cast<double>(midnight + kRises - kBegins) / static_cast<double>(kBeat));
        const std::vector<Burst> before = plan(part_at(at(next) - 1));
        const bool is_free = std::none_of(before.begin(), before.end(), [&](const Burst& one) { return one.opens < at(next) && one.opens > at(next) - kSecond; });
        const Burst first{kOfMidnight, at(is_free ? next : next + 1), kWillow, -0.42f, 0.80f, 1.35f, kFirst.first, kFirst.second, 0};
        add(first);
        alone = first.opens + kSecond;
    }
    for (int64_t part = part_at(from); part <= part_at(last); part++) {
        for (const Burst& burst : plan(part)) {
            if (clock.new_year < 0 || since(burst) < 0 || since(burst) >= kMidnight) add(burst);
        }
        if (clock.new_year < 0) continue;
        // More and more in the first ten seconds, and in the last ones fewer.
        for (const Burst& burst : plan_of_midnight(part)) {
            const float left = static_cast<float>(kMidnight - since(burst));
            if (burst.opens < alone || left <= kBeat) continue;
            if (chance_of(burst.number, kComes) < mix(kFew, 1, std::min({static_cast<float>(since(burst)) / kSwells, left / kSwells, 1.0f}))) add(burst);
        }
    }
    if (clock.new_year >= 0) std::stable_sort(all.begin(), all.end(), [](const Burst& a, const Burst& b) { return a.opens < b.opens; });
    return all;
}

int Fireworks::life(Kind kind) {
    constexpr int kLives[] = {104, 108, 172, 156, 92, 158, 158};
    static_assert(std::size(kLives) == kKinds);
    return kLives[kind];
}

void Fireworks::update(const Clock& clock, bool is_on) {
    constexpr float kOften = 0.7f;  // At midnight there is light from others already
    bursts_.clear();
    light_ = {};
    time_ = clock.time;
    if (!is_on || clock.time < kBegins - kRises) return;
    for (Burst& burst : opening(clock, clock.time - kLongest, clock.time + kRises)) {
        burst.age = static_cast<float>(clock.time - burst.opens);
        if (burst.age >= static_cast<float>(life(burst.kind))) continue;
        bursts_.push_back(burst);
        light_ = light_ + burst.colour() * (glow(burst) * std::min(0.35f + 0.65f * burst.size, 1.2f) * (burst.is_of_midnight() ? kOften : 1));
    }
    const float most = std::max({light_.red, light_.green, light_.blue, 1.0f});
    light_ = light_ * (1 / most);
}

void Fireworks::look_back(float early) {
    for (Burst& burst : bursts_) burst.age = static_cast<float>(time_ - burst.opens) - early;
}

float Fireworks::glow(const Burst& burst) {
    constexpr float kSwells = 13;
    constexpr float kFades[] = {30, 30, 58, 50, 26, 60, 60};
    static_assert(std::size(kFades) == kKinds);
    if (burst.age <= 0) return 0;
    const float last = static_cast<float>(life(burst.kind));
    return smooth(0, kSwells, burst.age) * std::exp(-burst.age / kFades[burst.kind]) * (1 - smooth(last * 0.6f, last, burst.age));
}

// --- Its sparks ------------------------------------------------------------------------------------------------------

namespace {

// All around, as evenly as can be: from the top down, a golden angle further each time.
Fireworks::Place around(int index, int count, float turned) {
    const float up = 1 - (2 * static_cast<float>(index) + 1) / static_cast<float>(count), wide = std::sqrt(1 - up * up), turn = turned + 2.3999632f * static_cast<float>(index);
    return {wide * std::cos(turn), wide * std::sin(turn), up};
}
Fireworks::Place times(const Fireworks::Place& place, float by) { return {place.x * by, place.y * by, place.z * by}; }

// The outlines of three triangles, each at the edge of an empty one.
Fireworks::Place on_triangles(int index, int count) {
    constexpr float kHigh = 1.732f, kFoot = -0.62f, kSmaller = 0.86f;
    constexpr float kFeet[3][2] = {{0, kFoot + kHigh / 2}, {-0.5f, kFoot}, {0.5f, kFoot}};  // the middle of their lower edges
    const int each = count / 3;
    const auto& foot = kFeet[std::min(index / each, 2)];
    const float corners[3][2] = {{-0.5f, 0}, {0, kHigh / 2}, {0.5f, 0}}, middle = kHigh / 6;
    const float along = 3 * static_cast<float>(index % each) / static_cast<float>(each);
    const int side = std::min(static_cast<int>(along), 2);
    const auto &from = corners[side], &to = corners[(side + 1) % 3];
    const float part = along - static_cast<float>(side), x = mix(from[0], to[0], part) * kSmaller, z = middle + (mix(from[1], to[1], part) - middle) * kSmaller;
    return {foot[0] + x, 0, foot[1] + z};
}

// The outline of a heart, with equal distances from one spark to the next.
Fireworks::Place on_heart(float part) {
    constexpr int kSteps = 120;
    struct Point {
        float x, z, way;
    };
    static const auto points = [] {
        std::array<Point, kSteps + 1> all{};
        for (int i = 0; i <= kSteps; i++) {
            const float turn = kTurn * static_cast<float>(i) / kSteps, across = std::sin(turn);
            Point& point = all[static_cast<size_t>(i)];
            point = {across * across * across, (13 * std::cos(turn) - 5 * std::cos(2 * turn) - 2 * std::cos(3 * turn) - std::cos(4 * turn)) / 16 + 0.10f, 0};
            if (i > 0) point.way = all[static_cast<size_t>(i) - 1].way + std::hypot(point.x - all[static_cast<size_t>(i) - 1].x, point.z - all[static_cast<size_t>(i) - 1].z);
        }
        return all;
    }();
    const auto found = std::lower_bound(points.begin(), points.end(), part * points.back().way, [](const Point& point, float way) { return point.way < way; });
    return {found->x, 0, found->z};
}

}  // namespace

int Fireworks::sparks(Kind kind, bool is_plain) {
    constexpr int kCounts[kKinds][2] = {{84, 45}, {54, 34}, {52, 28}, {56, 30}, {40, 22}, {90, 54}, {78, 48}};
    return kCounts[kind][is_plain];
}

Fireworks::Spark Fireworks::spark(const Burst& burst, int index, int count) {
    const auto drawn = [&](Which which) { return static_cast<float>(chance(burst.number, index, 900 + which)); };
    const float turned = kTurn * chance_of(burst.number, kTurned), one = drawn(kSpark), two = drawn(kSparkToo), part = static_cast<float>(index) / static_cast<float>(count);
    Spark spark;
    spark.own = drawn(kFlicker);
    switch (burst.kind) {
        case kBall: {
            const int inner = count / 3;  // a small one in the other colour in its middle
            spark.is_second = index < inner;
            spark.way = spark.is_second ? times(around(index, inner, turned), 0.46f) : times(around(index - inner, count - inner, turned), 0.94f + 0.10f * one);
            spark.tail = spark.is_second ? 9 : 26;
            spark.ends = 0.78f + 0.22f * two;
            break;
        }
        case kRing: {
            // It is seen from its side, more or less, with a few sparks in its middle.
            const int inner = count / 4;
            const float lean = kTurn * (0.10f + 0.08f * chance_of(burst.number, kLean)), side = kTurn * chance_of(burst.number, kWhere);
            spark.is_second = index < inner;
            if (spark.is_second) {
                spark.way = times(around(index, inner, turned), 0.30f);
            } else {
                const float turn = turned + kTurn * static_cast<float>(index - inner) / static_cast<float>(count - inner), x = std::cos(turn), y = std::sin(turn) * std::cos(lean), z = std::sin(turn) * std::sin(lean);
                const float tilt = 0.5f * std::sin(side);
                spark.way = {x * std::cos(tilt) - z * std::sin(tilt), y, x * std::sin(tilt) + z * std::cos(tilt)};
            }
            spark.tail = spark.is_second ? 6 : 14;
            spark.ends = 0.80f + 0.20f * two;
            break;
        }
        case kWillow:
            spark.way = times(around(index, count, turned), 0.55f + 0.45f * std::sqrt(one));
            spark.way.z = spark.way.z * 0.75f + 0.18f;
            spark.falls = 2.6f + 0.7f * two;
            spark.tail = 52;
            spark.ends = 0.70f + 0.30f * two;
            spark.is_second = two > 0.7f;
            break;
        case kGoldenRain:
            spark.way = times(around(index, count, turned), 0.30f + 0.55f * one);
            spark.way.z = std::fabs(spark.way.z) * 0.8f + 0.10f;
            spark.falls = 2.6f + 1.0f * two;
            spark.tail = 9;
            spark.ends = 0.55f + 0.45f * drawn(kSize);
            spark.is_second = one > 0.6f;
            break;
        case kCrackle:
            spark.way = times(around(index, count, turned), 0.55f + 0.42f * one);
            spark.tail = 9;
            spark.strength = 0.75f;
            spark.ends = 0.42f + 0.46f * two;
            break;
        case kTriangles:
            spark.way = on_triangles(index, count);
            spark.falls = 0.55f;
            spark.tail = 5;
            spark.ends = 0.86f + 0.14f * two;
            break;
        case kHeart: {
            const int inner = count / 3;
            spark.is_second = index < inner;
            spark.way = spark.is_second ? times(on_heart(static_cast<float>(index) / static_cast<float>(inner)), 0.52f) : on_heart(static_cast<float>(index - inner) / static_cast<float>(count - inner));
            spark.falls = 0.55f;
            spark.tail = 5;
            spark.ends = 0.86f + 0.14f * two;
            break;
        }
        case kKinds: break;
    }
    // No two are equally bright.
    spark.strength *= 0.82f + 0.18f * (part < 0.5f ? one : two);
    return spark;
}

// The air stops it soon. Then it sinks, faster and faster until that is stopped as well, and the wind of the storm takes it along.
Fireworks::Place Fireworks::place(const Burst& burst, const Spark& spark, float age) {
    constexpr float kStops[] = {15, 15, 19, 14, 12, 13, 13}, kSinks = 0.0038f, kSoon = 26, kDrifts = 0.0016f;
    static_assert(std::size(kStops) == kKinds);
    age = std::max(age, 0.0f);
    const float out = 1 - std::exp(-age / kStops[burst.kind]), down = kSinks * spark.falls * (age - kSoon * (1 - std::exp(-age / kSoon)));
    return {spark.way.x * out - kDrifts * age, spark.way.y * out, spark.way.z * out - down};
}

float Fireworks::shine(const Burst& burst, const Spark& spark) {
    const float part = burst.age / (static_cast<float>(life(burst.kind)) * spark.ends);
    if (burst.age < 0 || part >= 1) return 0;
    const float beat = std::floor(burst.age / 3 + spark.own * 3), lit = static_cast<float>(chance(burst.number, static_cast<int>(spark.own * 8191), 1000 + static_cast<int>(beat)));
    const float twinkles = burst.kind == kGoldenRain ? smooth(0.05f, 0.30f, part) : smooth(0.55f, 0.90f, part);
    return spark.strength * (1 - part * part * part) * mix(1, 0.15f + 0.85f * lit * lit, twinkles);
}

float Fireworks::cracks(const Burst& burst, const Spark& spark) {
    constexpr float kStays = 7;
    if (burst.kind != kCrackle) return 0;
    const float since = burst.age - static_cast<float>(life(burst.kind)) * spark.ends;
    return since < 0 || since >= kStays ? 0 : 1 - since / kStays;
}

float Fireworks::heat(float age) { return age < 0 ? 0 : std::exp(-age / 6); }

float Fireworks::below(float age) {
    const float left = std::clamp(-age / kRises, 0.0f, 1.0f);
    return left * left;
}

// It leans a little to the middle, and comes from further behind.
Fireworks::Place Fireworks::rocket(const Burst& burst, float age, float from) {
    constexpr float kLean = 0.0815f, kBehind = 0.10f;
    const float left = from * below(age);
    return {(burst.aside < 0 ? -kLean : kLean) * left, -kBehind * left, -left};
}

// --- What one hears --------------------------------------------------------------------------------------------------

int Fireworks::delay(const Burst& burst, bool is_near) { return static_cast<int>(std::lround((is_near ? 0.6f : 3) * kBeat + 5 * chance_of(burst.number, kDelay))); }

bool Fireworks::Ear::hear(const Clock& clock, Sound& sound, bool is_near) {
    constexpr int kPatience = 30, kLater = 24;  // The crackle comes after the boom
    constexpr float kOften = 0.6f;               // At midnight all together are no louder than otherwise two or three at once
    const int64_t time = clock.time;
    if (heard_ < 0 || time < heard_ || time > heard_ + kPatience) {
        waiting_.clear();
        heard_ = time;
    }
    const auto arrives = [&](int64_t at) { return at > heard_ && at <= time; };
    if (time > heard_ && time > kBegins) {
        for (const Burst& burst : opening(clock, heard_ - kPart, time)) {
            const int64_t at = burst.opens + delay(burst, is_near);
            const float pitch = 0.94f + 0.12f * chance_of(burst.number, kPitch), loud = burst.is_of_midnight() ? kOften : 1;
            if (arrives(at)) waiting_.push_back({burst.size > 1.2f ? Sound::kNear : burst.number % 2 ? Sound::kFar : Sound::kFurther, loud * std::min(0.45f + 0.45f * burst.size, 1.0f), pitch});
            if (burst.kind == kCrackle && arrives(at + kLater)) waiting_.push_back({Sound::kCrackling, 0.8f * loud, pitch});
        }
    }
    heard_ = time;
    if (waiting_.empty()) return false;
    sound = waiting_.front();
    waiting_.erase(waiting_.begin());
    return true;
}

}  // namespace beyond
