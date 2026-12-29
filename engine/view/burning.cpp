#include "view/burning.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"

namespace beyond {

namespace {

constexpr int kAround = 100000;  // steps, after which the clock of the view begins anew. Whatever comes back does so a whole number of times in them
constexpr float kGrown = 40;     // of these, after which one that has been lit is like all others

float smooth(float from, float to, float at) {
    const float part = std::clamp((at - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}
int around(int at, int period) { return (at % period + period) % period; }

// Glides from one number to the next, from -1 to 1, with a new one after so many steps.
float gliding(float time, int every, int own, int which) {
    const float at = time / static_cast<float>(every), cell = std::floor(at);
    const auto number = [&](int step) { return static_cast<float>(chance(around(static_cast<int>(cell) + step, kAround / every), own, which)) * 2 - 1; };
    const float part = smooth(0, 1, at - cell);
    return number(0) * (1 - part) + number(1) * part;
}

struct Habit {
    float quick, slow;   // of what always changes a little: so much of its light in a few steps, and so much in half a second,
    float ducks, flares; // how deep it ducks now and then, and how far it flares up,
    int every;           // about so many steps after the last time,
    float often;         // in so many of these cases,
    float sways;         // and how many pixels its light comes from further aside
    float jumps;         // how much more the height of its flame changes than its light,
    float rests;         // and how much its flame moves while nothing of that happens
};
constexpr Habit kHabits[Burning::kKinds] = {
    {0.018f, 0.024f, 0.16f, 0.00f, 500, 0.45f, 0.5f, 1.8f, 0.30f},   // a candle
    {0.030f, 0.032f, 0.22f, 0.10f, 250, 0.60f, 0.8f, 1.9f, 1.00f},   // a lamp on the wall
    {0.036f, 0.042f, 0.29f, 0.13f, 250, 0.70f, 1.5f, 1.45f, 1.00f},  // a bowl on the floor
    {0.032f, 0.045f, 0.20f, 0.12f, 250, 0.60f, 1.6f, 1.9f, 1.00f},   // a hearth
    {0.022f, 0.035f, 0.14f, 0.08f, 250, 0.50f, 0.6f, 1.9f, 1.00f},   // a stove
    {0.000f, 0.050f, 0.00f, 0.00f, 500, 0.00f, 0.0f, 1.0f, 1.00f},   // a hot plate
    {0.010f, 0.045f, 0.00f, 0.08f, 250, 0.40f, 0.6f, 1.6f, 1.00f},   // a forge
    {0.006f, 0.040f, 0.00f, 0.00f, 500, 0.00f, 0.8f, 1.0f, 1.00f},   // lava
    {0.008f, 0.014f, 0.05f, 0.00f, 500, 0.30f, 0.2f, 1.8f, 0.35f},   // behind glass
    {0.044f, 0.050f, 0.22f, 0.10f, 250, 0.70f, 1.8f, 1.6f, 1.00f},   // in the storm
    {0.020f, 0.022f, 0.10f, 0.00f, 500, 0.40f, 0.6f, 1.8f, 0.50f},   // in his hand
};

// Now and then it ducks: down in a few steps, back in half a second. Or it flares up, slower and for longer. That is added to its light, and it trembles
// for as long.
struct Event {
    float change = 0, trembles = 0;
};
Event event_of(const Habit& habit, int own, float time) {
    if (habit.often <= 0) return {};
    // Each has its own beginning, so that none of two that hang side by side follows the other.
    float at = time + static_cast<float>(chance(own, 3, 811)) * static_cast<float>(kAround);
    at -= at >= static_cast<float>(kAround) ? static_cast<float>(kAround) : 0;
    const int cell = static_cast<int>(at) / habit.every;
    const auto dice = [&](int which) { return static_cast<float>(chance(cell, own, which)); };
    if (dice(821) >= habit.often) return {};
    constexpr float kLasts = 90;
    const float since = at - static_cast<float>(cell * habit.every) - dice(822) * (static_cast<float>(habit.every) - kLasts);
    if (since <= 0) return {};
    const float strong = 0.55f + 0.45f * dice(823), trembles = smooth(0, 6, since) * (1 - smooth(30, 85, since));
    if (dice(824) < 0.30f) return {habit.flares * strong * smooth(0, 9, since) * (1 - smooth(14, 52, since)), trembles};
    const float ducks = smooth(0, 6, since) * (1 - smooth(9, 38, since));
    // Every third time it tries twice.
    const float again = dice(825) < 0.33f ? 0.6f * smooth(16, 21, since) * (1 - smooth(23, 48, since)) : 0;
    return {-habit.ducks * strong * std::max(ducks, again), trembles};
}

}  // namespace

int Burning::own_at(double x, double y) { return around(static_cast<int>(std::floor(x / 4)) * 7 + static_cast<int>(std::floor(y / 4)) * 131, 1 << 20); }

// hour_shaders.h works out the same, from what a corner keeps of that number: 64 steps. The next window is further than one lamp away, whether both parts of the
// golden ratio count (House::sleeps) or two fifths of them.
constexpr int kSteps = 64, kOfEach = 4;
int Burning::home_of(double sleeps) { return static_cast<int>(std::lround(std::clamp(sleeps, 0.0, 1.0) * kSteps)) / kOfEach % kHomes; }
double Burning::last_with(int home) { return static_cast<double>(around(home, kHomes) * kOfEach) / kSteps; }

Burning::Moment Burning::course(Kind kind, int own, float time, float wind) {
    const Habit& habit = kHabits[kind];
    const float restless = kind == kInWind ? 0.60f + 0.8f * wind : 1;
    const float quick = 0.6f * gliding(time, 8, own, 801) + 0.4f * gliding(time, 5, own, 802), slow = 0.6f * gliding(time, 25, own, 803) + 0.4f * gliding(time, 80, own, 804);
    const Event event = event_of(habit, own, time);
    const float change = restless * (habit.quick * quick * 1.5f + habit.slow * slow * 1.5f) + event.change;
    Moment now;
    now.light = 1 + change;
    now.high = 1 + habit.jumps * change;
    now.across = habit.sways * restless * (0.65f * gliding(time, 40, own, 805) + 0.35f * gliding(time, 16, own, 806));
    now.down = 0.5f * habit.sways * restless * gliding(time, 50, own, 807);
    now.up = 6 * habit.sways * change;
    now.restless = habit.rests + (1 - habit.rests) * event.trembles;
    return now;
}

float Burning::left_of(float change) {
    constexpr float kFree = 0.030f, kMost = 0.050f, kRest = kMost - kFree;
    const float much = std::fabs(change);
    return much <= kFree ? 1 : (kFree + kRest * (1 - std::exp((kFree - much) / kRest))) / much;
}

Burning::Tongue Burning::tongue(int own, int which, float time) {
    constexpr int kEvery = 125;
    const int name = own * 8 + which;
    float at = time + static_cast<float>(chance(name, 5, 841)) * static_cast<float>(kAround);
    at -= at >= static_cast<float>(kAround) ? static_cast<float>(kAround) : 0;
    const int cell = static_cast<int>(at) / kEvery;
    const auto dice = [&](int number) { return static_cast<float>(chance(cell, name, number)); };
    const float lasts = static_cast<float>(kEvery) * (0.35f + 0.40f * dice(842)), since = at - static_cast<float>(cell * kEvery) - dice(843) * (static_cast<float>(kEvery) - lasts);
    const float part = since / lasts;
    if (part <= 0 || part >= 1) return {};
    Tongue tongue;
    tongue.across = 0.75f * (2 * dice(844) - 1) + 0.50f * (dice(845) - 0.5f) * (2 * part - 1);
    tongue.down = 0.8f * (2 * dice(846) - 1);
    tongue.much = (0.55f + 0.45f * dice(847)) * smooth(0, 0.22f, part) * (1 - smooth(0.50f, 1, part));
    return tongue;
}

Burning::Moment Burning::at(Kind kind, int own, float time, float wind, float left) const {
    Moment now = course(kind, own, time, wind);
    const auto known = std::find_if(answers_.begin(), answers_.end(), [&](const Answer& one) { return one.own == own / 2; });
    // Glass keeps all air away, and what only glows does not mind.
    const float answers = kind == kBehindGlass || kind == kPlate || kind == kLava || kind == kInHand ? 0.0f : kind == kForge ? 0.5f : 1.0f;
    const float early = std::clamp(time_ - time, 0.0f, 1.0f);
    if (known != answers_.end() && answers > 0) {
        const float low = answers * (known->low + (known->was_low - known->low) * early), aside = answers * (known->aside + (known->was_aside - known->aside) * early);
        now.light -= 0.15f * low;
        now.high -= 0.30f * low;
        now.across += 1.6f * aside;
        now.leans = 0.26f * aside;
        now.restless = std::min(now.restless + std::fabs(aside) + low, 1.0f);
    }
    const float leans = known == answers_.end() ? 0 : answers * (known->leans + (known->was_leaning - known->leans) * early);
    const float part = part_ * left;
    now.light = 1 + part * (now.light - 1);
    now.high = std::max(1 + part * (now.high - 1), 0.58f);  // no lower, or a bowl would look as if nobody had lit it
    now.across *= part_;
    now.down *= part_;
    now.up *= part_;
    now.leans = now.leans * part_ + leans;
    const auto lit = std::find_if(new_.begin(), new_.end(), [&](const New& one) { return one.own == own / 2; });
    if (lit == new_.end()) return now;
    const float age = lit->age - early;
    now.caught = 0.08f + 0.92f * smooth(0, 15, age);
    const float grown = now.caught * (1 + 0.16f * (1 - smooth(15, kGrown, age)));
    now.light *= steady() ? now.caught : grown;
    now.high *= grown;
    now.restless = 1;
    return now;
}

void Burning::light_up(int own) {
    if (!is_new(own)) new_.push_back({own / 2});
}

bool Burning::is_new(int own) const {
    return std::any_of(new_.begin(), new_.end(), [&](const New& one) { return one.own == own / 2; });
}

void Burning::begin(float time, int passed) {
    constexpr float kBack = 0.0247f, kSlows = 0.157f, kGives = 0.7f * kBack, kUnseen = 0.01f;  // it comes back in half a second, and a little too far
    time_ = time;
    for (Answer& one : answers_) {
        for (int i = std::min(passed, 60); i > 0; i--) {
            one.was_low = one.low;
            one.was_aside = one.aside;
            one.sinks += kGives * one.push - kBack * one.low - kSlows * one.sinks;
            one.swings += kGives * one.side - kBack * one.aside - kSlows * one.swings;
            one.low = std::min(one.low + one.sinks, 1.2f);
            one.aside = std::clamp(one.aside + one.swings, -1.0f, 1.0f);
        }
        one.push = one.side = 0;
        one.was_leaning = one.leans;
        one.leans = one.draught;
        one.draught = 0;
    }
    for (New& one : new_) one.age += static_cast<float>(passed);
    new_.erase(std::remove_if(new_.begin(), new_.end(), [](const New& one) { return one.age > kGrown; }), new_.end());
    const auto rests = [](const Answer& one) {
        const bool leans = one.leans != 0 || one.was_leaning != 0;
        return !leans && std::fabs(one.low) + std::fabs(one.aside) < kUnseen && std::fabs(one.sinks) + std::fabs(one.swings) < kUnseen / 4;
    };
    answers_.erase(std::remove_if(answers_.begin(), answers_.end(), rests), answers_.end());
}

void Burning::push(int own, float across, float down) {
    constexpr float kLeast = 0.05f;
    const float strong = std::hypot(across, down);
    if (strong < kLeast) return;
    Answer& one = answer_of(own);
    one.push = strong;
    one.side = across;
}

void Burning::lean(int own, float much) {
    if (much != 0) answer_of(own).draught = much;
}

Burning::Answer& Burning::answer_of(int own) {
    const auto known = std::find_if(answers_.begin(), answers_.end(), [&](const Answer& one) { return one.own == own / 2; });
    if (known != answers_.end()) return *known;
    answers_.push_back({own / 2});
    return answers_.back();
}

}  // namespace beyond
