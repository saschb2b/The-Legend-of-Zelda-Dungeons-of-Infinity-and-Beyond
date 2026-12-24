#include "view/boughs.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr float kAround = 6.2831853f;
constexpr float kReach = 96;                 // of the largest crown from its middle, in pixels of the game
constexpr int kAcross = 168, kDown = 150;    // the cells of the world, of which each has one crown or none
constexpr double kMany = 0.62;

// Grows a crown as its shadow lies on the ground: boughs to all sides, twigs on them, and leaves on both.
class Grower {
public:
    explicit Grower(std::vector<Corner>& corners) : corners_(corners) {}

    void crown() {
        constexpr int kBoughs = 8;
        const float turn = dice_.between(0, kAround);
        for (int i = 0; i < kBoughs; i++) {
            const float angle = turn + (static_cast<float>(i) + dice_.around(0, 0.28f)) * kAround / kBoughs;
            // They stand at different heights, and the sun lays the higher ones further away.
            const float high = dice_.between(-1, 1);
            bough({9 * high, 3 * high}, angle, dice_.between(40, 62), 3.0f, true);
        }
    }

private:
    struct Point {
        float x, y;
    };

    void bough(Point at, float angle, float length, float thick, bool has_twigs) {
        constexpr float kStep = 7;
        const float bend = dice_.around(0, 0.05f);
        int side = dice_.roll() < 0.5f ? -1 : 1;
        for (float along = 0; along < length; along += kStep) {
            const Point next{at.x + std::cos(angle) * kStep, at.y + std::sin(angle) * kStep};
            const float left = 1 - along / length;
            add({(at.x + next.x) / 2, (at.y + next.y) / 2}, angle, kStep * 0.9f, std::max(thick * left, 1.1f));
            if (has_twigs && along > length * 0.22f && left > 0.18f && dice_.roll() < 0.72f) {
                bough(next, angle + static_cast<float>(side) * dice_.between(0.55f, 0.95f), dice_.between(14, 28) * (0.6f + 0.6f * left), 1.6f, false);
            }
            // Leaves stand in pairs, but some are missing.
            for (const int beside : {-1, 1}) {
                if (along > length * (has_twigs ? 0.3f : 0.0f) && dice_.roll() < 0.86f) leaf(next, angle + static_cast<float>(beside) * dice_.between(0.6f, 1.15f));
            }
            at = next;
            angle += bend + dice_.around(0, 0.07f);
            side = -side;
        }
        leaf(at, angle);
    }

    void leaf(const Point& stem, float angle) {
        const float half = dice_.between(5.4f, 7.4f), gap = half + 0.8f;
        add({stem.x + std::cos(angle) * gap, stem.y + std::sin(angle) * gap}, angle, half, half * dice_.between(0.46f, 0.60f));
    }

    // Something pointed at both ends (kBoughFragment), half as long and half as wide as given.
    void add(const Point& middle, float angle, float length, float wide) {
        const float x = std::cos(angle), y = std::sin(angle);
        constexpr float kCorners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        for (const auto& [u, v] : kCorners) {
            corners_.push_back({middle.x + x * u * length - y * v * wide, middle.y + y * u * length + x * v * wide, 0, 0xffffffff, u, v});
        }
    }

    std::vector<Corner>& corners_;
    Dice dice_;
};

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
    std::vector<Corner> corners;
    Grower grower(corners);
    for (int i = 0; i < kKinds; i++) {
        first_[i] = static_cast<uint32_t>(corners.size() / 4);
        grower.crown();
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
