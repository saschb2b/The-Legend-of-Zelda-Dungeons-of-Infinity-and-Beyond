#include "view/boughs.h"

#include <algorithm>
#include <cmath>

#include "view/bough_grower.h"
#include "view/chance.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr float kAround = 6.2831853f;
constexpr float kReach = 96;                 // of the largest crown from its middle, in pixels of the game
constexpr int kAcross = 168, kDown = 150;    // the cells of the world, of which each has one crown or none
constexpr double kMany = 0.62;

constexpr BoughGrower::Habit kOak{0.22f, 0.72f, 14, 28, 0.3f, 0.86f};

// Boughs to all sides
void grow_oak(BoughGrower& grower) {
    constexpr int kBoughs = 8;
    Dice& dice = grower.dice();
    const float turn = dice.between(0, kAround);
    for (int i = 0; i < kBoughs; i++) {
        const float angle = turn + (static_cast<float>(i) + dice.around(0, 0.28f)) * kAround / kBoughs;
        // They stand at different heights, and the sun lays the higher ones further away.
        const float high = dice.between(-1, 1);
        grower.bough({9 * high, 3 * high}, angle, dice.between(40, 62), 3.0f, true);
    }
}

}  // namespace

std::vector<Crown> crowns_in(const Rectangle& part) {
    std::vector<Crown> found;
    const auto cell = [](float at, int size) { return static_cast<int>(std::floor(at / static_cast<float>(size))); };
    for (int row = cell(part.top - kReach, kDown); row <= cell(part.bottom + kReach, kDown); row++) {
        for (int column = cell(part.left - kReach, kAcross); column <= cell(part.right + kReach, kAcross); column++) {
            enum Asked { kThere = 300, kX, kY, kTurn, kSize, kKind };
            const auto ask = [&](Asked which) { return chance(column, row, which); };
            if (ask(kThere) >= kMany) continue;
            const float size = static_cast<float>(0.92 + 0.34 * ask(kSize));
            found.push_back({static_cast<float>((column + 0.25 + 0.5 * ask(kX)) * kAcross), static_cast<float>((row + 0.25 + 0.5 * ask(kY)) * kDown),
                             static_cast<float>(ask(kTurn)) * kAround, size, static_cast<int>(ask(kKind) * Boughs::kKinds)});
        }
    }
    return found;
}

float shade_of_crowns(float x, float y) {
    constexpr float kInner = 26, kOuter = 62, kDark = 0.75f;
    float dark = 0;
    for (const Crown& crown : crowns_in({x, y, x, y})) {
        const float away = std::hypot(x - crown.x, y - crown.y) / crown.size;
        dark = std::max(dark, kDark * std::clamp((kOuter - away) / (kOuter - kInner), 0.0f, 1.0f));
    }
    return dark;
}

void Boughs::open() {
    if (mesh_) return;
    std::vector<Corner> corners;
    BoughGrower grower(corners, kOak);
    for (int i = 0; i < kKinds; i++) {
        first_[i] = static_cast<uint32_t>(corners.size() / 4);
        grow_oak(grower);
    }
    first_[kKinds] = static_cast<uint32_t>(corners.size() / 4);
    mesh_ = graphics_.add_mesh(corners.data(), corners.size() / 4);
}

void Boughs::close() {
    if (mesh_) graphics_.remove_block(mesh_);
    mesh_ = 0;
}

void Boughs::draw(const Frame& frame) const {
    const float much = frame.lighting.mood().leaves;
    if (much <= 0) return;
    const Rectangle& above = frame.atlas.above;
    graphics_.set_shader(shaders_[ShaderSet::kBough]);
    put(graphics_, "Much", much);
    for (const Crown& crown : crowns_in(above)) {
        const float phase = crown.x * 0.013f + crown.y * 0.029f;
        const float turn = crown.turn + 0.012f * std::sin(frame.time * 0.017f + phase), sway = 0.9f * std::sin(frame.time * 0.011f + phase * 1.7f);
        const float x = std::cos(turn) * crown.size, y = std::sin(turn) * crown.size;
        // The sun stands low in the west, so all of it is longer that way.
        constexpr float kLonger = 1.22f;
        graphics_.set_matrix(Graphics::kWorld, {{x * kLonger, y, 0, 0, -y * kLonger, x, 0, 0, 0, 0, 1, 0, crown.x + sway, crown.y + 0.3f * sway, 0, 1}});
        graphics_.draw_mesh(mesh_, first_[crown.kind], first_[crown.kind + 1] - first_[crown.kind], graphics_.plain().texture);
    }
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_shader(-1);
}

}  // namespace beyond
