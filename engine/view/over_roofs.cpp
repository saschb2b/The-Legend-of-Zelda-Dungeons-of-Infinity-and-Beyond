#include "view/over_roofs.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "view/chance.h"
#include "view/stage.h"

namespace beyond {

namespace {

// Its middle and two rings around that, for how much of it is seen.
constexpr int kAround = 8;
struct Sample {
    float x = 0, y = 0;
};
const std::array<Sample, 1 + 2 * kAround>& samples() {
    static const auto all = [] {
        std::array<Sample, 1 + 2 * kAround> points{};
        for (int i = 0; i < kAround; i++) {
            const float turn = 6.2831853f * static_cast<float>(i) / kAround;
            points[static_cast<size_t>(1 + i)] = {0.45f * std::cos(turn), 0.45f * std::sin(turn)};
            points[static_cast<size_t>(1 + kAround + i)] = {0.9f * std::cos(turn), 0.9f * std::sin(turn)};
        }
        return points;
    }();
    return all;
}
template <typename Is>
float part_with(const TiltedCamera::Point& middle, float radius, Is&& is) {
    int found = 0;
    for (const Sample& sample : samples()) found += is(static_cast<float>(middle.x) + sample.x * radius, static_cast<float>(middle.y) + sample.y * radius);
    return static_cast<float>(found) / static_cast<float>(samples().size());
}

float apart(const TiltedCamera::Point& a, const TiltedCamera::Point& b) { return static_cast<float>(std::hypot(a.x - b.x, a.y - b.y)); }

}  // namespace

bool OverRoofs::wants(const std::vector<Fireworks::Burst>& bursts) {
    const auto is_gone = [&](const Opened& one) { return std::none_of(bursts.begin(), bursts.end(), [&](const Fireworks::Burst& burst) { return burst.number == one.number; }); };
    opened_.erase(std::remove_if(opened_.begin(), opened_.end(), is_gone), opened_.end());
    return opened_.size() < bursts.size();
}

void OverRoofs::add(const std::vector<Fireworks::Burst>& bursts, const Seen& seen) {
    constexpr int kMostLamps = 2, kIsBright = 60;  // steps
    for (const Fireworks::Burst& burst : bursts) {
        if (find(burst.number)) continue;
        Opened opened = find_place(burst, seen, opened_);
        opened.is_lamp = burst.is_lamp && std::count_if(opened_.begin(), opened_.end(), [&](const Opened& other) { return other.is_lamp && burst.opens - other.opens < kIsBright; }) < kMostLamps;
        opened_.push_back(opened);
    }
}

const OverRoofs::Opened* OverRoofs::find(int number) const {
    const auto found = std::find_if(opened_.begin(), opened_.end(), [&](const Opened& one) { return one.number == number; });
    return found == opened_.end() ? nullptr : &*found;
}

// Most of it has to be in the picture, which may cut off the rest, and as much as possible in water. What is high lies further up in the picture than the
// land below it, and further down in the water.
OverRoofs::Opened OverRoofs::find_place(const Fireworks::Burst& burst, const Seen& seen, const std::vector<Opened>& others) {
    constexpr float kRadius = 42, kLargest = 1.25f, kStep = 14, kBeside = 10, kBelow = 110, kHeights[] = {60, 80, 102, 126}, kEnough = 0.86f, kMuchWater = 0.5f;
    constexpr float kOften = 33, kLargestOften = 1.1f;  // at midnight, where there are many
    const TiltedCamera& camera = seen.camera;
    const float width = static_cast<float>(camera.width()), height = static_cast<float>(camera.height());
    const float radius = burst.is_of_midnight() ? kOften * std::min(burst.size, kLargestOften) : kRadius * std::min(burst.size, kLargest);
    const auto in_picture = [&](float x, float y) { return x > 0 && y > 0 && x < width && y < height; };
    const auto in_water = [&](float x, float y) { return seen.water.at(x, y) == Pools::kAlways; };
    const TiltedCamera::Point player = camera.project(seen.x, seen.y, static_cast<double>(seen.ground));
    // Not all of them, or a river would have every one. The first one of the year is for the picture itself, and has a good place there.
    const bool is_first = burst.number == Fireworks::kOfMidnight;
    const float likes_water = !is_first && chance(burst.number, 0, 822) < 0.7 && seen.water.has(Pools::kAlways) ? 0.6f : 0, likes_row = is_first ? 0.6f : 0.15f;
    // No more than a quarter of the picture may get clearly lighter within a second, and one of the evening has a strong lamp. So the more light it gives, the
    // higher over the snow it opens, and higher still where another one has just done so.
    constexpr float kGlare = 0.8f, kNoGlare = 0.25f, kReach = 160;
    constexpr int kSecond = 60;
    const Colour colour = burst.colour();
    const float bright = burst.is_of_midnight() ? 0 : (0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue) * std::min(burst.size, kLargest);
    float glares = 0;
    for (const Opened& other : others) glares += burst.opens - other.opens < kSecond ? other.glare : 0;
    // Whatever cannot be better than the best one so far is not looked at any closer. A weak chip has no time for all of it between two pictures.
    constexpr float kSame = 0.001f;
    struct Near {
        TiltedCamera::Point at;
        float radius;
    };
    std::vector<Near> beside;
    beside.reserve(others.size());
    for (const Opened& other : others) beside.push_back({camera.project(static_cast<double>(other.x), static_cast<double>(other.y), static_cast<double>(other.z)), other.radius});
    Opened best;
    float most = -10;
    int number = 0;
    for (const float high : kHeights) {
        const double z = static_cast<double>(seen.ground + high), under = static_cast<double>(seen.ground - high);
        const float near = high / kReach, glare = bright * (1 - near * near) * (1 - near * near), dazzles = kGlare * std::max(glares + glare - kNoGlare, 0.0f);
        for (double y = camera.y; y < camera.y + camera.height() + static_cast<double>(kBelow); y += static_cast<double>(kStep)) {
            for (double x = camera.x - static_cast<double>(kBeside); x < camera.x + camera.width() + static_cast<double>(kBeside); x += static_cast<double>(kStep)) {
                const TiltedCamera::Point at = camera.project(x, y, z);
                const float wide = radius * static_cast<float>(at.size), row = static_cast<float>(at.y) / height;
                // What the evening wants for each of them, and no two in the same place.
                const float side = (static_cast<float>(at.x) < width / 2) == (burst.aside < 0) ? 0.12f : 0;
                const float own = likes_row * (1 - std::fabs(row - (0.85f - 0.7f * burst.high))) + 0.12f * static_cast<float>(chance(burst.number, number++, 823)) - dazzles;
                const auto is_worse = [&](float at_best) { return at_best + side + own + kSame <= most; };
                if (is_worse(1 + likes_water)) continue;
                float good = std::min(part_with(at, wide, in_picture) / kEnough, 1.0f);
                if (is_worse(good + likes_water)) continue;
                if (likes_water > 0) {
                    const TiltedCamera::Point below = camera.project(x, y, under);
                    good += likes_water * std::min(part_with(below, radius * static_cast<float>(below.size), in_water) / kMuchWater, 1.0f);
                    if (is_worse(good)) continue;
                }
                if (seen.has_player) good -= 1.2f * std::max(1 - apart(at, player) / (1.4f * wide), 0.0f);
                for (const Near& other : beside) good -= 0.7f * std::max(1 - apart(at, other.at) / (wide + other.radius), 0.0f);
                good += side;
                good += own;
                if (good <= most) continue;
                most = good;
                best = {burst.number, burst.opens, static_cast<float>(x), static_cast<float>(y), seen.ground + high, seen.ground, radius, false, glare};
            }
        }
    }
    return best;
}

Fireworks::Place OverRoofs::light_of(const Opened& opened, float age) {
    constexpr float kSinks = 0.30f, kDrifts = 0.22f, kLowest = 30;
    age = std::max(age, 0.0f);
    return {opened.x - kDrifts * age, opened.y, std::max(opened.z - kSinks * age, opened.ground + kLowest)};
}

}  // namespace beyond
