#include "system/first_window.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace beyond {

namespace {

constexpr float kSceneFires[][2] = {{0.5025f, 0.3448f}, {0.5236f, 0.3448f}};
constexpr double kGateX = 0.5, kGateY = 531.25 / 728.0;

double between(double from, double to, double part) { return from + (to - from) * part; }

double chance(int number, int which) {
    const double wild = std::sin(number * 12.9898 + which * 78.233) * 43758.5453;
    return wild - std::floor(wild);
}

uint8_t byte_of(double value) { return static_cast<uint8_t>(std::clamp(std::lround(value), 0l, 255l)); }

uint32_t pack_bgr(int r, int g, int b) {
    return (static_cast<uint32_t>(std::clamp(r, 0, 255)) << 16) |
           (static_cast<uint32_t>(std::clamp(g, 0, 255)) << 8) |
           static_cast<uint32_t>(std::clamp(b, 0, 255));
}

void blend_over(uint32_t& pixel, double r, double g, double b, double alpha) {
    if (alpha <= 0) return;
    alpha = std::clamp(alpha, 0.0, 1.0);
    const double dr = static_cast<double>((pixel >> 16) & 255);
    const double dg = static_cast<double>((pixel >> 8) & 255);
    const double db = static_cast<double>(pixel & 255);
    pixel = pack_bgr(byte_of(dr * (1 - alpha) + r * alpha), byte_of(dg * (1 - alpha) + g * alpha), byte_of(db * (1 - alpha) + b * alpha));
}

void blend_add(uint32_t& pixel, double r, double g, double b) {
    const int nr = static_cast<int>((pixel >> 16) & 255) + static_cast<int>(std::lround(r));
    const int ng = static_cast<int>((pixel >> 8) & 255) + static_cast<int>(std::lround(g));
    const int nb = static_cast<int>(pixel & 255) + static_cast<int>(std::lround(b));
    pixel = pack_bgr(nr, ng, nb);
}

// Bilinear sample from an RGBA image (premultiplied or straight depending on `premultiply`).
void sample_rgba(const Pixels& src, double sx, double sy, bool premultiply, double (&out)[4]) {
    const double cx = std::clamp(sx, 0.0, static_cast<double>(src.width - 1));
    const double cy = std::clamp(sy, 0.0, static_cast<double>(src.height - 1));
    const int x0 = static_cast<int>(cx), y0 = static_cast<int>(cy);
    const int x1 = std::min(x0 + 1, src.width - 1), y1 = std::min(y0 + 1, src.height - 1);
    const double fx = cx - x0, fy = cy - y0;
    const double w[4] = {(1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy};
    const int xs[4] = {x0, x1, x0, x1}, ys[4] = {y0, y0, y1, y1};
    out[0] = out[1] = out[2] = out[3] = 0;
    for (int i = 0; i < 4; i++) {
        const size_t at = 4 * static_cast<size_t>(ys[i] * src.width + xs[i]);
        const double a = src.rgba[at + 3] / 255.0;
        const double mult = premultiply ? a : 1.0;
        out[0] += src.rgba[at + 0] * mult * w[i];
        out[1] += src.rgba[at + 1] * mult * w[i];
        out[2] += src.rgba[at + 2] * mult * w[i];
        out[3] += a * w[i];
    }
}

void draw_radial_glow(std::vector<uint32_t>& pixels, int width, int height, double cx, double cy, double radius, double r, double g, double b) {
    if (radius < 1) return;
    const int x0 = std::max(0, static_cast<int>(std::floor(cx - radius)));
    const int x1 = std::min(width - 1, static_cast<int>(std::ceil(cx + radius)));
    const int y0 = std::max(0, static_cast<int>(std::floor(cy - radius)));
    const int y1 = std::min(height - 1, static_cast<int>(std::ceil(cy + radius)));
    const double inv = 1.0 / radius;
    for (int y = y0; y <= y1; y++) {
        const double dy = (y + 0.5 - cy) * inv;
        uint32_t* const row = &pixels[static_cast<size_t>(y) * static_cast<size_t>(width)];
        for (int x = x0; x <= x1; x++) {
            const double dx = (x + 0.5 - cx) * inv;
            const double dist2 = dx * dx + dy * dy;
            if (dist2 >= 1.0) continue;
            const double near = 1.0 - std::sqrt(dist2);
            const double strength = near * near * (3.0 - 2.0 * near);
            blend_add(row[x], r * strength, g * strength, b * strength);
        }
    }
}

}  // namespace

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

bool FirstBackdrop::prepare(int across, int down, const Pixels& scene, const Pixels& title, bool calm) {
    if (across <= 0 || down <= 0 || scene.width <= 0 || scene.height <= 0 || scene.rgba.size() < static_cast<size_t>(scene.width * scene.height) * 4) {
        return false;
    }
    width = across;
    height = down;
    calm_ = calm;
    const double w = static_cast<double>(across), h = static_cast<double>(down);
    unit = std::min(w / 400.0, h / 300.0);
    const double upright = std::clamp((h / w - 0.8) / 0.8, 0.0, 1.0);
    const double slim = h / w;

    // Cover-fill the stormy forest & castle scene, matching app/page_layout.cpp.
    const double scene_scale = std::max(w / scene.width, h / scene.height);
    scene_w_ = scene.width * scene_scale;
    scene_h_ = scene.height * scene_scale;
    scene_x_ = (w - scene_w_) * 0.5;
    scene_y_ = (h - scene_h_) * 0.5;

    // Title logo placement, matching app/page_layout.cpp.
    const double name = std::min(h * between(0.66, 0.72, std::clamp((slim - 0.75) / 0.375, 0.0, 1.0)), w * 0.90);
    const double title_x = (w - name) * 0.5;
    const double title_y = h * between(0.016, 0.085, std::clamp((slim - 0.8) / 0.8, 0.0, 1.0));
    const double title_h = title.width > 0 ? name * title.height / title.width : 0;
    title_w_ = name;
    gate_x_ = title_x + kGateX * name;
    gate_y_ = title_y + kGateY * title_h;

    // Progress bar centered in the lower vignette band, below Link with generous room for headline above and 2 status lines below.
    const int half = static_cast<int>(std::lround(std::min(name, w * between(0.46, 0.60, upright)) * 0.5));
    bar_w = std::max(40, 2 * half);
    bar_h = std::max(6, static_cast<int>(std::lround(5.2 * unit)));
    bar_x = (across - bar_w) / 2;
    bar_y = static_cast<int>(std::lround(h * between(0.870, 0.885, upright)));

    base_.assign(static_cast<size_t>(across) * static_cast<size_t>(down), 0);

    // 1. Scale the scene with a 2x2 supersampled bilinear filter when downscaling for crisp leaves & castle stone.
    const bool downscale = scene_scale < 0.85;
    const double inv_scale = 1.0 / scene_scale;
    for (int y = 0; y < down; y++) {
        uint32_t* const row = &base_[static_cast<size_t>(y) * static_cast<size_t>(across)];
        const double sy_base = (y + 0.5 - scene_y_) * inv_scale - 0.5;
        for (int x = 0; x < across; x++) {
            const double sx_base = (x + 0.5 - scene_x_) * inv_scale - 0.5;
            double c[4] = {0, 0, 0, 0};
            if (downscale) {
                const double off = 0.25 * inv_scale;
                for (const double oy : {-off, off}) {
                    for (const double ox : {-off, off}) {
                        double s[4];
                        sample_rgba(scene, sx_base + ox, sy_base + oy, false, s);
                        for (int k = 0; k < 3; k++) c[k] += s[k] * 0.25;
                    }
                }
            } else {
                sample_rgba(scene, sx_base, sy_base, false, c);
            }
            row[x] = pack_bgr(byte_of(c[0]), byte_of(c[1]), byte_of(c[2]));
        }
    }

    // 2. Top dark shade behind the logo (matching FirstPage: 0..40% height, 0.30 -> 0.0, kNight #060a12).
    const int top_end = std::min(down, static_cast<int>(std::lround(h * 0.40)));
    for (int y = 0; y < top_end; y++) {
        const double alpha = 0.30 * (1.0 - static_cast<double>(y) / std::max(1, top_end));
        uint32_t* const row = &base_[static_cast<size_t>(y) * static_cast<size_t>(across)];
        for (int x = 0; x < across; x++) blend_over(row[x], 6, 10, 18, alpha);
    }

    // 3. Bottom smooth dark vignette behind headline, progress bar, and live status text.
    const double vig_start = std::max(0.0, bar_y - 30.0 * unit);
    const double vig_mid = std::max(vig_start + 1.0, bar_y - 14.0 * unit);
    for (int y = static_cast<int>(std::floor(vig_start)); y < down; y++) {
        double alpha = 0;
        if (y < vig_mid) {
            const double t = (y - vig_start) / (vig_mid - vig_start);
            alpha = 0.62 * t * t * (3.0 - 2.0 * t);
        } else {
            const double t = (y - vig_mid) / std::max(1.0, h - vig_mid);
            alpha = 0.62 + 0.20 * t;
        }
        uint32_t* const row = &base_[static_cast<size_t>(y) * static_cast<size_t>(across)];
        for (int x = 0; x < across; x++) blend_over(row[x], 6, 10, 18, alpha);
    }

    // 4. Composite engraved gold title logo with premultiplied alpha + supersampling for razor-sharp edges.
    if (title.width > 0 && title.height > 0 && title.rgba.size() >= static_cast<size_t>(title.width * title.height) * 4 && title_h > 1) {
        const double t_scale = name / title.width;
        const double inv_t = 1.0 / t_scale;
        const bool t_down = t_scale < 0.85;
        const int ty0 = std::max(0, static_cast<int>(std::floor(title_y)));
        const int ty1 = std::min(down - 1, static_cast<int>(std::ceil(title_y + title_h)));
        const int tx0 = std::max(0, static_cast<int>(std::floor(title_x)));
        const int tx1 = std::min(across - 1, static_cast<int>(std::ceil(title_x + name)));
        for (int y = ty0; y <= ty1; y++) {
            const double sy = (y + 0.5 - title_y) * inv_t - 0.5;
            if (sy < -0.5 || sy > title.height - 0.5) continue;
            uint32_t* const row = &base_[static_cast<size_t>(y) * static_cast<size_t>(across)];
            for (int x = tx0; x <= tx1; x++) {
                const double sx = (x + 0.5 - title_x) * inv_t - 0.5;
                if (sx < -0.5 || sx > title.width - 0.5) continue;
                double c[4] = {0, 0, 0, 0};
                if (t_down) {
                    const double off = 0.25 * inv_t;
                    for (const double oy : {-off, off}) {
                        for (const double ox : {-off, off}) {
                            double s[4];
                            sample_rgba(title, sx + ox, sy + oy, true, s);
                            for (int k = 0; k < 4; k++) c[k] += s[k] * 0.25;
                        }
                    }
                } else {
                    sample_rgba(title, sx, sy, true, c);
                }
                if (c[3] <= 0.002) continue;
                const double inv_a = 1.0 - std::clamp(c[3], 0.0, 1.0);
                const double dr = static_cast<double>((row[x] >> 16) & 255);
                const double dg = static_cast<double>((row[x] >> 8) & 255);
                const double db = static_cast<double>(row[x] & 255);
                row[x] = pack_bgr(byte_of(dr * inv_a + c[0]), byte_of(dg * inv_a + c[1]), byte_of(db * inv_a + c[2]));
            }
        }
    }

    pixels.resize(base_.size());
    return true;
}

void FirstBackdrop::draw(double seconds, double part, double fade) {
    if (base_.empty()) return;
    std::memcpy(pixels.data(), base_.data(), base_.size() * sizeof(uint32_t));
    const double clamped = std::clamp(part, 0.0, 1.0);
    const double opacity = std::clamp(fade, 0.0, 1.0);

    // 1. Soft flickering torch glow on the castle walls (matching FirstPage::draw_scene).
    int fire_index = 0;
    for (const auto& fire : kSceneFires) {
        const double fx = scene_x_ + fire[0] * scene_w_;
        const double fy = scene_y_ + fire[1] * scene_h_;
        const double begin = 1.7 * fire_index++;
        const double flicker = calm_ ? 0.65
                                     : 0.5 + 0.22 * std::sin(seconds * 5.3 + begin) + 0.16 * std::sin(seconds * 8.9 + 2 * begin) +
                                           0.12 * std::sin(seconds * 14.3 + 3 * begin);
        const double scale = 0.94 + 0.12 * flicker;
        draw_radial_glow(pixels, width, height, fx, fy, 0.095 * scene_h_ * scale, 255 * 0.18 * flicker, 160 * 0.18 * flicker, 80 * 0.18 * flicker);
        draw_radial_glow(pixels, width, height, fx, fy, 0.018 * scene_h_ * scale, 255 * 0.40 * flicker, 160 * 0.40 * flicker, 80 * 0.40 * flicker);
    }

    // 2. Gentle slanted rain streaks across the night sky and forest (matching FirstPage::draw_drops), dimmed over the bottom text band.
    if (!calm_) {
        constexpr int kDrops = 72;
        constexpr double kFall = 0.78;
        const double w = static_cast<double>(width), h = static_cast<double>(height);
        const double ui_fade_top = bar_y - 24.0 * unit;
        const double ui_fade_bot = bar_y - 6.0 * unit;
        for (int i = 0; i < kDrops; i++) {
            const double pause = 0.8 + 0.6 * chance(i, 1);
            const double time = seconds / pause + chance(i, 2);
            const int fall = static_cast<int>(std::floor(time));
            const double frac = (time - fall) * pause / kFall;
            if (frac > 1.0) continue;
            const double near = 0.45 + 0.55 * chance(i, 3);
            const double length = 0.052 * h * near;
            const double slant = -0.20;
            const double y0 = (frac * 1.2 - 0.1) * h;
            const double x0 = chance(fall % 1000 + 100 * i, 4) * 1.2 * w + slant * y0;
            const int steps = std::max(2, static_cast<int>(std::ceil(length)));
            const double strength = 0.38 * near;
            for (int s = 0; s < steps; s++) {
                const double t = static_cast<double>(s) / steps;
                const double env = std::sin(t * 3.14159265);
                const double fx = x0 + slant * length * t;
                const int py = static_cast<int>(std::lround(y0 + length * t));
                if (py < 0 || py >= height) continue;
                const double ui_quiet = py <= ui_fade_top ? 1.0
                                      : py >= ui_fade_bot ? 0.12
                                                          : between(1.0, 0.12, (py - ui_fade_top) / std::max(1.0, ui_fade_bot - ui_fade_top));
                const int px = static_cast<int>(std::floor(fx));
                const double right_w = fx - px;
                const double left_w = 1.0 - right_w;
                const double a = strength * env * ui_quiet;
                if (px >= 0 && px < width) {
                    blend_add(pixels[static_cast<size_t>(py) * static_cast<size_t>(width) + static_cast<size_t>(px)], 192 * a * left_w, 216 * a * left_w, 255 * a * left_w);
                }
                if (px + 1 >= 0 && px + 1 < width) {
                    blend_add(pixels[static_cast<size_t>(py) * static_cast<size_t>(width) + static_cast<size_t>(px + 1)], 192 * a * right_w, 216 * a * right_w, 255 * a * right_w);
                }
            }
        }
    }

    // 3. Soft pulsing golden spark at the gatehouse in the logo (matching FirstPage::draw_spark).
    if (title_w_ > 0) {
        const double pulse = calm_ ? 1.0 : 1.0 + 0.08 * std::sin(seconds * 4.1) + 0.05 * std::sin(seconds * 9.7 + 1.0);
        const double radius = (0.045 + 0.095 * clamped) * title_w_ * pulse * 0.5;
        const double strength = (0.35 + 0.50 * clamped) * opacity;
        draw_radial_glow(pixels, width, height, gate_x_, gate_y_, radius, 255 * strength, 198 * strength, 96 * strength);
    }

    // 4. Gold-in-glass progress bar with subtle drop shadow, crisp border, top sheen, and calm moving glint.
    if (opacity > 0.01 && bar_w > 4 && bar_h > 2) {
        // Drop shadow under bar
        const int shadow_h = std::max(2, static_cast<int>(std::lround(2.5 * unit)));
        for (int sy = 0; sy < shadow_h; sy++) {
            const int py = bar_y + bar_h + sy;
            if (py < 0 || py >= height) continue;
            const double sa = 0.42 * opacity * (1.0 - static_cast<double>(sy) / shadow_h);
            uint32_t* const row = &pixels[static_cast<size_t>(py) * static_cast<size_t>(width)];
            for (int px = std::max(0, bar_x + 1); px < std::min(width, bar_x + bar_w - 1); px++) blend_over(row[px], 0, 0, 0, sa);
        }

        // Smoked glass track + subtle border (matching FirstPage::kTrack)
        const int edge = std::max(1, static_cast<int>(std::lround(unit * 0.75)));
        for (int y = 0; y < bar_h; y++) {
            const int py = bar_y + y;
            if (py < 0 || py >= height) continue;
            uint32_t* const row = &pixels[static_cast<size_t>(py) * static_cast<size_t>(width)];
            for (int x = 0; x < bar_w; x++) {
                const int px = bar_x + x;
                if (px < 0 || px >= width) continue;
                const bool corner = (x == 0 || x == bar_w - 1) && (y == 0 || y == bar_h - 1);
                if (corner) continue;
                const bool border = x < edge || x >= bar_w - edge || y < edge || y >= bar_h - edge;
                if (border) blend_over(row[px], 217, 199, 230, 0.50 * opacity);
                else blend_over(row[px], 12, 9, 17, 0.80 * opacity);
            }
        }

        // Warm gold fill with vertical sheen + calm travelling light band (proof of life during heavy shader links)
        const int in_x = bar_x + edge, in_y = bar_y + edge;
        const int in_w = bar_w - 2 * edge, in_h = bar_h - 2 * edge;
        if (in_w > 0 && in_h > 0 && clamped > 0) {
            const double fill = in_w * clamped;
            const int full_cols = static_cast<int>(std::floor(fill));
            const double frac = fill - full_cols;
            const double cycle = std::fmod(seconds * 0.42, 1.0);  // one calm sweep every ~2.4s
            const double glint_x = (-0.25 + 1.50 * cycle) * std::max(fill, in_w * 0.20);
            const double glint_w = std::max(14.0 * unit, in_w * 0.16);
            const bool show_glint = !calm_ && clamped > 0.01 && clamped < 0.995;

            for (int y = 0; y < in_h; y++) {
                const int py = in_y + y;
                if (py < 0 || py >= height) continue;
                const double v = in_h > 1 ? static_cast<double>(y) / (in_h - 1) : 0.0;
                // Subtle glass-gold vertical shading: brighter sheen near top, richer gold at bottom.
                const double sheen = std::max(0.0, 1.0 - v * 2.1);
                const double base_r = between(248, 224, v) + 7 * sheen;
                const double base_g = between(208, 172, v) + 32 * sheen;
                const double base_b = between(96, 62, v) + 64 * sheen;
                uint32_t* const row = &pixels[static_cast<size_t>(py) * static_cast<size_t>(width)];
                for (int x = 0; x <= full_cols && x < in_w; x++) {
                    const int px = in_x + x;
                    if (px < 0 || px >= width) continue;
                    const double cov = (x < full_cols ? 1.0 : frac) * opacity;
                    double r = base_r, g = base_g, b = base_b;
                    if (show_glint) {
                        const double d = (x - glint_x) / glint_w;
                        const double glow = std::exp(-d * d * 2.4) * 0.34;
                        r = std::min(255.0, r + (255.0 - r) * glow);
                        g = std::min(255.0, g + (248.0 - g) * glow);
                        b = std::min(255.0, b + (214.0 - b) * glow);
                    }
                    blend_over(row[px], r, g, b, cov);
                }
            }
            // Subtle warm leading-edge glow while advancing
            if (clamped > 0.01 && clamped < 0.995) {
                draw_radial_glow(pixels, width, height, in_x + fill, in_y + in_h * 0.5, std::max(5.0, 4.0 * unit), 255 * 0.22 * opacity, 224 * 0.22 * opacity, 140 * 0.22 * opacity);
            }
        }
    }
}

}  // namespace beyond
