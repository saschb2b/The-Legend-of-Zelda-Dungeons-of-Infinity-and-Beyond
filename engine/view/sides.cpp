#include "view/sides.h"

#include <cmath>
#include <map>
#include <string>
#include <string_view>

namespace beyond {

namespace {
constexpr std::string_view kNames[Sides::kWays] = {"_Up", "_Right", "_Down", "_Left"};
constexpr std::string_view kParts[] = {"Mouth", "ShootHead", "Attack"};
constexpr double kPi = 3.14159265358979323846;
}  // namespace

void Sides::read_names() {
    sides_.resize(game_.sprites.size());
    std::map<std::string, std::vector<int>, std::less<>> together;
    const auto stem_of = [](std::string_view name, int way) {
        const std::string_view end = kNames[way];
        return name.size() > end.size() && name.substr(name.size() - end.size()) == end ? name.substr(0, name.size() - end.size()) : std::string_view();
    };
    for (size_t sprite = 0; sprite < sides_.size(); sprite++) {
        const std::string_view name = game_.sprites[sprite].name;
        for (int way = 0; way < kWays; way++) {
            const std::string_view stem = stem_of(name, way);
            if (stem.empty()) continue;
            sides_[sprite].way = way;
            for (const std::string_view part : kParts) sides_[sprite].is_part = sides_[sprite].is_part || stem.find(part) != stem.npos;
            std::vector<int>& all = together[std::string(stem)];
            all.resize(kWays, -1);
            all[static_cast<size_t>(way)] = static_cast<int>(sprite);
        }
    }
    for (Side& side : sides_) {
        if (side.way < 0) continue;
        const std::string_view name = game_.sprites[static_cast<size_t>(&side - sides_.data())].name;
        const auto all = together.find(stem_of(name, side.way));
        if (all == together.end()) continue;
        for (size_t way = 0; way < all->second.size(); way++) side.all[way] = all->second[way];
    }
}

void Sides::begin(bool jumped) {
    constexpr size_t kMost = 400;
    if (jumped || quarters_.size() > kMost) quarters_.clear();
}

int Sides::quarter(int instance, double x, double y, const TiltedCamera& camera) {
    constexpr double kHesitates = 7;  // degrees
    const TiltedCamera::Way eye = camera.eye();
    const double way = std::atan2(x - static_cast<double>(eye.x), static_cast<double>(eye.y) - y) * (2 / kPi);  // in quarters, 0 to the north
    const int now = static_cast<int>(std::lround(way) + 2 * kWays) % kWays;
    const auto found = quarters_.find(instance);
    if (found == quarters_.end()) return quarters_[instance] = now;
    const double past = std::remainder(way - found->second, static_cast<double>(kWays));
    if (std::fabs(past) > 0.5 + kHesitates / 90) found->second = now;
    return found->second;
}

int Sides::seen(int sprite, int quarters) {
    if (sides_.empty()) read_names();
    if (quarters == 0 || sprite < 0 || static_cast<size_t>(sprite) >= sides_.size()) return sprite;
    const Side& side = sides_[static_cast<size_t>(sprite)];
    if (side.way < 0) return sprite;
    const int other = side.all[(side.way - quarters + kWays) % kWays];
    return other >= 0 || side.is_part ? other : sprite;
}

}  // namespace beyond
