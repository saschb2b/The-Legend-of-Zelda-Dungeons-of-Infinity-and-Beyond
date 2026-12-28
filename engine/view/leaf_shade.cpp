#include "view/leaf_shade.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/bough_grower.h"
#include "view/chance.h"
#include "view/openings.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr BoughGrower::Habit kAsh{0, 0, 0, 0, 0, 0.96f, 1.12f, 10.5f, 1.6f, 1.1f};
constexpr float kWide = 22.5f;  // half as wide as the light is for which they are grown. For any other they are drawn out.

// Places are pixels from the middle of the light towards the tree, and from where the light ends towards the wall.
struct Bough {
    float aside, back;    // where it begins,
    float turn, length;   // which way it goes, and how far
    float thick;
    bool has_twigs;
};
constexpr Bough kBoughs[] = {{27, 27, 2.50f, 42, 2.2f, false}, {-14, 8, 1.75f, 20, 1.6f, false}, {27, 62, 2.95f, 14, 1.4f, false}, {0, 0, 0, 0, 0, false}};
// The last one is the edge of the crown.
constexpr int kMany = static_cast<int>(std::size(kBoughs));
constexpr float kOwn = 7;  // how far the boughs differ from one opening to the next
constexpr float kCrown = 13, kThins = 9;  // from the end of the light so far it is dense, and after these there is none

