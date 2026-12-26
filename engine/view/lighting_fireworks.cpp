// The light of the fireworks (fireworks.h) on the land before the castle, in the forest and on the title, and on the village below them.
#include <algorithm>

#include "view/camera.h"
#include "view/cover.h"
#include "view/lighting.h"
#include "view/read.h"
#include "view/rooms.h"
#include "view/stage.h"
#include "world/world.h"

namespace beyond {

namespace {

// How much of it falls on everything, hangs in the air and is seen in puddles. On the title one looks at them over all the land. In the forest one looks
// down, and it comes over the upper edge of the picture. In the village most of it is that of lamps, one for each.
struct Share {
    float key, ambient, air, puddles;
};
constexpr Share kOnTitle{1.6f, 0.35f, Fireworks::kInAir, 0.8f}, kInForest{0.5f, 0.10f, 0.08f, 0.2f}, kInVillage{0.04f, 0.012f, 0.02f, 0};

const Share& share_of(bool is_title, bool is_forest) { return is_title ? kOnTitle : is_forest ? kInForest : kInVillage; }

constexpr int kNames = -5000, kAtOnce = 64;  // of its lamps

float strongest(const Colour& light) { return std::max({light.red, light.green, light.blue}); }
float brightness(const Colour& light) { return 0.30f * light.red + 0.59f * light.green + 0.11f * light.blue; }

// With less of what all of its colours share, and as strong as before. Snow makes everything that falls on it paler.
Colour purer(const Colour& light) {
    constexpr float kPure = 0.8f;
    const float grey = kPure * std::min({light.red, light.green, light.blue}), most = strongest(light);
    return Colour{light.red - grey, light.green - grey, light.blue - grey} * (most / std::max(most - grey, 0.01f));
}

}  // namespace

// Also the title's place asks the scripts for that: what it keeps knows no days.
bool Lighting::is_new_year() const { return read_number(world_.scripts.globals().find(new_year_), 0) > 0.5; }
int64_t Lighting::since_new_year() const { return static_cast<int64_t>(read_number(world_.scripts.globals().find(midnight_), -1)); }

bool Lighting::is_in_village() const {
    bool found = false;
    rooms_.each([&](const RoomModel& model) { found = found || is_outdoors(model); });
    return found;
}

bool Lighting::has_fireworks() const { return is_new_year() && (rain_ || is_in_village()); }

Colour Lighting::in_puddles() const { return burst() * share_of(rooms_.level().is_kept(), rain_).puddles; }

// When a rocket starts over the village: where it will open, for what the picture shows now.
void Lighting::place_fireworks() {
    constexpr double kStep = 5;
    if (rain_) return over_roofs_.clear();
    if (!over_roofs_.wants(fireworks_.bursts())) return;
    OverRoofs::Seen seen{{}, static_cast<float>(floor_at(x_ + TiltedCamera::kWidth / 2, y_ + TiltedCamera::kHeight / 2)), {static_cast<float>(TiltedCamera::kWidth), static_cast<float>(TiltedCamera::kHeight)}};
    TiltedCamera& camera = seen.camera;
    camera.x = x_;
    camera.y = y_;
    camera.aim(rim_);
    for (double y = camera.north(); y < camera.south(); y += kStep) {
        for (double x = x_; x < x_ + TiltedCamera::kWidth; x += kStep) {
            if (!rooms_.has_liquid(x, y) || cover_at(rooms_, x, y, camera.eye()).on != Cover::kWater) continue;
            const TiltedCamera::Point at = camera.project(x, y, static_cast<double>(seen.ground));
            seen.water.set(static_cast<float>(at.x), static_cast<float>(at.y), Pools::kAlways);
        }
    }
    if (const Instance* const link = rooms_.level().first(link_)) {
        seen.has_player = true;
        seen.x = link->x;
        seen.y = link->y;
    }
    over_roofs_.add(fireworks_.bursts(), seen);
}

// Over the castle they open where the moon stands. Over the village the last light of the day steps back while one of them shines: gold and blue
// together would be white on snow. Their own light ends in the picture, so further away the evening stays blue. A sun is too strong for that.
void Lighting::light_up(Mood& mood) const {
    constexpr float kLow = 0.3f, kSky = 0.12f, kByEvening = 0.6f, kBySun = 1.1f;
    const Share& share = share_of(rooms_.level().is_kept(), rain_);
    const Colour light = burst();
    const float back = rain_ ? 0 : strongest(light) * (1 - part_of(brightness(mood.key + mood.ambient), kByEvening, kBySun));
    mood.key = mood.key * (1 - kLow * back) + light * share.key;
    mood.ambient = mood.ambient * (1 - kSky * back) + light * share.ambient;
    mood.haze = mood.haze + light * share.air;
    mood.back = mood.back + light * share.air;
}

void Lighting::add_fireworks() {
    constexpr float kLeast = 0.02f, kReach = 300, kNearer = 160, kLargest = 1.2f;
    constexpr float kOften = 0.55f, kOftenNearer = 136;  // at midnight over the village, where one follows the other
    // Behind the upper edge of the picture, so the mist and the crowns there have most of their light
    constexpr float kBehind = 46, kHigh = 100, kInForestBright = 2.6f;
    // Before one opens over the village its lamp takes the place of a weak one, which has so many steps to fade. Its light has gone before that comes back.
    constexpr float kBefore = 16, kOverVillage = 60, kBright = 0.9f, kFaint = 0.04f, kClear = 0.22f, kDark = 0.001f;
    if (rooms_.level().is_kept()) return;
    for (const Fireworks::Burst& burst : fireworks_.bursts()) {
        const float glow = Fireworks::glow(burst) * (1 - night_.flash()), size = std::min(burst.size, burst.is_of_midnight() && !rain_ ? kOften : kLargest);
        const int name = kNames - burst.number % kAtOnce;
        Lamp lamp;
        lamp.reach = kReach;
        if (rain_) {
            if (glow < kLeast || !burst.is_lamp) continue;
            lamp.x = static_cast<float>(x_ + TiltedCamera::kWidth * (0.5 + 0.45 * burst.aside));
            lamp.y = static_cast<float>(y_) - kBehind;
            lamp.z = kHigh;
            lamp.colour = burst.colour() * (glow * size * kInForestBright);
            add(name, lamp, 1);
            continue;
        }
        const OverRoofs::Opened* const opened = over_roofs_.find(burst.number);
        const bool is_over = glow < kFaint && burst.age > kBefore;
        if (!opened || !opened->is_lamp || burst.age < -kBefore || is_over) continue;
        const Fireworks::Place place = OverRoofs::light_of(*opened, burst.age);
        lamp.x = place.x;
        lamp.y = place.y;
        lamp.z = place.z;
        lamp.reach = burst.is_of_midnight() ? kOftenNearer : kNearer;
        lamp.slow = true;
        lamp.colour = purer(burst.colour()) * std::max(glow * size * kBright * std::clamp((glow - kFaint) / (kClear - kFaint), 0.0f, 1.0f), kDark);
        add(name, lamp, kOverVillage);
    }
}

}  // namespace beyond
