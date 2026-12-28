#include "view/lamps.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace beyond {

namespace {
constexpr float kFade = 0.1f;       // of a lamp that comes or goes, for every picture
constexpr float kStays = 1.3f;      // what is there already is only replaced by something clearly stronger
constexpr int kStill = 30;          // pictures in which a lamp has not moved, after it did
constexpr float kFurthest = 16;     // that one comes in a step. Otherwise it has been put there
constexpr float kSwings = 3.5f;     // Whatever strays further aside than that is no flame, not even one that ducks because somebody runs past (FireShade::leans).
}  // namespace

Lamp::Arrival Lamp::arrive(float at_x, float at_y, float at_z) const {
    const float across = x - at_x, down = y - at_y, up = z - at_z;
    const float part = 1 - (across * across + down * down + up * up) / (reach * reach);
    return {part <= 0 ? 0 : part * part, across, down};
}

void Lamp::wander(float across, float down, float up) {
    constexpr float kMost = 0.5f;
    const float part = kMost / std::sqrt(kMost * kMost + across * across + down * down + up * up);
    strays[0] = across * part;
    strays[1] = down * part;
    strays[2] = up * part;
}

float Lamp::thrown_back(float at_x, float at_y, float at_z) const {
    if (!flame) return 0;
    const float across = x - at_x, down = y - at_y, up = z - at_z, far = wide();
    const float part = std::max(1 - (across * across + down * down + up * up) / (far * far), 0.0f);
    return part * part;
}

void Lamp::sway(float time) {
    const float beat = time * 0.045f + (fixed ? x * 0.37f + y * 0.61f : 0);
    strays[0] = 0.7f * std::sin(beat);
    strays[1] = 0.5f * std::sin(beat * 1.7f + 1);
}

void Lamps::begin(bool jumped, int passed) {
    jumped_ = jumped;
    passed_ = passed;
    fade_ = kFade * static_cast<float>(passed);
    known_.clear();
    for (const Candidate& candidate : candidates_) known_.push_back(candidate.name);
    candidates_.clear();
    before_.swap(all_);
    all_.clear();
    if (!jumped) return;
    held_.clear();
    before_.clear();
}

void Lamps::add(int name, const Lamp& lamp, float weight) {
    all_.push_back({name, lamp, weight, 0, std::hypot(lamp.strays[0], lamp.strays[1]) > kSwings ? kStill : 0});
    Known& here = all_.back();
    const auto before = std::find_if(before_.begin(), before_.end(), [&](const Known& one) { return one.name == name; });
    here.lamp.wanders = lamp.strays[0] != 0 || lamp.strays[1] != 0;
    if (before != before_.end()) {
        here.lamp.wanders = here.lamp.wanders || before->lamp.wanders;
        const bool moves = before->lamp.x != lamp.x || before->lamp.y != lamp.y || before->lamp.z != lamp.z;
        here.still = moves ? kStill : std::max(before->still - passed_, 0);
        here.lamp.fixed = lamp.fixed && here.still == 0;
        here.calm = std::max(here.calm, before->calm - passed_);
    }
    here.lamp.swings = here.calm > 0;
    if (weight > 0) candidates_.push_back({name, here.lamp, weight});
}

std::array<const Lamp*, Lamps::kMost> Lamps::with(const std::vector<Lamp>& others) const {
    std::array<const Lamp*, kMost> all{};
    for (size_t i = 0; i < all.size(); i++) all[i] = &shown_[i];
    for (const Lamp& other : others) {
        size_t weakest = all.size();
        for (size_t i = 0; i < all.size(); i++) {
            if (all[i] == &shown_[i] && (weakest == all.size() || shown_[i].sum() < shown_[weakest].sum())) weakest = i;
        }
        if (weakest < all.size()) all[weakest] = &other;
    }
    return all;
}

void Lamps::choose() {
    hold();
    give_channels();
    place();
}

