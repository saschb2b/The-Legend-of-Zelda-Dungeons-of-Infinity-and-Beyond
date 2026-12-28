#include "view/steam.h"

#include <algorithm>
#include <cmath>

#include "view/figure_light.h"

namespace beyond {

void Steam::follow(const Now& now) {
    constexpr float kFastest = 6, kTakes = 9, kRests = 45;  // faster is no walking but another place, and it takes so many steps
    if (now.steps <= 0) return;
    const float steps = static_cast<float>(now.steps);
    float x = 0, y = 0;
    if (now.has_link && knows_) x = (now.link_x - last_x_) / steps, y = (now.link_y - last_y_) / steps;
    if (std::hypot(x, y) > kFastest) x = y = 0;
    const float part = 1 - std::exp(-steps / (std::hypot(x, y) > std::hypot(wake_x_, wake_y_) ? kTakes : kRests));
    wake_x_ += (x - wake_x_) * part, wake_y_ += (y - wake_y_) * part;
    last_x_ = now.link_x, last_y_ = now.link_y, knows_ = now.has_link;
}

void Steam::show(const RoomModel& room, const Now& now, std::vector<ParticleDrawing::Piece>& pieces) {
    follow(now);
    for (const Props::Hot& hot : room.props.hot) rise(hot, now, pieces);
    if (now.kettle.much > 0) rise(now.kettle, now, pieces);
}

void Steam::rise(const Props::Hot& hot, const Now& now, std::vector<ParticleDrawing::Piece>& pieces) const {
    using Part = ParticleDrawing::Piece;
    constexpr float kFlat = 0.35f, kNear = 56, kLeans = 6, kGone = 60;  // pixels around the pan
    constexpr Colour kVapour{0.98f, 0.96f, 0.93f};
    const bool many = now.much > 0.5f;
    const int parts = many ? 10 : 6, threads = many ? 2 : 1;
    // It faces whoever looks at it.
    const TiltedCamera::Way ahead = now.camera.is_around() ? now.camera.ahead() : TiltedCamera::Way{0, -1, 0};
    const float time = static_cast<float>(now.clock % 200000);
    const double across = hot.x - now.camera.x;
    if (!now.camera.is_around() && (across < -static_cast<double>(kGone) || across > now.camera.width() + static_cast<double>(kGone) || hot.y < now.camera.north() - static_cast<double>(kGone) || hot.y > now.camera.south() + static_cast<double>(kGone))) return;
    const float x = static_cast<float>(hot.x), y = static_cast<float>(hot.y), foot = static_cast<float>(hot.z), own = static_cast<float>(std::fmod(hot.x * 0.37 + hot.y * 0.61, 6.28));
    const Colour light = light_on(now.lighting, now.camera, hot.x, hot.y, hot.z, kFlat).on_all_sides();
    // What light there is goes through it, so it is brighter than a wall in the same light.
    const auto through = [](float white, float there) { return white * std::min(there * 1.5f, 1.05f); };
    const Colour vapour{through(kVapour.red, light.red), through(kVapour.green, light.green), through(kVapour.blue, light.blue)};
    const float near = now.has_link ? kLeans * std::max(1 - std::hypot(x - now.link_x, y - now.link_y) / kNear, 0.0f) : 0, lean_x = wake_x_ * near, lean_y = wake_y_ * near;
    for (int thread = 0; thread < threads; thread++) {
        const float turn = own + 2.5f * static_cast<float>(thread), begins = (thread ? 1.3f : -0.9f) * std::min(static_cast<float>(threads - 1), 1.0f);
        const float breath = 0.72f + 0.28f * std::sin(time * 0.017f + turn * 1.7f), long_ = static_cast<float>(hot.high) * (thread ? 0.78f : 1) * (0.9f + 0.1f * breath);
        const auto point = [&](int number, float side) {
            const float part = static_cast<float>(number) / static_cast<float>(parts), up = long_ * part;
            const float sway = part * (2.3f * std::sin(up * 0.21f - time * 0.040f + turn) + 1.1f * std::sin(up * 0.43f - time * 0.071f + turn * 2)) + 1.6f * part * part;
            const float strength = static_cast<float>(hot.much) * breath * (thread ? 0.50f : 0.70f) * std::min(7 * part, 1.0f) * std::pow(1 - part, 1.2f);
            const float out = begins * (1 - part) + sway + side * (0.45f + 2.5f * part);
            return Part::Point{x - ahead.y * out + lean_x * part * part, y + ahead.x * out + lean_y * part * part, foot + up, vapour, side == 0 ? strength : 0.0f};
        };
        for (int i = 0; i < parts; i++) {
            for (const float side : {-1.0f, 1.0f}) {
                Part& piece = pieces.emplace_back();
                piece.points[0] = point(i, 0), piece.points[1] = point(i, side), piece.points[2] = point(i + 1, side), piece.points[3] = point(i + 1, 0);
                piece.covers = 0.8f;
                // After the piece of furniture on which it stands
                piece.depth.level = hot.lower ? kLevelLower : kLevelUpper;
                piece.depth.low = hot.lower;
                piece.depth.row = static_cast<float>(hot.order) + 0.6f - piece.points[0].y;
            }
        }
    }
}

}  // namespace beyond
