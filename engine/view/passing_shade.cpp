#include "view/passing_shade.h"

#include <algorithm>
#include <cmath>

#include "view/shader_set.h"
#include "view/shader_tools.h"

namespace beyond {

namespace {

constexpr float kEnds = 0.95f;         // so far behind its nose its body ends. The rest is the fin of its tail.
constexpr int kFin = 8, kFeeler = 9;   // pieces of one of them,
constexpr int kBody = 28;              // and of its body

float eased(float part) {
    part = std::clamp(part, 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

// So wide its body is to either side, as a part of half its width: a round head, and narrower from there on. Its soft edge begins a little before its nose.
float wide_at(float on) {
    const float head = std::clamp((on + 0.026f) / 0.326f, 0.0f, 1.0f);
    return std::pow(head * (2 - head), 0.42f) * (1 - 0.90f * eased((on - 0.26f) / 0.64f));
}

}  // namespace

void PassingShade::swim(double from_x, double from_y, double to_x, double to_y, float part, int steps) {
    const double way_x = to_x - from_x, way_y = to_y - from_y, far = std::max(std::hypot(way_x, way_y), 1.0), there = static_cast<double>(part);
    x = static_cast<float>(from_x + way_x * there);
    y = static_cast<float>(from_y + way_y * there);
    across = static_cast<float>(way_x / far);
    down = static_cast<float>(way_y / far);
    speed = static_cast<float>(far) / static_cast<float>(steps);
    bend = part;
    bends = 1 / static_cast<float>(steps);
}

float PassingShade::sways(float on) const {
    constexpr float kAround = 6.2831853f, kLong = 0.8f, kFar = 0.62f;  // how much of a wave it is, and how far its tail gets aside, as a part of half its width
    return std::sin(kAround * (kLong * on - bend + bends * early)) * (0.12f + 0.88f * std::clamp(on, 0.0f, 1.0f)) * kFar * width / 2;
}

float PassingShade::at(double at_x, double at_y) const {
    if (strength <= 0) return 0;
    const float from_x = static_cast<float>(at_x) - x + across * speed * early, from_y = static_cast<float>(at_y) - y + down * speed * early;
    const float on = 0.5f - (from_x * across + from_y * down) / length, aside = from_y * across - from_x * down - sways(on);
    // As a strip has it: from its middle it gets less all the way to its edge.
    const float wide = wide_at(on) * width / 2, middle = std::min({wide, on * length, (kEnds - on) * length}) / soft + 0.5f;
    return strength * eased(std::max(middle, 0.0f) * std::max(1 - std::fabs(aside) / (wide + soft / 2), 0.0f));
}

void PassingShade::add_body(std::vector<Rib>& ribs) const {
    const float half = width / 2, before = -soft / 2 / length;
    for (int i = 0; i <= kBody; i++) {
        // The shortest ones are at its ends.
        const float part = static_cast<float>(i) / kBody, on = before + (kEnds - 2 * before) * (part + eased(part)) / 2, wide = wide_at(on) * half;
        ribs.push_back({on * length, sways(on), 0, 1, wide, std::min({wide, on * length, (kEnds - on) * length}), 1});
    }
}

// It is an ellipse that lies back. `out` is how far aside its middle is, `deep` and `thick` half of its size, all as parts of half the width of the body.
void PassingShade::add_fin(std::vector<Rib>& ribs, float on, float out, float deep, float thick, float side) const {
    constexpr float kBack = 0.80f, kOut = 0.60f;
    const float half = width / 2, ends = 1 + soft / 2 / (deep * half);
    for (int i = 0; i <= kFin; i++) {
        const float along = ends * (2 * static_cast<float>(i) / kFin - 1), back = on * length + along * deep * kBack * half;
        const float wide = thick * half * std::sqrt(std::max(1 - along * along, 0.0f)), inside = std::min(wide, (1 - std::fabs(along)) * deep * half);
        ribs.push_back({back, sways(back / length) + side * (out + along * deep * kOut) * half, -kOut * side, kBack, wide, inside, 1});
    }
}

// It begins in the head, gets out of that, and ends bit by bit. And it follows later than the body does.
void PassingShade::add_feeler(std::vector<Rib>& ribs, float side) const {
    constexpr float kFrom = 0.04f, kLong = 0.56f, kThin = 2.2f, kLate = 0.16f, kNear = 0.30f, kWidest = 1.75f;
    for (int i = 0; i <= kFeeler; i++) {
        const float part = static_cast<float>(i) / kFeeler, left = 1 - part, on = kFrom + part * kLong, out = kWidest - (kWidest - kNear) * left * left * left;
        const float slope = side * 3 * (kWidest - kNear) * left * left * width / 2 / (kLong * length), over = 1 / std::hypot(slope, 1.0f);
        ribs.push_back({on * length, sways(on - kLate) + side * out * width / 2, -slope * over, over, kThin, kThin, 0.9f * std::min(4 * part, 1.0f) * (1 - part * part)});
    }
}

void PassingShade::draw(Graphics& graphics, const ShaderSet& shaders) const {
    if (strength <= 0) return;
    graphics.set_shader(shaders[ShaderSet::kPassing]);
    graphics.set_blend_most();
    const float nose_x = x + across * (length / 2 - speed * early), nose_y = y + down * (length / 2 - speed * early);
    std::vector<Rib> ribs;
    const auto put_strip = [&] {
        Vertex* corner = graphics.quads(2 * static_cast<int>(ribs.size() - 1), graphics.plain().texture);
        const auto add = [&](const Rib& rib, float side) {
            const float over = side * (rib.wide + soft / 2), back = rib.back + rib.over_back * over, aside = rib.aside + rib.over_aside * over;
            const uint32_t much = static_cast<uint32_t>(std::lround(255 * std::clamp(strength * rib.there, 0.0f, 1.0f))) << 24;
            *corner++ = {nose_x - across * back - down * aside, nose_y - down * back + across * aside, much, side == 0 ? rib.inside / soft + 0.5f : 0, 0};
        };
        for (size_t i = 0; i + 1 < ribs.size(); i++) {
            for (const float side : {-1.0f, 1.0f}) add(ribs[i], side), add(ribs[i], 0), add(ribs[i + 1], 0), add(ribs[i + 1], side);
        }
        ribs.clear();
    };
    add_body(ribs);
    put_strip();
    for (const float side : {-1.0f, 1.0f}) {
        add_fin(ribs, 0.42f, wide_at(0.42f) + 0.20f, 0.76f, 0.30f, side);
        put_strip();
        add_fin(ribs, 0.70f, wide_at(0.70f) + 0.14f, 0.46f, 0.22f, side);
        put_strip();
        add_fin(ribs, 0.935f, 0.30f, 0.62f, 0.20f, side);
        put_strip();
        add_feeler(ribs, side);
        put_strip();
    }
    graphics.set_shader(-1);
    graphics.set_blend_factors(5, 6, 2, 6);
}

}  // namespace beyond
