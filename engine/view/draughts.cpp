#include "view/draughts.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

constexpr float kHalfRound = 3.14159265f;
constexpr float kBlastFast = 4.5f, kSlamFast = 3;                  // pixels in a step: so fast they go through the room,
constexpr float kBlastLasts = 11, kSlamLasts = 14;                 // and so many steps they last at a place,
constexpr float kDrawnOut = 1.0f / 12;                              // a blast longer for each pixel that it has come
constexpr float kBlastStrong = 3, kSlamStrong = 2.6f, kStrokeStrong = 2.2f, kRunStrong = 1.6f;
constexpr float kNear = 64, kSlamFar = 160, kStrokeFar = 28, kPassFar = 27;  // so far they reach. Of a blast half as strong as in its middle
constexpr float kWalk = 1.5f;                                      // pixels in a step
constexpr float kWake = 9, kStrokeLasts = 13;                      // steps

// It comes quickly and goes slowly.
float pulse(float part) { return part <= 0 || part >= 1 ? 0 : std::sin(kHalfRound * std::sqrt(part)); }

}  // namespace

float Draughts::Air::strong() const { return std::hypot(across, down); }

void Draughts::add(const Happening& happening, const Rectangle& room) {
    Gust gust;
    gust.kind = happening.kind;
    gust.room = room;
    gust.x = happening.x;
    gust.y = happening.y;
    const float fast = std::hypot(happening.across, happening.down);
    if (fast > 0) gust.across = happening.across / fast, gust.down = happening.down / fast;
    switch (happening.kind) {
        case Happening::kPassing: {
            if (fast <= 0) return;
            gust.strong = std::min(fast / kWalk, kRunStrong);
            gust.far = kPassFar;
            gust.life = kWake;
            break;
        }
        case Happening::kStroke:
            gust.strong = kStrokeStrong * happening.much;
            gust.far = kStrokeFar;
            gust.life = kStrokeLasts;
            break;
        case Happening::kBlast: {
            gust.strong = kBlastStrong * happening.much;
            // Until it has come to the farthest corner
            const float wide = std::max(gust.x - room.left, room.right - gust.x), high = std::max(gust.y - room.top, room.bottom - gust.y);
            gust.life = std::hypot(wide, high) * (1 / kBlastFast + kDrawnOut) + kBlastLasts;
            break;
        }
        case Happening::kSlam:
            gust.strong = kSlamStrong * happening.much;
            gust.far = kSlamFar;
            gust.life = kSlamFar / kSlamFast + kSlamLasts;
            break;
        default: return;
    }
    // Somebody goes on, or the same blade: it is the same air that they take along.
    const auto same = [&](const Gust& other) { return other.kind == gust.kind; };
    if (gust.kind == Happening::kPassing || gust.kind == Happening::kStroke) gusts_.erase(std::remove_if(gusts_.begin(), gusts_.end(), same), gusts_.end());
    gusts_.push_back(gust);
}

void Draughts::step(int passed) {
    for (Gust& gust : gusts_) gust.age += static_cast<float>(passed);
    gusts_.erase(std::remove_if(gusts_.begin(), gusts_.end(), [](const Gust& gust) { return gust.age >= gust.life; }), gusts_.end());
}

Draughts::Air Draughts::of(const Gust& gust, float x, float y) {
    if (x < gust.room.left || x > gust.room.right || y < gust.room.top || y > gust.room.bottom) return {};
    const float right = x - gust.x, below = y - gust.y, far = std::hypot(right, below);
    const float out_right = far > 1 ? right / far : 0, out_below = far > 1 ? below / far : 0;
    switch (gust.kind) {
        case Happening::kBlast: {
            const float strong = gust.strong / std::sqrt(1 + far * far / (kNear * kNear)) * pulse((gust.age - far / kBlastFast) / (kBlastLasts + far * kDrawnOut));
            return {out_right * strong, out_below * strong};
        }
        case Happening::kSlam: {
            // Straight into the room, and to the sides
            const float strong = gust.strong * std::max(1 - far / gust.far, 0.0f) * pulse((gust.age - far / kSlamFast) / kSlamLasts);
            return {(0.6f * gust.across + 0.4f * out_right) * strong, (0.6f * gust.down + 0.4f * out_below) * strong};
        }
        default: {
            const float near = std::max(1 - far / gust.far, 0.0f), left = 1 - gust.age / gust.life;
            const float strong = gust.strong * std::min(near * 1.5f, 1.0f) * left, aside = gust.kind == Happening::kPassing ? 0.35f : 0.15f;
            return {(gust.across + aside * out_right) * strong, (gust.down + aside * out_below) * strong};
        }
    }
}

bool Draughts::reaches(const Rectangle& part) const {
    return std::any_of(gusts_.begin(), gusts_.end(), [&](const Gust& gust) {
        const float far = gust.kind == Happening::kBlast ? (gust.age + 1) * kBlastFast : gust.far;  // It may be anywhere behind its front.
        return gust.x + far > part.left && gust.x - far < part.right && gust.y + far > part.top && gust.y - far < part.bottom;
    });
}

Draughts::Air Draughts::sum_at(float x, float y) const {
    Air sum;
    for (const Gust& gust : gusts_) {
        const Air own = of(gust, x, y);
        sum.across += own.across;
        sum.down += own.down;
    }
    return sum;
}

}  // namespace beyond
