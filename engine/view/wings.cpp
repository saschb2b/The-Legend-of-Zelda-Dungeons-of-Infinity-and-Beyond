#include "view/wings.h"

#include <algorithm>
#include <cmath>

#include "view/figure_light.h"

namespace beyond {

namespace {

constexpr float kRound = 6.2832f, kUpright = static_cast<float>(kSolidRise);
constexpr float kBeside = 50;  // so far beside the picture somebody else comes instead
constexpr Colour kButterflies[] = {{1.10f, 1.06f, 0.92f}, {1.10f, 0.86f, 0.36f}, {0.62f, 0.78f, 1.10f}, {1.10f, 0.62f, 0.42f}};
constexpr Colour kMoth{0.92f, 0.82f, 0.68f};

// The shortest way from one direction to another.
float turned(float from, float to) { return std::remainder(to - from, kRound); }

float width(const TiltedCamera& camera) { return static_cast<float>(camera.width()); }

}  // namespace

void Wings::clear() {
    insects_.clear();
    birds_.clear();
    until_birds_ = static_cast<int>(dice_.between(200, 700));
}

// --- Who is there ----------------------------------------------------------------------------------------------------

void Wings::step(const Kinds& kinds, const Now& now) {
    const float left = static_cast<float>(now.camera.x), top = static_cast<float>(now.camera.north()), bottom = static_cast<float>(now.camera.south());
    const auto is_away = [&](const auto& one) {
        return one.x < left - kBeside || one.x > left + width(now.camera) + kBeside || one.y < top - kBeside || one.y > bottom + kBeside;
    };
    insects_.erase(std::remove_if(insects_.begin(), insects_.end(), is_away), insects_.end());
    birds_.erase(std::remove_if(birds_.begin(), birds_.end(), is_away), birds_.end());
    const auto butterflies = std::count_if(insects_.begin(), insects_.end(), [](const Insect& one) { return !one.is_moth; });
    if (butterflies < kinds.butterflies) bring_butterfly(now, butterflies > 0);
    if (kinds.moths) bring_moths(now);
    until_birds_ -= now.steps;
    if (kinds.birds > 0 && until_birds_ <= 0) {
        bring_birds(now);
        until_birds_ = static_cast<int>(static_cast<float>(kinds.birds) * dice_.between(0.6f, 1.5f));
    }
    for (int i = 0; i < now.steps; i++) {
        for (Insect& one : insects_) fly(one, now);
        for (Bird& bird : birds_) {
            bird.x += bird.across;
            bird.y += bird.down;
            bird.beat += 0.20f;
        }
    }
}

void Wings::bring_butterfly(const Now& now, bool from_beside) {
    Insect one;
    one.x = static_cast<float>(now.camera.x) + width(now.camera) * (from_beside ? (dice_.roll() < 0.5f ? -0.08f : 1.08f) : dice_.roll());
    one.y = static_cast<float>(now.camera.north()) + static_cast<float>(now.camera.south() - now.camera.north()) * dice_.roll();
    one.z = dice_.between(8, 20);
    one.own = dice_.between(0, kRound);
    one.size = dice_.between(0.85f, 1.15f);
    one.colour = kButterflies[static_cast<size_t>(dice_.roll() * 3.99f)];
    one.way = dice_.between(0, kRound);
    choose_goal(one, now);
    insects_.push_back(one);
}

// Not to every flame, but always to the same.
void Wings::bring_moths(const Now& now) {
    constexpr double kOften = 0.55;
    constexpr float kSame = 4;
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = now.lighting.lamps().at(i);
        if (!lamp.flame || lamp.sum() <= 0 || beyond::chance(static_cast<int>(lamp.x), static_cast<int>(lamp.y), 7) > kOften) continue;
        const auto lives_there = [&](const Insect& one) { return one.is_moth && std::fabs(one.home_x - lamp.x) + std::fabs(one.home_y - lamp.y) < kSame; };
        if (std::any_of(insects_.begin(), insects_.end(), lives_there)) continue;
        Insect one;
        one.is_moth = true;
        one.x = one.home_x = lamp.x;
        one.y = one.home_y = lamp.y;
        one.z = one.home_z = lamp.z;
        one.x += dice_.around(0, 12);
        one.own = dice_.between(0, kRound);
        one.size = dice_.between(0.42f, 0.55f);
        one.colour = kMoth;
        choose_goal(one, now);
        insects_.push_back(one);
    }
}

// A few of them, one behind the other.
void Wings::bring_birds(const Now& now) {
    const bool to_the_east = dice_.roll() < 0.5f;
    const float fast = dice_.between(1.7f, 2.3f), slant = dice_.around(0, 0.5f);
    const float y = static_cast<float>(now.camera.north()) + static_cast<float>(now.camera.south() - now.camera.north()) * dice_.between(0.15f, 0.85f);
    for (int i = static_cast<int>(dice_.between(1, 4.5f)); i > 0; i--) {
        Bird bird;
        bird.across = to_the_east ? fast : -fast;
        bird.down = fast * slant;
        bird.x = to_the_east ? static_cast<float>(now.camera.x) - 14 : static_cast<float>(now.camera.x) + width(now.camera) + 14;
        bird.x -= bird.across * static_cast<float>(i) * 6;
        bird.y = y + dice_.around(0, 16);
        bird.beat = dice_.between(0, kRound);
        birds_.push_back(bird);
    }
}

