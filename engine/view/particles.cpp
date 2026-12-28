#include "view/particles.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/wind.h"

namespace beyond {

namespace {
constexpr float kBottom = -60;    // nobody sees what falls deeper
constexpr float kStep = 3;        // what is higher than this over a thing is a wall for it
constexpr float kWall = 26;       // what is higher than this is one of the room's
constexpr float kSlowest = 0.7f;  // a thing that falls slower does not bounce any more

Colour mixed(const Colour& a, const Colour& b, float part) { return a * (1 - part) + b * part; }
}  // namespace

float Particle::over() const { return std::cos(flips * now() + static_cast<float>(seed)); }

uint8_t Particle::turned(float turn) {
    constexpr float kOne = 0.012f;  // as in the shader
    return static_cast<uint8_t>(std::lround(static_cast<float>(kUpright) + std::clamp(turn / kOne, -31.0f, 31.0f)));
}

float Particle::there() const {
    const float now = this->now(), left = static_cast<float>(life) - now;
    if (now <= 0) return 0;
    float much = opens > 0 ? std::min(now / opens, 1.0f) : 1;
    if (fades > 0) much *= std::min(left / (fades * static_cast<float>(life)), 1.0f);
    if (blinks > 0) much *= 1 - blinks * (0.5f + 0.5f * std::sin(now * 0.8f + static_cast<float>(seed)));
    return much;
}

Colour Particle::tint() const { return mixed(colour, last, std::clamp(part() / cools, 0.0f, 1.0f)); }

Particle Particle::before(float steps) const {
    Particle past = *this;
    past.x -= came_x * steps;
    past.y -= came_y * steps;
    past.z -= came_z * steps;
    if (!goes) return past;
    past.early = steps;
    past.size -= grows * steps;
    if (!rests) past.turn -= spin * steps;
    return past;
}

void Particle::land_at(float to_x, float to_y, float to_z, int steps, float pull) {
    constexpr float kUnder = 0.01f;  // a little below the floor, or it would only touch it one step later
    const float count = static_cast<float>(steps);
    across = (to_x - x) / count;
    down = (to_y - y) / count;
    up = (to_z - kUnder - z) / count + pull * (count + 1) / 2;
    weight = pull;
    drag = bounce = 0;
}

void Particles::fade(int steps) {
    for (Particle& particle : all_) particle.life = std::min(particle.life, std::max(particle.age, 0) + steps);
}

void Particles::add(const Particle& particle, float matters) {
    if (matters >= kTells || static_cast<float>(all_.size()) < static_cast<float>(most_) * matters) all_.push_back(particle);
}

void Particles::let_stay(size_t first, int count, uint8_t number) {
    constexpr float kLeast = 0.9f, kMost = 3.3f;
    for (size_t i = first; i < all_.size() && count > 0; i++) {
        if (all_[i].size < kLeast || all_[i].size > kMost || all_[i].bounce < 0) continue;
        all_[i].stays = number;
        count--;
    }
}

void Particles::step(const Ground& ground, const Air& air, bool game_waits) {
    constexpr int kStill = 5, kGoes = 9;  // steps, until what somebody else goes on with is there and this one is gone
    const auto is_over = [&](Particle& particle) {
        particle.goes = !(game_waits && particle.waits);
        particle.came_x = particle.came_y = particle.came_z = 0;
        if (!particle.goes) return false;
        const bool is_gone = !move(particle, ground, air);
        if (is_gone || !particle.rests || particle.stays == 0) return is_gone;
        landed_.push_back(particle);
        particle.stays = 0;
        particle.life = particle.age + kStill + kGoes;
        particle.fades = static_cast<float>(kGoes) / static_cast<float>(particle.life);
        return false;
    };
    all_.erase(std::remove_if(all_.begin(), all_.end(), is_over), all_.end());
}

void Particles::stand_still() {
    for (Particle& particle : all_) particle.came_x = particle.came_y = particle.came_z = 0, particle.goes = false;
}

// Where it cannot stay, like on the bowl of a torch or on the foot of a wall, it goes to where it is lower.
void Particles::slide(Particle& particle, const Ground& ground, float x, float y) {
    constexpr float kFar = 6, kFast = 1.2f;
    const auto high = [&](float across, float down) {
        bool low = particle.depth.low;
        return ground.height(ground.self, x + across, y + down, low);
    };
    const float across = high(-kFar, 0) - high(kFar, 0), down = high(0, -kFar) - high(0, kFar), steep = std::hypot(across, down);
    particle.across = steep > 0 ? across / steep * kFast : 0;
    particle.down = steep > 0 ? down / steep * kFast : kFast;
}

// What falls into water is gone, and a ring opens there.
void Particles::sink(Particle& particle, const Colour& colour) {
    constexpr float kLargest = 9;
    Particle ring;
    ring.shape = Particle::kRing;
    ring.light = Particle::kShines;
    ring.seed = Particle::kWave;
    ring.depth = particle.depth;
    ring.waits = particle.waits;
    ring.x = particle.x;
    ring.y = particle.y;
    ring.z = particle.z + 0.4f;
    ring.size = std::min(2.5f + 2.2f * particle.size, kLargest);
    ring.life = 18 + static_cast<int>(2 * ring.size);
    ring.fades = 0.85f;
    ring.strength = 0.45f;
    ring.colour = ring.last = colour;
    particle = ring;
}

// False when it is over.
bool Particles::move(Particle& particle, const Ground& ground, const Air& air) {
    const float from_x = particle.x, from_y = particle.y, from_z = particle.z;
    if (++particle.age <= 0) return true;
    particle.size += particle.grows;
    if (particle.age >= particle.life || particle.size <= 0 || particle.z < kBottom) return false;
    if (particle.rests) return true;
    const float kept = 1 - particle.drag;
    particle.across *= kept;
    particle.down *= kept;
    particle.up = particle.up * kept - particle.weight;
    particle.turn += particle.spin;
    const float sway = particle.sways == 0 ? 0 : particle.sways * std::cos(static_cast<float>(particle.age) * 0.11f + static_cast<float>(particle.seed));
    const float blow = particle.wind * air.wind > 0 ? particle.wind * air.wind * (0.15f + 0.8f * Wind::gust(particle.x, particle.y, air.time)) : 0;
    float x = particle.x + particle.across + sway + blow * Wind::kAcross, y = particle.y + particle.down + blow * Wind::kDown;
    float z = particle.z + particle.up;
    if (particle.bounce >= 0 && ground.height) {
        const auto high_at = [&](float at_x, float at_y, bool& low) {
            low = particle.depth.low;
            return ground.height(ground.self, at_x, at_y, low);
        };
        // Nothing hard flies over the walls.
        const auto is_wall = [&](float high) { return high > z + kStep || (high > kWall && particle.bounce > 0); };
        bool low = false, other = false;
        float high = high_at(x, y, low);
        if (is_wall(high) && !is_wall(high_at(particle.x, particle.y, other))) {
            // It has run into one, and turns back from the side on which that is.
            float& way = is_wall(high_at(x, particle.y, other)) ? particle.across : particle.down;
            way *= -particle.bounce;
            x = particle.x;
            y = particle.y;
            high = high_at(x, y, low);
        }
        if (z <= high && high <= particle.z + kStep) {
            z = high;
            const bool lies = high < (low ? kLowerFloor : 0) + kStep;
            Colour ring;
            if (lies && particle.shape != Particle::kLeaf && ground.water && ground.water(ground.self, x, y, ring)) {
                particle.x = x;
                particle.y = y;
                particle.z = z;
                sink(particle, ring);
                return true;
            }
            if (!lies) slide(particle, ground, x, y);
            particle.rests = lies && (particle.up > -kSlowest || particle.bounce <= 0);
            particle.up *= -particle.bounce;
            particle.across *= 0.6f;
            particle.down *= 0.6f;
            particle.spin *= 0.6f;
            particle.flips *= particle.rests ? 0 : 0.6f;
        }
        particle.under = high;
        particle.depth.low = low;
        if (low && z < -1) particle.depth.level = 0;  // it fell over the edge of the upper floor
        if (particle.rests) particle.depth.level = particle.depth.on_floor();
    }
    particle.x = x;
    particle.y = y;
    particle.z = z;
    particle.came_x = x - from_x;
    particle.came_y = y - from_y;
    particle.came_z = z - from_z;
    return true;
}

}  // namespace beyond
