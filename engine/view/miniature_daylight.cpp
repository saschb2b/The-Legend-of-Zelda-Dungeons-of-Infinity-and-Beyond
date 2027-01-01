#include "view/miniature.h"

#if defined(__3DS__)

#include <algorithm>
#include <cmath>

#include "view/mood.h"
#include "view/rooms.h"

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

}  // namespace

// Both ends of a ray from the room builder. The glass stands on the wall. Its light falls on the
// floor in the direction chosen for this room, which can put it on another floor or out of sight.
void Miniature::daylight() {
    openings_ = 0;
    if (dark_) return;
    const RoomWindows& windows = room_->windows;
    for (const RoomWindow& window : windows.all) {
        if (openings_ == beams_.size()) break;
        if (!window.gives_light() || window.is_above()) continue;
        const bool side = window.side != WallFrame::kNorth;
        const auto shape = body_of(window.style);
        const double x = window.middle.x - left_, y = window.middle.y - top_;
        const double base = window.lower ? kLowerFloor : 0;
        const double sill = window.middle.z - shape.tall, cap = window.middle.z + shape.tall;
        const auto start = eye_.project(x, y, sill), head = eye_.project(x, y, cap);
        const auto cast = [&](double z) {
            const double across = x + (z - base) * windows.across, depth = y + (z - base) * windows.down;
            return eye_.project(across, depth, base);
        };
        const auto near = cast(sill), far = cast(cap);
        const int half = std::max(3, rounded(start.size * shape.half * (side ? 0.32 : 1)));
        if (x + half < -64 || x - half > MiniatureLight::kWidth + 64 || head.y >= MiniatureLight::kHeight) continue;
        Beam& beam = beams_[openings_++];
        beam = {rounded(start.x), rounded(head.y), rounded(start.y), half, rounded(near.x), rounded(near.y), rounded(far.x), rounded(far.y),
                window.style == RoomWindow::kStained || window.style == RoomWindow::kLake};
        if (side) {
            beam.x = rounded((start.x + head.x) * 0.5);
            beam.glass = true;
        }
        if (!window.sunny || side) beam.far_y = beam.near_y = beam.sill;
        if (beam.glass) {
            light_.lamp(rounded(x), beam.sill, 39, 1, 2, 6);
        } else light_.lamp(rounded(x), beam.sill, 49, 42, 48, 61);
        if (window.sunny) {
            const int amount = beam.glass ? 3 : 24;
            light_.lamp(rounded(x + (window.middle.z - base) * windows.across), (beam.near_y + beam.far_y) / 2, 64, amount, amount + 5, amount + 13);
        }
    }
}

// Paint the pool of light onto the floor before it receives any shadows or figures.
void Miniature::sun(int row, uint32_t* pixels) const {
    for (size_t i = 0; i < openings_; ++i) {
        const Beam& beam = beams_[i];
        if (row < beam.near_y || row > beam.far_y || beam.far_y <= beam.near_y) continue;
        const int half = beam.wide;
        const int end = between(beam.near_x, beam.far_x, row, beam.near_y, beam.far_y);
        const int center = rounded(128 + static_cast<float>(end - 128) / light_.width_at(static_cast<float>(row)));
        const int depth = between(0, 60, row, beam.near_y, beam.far_y);
        for (int x = std::max(0, center - half); x < std::min(MiniatureLight::kWidth, center + half + 1); ++x) {
            if (!(pixels[x] >> 24)) continue;
            const int u = x - center;
            if (depth > 51 && u * u + (depth - 51) * (depth - 51) > half * half) continue;
            const int pane = (u + half) * 4 % (2 * half);
            const bool open = pane >= 3 && depth % 12 > 1;
            const int power = open ? 62 : 14;
            if (beam.glass) {
                const int part = (u + depth + 60) % 17;
                add(pixels[x], part < 6 ? power / 2 : power / 7, power / 3, part < 6 ? power / 9 : power / 3);
            } else add(pixels[x], power * 3 / 5, power, power * 3 / 2);
        }
    }
}

void Miniature::windows(int row, uint32_t* pixels, bool overlay) const {
    constexpr int width = MiniatureLight::kWidth;
    for (size_t i = 0; i < openings_; ++i) {
        const Beam& beam = beams_[i];
        if (row < beam.top - 2 || row > beam.near_y) continue;
        const int half = beam.wide;
        if (row <= beam.sill) {
            const int d = std::max(0, beam.top + half - row);
            for (int x = std::max(0, beam.x - half - 4); x < std::min(width, beam.x + half + 5); ++x) {
                const int u = x - beam.x, v = beam.sill - row, square = u * u + d * d;
                if (square > (half + 3) * (half + 3)) continue;
                if (square >= half * half || v < 2) {
                    pixels[x] = square >= (half + 1) * (half + 1) && v != 1 ? 0xff68675bu : 0xff342a23u;
                    continue;
                }
                const int panes = (u + half) * 4 % (2 * half);
                const int clear = 251 - std::min(157, v * 3) - std::abs(u) * 2;
                const int value = ((panes < 4 || v % 10 == 0 ? clear * 3 / 5 : clear) + (u * v & 15)) / (beam.glass ? 3 : 1);
                pixels[x] = lit(value * 8 / 9, value, value + 49);
            }
        } else {
            const int center = between(beam.x, beam.near_x, row, beam.sill, beam.near_y);
            const int radius = half + 7;
            for (int x = std::max(0, center - radius); x < std::min(width, center + radius + 1); ++x) {
                const int u = x - center, edge = std::abs(u);
                const int pane = (u + half) * 4 % (2 * half);
                const int power = ((radius - edge) * 2 + (edge < half && pane >= 3 ? 17 : 0)) / (beam.glass ? 5 : 1);
                // On an overlay the ray adds its own colour, while the frame and glass cover the wall.
                const uint32_t alpha = pixels[x] & 0xff000000u;
                add(pixels[x], power * 4 / 5, power, power * 5 / 4);
                if (overlay) pixels[x] = (pixels[x] & 0xffffffu) | alpha;
            }
        }
    }
}

// The blurred ends take their colour from the same air as the full view.
uint32_t Miniature::haze(int row) const {
    const int edge = std::abs(row - MiniatureLight::kHeight / 2) - 78;
    if (edge <= 0) return 0;
    const Mood& mood = rain_ ? mood_of_the_rain() : room_->snows && room_->place.is_outdoors ? mood_of_the_winter() : mood_of(floor_);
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
