#include "view/miniature.h"

#if defined(__3DS__)

#include <algorithm>
#include <cmath>

#include "view/mood.h"
#include "view/openings.h"
#include "view/rooms.h"
#include "view/window_light.h"

namespace beyond {

namespace {

int rounded(double at) { return static_cast<int>(std::lround(at)); }

uint32_t lit(int r, int g, int b) {
    return 0xff000000u | static_cast<uint32_t>(std::min(r, 255) | (std::min(g, 255) << 8) | (std::min(b, 255) << 16));
}

int red(uint32_t ink) { return static_cast<int>(ink & 255); }
int green(uint32_t ink) { return static_cast<int>((ink >> 8) & 255); }
int blue(uint32_t ink) { return static_cast<int>((ink >> 16) & 255); }

void add(uint32_t& ink, int r, int g, int b) { ink = lit(red(ink) + r, green(ink) + g, blue(ink) + b); }

int between(int a, int b, int row, int first, int last) {
    return a + (b - a) * (row - first) / std::max(1, last - first);
}

uint8_t byte_of(float v) { return static_cast<uint8_t>(std::clamp(v * 255.0f + 0.5f, 0.0f, 255.0f)); }

Colour mul_colour(const Colour& a, const Colour& b) { return {a.red * b.red, a.green * b.green, a.blue * b.blue}; }

}  // namespace

// Volumetric air shafts and soft figure bounce from the room's windows. The recessed 3D window frames,
// stained glass, lake glass, and floor/wall light projections are baked directly into Land in world space.
void Miniature::daylight() {
    openings_ = 0;
    if (dark_) return;
    const RoomWindows& windows = room_->windows;
    const Mood& mood = rain_ ? mood_of_the_rain() : room_->is_house && floor_ == 6 ? mood_of_a_house() : room_->snows ? mood_of_the_winter() : mood_of(floor_);
    for (const RoomWindow& window : windows.all) {
        if (openings_ == beams_.size()) break;
        if (!window.gives_light() || window.is_above()) continue;
        // Lake arches have clear air between floor and glass (Lighting::find_light sets beam_strength = 0).
        if (window.style == RoomWindow::kLake) continue;
        const bool side = window.side != WallFrame::kNorth;
        const bool is_below = windows.is_below(window);
        const auto shape = body_of(window.style);
        const double base = window.lower ? kLowerFloor : 0;
        const double sill_z = window.middle.z - shape.tall, cap_z = window.middle.z + shape.tall;
        const float across = is_below ? (window.style == RoomWindow::kStained && window.side == WallFrame::kEast ? -windows.below.across : windows.below.across)
                                      : windows.across;
        const float down_ray = is_below ? windows.below.down : windows.down;

        float sill_pre = 0, sill_y = 0, head_pre = 0, head_y = 0;
        land_point(window.middle.x, window.middle.y, sill_z, sill_pre, sill_y);
        land_point(window.middle.x, window.middle.y, cap_z, head_pre, head_y);
        const float mid_pre = (sill_pre + head_pre) * 0.5f;
        const float sill_x = 128.0f + (sill_pre - 128.0f) * light_.width_at(sill_y);
        const float head_x = 128.0f + (head_pre - 128.0f) * light_.width_at(head_y);
        const int half = std::max(4, rounded(shape.half * light_.width_at(sill_y) * (side ? 0.45 : 1.0)));

        const double cast_x_mid = window.middle.x + (window.middle.z - base) * across;
        const double cast_y_mid = window.middle.y + (window.middle.z - base) * down_ray;
        const double cast_x_near = window.middle.x + std::max(sill_z - base, 0.0) * across;
        const double cast_y_near = window.middle.y + std::max(sill_z - base, 0.0) * down_ray;
        const double cast_x_far = window.middle.x + std::max(cap_z - base, 0.0) * across;
        const double cast_y_far = window.middle.y + std::max(cap_z - base, 0.0) * down_ray;

        float near_pre = 0, near_y = 0, far_pre = 0, far_y = 0, mid_cast_pre = 0, mid_cast_y = 0;
        land_point(cast_x_near, cast_y_near, base, near_pre, near_y);
        land_point(cast_x_far, cast_y_far, base, far_pre, far_y);
        land_point(cast_x_mid, cast_y_mid, base, mid_cast_pre, mid_cast_y);
        const float near_x = 128.0f + (near_pre - 128.0f) * light_.width_at(near_y);
        const float far_x = 128.0f + (far_pre - 128.0f) * light_.width_at(far_y);

        const WindowLight& wl = light_through(window.style);
        const bool stained = window.style == RoomWindow::kStained;
        // Subtle light-grid bounce so figures standing in window light catch its tint.
        if (window.sunny) {
            const Colour hue = stained ? Colour{0.75f, 0.92f, 0.85f} : mul_colour(wl.hue, mood.beams.red + mood.beams.green + mood.beams.blue > 0.05f ? mood.beams : Colour{1, 1, 1});
            const float bounce = stained ? 14.0f : 22.0f;
            light_.lamp(rounded(mid_cast_pre), rounded(mid_cast_y), 52, rounded(bounce * hue.red), rounded(bounce * hue.green), rounded(bounce * hue.blue));
        }

        // Only add soft volumetric air shafts for sunny north windows whose style shows air shafts.
        if (!window.sunny || side || wl.air < 0.0f) continue;
        if (mid_pre + static_cast<float>(half) < -48.0f || mid_pre - static_cast<float>(half) > static_cast<float>(MiniatureLight::kWidth) + 48.0f) continue;
        if (head_y >= static_cast<float>(MiniatureLight::kHeight)) continue;
        const Colour tint = stained ? Colour{0.85f, 0.92f, 0.78f}
                                    : (mood.beams.red + mood.beams.green + mood.beams.blue > 0.05f ? mood.beams : wl.hue);
        const float strength = stained ? 0.42f : std::clamp(mood.beam_strength * 1.45f, 0.22f, 0.52f);
        Beam& beam = beams_[openings_++];
        beam = {
            rounded((sill_x + head_x) * 0.5f),
            rounded(head_y),
            rounded(sill_y),
            half,
            rounded(near_x),
            rounded(near_y),
            rounded(far_x),
            rounded(far_y),
            byte_of(tint.red * strength),
            byte_of(tint.green * strength),
            byte_of(tint.blue * strength),
            static_cast<uint8_t>(window.style),
        };
    }
}

void Miniature::sun(int, uint32_t*) const {}

// Subtle additive volumetric shafts in the air in front of figures. Never paints opaque 2D boxes over walls,
// and tapers smoothly to 0 before the 40 px stage edges so shafts never clip sharply.
void Miniature::windows(int row, uint32_t* pixels, bool overlay) const {
    constexpr int width = MiniatureLight::kWidth;
    for (size_t i = 0; i < openings_; ++i) {
        const Beam& beam = beams_[i];
        const int start_y = std::max(0, beam.sill - 10);
        if (beam.far_y <= beam.sill || row < start_y || row > beam.far_y) continue;
        const float along = static_cast<float>(row - start_y) / static_cast<float>(std::max(1, beam.far_y - start_y));
        const float vert = std::clamp(along / 0.18f, 0.0f, 1.0f) * (1.0f - along) * (1.0f - 0.30f * along);
        if (vert <= 0.005f) continue;
        const int center = between(beam.x, beam.far_x, std::max(row, beam.sill), beam.sill, beam.far_y);
        const int radius = beam.wide + 5 + static_cast<int>(along * 6.0f);
        const bool stained = beam.style == RoomWindow::kStained;
        const int x0 = std::max(0, center - radius), x1 = std::min(width - 1, center + radius);
        for (int x = x0; x <= x1; ++x) {
            const float u = static_cast<float>(x - center) / static_cast<float>(std::max(1, radius));
            const float across = std::max(0.0f, 1.0f - u * u);
            const float margin_fade = std::clamp(static_cast<float>(std::min(x, width - 1 - x)) / 14.0f, 0.0f, 1.0f);
            float weight = vert * across * across * margin_fade;
            if (weight <= 0.004f) continue;
            float cr = static_cast<float>(beam.red), cg = static_cast<float>(beam.green), cb = static_cast<float>(beam.blue);
            if (stained) {
                // Soft jewel shaft color bands (amber centre, ruby/emerald flanks, violet edge) matching kJewelLight.
                const float ax = std::fabs(u);
                if (ax < 0.28f) { cr *= 1.32f; cg *= 0.90f; cb *= 0.30f; }
                else if (ax < 0.56f) { cr *= 1.25f; cg *= 0.48f; cb *= 0.34f; }
                else if (ax < 0.80f) { cr *= 0.40f; cg *= 1.12f; cb *= 0.52f; }
                else { cr *= 0.72f; cg *= 0.42f; cb *= 1.24f; }
                weight *= 0.44f;
            } else {
                weight *= 0.42f;
            }
            const int dr = static_cast<int>(cr * weight + 0.5f);
            const int dg = static_cast<int>(cg * weight + 0.5f);
            const int db = static_cast<int>(cb * weight + 0.5f);
            if (!(dr | dg | db)) continue;
            const uint32_t alpha = pixels[x] & 0xff000000u;
            add(pixels[x], dr, dg, db);
            // In overlay mode (gpu.glass), alpha=0 keeps pure additive blending (GPU_ONE, GPU_ONE_MINUS_SRC_ALPHA).
            if (overlay) pixels[x] = (pixels[x] & 0xffffffu) | alpha;
        }
    }
}

// The blurred ends take their colour from the same air as the full view.
uint32_t Miniature::haze(int row) const {
    const int edge = std::abs(row - MiniatureLight::kHeight / 2) - 78;
    if (edge <= 0) return 0;
    const Mood& mood = rain_ ? mood_of_the_rain() : room_->is_house && floor_ == 6 ? mood_of_a_house() : room_->snows && room_->place.is_outdoors ? mood_of_the_winter() : mood_of(floor_);
    const float amount = static_cast<float>(edge * edge) * (dark_ ? 0.029f : 0.115f);
    const auto channel = [amount](float colour) { return std::min(57, rounded(amount * colour)); };
    return lit(channel(mood.haze.red), channel(mood.haze.green), channel(mood.haze.blue));
}

void Miniature::shine(int row, uint32_t* pixels) const {
    constexpr int width = MiniatureLight::kWidth;
    windows(row, pixels, false);
    if (const auto air = haze(row)) {
        for (int x = 0; x < width; ++x) add(pixels[x], red(air), green(air), blue(air));
    }
    for (size_t i = 0; i < count_; ++i) {
        const Glow& glow = glows_[i];
        const int size = rounded(glow.radius), y = row - rounded(glow.y);
        if (std::abs(y) >= size) continue;
        const int center = rounded(128 + (glow.x - 128) * light_.width_at(glow.y));
        const int square = size * size, rest = square - y * y, step = 65536 / square;
        for (int x = std::max(0, center - size); x < std::min(width, center + size + 1); ++x) {
            const int u = x - center;
            const int portion = std::max(0, rest - u * u) * step >> 8;
            const int amount = portion * portion >> 8;
            add(pixels[x], red(glow.ink) * amount >> 8, green(glow.ink) * amount >> 8, blue(glow.ink) * amount >> 8);
        }
    }
}

}  // namespace beyond
#endif
