#include "view/swings.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

constexpr float kRound = 6.2831853f;
constexpr float kFelt = 0.06f;                 // Less than this moves nothing.
constexpr int kCalm = 50, kOver = 108;         // So many steps after the last push it begins to come to rest, and hangs still.
constexpr float kPressed = 0.7f;               // pixels that a cloth can be nearer to its wall than at rest

struct Nature {
    float period;      // steps from one side to the other and back
    float damped;      // so much of its way is lost: 1 would never swing back
    float along, out;  // pixels that air as strong as 1 takes its lower end with it, if it goes on
    float most;        // and never more than that
    float late;        // steps that its lower end comes later
    float bends;       // 1: it is as straight as a board. More: its upper part hangs steeper
    float ripples;     // pixels
};
constexpr Nature kNatures[Swing::kKinds] = {
    {1, 1, 0, 0, 0, 0, 1, 0},
    {46, 0.17f, 1.9f, 2.2f, 8.0f, 8, 1.20f, 2.2f},  // cloth
    {38, 0.25f, 1.0f, 0.9f, 3.4f, 6, 1.10f, 0.4f},  // roots
    {20, 0.28f, 0.7f, 0.7f, 1.8f, 3, 1.00f, 0.4f},  // webs
    {66, 0.12f, 1.6f, 0.0f, 4.0f, 0, 1.00f, 0.0f},  // iron
    {74, 0.11f, 1.7f, 0.7f, 3.4f, 7, 0.75f, 0.0f},  // bones
};

// A strong push does much more than two of half the strength.
float pressing(float strong) { return std::pow(strong, 0.35f) * (1 + 2.6f * std::max(strong - 1.4f, 0.0f)); }
float held(float way, float most) { return most * std::tanh(way / most); }
float smooth(float part) { return part * part * (3 - 2 * part); }

}  // namespace

bool Swing::Air::is_felt() const { return std::hypot(along, out) > kFelt; }

void Swing::step(const Air (&air)[kPlaces]) {
    const Nature& nature = kNatures[kind_];
    const float fast = kRound / nature.period, pull = fast * fast, lost = 2 * nature.damped * fast;
    float along = 0, strong = 0;
    bool felt = false;
    for (const Air& here : air) {
        const float all = std::hypot(here.along, here.out);
        along += here.along * pressing(all) / kPlaces;
        strong = std::max(strong, all);
        felt = felt || here.is_felt();
    }
    quiet_ = felt ? 0 : quiet_ + 1;
    if (felt) still_ = false;
    if (still_) return;
    if (quiet_ > kOver + kKept) {
        *this = Swing(kind_);
        return;
    }
    along_fast_ += pull * (nature.along * along - along_) - lost * along_fast_;
    along_ += along_fast_;
    // Its sides hold on to each other.
    constexpr float kTogether = 0.02f, kFills = 0.13f, kThrows = 0.9f, kLifts = 0.35f, kPresses = 0.3f, kBounces = 0.4f;
    float beside[kPlaces];
    for (int i = 0; i < kPlaces; i++) beside[i] = (out_[std::max(i - 1, 0)] + out_[std::min(i + 1, kPlaces - 1)]) / 2 - out_[i];
    for (int i = 0; i < kPlaces; i++) {
        // What goes past lifts it off the wall. What presses it against the wall throws it off a moment later.
        const float much = pressing(std::hypot(air[i].along, air[i].out)), push = air[i].out * much, in = std::max(-push, 0.0f);
        dammed_[i] += (in - dammed_[i]) * kFills;
        const float away = std::max(push, 0.0f) + kThrows * dammed_[i] + kLifts * std::fabs(air[i].along * much) - kPresses * in;
        out_fast_[i] += pull * (nature.out * away - out_[i]) + kTogether * beside[i] - lost * out_fast_[i];
        out_[i] += out_fast_[i];
        if (out_[i] < -kPressed) {
            out_[i] = -kPressed;
            out_fast_[i] = std::max(out_fast_[i], -kBounces * out_fast_[i]);
        }
    }
    constexpr float kFades = 0.95f, kStirs = 0.075f, kFlutters = 0.42f;
    const float more = std::max(strong - 0.9f, 0.0f);
    ripple_ = std::min(ripple_ * kFades + nature.ripples * kStirs * more * more, nature.ripples);
    phase_ = std::fmod(phase_ + kFlutters, kRound);
    keep(quiet_ <= kCalm ? 1 : 1 - smooth(std::min(static_cast<float>(quiet_ - kCalm) / (kOver - kCalm), 1.0f)));
}

// Notes down how it hangs now. `left` is how much of its way it still goes.
void Swing::keep(float left) {
    const float most = kNatures[kind_].most;
    last_ = (last_ + 1) % kKept;
    State& now = states_[last_];
    now.along = held(along_, most) * left;
    for (int i = 0; i < kPlaces; i++) now.out[i] = held(out_[i], most) * left;
    now.ripple = ripple_ * left;
    now.phase = phase_;
}

Swing::State Swing::before(float steps) const {
    const float back = std::clamp(steps, 0.0f, static_cast<float>(kKept - 2));
    const int whole = static_cast<int>(back);
    const float part = back - static_cast<float>(whole);
    const State &one = states_[(last_ + kKept - whole) % kKept], &other = states_[(last_ + 2 * kKept - whole - 1) % kKept];
    const auto between = [part](float from, float to) { return from + (to - from) * part; };
    State state;
    state.along = between(one.along, other.along);
    for (int i = 0; i < kPlaces; i++) state.out[i] = between(one.out[i], other.out[i]);
    state.ripple = between(one.ripple, other.ripple);
    state.phase = between(one.phase < other.phase ? one.phase + kRound : one.phase, other.phase);
    return state;
}

Swing::Way Swing::at(float across, float low, float early) const {
    if (still_ || low <= 0) return {};
    const Nature& nature = kNatures[kind_];
    const State then = before(early + nature.late * low);
    const float where = std::clamp(across, 0.0f, 1.0f) * (kPlaces - 1);
    const int place = std::min(static_cast<int>(where), kPlaces - 2);
    const float out = then.out[place] + (then.out[place + 1] - then.out[place]) * smooth(where - static_cast<float>(place));
    const float much = std::pow(low, nature.bends);
    return {then.along * much, (out + then.ripple * std::sin(then.phase - 3.2f * low + 2.4f * across)) * much};
}

}  // namespace beyond
