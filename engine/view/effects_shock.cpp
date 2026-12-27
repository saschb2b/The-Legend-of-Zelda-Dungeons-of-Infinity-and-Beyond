// Electricity: crooked lines of light with branches. Each is there at once and fades, and the next one takes another way.
#include <algorithm>
#include <cmath>

#include "view/effects.h"
#include "view/read.h"

namespace beyond {

namespace {
constexpr float kRound = 6.2832f, kUpright = static_cast<float>(kSolidRise);
constexpr Colour kElectric{0.72f, 0.86f, 1.25f}, kYellow{1.20f, 1.08f, 0.56f};
}  // namespace

// Each half of it is bent again, less and less.
void Effects::add_bolt(const Particle& from, const Particle& to, float wide, int life, const Colour& colour, int branches) {
    constexpr int kSteps = 3;
    Bolt bolt;
    bolt.depth = from.depth;
    bolt.colour = colour;
    bolt.wide = wide;
    bolt.life = life;
    bolt.points = {{from.x, from.y, from.z / kUpright}, {to.x, to.y, to.z / kUpright}};
    float bends = std::hypot(to.x - from.x, (to.z - from.z) / kUpright) * 0.20f;
    for (int step = 0; step < kSteps; step++, bends *= 0.55f) {
        std::vector<Bolt::Point> finer;
        for (size_t i = 0; i + 1 < bolt.points.size(); i++) {
            const Bolt::Point &one = bolt.points[i], &other = bolt.points[i + 1];
            finer.push_back(one);
            finer.push_back({(one.x + other.x) / 2 + around(0, bends), (one.y + other.y) / 2, (one.high + other.high) / 2 + around(0, bends)});
        }
        finer.push_back(bolt.points.back());
        bolt.points = finer;
    }
    for (int i = 0; i < branches; i++) {
        const Bolt::Point& root = bolt.points[static_cast<size_t>(between(1, static_cast<float>(bolt.points.size()) - 2))];
        Particle begin = from, end = from;
        begin.x = root.x;
        begin.y = end.y = root.y;
        begin.z = root.high * kUpright;
        const float far = 0.45f, turn = around(0, 0.8f), across = (to.x - root.x) * far, high = (to.z / kUpright - root.high) * far;
        end.x = root.x + across * std::cos(turn) - high * std::sin(turn);
        end.z = (root.high + across * std::sin(turn) + high * std::cos(turn)) * kUpright;
        add_bolt(begin, end, wide * 0.6f, life * 3 / 4, colour, 0);
    }
    bolts_.push_back(bolt);
}

void Effects::move_bolts() {
    for (Bolt& bolt : bolts_) {
        const float part = static_cast<float>(bolt.age) / static_cast<float>(bolt.life), bright = 1 - part * part;
        // The light around it, and the line itself, which gets thinner towards its end.
        for (const bool is_glow : {true, false}) {
            const Colour tone = is_glow ? bolt.colour : bolt.colour * 0.25f + Colour{0.85f, 0.85f, 0.85f};
            const float half = bolt.wide * (is_glow ? 3.4f : 0.55f), much = bright * (is_glow ? 0.34f : 1.0f);
            const size_t last = bolt.points.size() - 1;
            const auto edge = [&](size_t i, float side) {
                const Bolt::Point &here = bolt.points[i], &before = bolt.points[i > 0 ? i - 1 : 0], &after = bolt.points[std::min(i + 1, last)];
                const float across = after.x - before.x, high = after.high - before.high, far = std::max(std::hypot(across, high), 0.01f);
                const float out = half * side * (1 - 0.7f * static_cast<float>(i) / static_cast<float>(last));
                return ParticleDrawing::Piece::Point{here.x - high / far * out, here.y, (here.high + across / far * out) * kUpright, tone, is_glow && side != 0 ? 0.0f : much};
            };
            for (size_t i = 0; i < last; i++) {
                for (const float side : {-1.0f, 1.0f}) {
                    ParticleDrawing::Piece& piece = pieces_.emplace_back();
                    piece.points[0] = edge(i, 0);
                    piece.points[1] = edge(i, side);
                    piece.points[2] = edge(i + 1, side);
                    piece.points[3] = edge(i + 1, 0);
                    piece.depth = bolt.depth;
                    piece.covers = is_glow ? 0.0f : 0.8f;
                }
            }
        }
        bolt.age += elapsed_;
    }
    bolts_.erase(std::remove_if(bolts_.begin(), bolts_.end(), [](const Bolt& bolt) { return bolt.age >= bolt.life; }), bolts_.end());
}

// Small arcs jump over a body from one place of its outline to another.
void Effects::crackle(const Particle& middle, float wide, float high, const Colour& colour) {
    const float begin = between(0, kRound), end = begin + between(1.0f, 2.4f) * (chance() < 0.5f ? -1.0f : 1.0f);
    const auto on_edge = [&](float way) {
        Particle place = middle;
        place.x += std::cos(way) * wide;
        place.z += std::sin(way) * high * kUpright;
        return place;
    };
    add_bolt(on_edge(begin), on_edge(end), 0.8f, 7, colour, 1);
    if (chance() < 0.35f) {
        Particle tip = on_edge(end);
        add_sparks(tip, 2, 1.0f, colour);
    }
}

// Those who are under current now, which their picture tells: nobody should touch them.
bool Effects::watch_shocker(Sight& sight) {
    constexpr int kShocks = 14;  // EnemyState
    const bool is_jelly = number_of(sight) > 0;
    const bool shocks = is_jelly ? sight.instance->sprite == shock_sprite_ : read_whole(sight.instance->find(known_.state), 0) == kShocks;
    Particle middle = middle_of(sight);
    middle.depth.row = 4;
    if (shocks) {
        const Colour& colour = is_jelly ? kElectric : kYellow;
        show_light(middle, 17, colour, 0.10f);
        if (now(sight, 5)) crackle(middle, 9, 9, colour);
    }
    return watch_enemy(sight);
}

// The player has touched one.
void Effects::shock_player(const Sight& sight) {
    Particle middle = over(sight, sight.instance->x, sight.foot, 11);
    middle.depth.row = 6;
    show_light(middle, 22, kElectric, 0.14f);
    light_around(sight, middle, 60, kElectric * 0.35f);
    if (now(sight, 3)) crackle(middle, 9, 12, chance() < 0.6f ? kElectric : kYellow);
}

}  // namespace beyond
