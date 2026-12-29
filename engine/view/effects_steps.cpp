// Dust: what is stirred up by those who run, slide, roll and land. And what the player feels when something hits him.
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/read.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr float kRound = 6.2832f, kUpright = static_cast<float>(kSolidRise);

enum Doing { kWalks = 2, kIsHurt = 3, kSwings = 12, kIsShocked = 20, kFalls = 22, kJumpsDown = 23 };  // of the player, as the game counts it

bool is_soft(Matter::Kind matter) { return matter == Matter::kSand || matter == Matter::kEarth; }

}  // namespace

// Where it stands on the floor.
Particle Effects::foot_of(const Sight& sight) const { return at(sight, sight.instance->x, sight.foot); }

bool Effects::watch_player(Sight& sight) {
    constexpr float kRuns = 1.9f;  // pixels in a step
    const int doing = read_whole(sight.instance->find(known_.state), 0);
    const float across = static_cast<float>(sight.x - sight.last_x), down = static_cast<float>(sight.y - sight.last_y);
    const float fast = std::hypot(across, down) / static_cast<float>(std::max(passed_, 1));
    if (passed_ > 0 && fast > 0.3f) {
        Happening& passing = tell(Happening::kPassing, at(sight, sight.instance->x, sight.foot), 8);
        passing.across = across / static_cast<float>(passed_);
        passing.down = down / static_cast<float>(passed_);
    }
    if ((doing == kWalks || doing == kSwings) && fast > 0.5f) {
        Particle heel = foot_of(sight);
        heel.x -= across * 2 + around(0, 2);
        heel.y -= down * 2;
        const bool in_sand = is_soft(rooms_.matter_at(heel.x, heel.y, heel.depth.low)), runs = fast >= kRuns;
        if (!is_water(sight.instance->x, sight.foot)) {
            if (now(sight, runs ? 7 : 11) && (runs || in_sand)) stir_up(heel, runs ? 2 : 1, 5, in_sand ? 2.0f : 1.7f, in_sand ? 0.50f : 0.28f);
            if (in_sand && now(sight, runs ? 5 : 9)) add_chips(heel, 1, 0.45f, 0.9f, 0.6f, crumbs_of(heel));
        }
    }
    if (doing == kIsShocked) shock_player(sight);
    wade(sight);
    player().sight = sight;
    return true;
}

// What happens to the player is seen even while he blinks and is not drawn.
void Effects::follow_player(Instance* link, Player& player) {
    const int doing = link ? read_whole(link->find(known_.state), 0) : 0, before = player.does;
    player.does = doing;
    player.facing = link ? read_whole(link->find(known_.facing), 0) : 0;
    const Trace& sight = player.sight;
    if (!link || sight.id != link->id || doing == before) return;
    const Particle foot = at(sight, link->x, sight.foot);
    if (doing == kIsHurt) {
        constexpr Colour kPain{1.25f, 0.46f, 0.36f};
        Particle middle = over(sight, link->x, sight.foot, 9);
        middle.depth.row = 6;
        add_flash(middle, 13, 7, kPain, 0.28f);  // he blinks away in these pictures, so a strong one would lie there like a fire
        add_sparks(middle, 9, 1.8f, {1.25f, 0.80f, 0.52f});
    } else if (before == kJumpsDown) {
        stir_up(foot, 9, 13, 2.1f, 0.45f);
        add_chips(foot, 4, 0.9f, 1.3f, 0.8f, crumbs_of(foot));
    } else if (doing == kFalls) {
        stir_up(foot, 5, 9, 1.6f, 0.36f);
    }
}

// A heavy block grinds over the floor and pushes the dust before it.
bool Effects::watch_push_block(Sight& sight) {
    constexpr float kHalf = 8;
    const float across = static_cast<float>(sight.x - sight.last_x), down = static_cast<float>(sight.y - sight.last_y), far = std::hypot(across, down);
    float& moved = sight.held[0];
    const bool moves = far > 0.05f;
    const Particle middle = at(sight, sight.instance->x + kHalf, sight.instance->y + kHalf);
    if (moves) {
        const float ahead_x = across / far, ahead_y = down / far, aside = between(-kHalf, kHalf);
        Particle edge = middle;
        edge.x += ahead_x * kHalf + ahead_y * aside;
        edge.y += ahead_y * kHalf + ahead_x * aside;
        edge.depth.row = edge.y - middle.y;
        if (now(sight, 2)) stir_up(edge, 1, 7, 2.1f, 0.50f);
        if (now(sight, 5)) add_chips(edge, 1, 0.5f, 0.8f, 0.7f, colour_of_walls(edge));
    } else if (moved > 0) {
        blow_out(middle, kHalf, kHalf, 15, 10, 2.4f, 0.52f);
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
        stir_up(place, 1, 5, 1.6f, 0.30f);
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
    constexpr Colour kGold{1.25f, 0.90f, 0.26f}, kBlue{0.42f, 0.70f, 1.25f}, kCloud{0.36f, 0.50f, 1.25f}, kLast{0.34f, 0.44f, 1.25f};
    constexpr int kPicture = 5, kParts = 4;  // steps
    Particle middle = on(sight, sight.instance->x, sight.instance->y);
    middle.depth.row = 24;  // also in front of whoever stands just before it
    lift(sight, sight.instance->x, sight.instance->y, middle, kAny);
    add_cross(middle, 5, kPicture + 1);
    add_orb(middle, 5, kPicture + 2, kBlue, 0, kPicture);
    add_hoop(middle, 8, kPicture + 2, kGold, 0, kPicture);
    add_puff(middle, 10, kPicture + 2, kCloud, 2 * kPicture, 0.3f);
    for (int i = 0; i < kParts; i++) {
        const float way = kRound * (static_cast<float>(i) + 0.5f) / kParts;
        const auto part_at = [&](float far, float fast) {
            Particle part = middle;
            part.x += std::cos(way) * far;
            part.z -= std::sin(way) * far * kUpright;
            part.across = std::cos(way) * fast;
            part.up = -std::sin(way) * fast * kUpright;
            return part;
        };
        Particle puff = part_at(5.4f, 0.22f);
        puff.grows = -0.16f;
        add_puff(puff, 4.2f, kPicture + 3, kCloud, 3 * kPicture - 1);
        add_star(part_at(7.6f, 0.12f), 3.4f, 2 * kPicture, kLast, 0, 4 * kPicture);
    }
    add_flash(middle, 15, 3 * kPicture, kBlue, 0.14f);
    add_pool(middle, 22, 3 * kPicture, kBlue, 0.20f);
    return false;
}

}  // namespace beyond
