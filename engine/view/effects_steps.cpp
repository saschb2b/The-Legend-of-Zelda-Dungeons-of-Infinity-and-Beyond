// Dust: what is stirred up by those who run, slide, roll and land. And what the player feels when something hits him.
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {

enum Doing { kWalks = 2, kIsHurt = 3, kIsShocked = 20, kFalls = 22, kJumpsDown = 23 };  // of the player, as the game counts it

bool is_soft(Matter::Kind matter) { return matter == Matter::kSand || matter == Matter::kEarth; }

}  // namespace

// Where it stands on the floor.
Particle Effects::foot_of(const Sight& sight) const { return at(sight, sight.instance->x, sight.foot); }

bool Effects::watch_player(Sight& sight) {
    constexpr float kRuns = 1.9f;  // pixels in a step
    const int doing = read_whole(sight.instance->find(known_.state), 0);
    const float across = static_cast<float>(sight.x - sight.last_x), down = static_cast<float>(sight.y - sight.last_y);
    const float fast = std::hypot(across, down) / static_cast<float>(std::max(passed_, 1));
    if (doing == kWalks && fast > 0.5f) {
        Particle heel = foot_of(sight);
        heel.x -= across * 2 + around(0, 2);
        heel.y -= down * 2;
        const bool in_sand = is_soft(rooms_.matter_at(heel.x, heel.y, heel.depth.low)), runs = fast >= kRuns;
        const Colour colour = dust_of(heel);
        if (!rooms_.has_liquid(sight.instance->x, sight.foot)) {
            if (now(sight, runs ? 7 : 11) && (runs || in_sand)) add_dust(heel, runs ? 2 : 1, 5, in_sand ? 2.0f : 1.7f, colour, in_sand ? 0.50f : 0.28f);
            if (in_sand && now(sight, runs ? 5 : 9)) add_chips(heel, 1, 0.45f, 0.9f, 0.6f, colour);
        }
    }
    if (doing == kIsShocked) shock_player(sight);
    player_ = sight;
    return true;
}

// What happens to the player is seen even while he blinks and is not drawn.
void Effects::follow_player(Instance* link) {
    const int doing = link ? read_whole(link->find(known_.state), 0) : 0, before = player_does_;
    player_does_ = doing;
    if (!link || player_.id != link->id || doing == before) return;
    player_.instance = link;
    const Particle foot = at(player_, link->x, player_.foot);
    if (doing == kIsHurt) {
        constexpr Colour kPain{1.25f, 0.46f, 0.36f};
        Particle middle = foot;
        middle.z += 14;
        middle.depth.row = 6;
        add_flash(middle, 15, 9, kPain, 0.55f);
        add_sparks(middle, 9, 1.8f, {1.25f, 0.80f, 0.52f});
    } else if (before == kJumpsDown) {
        add_dust(foot, 9, 13, 2.1f, dust_of(foot), 0.45f);
        add_chips(foot, 4, 0.9f, 1.3f, 0.8f, dust_of(foot));
    } else if (doing == kFalls) {
        add_dust(foot, 5, 9, 1.6f, dust_of(foot), 0.36f);
    }
    player_.instance = nullptr;
}

// A heavy block grinds over the floor.
bool Effects::watch_push_block(Sight& sight) {
    constexpr float kWide = 16;
    const float across = static_cast<float>(sight.x - sight.last_x), down = static_cast<float>(sight.y - sight.last_y);
    float& moved = sight.held[0];
    const bool moves = std::fabs(across) + std::fabs(down) > 0.05f;
    if (moves || moved > 0) {
        Particle edge = at(sight, sight.instance->x + between(0, kWide), sight.instance->y + kWide);
        const Colour colour = dust_of(edge);
        if (moves && now(sight, 3)) add_dust(edge, 1, 5, 1.7f, colour, 0.40f);
        if (moves && now(sight, 5)) add_chips(edge, 1, 0.5f, 0.8f, 0.7f, colour * 0.8f);
        if (!moves) {
            edge.x = static_cast<float>(sight.x) + kWide / 2;
            add_dust(edge, 5, 12, 2.0f, colour, 0.45f);
        }
    }
    moved = moves ? 1.0f : 0.0f;
    return true;
}

// Rolls with spikes, and blocks with spikes that rush to and fro.
bool Effects::watch_roller(Sight& sight) {
    const float across = static_cast<float>(sight.x - sight.last_x), down = static_cast<float>(sight.y - sight.last_y);
    if (std::fabs(across) + std::fabs(down) > 0.2f && now(sight, 6)) {
        const double wide = read(sight, known_.wide, 12), high = read(sight, known_.high, 12);
        const bool lies = wide > high;  // it rolls up and down
        const double behind_x = across > 0 ? 0 : wide, behind_y = down > 0 ? 0 : high;
        const double x = lies ? wide * static_cast<double>(chance()) : behind_x, y = lies ? behind_y : high * static_cast<double>(chance());
        const Particle place = at(sight, sight.instance->x + x, sight.instance->y + y);
        add_dust(place, 1, 5, 1.6f, dust_of(place), 0.30f);
    }
    return watch_enemy(sight);
}

// Wheels on rails.
bool Effects::watch_cart(Sight& sight) {
    const bool moves = std::fabs(sight.x - sight.last_x) + std::fabs(sight.y - sight.last_y) > 0.05;
    if (moves && now(sight, 13, sight.id % 13)) {
        Particle wheel = at(sight, sight.instance->x + between(2, 14), sight.instance->y + 14, 1);
        wheel.depth.row = 3;
        add_sparks(wheel, 2, 0.8f, {1.25f, 0.85f, 0.38f});
    }
    return true;
}

// Whatever turns into something else, or into nothing.
bool Effects::watch_poof(Sight& sight) {
    if (sight.age > 0) return false;
    constexpr Colour kLight{0.98f, 0.98f, 1.08f}, kDark{0.70f, 0.74f, 0.98f}, kGlow{0.80f, 0.90f, 1.25f};
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = 6;
    add_flash(middle, 14, 9, kGlow, 0.30f);
    add_cloud(middle, 9.5f, 8, kLight, kDark, 0.85f);
    add_motes(middle, 6, 8, kGlow);
    return false;
}

}  // namespace beyond