// --- How they fly ----------------------------------------------------------------------------------------------------

void Wings::choose_goal(Insect& one, const Now& now) {
    if (one.is_moth) {
        const float way = dice_.between(0, kRound), far = dice_.between(2, 13);
        one.goal_x = one.home_x + std::cos(way) * far;
        one.goal_y = one.home_y + 1 + std::fabs(std::sin(way)) * far * 0.4f;
        one.goal_z = one.home_z + dice_.between(-5, 15);
        return;
    }
    constexpr int kTries = 8;
    constexpr float kFar = 80, kNear = 34;
    for (int i = 0; i < kTries; i++) {
        one.goal_x = one.x + dice_.around(0, kFar);
        one.goal_y = one.y + dice_.around(0, kFar * 0.7f);
        const bool is_low = rooms_.is_low(one.goal_x, one.goal_y);
        one.wants_rest = rooms_.matter_at(one.goal_x, one.goal_y, is_low) == Matter::kGrass && dice_.roll() < 0.6f;
        const bool is_near = now.heroes.is_near(static_cast<double>(one.goal_x), static_cast<double>(one.goal_y), static_cast<double>(kNear));
        if (rooms_.has_floor(one.goal_x, one.goal_y) && !is_near && (one.wants_rest || i > kTries / 2)) break;
    }
    one.goal_z = one.wants_rest ? 5.0f : dice_.between(9, 24);
}

// Never straight. A butterfly flutters from one place to the next, rests there, and leaves when somebody comes. A moth reels.
void Wings::fly(Insect& one, const Now& now) {
    constexpr float kNear = 26, kThere = 3;
    const Heroes::Place* const hero = one.is_moth ? nullptr : now.heroes.nearest(static_cast<double>(one.x), static_cast<double>(one.y));
    const float away_x = hero ? one.x - static_cast<float>(hero->x) : 0, away_y = hero ? one.y - static_cast<float>(hero->y) : 0, away = std::hypot(away_x, away_y);
    const bool flees = hero && away < kNear;
    if (flees) {
        constexpr float kFlees = 48;
        one.rests = 0;
        one.wants_rest = false;
        one.goal_x = one.x + away_x / std::max(away, 1.0f) * kFlees;
        one.goal_y = one.y + away_y / std::max(away, 1.0f) * kFlees;
        one.goal_z = 22;
    }
    if (one.rests > 0) {
        one.rests -= 1;
        one.beat += 0.055f;
        if (one.rests <= 0) choose_goal(one, now);
        return;
    }
    const float across = one.goal_x - one.x, down = one.goal_y - one.y, far = std::hypot(across, down);
    const float time = one.beat + one.own, reels = one.is_moth ? 1.5f : 1.0f;
    const float wish = std::atan2(down, across) + reels * (0.9f * std::sin(time * 0.17f) + 0.6f * std::sin(time * 0.41f + 2));
    const float fast = (one.is_moth ? 0.55f : 0.40f) * (flees ? 2.2f : 1.0f) * (1 + 0.35f * std::sin(time * 0.29f + 1));
    one.way += turned(one.way, wish) * (one.is_moth ? 0.25f : 0.14f);
    one.x += std::cos(one.way) * fast;
    one.y += std::sin(one.way) * fast * (one.is_moth ? 0.4f : 1.0f);
    one.z += (one.goal_z - one.z) * 0.035f + 0.30f * std::sin(time * 0.33f);
    one.beat += one.is_moth ? 0.9f : 0.52f;
    if (far > kThere) return;
    if (one.wants_rest && one.z > one.goal_z + 2) return;  // it comes down there
    one.rests = one.wants_rest ? dice_.between(130, 420) : 0;
    if (one.rests <= 0) choose_goal(one, now);
}

// --- How they look ---------------------------------------------------------------------------------------------------

void Wings::draw(const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) const {
    constexpr float kShade = 0.2f;
    for (const Insect& one : insects_) {
        const Colour light = light_on(now.lighting, now.camera, one.x, one.y, one.z, kShade).on_all_sides() * now.lighting.shown_at(static_cast<double>(one.x), static_cast<double>(one.y));
        draw_insect(one, light, pieces);
        if (one.is_moth) continue;
        Particle shade;  // of which only the shadow is seen
        shade.shape = Particle::kPool;
        shade.x = one.x;
        shade.y = one.y;
        shade.z = shade.under = 0;
        shade.strength = 0.01f;
        shade.size = 2.0f * one.size;
        shade.shades = 0.30f;
        shade.age = 1;
        shade.life = 1000;
        shown.push_back(shade);
    }
    for (const Bird& bird : birds_) draw_bird(bird, pieces);
}