// Decides which lamps light the picture.
void Lamps::hold() {
    for (Held& held : held_) held.wanted = held.sudden = false;
    const auto find = [&](int name) { return std::find_if(held_.begin(), held_.end(), [&](const Held& held) { return held.name == name; }); };
    for (Candidate& candidate : candidates_) {
        const auto held = find(candidate.name);
        if (held == held_.end()) continue;
        const Place now = light_of(candidate.lamp), last = light_of(held->lamp);
        const float across = now.x - last.x, down = now.y - last.y, up = now.z - last.z;
        const float steps = static_cast<float>(std::max(passed_, 1)), part = std::hypot(across, down, up) <= kFurthest * steps ? 1 / steps : 0;
        held->across = across * part;
        held->down = down * part;
        held->up = up * part;
        held->lamp = candidate.lamp;
        held->weight = candidate.weight;
        candidate.weight *= kStays;
    }
    std::stable_sort(candidates_.begin(), candidates_.end(), [](const Candidate& a, const Candidate& b) { return a.weight > b.weight; });
    const size_t most = std::min<size_t>(candidates_.size(), kMost);
    for (size_t i = 0; i < most; i++) {
        const auto held = find(candidates_[i].name);
        if (held != held_.end()) held->wanted = true;
    }
    // One that the game has put out is gone at once, one that only lost its place fades.
    for (size_t i = held_.size(); i-- > 0;) {
        Held& held = held_[i];
        held.strength = std::clamp(held.strength + (held.wanted ? fade_ : -fade_), 0.0f, 1.0f);
        const bool exists = std::any_of(candidates_.begin(), candidates_.end(), [&](const Candidate& one) { return one.name == held.name; });
        if (!exists || held.strength <= 0) held_.erase(held_.begin() + static_cast<ptrdiff_t>(i));
    }
    for (size_t i = 0; i < most; i++) {
        const Candidate& candidate = candidates_[i];
        if (find(candidate.name) != held_.end()) continue;
        // A light that has just been lit, like that of an explosion, cannot wait.
        const bool sudden = jumped_ || (!candidate.lamp.slow && std::find(known_.begin(), known_.end(), candidate.name) == known_.end());
        if (held_.size() >= kMost) {
            const auto weakest = std::find_if(held_.begin(), held_.end(), [](const Held& held) { return !held.wanted; });
            if (!sudden || weakest == held_.end()) continue;
            held_.erase(weakest);
        }
        held_.push_back({candidate.name, candidate.lamp, candidate.weight, sudden ? 1 : fade_, -1, 0, true, sudden});
    }
}

// Decides which of them throw shadows.
void Lamps::give_channels() {
    std::vector<Held*> casting;
    for (Held& held : held_) {
        if (held.lamp.casts) casting.push_back(&held);
    }
    const auto rank = [](const Held* held) { return held->weight * (held->channel >= 0 ? kStays : 1); };
    std::stable_sort(casting.begin(), casting.end(), [&](const Held* a, const Held* b) { return rank(a) > rank(b); });
    if (casting.size() > kShadows) casting.resize(kShadows);
    bool taken[kShadows] = {};
    for (Held& held : held_) {
        if (held.channel < 0) continue;
        const bool stays = std::find(casting.begin(), casting.end(), &held) != casting.end();
        held.shadow = std::min(held.shadow + (stays ? fade_ : -fade_), 1.0f);
        if (held.shadow <= 0) held.channel = -1;
        else taken[held.channel] = true;
    }
    // Every second one shares a colour of the canvas with it (shadows.h), so that comes last.
    const auto find_free = [&] {
        for (int i = 0; i < kShadows; i++) {
            if (!taken[i] && !taken[(i + 2) % kShadows]) return i;
        }
        return static_cast<int>(std::find(taken, taken + kShadows, false) - taken);
    };
    for (Held* held : casting) {
        const int free = find_free();
        if (held->channel >= 0 || free == kShadows) continue;
        held->channel = free;
        held->shadow = held->sudden ? 1 : std::min(fade_, 1.0f);
        taken[held->channel] = true;
    }
}

void Lamps::look_back(float early) { place(early); }

void Lamps::place(float early) {
    const Held* places[kMost] = {};
    for (const Held& held : held_) {
        if (held.channel >= 0) places[held.channel] = &held;
    }
    // The shaders stop at the first empty place after those.
    const Held** next = places;
    for (const Held& held : held_) {
        if (held.channel >= 0) continue;
        while (*next) next++;
        *next = &held;
    }
    for (int i = 0; i < kMost; i++) {
        shown_[i] = places[i] ? places[i]->lamp : Lamp{};
        rests_[i] = {shown_[i].x, shown_[i].y, shown_[i].z};
        if (!places[i]) continue;
        Colour& colour = shown_[i].colour;
        const float strength = places[i]->strength;
        const Place light = light_of(shown_[i]);
        shown_[i].x = light.x - places[i]->across * early;
        shown_[i].y = light.y - places[i]->down * early;
        shown_[i].z = light.z - places[i]->up * early;
        colour = {colour.red * strength, colour.green * strength, colour.blue * strength};
        shown_[i].halo *= strength;
    }
    for (int i = 0; i < kShadows; i++) shadows_[i] = places[i] && places[i]->channel == i ? places[i]->shadow : 0;
}

}  // namespace beyond