float smooth(float part) {
    part = std::clamp(part, 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

}  // namespace

LeafField leaf_field_of(const Sunlight& light, const RoomWindow& window, float floor) {
    const Opening* const opening = opening_of(window.style);
    if (!opening || opening->leaves <= 0) return {};
    const auto top = window.at(0, -opening->shape.tall, 0);
    const float high = static_cast<float>(top.z) - floor;
    const float east = -static_cast<float>(window.down.x + window.down.z * light.across), south = -static_cast<float>(window.down.y + window.down.z * light.down);
    const float steep = std::max(std::hypot(east, south), 0.01f);
    const int column = static_cast<int>(window.middle.x), row = static_cast<int>(window.middle.y);
    const float side = window.boughs ? window.boughs : chance(column, row, 611) < 0.5 ? -1 : 1;
    return {static_cast<float>(top.x) + light.across * high, static_cast<float>(top.y) + light.down * high,
            static_cast<float>(window.along.x) * side, static_cast<float>(window.along.y) * side, -east / steep, -south / steep,
            opening->shape.half, opening->leaves, static_cast<int>(chance(column, row, 612) * LeafShade::kTrees), static_cast<float>(chance(column, row, 613)) * 2 - 1};
}

SunRays sun_rays(int room, const RoomWindow& window, float stir) {
    const int place = static_cast<int>(window.middle.x + 3 * window.middle.y);
    const auto own = [&](int i) { return static_cast<float>(chance(room, place, 680 + i)); };
    SunRays rays;
    const float side = own(1) < 0.5f ? -1 : 1;
    const float shift = 5 * own(2) - 2.5f;
    for (int i = 0; i < 2; i++) {
        const float phase = own(3 + i) * 6.28f;
        const float x = side * (i == 0 ? 1 : -1) * (7 + 5 * own(7 + i));
        const float y = (i == 0 ? -8 : 10) + shift + 7 * (own(11 + i) - 0.5f);
        rays.here[2 * i] = x + 1.3f * std::sin(stir + phase);
        rays.here[2 * i + 1] = y + 0.9f * std::sin(0.82f * stir + phase);
    }
    return rays;
}

// A grain of dust is visible only while it crosses a shaft (through_leaves in shaft_shaders.h).
float SunRays::in_air(float x, float y) const {
    const auto near = [&](int i, float wide) { return smooth(1 - std::hypot(x - here[i], y - here[i + 1]) / wide); };
    return near(0, 16) + 0.74f * near(2, 13);
}

float shade_of_crown(const LeafField& field, float x, float y) {
    if (field.much <= 0) return 0;
    const float back = (x - field.x) * field.back_x + (y - field.y) * field.back_y;
    return field.much * smooth((kCrown + kThins + 4 - back) / (kThins + 4));
}

void LeafShade::open() {
    std::vector<Corner> corners;
    BoughGrower grower(corners, kAsh);
    first_.clear();
    for (int tree = 0; tree < kTrees; tree++) {
        for (const Bough& bough : kBoughs) {
            const size_t first = corners.size();
            first_.push_back(static_cast<uint32_t>(first / 4));
            if (bough.length > 0) {
                grower.bough({0, 0}, 0, bough.length, bough.thick, bough.has_twigs);
            } else {
                constexpr float kApart = 5, kRow = 5;
                Dice& dice = grower.dice();
                for (int row = 0; row < 2; row++) {
                    for (float aside = -kWide; aside <= kWide; aside += kApart) {
                        grower.leaf({aside + dice.around(0, 2), kCrown - 6 + kRow * static_cast<float>(row) + dice.around(0, 1.8f)}, 1.5708f + dice.around(0, 1.1f), 1.3f - 0.2f * static_cast<float>(row));
                    }
                }
            }
            // Beside the light there is nothing that they could take. So each knows how far it is to the side that is closer to it, in parts of 64 pixels.
            const auto aside_at = [&](size_t i) { return bough.aside + corners[i].x * std::cos(bough.turn) - corners[i].y * std::sin(bough.turn); };
            for (size_t i = first; i < corners.size(); i += 4) {
                const float side = aside_at(i) + aside_at(i + 2) > 0 ? 1 : -1;
                for (size_t j = i; j < i + 4; j++) {
                    corners[j].colour = (corners[j].colour & 0xffffff00u) | static_cast<uint32_t>(std::lround(255 * std::clamp(0.5f + (kWide + 1 - side * aside_at(j)) / 64, 0.0f, 1.0f)));
                }
            }
        }
    }
    first_.push_back(static_cast<uint32_t>(corners.size() / 4));
    mesh_ = graphics_.add_mesh(corners.data(), corners.size() / 4);
}

void LeafShade::close() {
    if (mesh_) graphics_.remove_block(mesh_);
    mesh_ = 0;
}

void LeafShade::draw(const LeafField& field, float time) const {
    if (field.much <= 0) return;
    const float longer = field.wide / kWide, way_x = field.aside_x * longer, way_y = field.aside_y * longer;
    graphics_.set_blend_factors(2, 4, 2, 6);  // Two on each other are no darker than one.
    graphics_.set_shader(shaders_[ShaderSet::kBough]);
    put(graphics_, "Much", 0.98f * much_of(field));
    for (int i = 0; i < kMany; i++) {
        // To and fro in some six seconds. The end of a bough goes furthest, and no two of them go together.
        const Bough& bough = kBoughs[i];
        const float phase = static_cast<float>(i) * 1.9f + field.x * 0.05f, slow = std::sin(time * SunRays::kSway + phase), other = std::sin(time * 0.0291f + phase * 1.7f);
        const float turn = bough.turn + (bough.length > 0 ? 0.055f * slow + 0.025f * other : 0), aside = bough.aside + 1.0f * slow;
        const float own = bough.length > 0 ? kOwn * std::sin(field.own * (7 + 5 * static_cast<float>(i))) : 0, back = bough.back + own + 0.5f * other;
        const float x = std::cos(turn), y = std::sin(turn);
        graphics_.set_matrix(Graphics::kWorld, {{way_x * x + field.back_x * y, way_y * x + field.back_y * y, 0, 0, field.back_x * x - way_x * y, field.back_y * x - way_y * y, 0, 0, 0, 0, 1, 0,
                                                 field.x + way_x * aside + field.back_x * back, field.y + way_y * aside + field.back_y * back, 0, 1}});
        const size_t which = static_cast<size_t>(field.tree * kMany + i);
        graphics_.draw_mesh(mesh_, first_[which], first_[which + 1] - first_[which], graphics_.plain().texture);
    }
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_shader(-1);
    graphics_.set_blend_factors(5, 6, 2, 6);
}

// In the lighter qualities a shade takes some of all light. So there this one leaves as much of what falls in as makes up for that, or the floor would be darker below
// the tree than where that light never comes.
float LeafShade::much_of(const LeafField& field) const {
    constexpr float kInLighter = 0.66f;
    return std::clamp(field.much, 0.0f, 1.0f) * (is_full(shaders_.quality()) ? 1 : kInLighter);
}

}  // namespace beyond
