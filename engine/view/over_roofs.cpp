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
        opened.is_lamp = std::count_if(opened_.begin(), opened_.end(), [&](const Opened& other) { return other.is_lamp && burst.opens - other.opens < kIsBright; }) < kMostLamps;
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
    const TiltedCamera& camera = seen.camera;
    const float width = static_cast<float>(camera.width()), height = static_cast<float>(camera.height()), radius = kRadius * std::min(burst.size, kLargest);
    const auto in_picture = [&](float x, float y) { return x > 0 && y > 0 && x < width && y < height; };
    const auto in_water = [&](float x, float y) { return seen.water.at(x, y) == Pools::kAlways; };
    const TiltedCamera::Point player = camera.project(seen.x, seen.y, static_cast<double>(seen.ground));
    const float likes_water = chance(burst.number, 0, 822) < 0.7 ? 0.6f : 0;  // not all of them, or a river would have every one
    Opened best;
    float most = -10;
    int number = 0;
    for (const float high : kHeights) {
        const double z = static_cast<double>(seen.ground + high), under = static_cast<double>(seen.ground - high);
        for (double y = camera.y; y < camera.y + camera.height() + static_cast<double>(kBelow); y += static_cast<double>(kStep)) {
            for (double x = camera.x - static_cast<double>(kBeside); x < camera.x + camera.width() + static_cast<double>(kBeside); x += static_cast<double>(kStep)) {
                const TiltedCamera::Point at = camera.project(x, y, z), below = camera.project(x, y, under);
                const float wide = radius * static_cast<float>(at.size), row = static_cast<float>(at.y) / height;
                float good = std::min(part_with(at, wide, in_picture) / kEnough, 1.0f);
                if (likes_water > 0) good += likes_water * std::min(part_with(below, radius * static_cast<float>(below.size), in_water) / kMuchWater, 1.0f);
                if (seen.has_player) good -= 1.2f * std::max(1 - apart(at, player) / (1.4f * wide), 0.0f);
                for (const Opened& other : others) {
                    const TiltedCamera::Point there = camera.project(static_cast<double>(other.x), static_cast<double>(other.y), static_cast<double>(other.z));
                    good -= 0.7f * std::max(1 - apart(at, there) / (wide + other.radius), 0.0f);
                }
                // What the evening wants for each of them, and no two in the same place.
                if ((static_cast<float>(at.x) < width / 2) == (burst.aside < 0)) good += 0.12f;
                good += 0.15f * (1 - std::fabs(row - (0.85f - 0.7f * burst.high))) + 0.12f * static_cast<float>(chance(burst.number, number++, 823));
                if (good <= most) continue;
                most = good;
                best = {burst.number, burst.opens, static_cast<float>(x), static_cast<float>(y), seen.ground + high, seen.ground, radius, false};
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
