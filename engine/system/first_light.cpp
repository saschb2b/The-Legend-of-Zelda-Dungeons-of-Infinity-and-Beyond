#include "system/first_window.h"

#include <algorithm>
#include <cmath>

namespace beyond {

// The line and diamond of shd_NovaLight, in pixels. Only this small rectangle changes.
void FirstLight::draw(int across, int down, double seconds, double part) {
    const double unit = std::min(across / 400.0, down / 300.0);
    if (unit <= 0) return;
    width = 2 * static_cast<int>(std::ceil(80 * unit));
    height = 2 * static_cast<int>(std::ceil(8 * unit));
    pixels.resize(static_cast<size_t>(width * height));
    const double opacity = 0.75 + 0.25 * std::cos(seconds * 60 * 6.2831853 / 170);
    const double fade = std::clamp(seconds - 1, 0.0, 1.0);
    const double half = 72 * unit * fade * fade * (3 - 2 * fade);
    const auto clamp = [](double x) { return std::clamp(x, 0.0, 1.0); };
    for (int row = 0; row < height; row++) {
        const double y = std::abs(row + 0.5 - height / 2);
        for (int col = 0; col < width; col++) {
            const double x = std::abs(col + 0.5 - width / 2);
            const auto beam = [&](double size, double length, double thick, double glow) {
                const double diamond = (x + y - size) * 0.7071;
                const double line = std::max(y - std::max(thick * unit, 1.0) * 0.5, size * 1.9 - x);
                const double distance = std::min(diamond, line);
                const double strength = diamond < line ? 1 : clamp((1 - x / std::max(length, 1.0)) * 1.6);
                const double light = clamp(0.5 - distance) * strength, halo = clamp(1 - distance / (4 * unit));
                return light + halo * halo * halo * glow * strength * (1 - light);
            };
            const double gold = opacity * beam(3 * unit, 3 * unit + half * part, part > 0 ? 0.7 : 0, 0.6);
            const double track = (1 - gold) * 0.30 * half / (72 * unit) * beam(0.4 * unit, half, 0.45, 0);
            const auto channel = [&](int a, int b) { return static_cast<uint32_t>(std::lround(a * gold + b * track)); };
            pixels[static_cast<size_t>(row * width + col)] = (channel(248, 206) << 16) | (channel(208, 198) << 8) | channel(96, 206);
        }
    }
}

}  // namespace beyond
