#include "view/glowworms.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/wall_face.h"
#include "view/wood.h"

namespace beyond {

namespace {

constexpr int kWaits = 150;  // steps

Particle shining(const Particle& at, Particle::Shape shape, float size, const Colour& colour, float strength) {
    Particle one = at;
    one.shape = shape;
    one.light = Particle::kShines;
    one.size = size;
    one.colour = one.last = colour;
    one.strength = strength;
    one.age = 1;
    one.life = 1000;
    return one;
}

bool is_on_grass(const RoomModel& room, const Particle& place) {
    const CellGrid& grid = room.grid;
    if (grid.matters.empty()) return false;
    const int column = static_cast<int>((static_cast<double>(place.x) - grid.x) / kTile), row = static_cast<int>((static_cast<double>(place.y) - grid.y) / kTile);
    return column >= 0 && row >= 0 && column < grid.width && row < grid.height && grid.matters[grid.cells.size() * CellGrid::kUpper + grid.at(column, row)] == Matter::kGrass;
}

}  // namespace

bool Glowworms::is_somebody_near(const Worm& worm, const std::vector<Stand>& stands) {
    constexpr double kShy = 48;
    return std::any_of(stands.begin(), stands.end(), [&](const Stand& stand) {
        const bool lives = stand.type->kind == ThingType::kStanding && !stand.type->falls && !stand.form && stand.casts;
        return lives && std::hypot(stand.middle - static_cast<double>(worm.at.x), stand.spot.y - static_cast<double>(worm.at.y)) < kShy;
    });
}

void Glowworms::settle(const RoomModels& rooms, const RoomModel& room, int place, const std::vector<Stand>& stands) {
    constexpr int kTries = 3;       // at every tree
    constexpr float kApart = 60;    // pixels between two of them
    constexpr float kOften = 0.6f;
    constexpr double kHighest = 7;  // of a root, or it is the trunk
    clear();
    const std::vector<Props::Trunk>& trunks = room.props.trunks;
    for (size_t i = 0; i < trunks.size() * kTries; i++) {
        const Props::Trunk& trunk = trunks[i % trunks.size()];
        const auto own = [&](int which) { return static_cast<float>(chance(place * 577 + static_cast<int>(i), which, 733)); };
        if (trunk.lower || own(0) > kOften) continue;
        const float turn = 3.1416f * own(1), far = static_cast<float>(trunk.wide) * (1.4f + 1.8f * own(2));  // on the side that one sees
        Particle at;
        at.x = static_cast<float>(trunk.x) + std::cos(turn) * far;
        at.y = static_cast<float>(trunk.y) + std::sin(turn) * far * 0.8f;
        if (!is_on_grass(room, at) || !stand_on(rooms, at) || rooms.is_covered(static_cast<double>(at.x), static_cast<double>(at.y), at.depth.low)) continue;
        if (std::any_of(all_.begin(), all_.end(), [&](const Worm& other) { return std::hypot(other.at.x - at.x, other.at.y - at.y) < kApart; })) continue;
        const double root = wood_over(trunk.wood, trunk.turned, static_cast<double>(at.x) - trunk.x, static_cast<double>(at.y) - trunk.y);
        if (root > kHighest) continue;
        at.z += static_cast<float>(root) + 1.5f + 2.5f * own(3);  // on a leaf, or on one that lies on a root
        sit(at, 0.65f + 0.35f * own(4), stands);
    }
}

void Glowworms::sit(const Particle& at, float bright, const std::vector<Stand>& stands) {
    Worm worm;
    worm.at = at;
    worm.bright = bright;
    if (is_somebody_near(worm, stands)) {
        worm.there = 0;
        worm.waits = kWaits;
    }
    all_.push_back(worm);
}

void Glowworms::step(const TiltedCamera& camera, const std::vector<Stand>& stands, int steps, std::vector<Particle>& shown) {
    constexpr float kGoes = 1 / 22.0f, kComes = 1 / 170.0f;  // in a step
    constexpr double kAside = 12;
    constexpr Colour kGreen{0.38f, 1.0f, 0.46f}, kPale{0.74f, 1.0f, 0.66f};
    for (Worm& worm : all_) {
        const bool is_shy = steps > 0 && is_somebody_near(worm, stands);
        for (int i = 0; i < steps; i++) {
            worm.waits = is_shy ? kWaits : std::max(worm.waits - 1, 0);
            worm.there = std::clamp(worm.there + (worm.waits > 0 ? -kGoes : kComes), 0.0f, 1.0f);
        }
        const double x = static_cast<double>(worm.at.x), y = static_cast<double>(worm.at.y);
        if (worm.there <= 0 || x < camera.x - kAside || x > camera.x + camera.width() + kAside || y < camera.north() - kAside || y > camera.south() + kAside) continue;
        const float much = worm.bright * worm.there * worm.there * (3 - 2 * worm.there);
        shown.push_back(shining(worm.at, Particle::kSoftLight, 6.5f, kGreen, 0.26f * much));
        shown.push_back(shining(worm.at, Particle::kGrain, 0.42f, kPale, 0.95f * much));
        Particle leaf = worm.at;  // on which it sits
        leaf.z = std::max(leaf.z - 2.5f, 0.3f);
        shown.push_back(shining(leaf, Particle::kPool, 7, kGreen, 0.15f * much));
    }
}

}  // namespace beyond
