#include "view/lamps.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace beyond {

namespace {
constexpr float kFade = 0.1f;       // of a lamp that comes or goes, for every picture
constexpr float kStays = 1.3f;      // what is there already is only replaced by something clearly stronger
constexpr int kStill = 30;          // pictures in which a lamp has not moved, after it did
}  // namespace

Lamp::Arrival Lamp::arrive(float at_x, float at_y, float at_z) const {
    const float across = x - at_x, down = y - at_y, up = z - at_z;
    const float part = 1 - (across * across + down * down + up * up) / (reach * reach);
    return {part <= 0 ? 0 : part * part, across, down};
}

void Lamps::begin(bool jumped, int passed) {
    jumped_ = jumped;
    passed_ = passed;
    fade_ = kFade * static_cast<float>(passed);
    known_.clear();
    for (const Candidate& candidate : candidates_) known_.push_back(candidate.name);
    candidates_.clear();
    if (jumped) held_.clear();
}

void Lamps::add(int name, const Lamp& lamp, float weight) { candidates_.push_back({name, lamp, weight}); }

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
        const bool moves = held->lamp.x != candidate.lamp.x || held->lamp.y != candidate.lamp.y || held->lamp.z != candidate.lamp.z;
        held->still = moves ? kStill : std::max(held->still - passed_, 0);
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
        held_.push_back({candidate.name, candidate.lamp, candidate.weight, sudden ? 1 : fade_, -1, 0, true, sudden, 0});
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

void Lamps::place() {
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
        if (!places[i]) continue;
        Colour& colour = shown_[i].colour;
        const float strength = places[i]->strength;
        colour = {colour.red * strength, colour.green * strength, colour.blue * strength};
        shown_[i].halo *= strength;
        shown_[i].fixed = shown_[i].fixed && places[i]->still == 0;
    }
    for (int i = 0; i < kShadows; i++) shadows_[i] = places[i] && places[i]->channel == i ? places[i]->shadow : 0;
}

}  // namespace beyond