// Two wings on each side that fold up over the body.
void Wings::draw_insect(const Insect& one, const Colour& light, std::vector<ParticleDrawing::Piece>& pieces) {
    const bool sits = one.rests > 0;
    const float lift = sits ? 0.95f + 0.45f * std::sin(one.beat + one.own) : 0.35f + 1.0f * std::sin(one.beat + one.own);
    const float ahead_x = std::cos(one.way), ahead_y = std::sin(one.way), out = std::cos(lift), up = std::sin(lift);
    const Colour colour{one.colour.red * light.red, one.colour.green * light.green, one.colour.blue * light.blue};
    const auto point = [&](float along, float aside, float side, float bright) {
        const float level = aside * out * side;
        return ParticleDrawing::Piece::Point{one.x + (ahead_x * along - ahead_y * level) * one.size, one.y + (ahead_y * along + ahead_x * level) * one.size,
                                             one.z + aside * up * one.size * kUpright, colour * bright, 1};
    };
    const auto add = [&](const ParticleDrawing::Piece::Point& a, const ParticleDrawing::Piece::Point& b, const ParticleDrawing::Piece::Point& c,
                         const ParticleDrawing::Piece::Point& d) {
        ParticleDrawing::Piece& piece = pieces.emplace_back();
        piece.points[0] = a;
        piece.points[1] = b;
        piece.points[2] = c;
        piece.points[3] = d;
        piece.covers = 1;
    };
    for (const float side : {-1.0f, 1.0f}) {
        const float bright = side < 0 ? 1.0f : 0.84f;
        add(point(0.0f, 0.1f, side, 0.55f * bright), point(-0.6f, 1.9f, side, 0.92f * bright), point(-1.7f, 1.3f, side, 0.78f * bright), point(-1.1f, 0.1f, side, 0.5f * bright));
        add(point(0.7f, 0.1f, side, 0.6f * bright), point(1.6f, 2.0f, side, 0.72f * bright), point(0.5f, 2.6f, side, 1.05f * bright), point(-0.2f, 0.1f, side, 0.6f * bright));
    }
    const float thin = 0.22f;
    const Colour body = Colour{0.30f * light.red, 0.22f * light.green, 0.18f * light.blue};
    ParticleDrawing::Piece::Point ends[4] = {point(1.2f, thin, -1, 1), point(1.2f, thin, 1, 1), point(-1.3f, thin, 1, 1), point(-1.3f, thin, -1, 1)};
    for (ParticleDrawing::Piece::Point& end : ends) end.colour = body, end.z = one.z;
    add(ends[0], ends[1], ends[2], ends[3]);
}

// Only its shadow, soft at its edges: it glides, and beats its wings a few times.
void Wings::draw_bird(const Bird& bird, std::vector<ParticleDrawing::Piece>& pieces) {
    constexpr float kDark = 0.20f, kHeight = 0.6f;
    const float far = std::max(std::hypot(bird.across, bird.down), 0.01f), ahead_x = bird.across / far, ahead_y = bird.down / far;
    const float beats = std::max(std::sin(bird.beat * 0.11f), 0.0f), span = 8.5f * (1 - 0.45f * beats * (0.5f + 0.5f * std::sin(bird.beat * 2.2f)));
    const auto point = [&](float along, float aside, float dark) {
        return ParticleDrawing::Piece::Point{bird.x + ahead_x * along - ahead_y * aside, bird.y + ahead_y * along + ahead_x * aside, kHeight, {}, dark * kDark};
    };
    const auto add = [&](const ParticleDrawing::Piece::Point& a, const ParticleDrawing::Piece::Point& b, const ParticleDrawing::Piece::Point& c,
                         const ParticleDrawing::Piece::Point& d) {
        ParticleDrawing::Piece& piece = pieces.emplace_back();
        piece.points[0] = a;
        piece.points[1] = b;
        piece.points[2] = c;
        piece.points[3] = d;
        piece.covers = 1;
        piece.depth.row = -400;  // it lies on the ground, behind whatever stands there
    };
    for (const float side : {-1.0f, 1.0f}) {
        add(point(1.4f, 0, 1), point(1.6f, span * 0.5f * side, 0.9f), point(-0.6f, span * 0.5f * side, 0.2f), point(-1.6f, 0, 1));
        add(point(1.6f, span * 0.5f * side, 0.9f), point(-0.6f, span * side, 0), point(-1.4f, span * 0.8f * side, 0), point(-0.6f, span * 0.5f * side, 0.2f));
        add(point(4.2f, 0, 0), point(1.4f, 1.1f * side, 0.3f), point(-3.4f, 0.8f * side, 0), point(0, 0, 1.0f));
    }
}

}  // namespace beyond
