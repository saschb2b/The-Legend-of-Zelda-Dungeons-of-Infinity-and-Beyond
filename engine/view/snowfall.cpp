#include "view/snowfall.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/chance.h"

namespace beyond {

namespace {

struct Flakes {
    int many;
    float size, sizes;       // half as wide as the smallest one is, in pixels, and how much larger others are
    float fall, sways;       // in a step, and how far to both sides
    float low, high;         // where they are gone, and where they begin, over the ground
    float strength;
};
constexpr Flakes kInTheAir[] = {{96, 0.42f, 0.22f, 0.27f, 3.5f, 3, 80, 0.85f}, {40, 0.62f, 0.34f, 0.36f, 5, 26, 170, 0.95f}};
constexpr Flakes kAtTheLens = {7, 4.0f, 4.0f, 0.75f, 9, 0, 0, 0.15f};
constexpr float kMuch[kQualities] = {0.6f, 0.8f, 1, 1};
constexpr float kFlurry = 1.9f;                 // so many more there are in a shower of snow (hours.h), whose numbers begin here:
constexpr int kOfFlurry = 1000;
constexpr float kDrift = 0.07f;                 // to the west in a step, as all wind there
constexpr float kBeside = 30, kKeptApart = 1.7f;  // what is close to the lens passes that much faster while the camera moves
constexpr Colour kFlake{0.93f, 0.95f, 1.0f};
constexpr float kShown = 0.8f;                  // so much of the brightness is on the canvas

float within(double at, double length) { return static_cast<float>(at - std::floor(at / length) * length); }
float ease(float part) {
    part = std::clamp(part, 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

}  // namespace

void Snowfall::draw(const Frame& frame) {
    const TiltedCamera& camera = frame.camera;
    plain_ = graphics_.plain();
    const double middle_x = camera.x + camera.width() / 2, middle_y = (camera.north() + camera.south()) / 2;
    light_ = frame.lighting.away_from_lamps(middle_x, middle_y);
    const float wide = static_cast<float>(camera.width()), high = static_cast<float>(camera.height()), much = kMuch[static_cast<int>(quality_)] * static_cast<float>(camera.times());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_view(0, 0, wide, high, graphics_.port());
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kRain]);
    // An eye that goes around the player has them on all sides of him.
    constexpr double kAround = 300, kMore = 4.5;
    const bool is_around = camera.is_around();
    const double time = static_cast<double>(frame.time), left = is_around ? middle_x - kAround : camera.x - kBeside;
    const double top = is_around ? camera.y + camera.height() / 2 - kAround : camera.north() - kBeside;
    const float usual = is_around ? static_cast<float>(camera.focal() / camera.away()) : 1;
    afloat_.clear();
    int first = 0;
    for (const Flakes& kind : kInTheAir) {
        // What is high in the air stands further south than what one sees behind it.
        const double across = is_around ? 2 * kAround : camera.width() + 2 * kBeside, down = is_around ? 2 * kAround : camera.south() - camera.north() + 2 * kBeside + static_cast<double>(kind.high) * 0.7;
        const int always = static_cast<int>(static_cast<double>(kind.many) * static_cast<double>(much) * (is_around ? kMore : 1));
        const float many = static_cast<float>(always) * (1 + kFlurry * frame.lighting.hour().rain);
        for (int i = 0; static_cast<float>(i) < many; i++) {
            const int number = i < always ? first + i : kOfFlurry + first + i;
            const auto own = [&](int which) { return chance(number, which, 650); };
            const double pace = static_cast<double>(kind.fall) * (0.75 + 0.5 * own(0)), length = static_cast<double>(kind.high - kind.low);
            const float fallen = within(time * pace / length + own(1), 1), turn = static_cast<float>(time * (0.012 + 0.012 * own(2)) + 40 * own(3));
            const float x = within(own(4) * across - time * static_cast<double>(kDrift) - left, across) + static_cast<float>(left) + kind.sways * std::sin(turn);
            const float y = within(own(5) * down - top, down) + static_cast<float>(top) + 0.5f * kind.sways * std::cos(turn * 0.8f);
            if (!frame.lighting.room_at(static_cast<double>(x), static_cast<double>(y)).snows) continue;
            const double z = static_cast<double>(kind.high) - length * static_cast<double>(fallen) + kLowerFloor;
            const TiltedCamera::Point at = camera.project(static_cast<double>(x), static_cast<double>(y), z);
            const float size = static_cast<float>(at.size) / std::sqrt(usual) * (kind.size + kind.sizes * static_cast<float>(own(6)));
            far_ = is_around ? camera.far_of(static_cast<double>(x), static_cast<double>(y), z) : 0;
            if (is_around && far_ < Afloat::kNearest) continue;
            add(frame, static_cast<float>(at.x), static_cast<float>(at.y), size, kind.strength * std::min(many - static_cast<float>(i), 1.0f) * ease(fallen * 6) * ease((1 - fallen) * 8) * (is_around ? Afloat::there(far_) : 1));
        }
        first += always;
    }
    afloat_.draw(graphics_, plain_.texture);
    far_ = 0;
    if (is_around) Afloat::put(graphics_, Afloat::kNearest);
    for (int i = 0; i < static_cast<int>(static_cast<float>(kAtTheLens.many) * much); i++) {
        if (!frame.lighting.room_at(middle_x, middle_y).snows) break;
        const auto own = [&](int which) { return chance(i, which, 651); };
        const float turn = static_cast<float>(time * (0.008 + 0.006 * own(0)) + 40 * own(1)), around = 2 * kBeside;
        const float x = within(own(2) * 400 - time * 0.2 - camera.x * static_cast<double>(kKeptApart), static_cast<double>(wide + around)) - kBeside + kAtTheLens.sways * std::sin(turn);
        const float y = within(own(3) * 400 + time * static_cast<double>(kAtTheLens.fall) * (0.7 + 0.6 * own(4)) - camera.y * static_cast<double>(kKeptApart), static_cast<double>(high + around)) - kBeside;
        add(frame, x, y, kAtTheLens.size + kAtTheLens.sizes * static_cast<float>(own(5)), kAtTheLens.strength);
    }
    graphics_.set_shader(-1);
}

// A soft dot, no finer than the canvas
void Snowfall::add(const Frame& frame, float x, float y, float half, float strength) {
    constexpr float kDot = 1;  // among what that shader draws (rain_drawing.h)
    const float finest = 1 / std::max(frame.density.down, 1.0f);
    if (half < finest) strength *= half / finest, half = finest;
    const auto part = [](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value * kShown, 0.0f, 1.0f) * 255)); };
    const uint32_t colour = part(kFlake.red * light_.red) | part(kFlake.green * light_.green) << 8 | part(kFlake.blue * light_.blue) << 16 | static_cast<uint32_t>(std::lround(strength * 255)) << 24;
    Vertex* const to = far_ > 0 ? afloat_.add(far_) : graphics_.quads(1, plain_.texture);
    const float u = 2 * kDot;
    to[0] = {x - half, y - half, colour, u, 0};
    to[1] = {x + half, y - half, colour, u + 1, 0};
    to[2] = {x + half, y + half, colour, u + 1, 1};
    to[3] = {x - half, y + half, colour, u, 1};
}

}  // namespace beyond
