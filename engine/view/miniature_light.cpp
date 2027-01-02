#include "view/miniature.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "view/camera.h"
#include "view/mood.h"

namespace beyond {

namespace {

uint32_t rgb(int red, int green, int blue) {
    return 0xff000000u | static_cast<uint32_t>(std::min(red, 255) | (std::min(green, 255) << 8) | (std::min(blue, 255) << 16));
}

int channel(uint32_t pixel, int shift) { return static_cast<int>((pixel >> shift) & 255); }

uint32_t mix_eighths(uint32_t a, uint32_t b, uint32_t part) {
    constexpr uint32_t rb = 0xff00ff, g = 0xff00;
    const uint32_t both = ((a & rb) * (8 - part) + (b & rb) * part) >> 3;
    const uint32_t green = ((a & g) * (8 - part) + (b & g) * part) >> 3;
    return (both & rb) | (green & g);
}

}  // namespace

uint32_t MiniatureLight::cell(int row, int column) const {
    const int r = std::clamp(row, 0, kDown - 1);
    if (column < 0) return wings[0][r][std::clamp(column + kPadCols, 0, kPadCols - 1)];
    if (column >= kAcross) return wings[1][r][std::clamp(column - kAcross, 0, kPadCols - 1)];
    return light[r][column];
}

uint32_t& MiniatureLight::cell_mut(int row, int column) {
    if (column < 0) return wings[0][row][column + kPadCols];
    if (column >= kAcross) return wings[1][row][column - kAcross];
    return light[row][column];
}

void MiniatureLight::aim(const TiltedCamera& camera) {
    const auto back = camera.project(128, 0, 0), front = camera.project(128, kHeight, 0);
    step = static_cast<float>((front.size - back.size) / (front.y - back.y));
    scale = static_cast<float>(back.size - back.y * step);
}

// The end of the line has no more light than the last stone. The near and far ends go out of focus.
void MiniatureLight::project(int row, uint32_t* pixels) {
    project(row, pixels, 0, line);
    std::copy(line, line + kWidth, pixels);
}

void MiniatureLight::project(int row, const uint32_t* source, int margin, uint32_t* output) const {
    const int total = kWidth + 2 * margin;
    const int stride = static_cast<int>(4096 / width_at(static_cast<float>(row)) + 0.5f);
    const int half = kWidth / 2;
    int at = (margin + half) * 4096 - half * stride + stride / 2;
    const auto mean = [](uint32_t a, uint32_t b) { return (a & b) + (((a ^ b) & 0xfefefefeu) >> 1); };
    const int blur = std::clamp((std::abs(row - kHeight / 2) - 78) / 11, 0, 3);
    for (int x = 0; x < kWidth; ++x, at += stride) {
        const int from = std::clamp(at >> 12, 0, total - 1);
        uint32_t value = source[from];
        if (blur) {
            const uint32_t beside = mean(source[std::max(0, from - blur)], source[std::min(total - 1, from + blur)]);
            value = mean(value, beside);
        }
        output[x] = value;
    }
}

void MiniatureLight::begin(int floor, bool night, bool dark, int lift, float flash, bool snows, bool house) {
    const Mood& mood = night ? mood_of_the_rain() : house && floor == 6 ? mood_of_a_house() : snows ? mood_of_the_winter() : mood_of(floor);
    const auto shade_of = [&](float key) {
        if (dark) return static_cast<int>(std::min(1.05f, key * 0.29f + 0.67f) * static_cast<float>(16 + 10 * std::clamp(lift, 0, 10)));
        // Keep the centre close to neutral (128 = 1.0x after TEVSCALE_2) so baked room lighting and pixel figures keep their true hues.
        return static_cast<int>(std::clamp(112.0f + key * 18.0f, 114.0f, 134.0f));
    };
    const Colour stroke = mood_of_a_stroke().key * (flash * 34);
    const int red = night ? 44 + static_cast<int>(stroke.red) : shade_of(mood.key.red);
    const int green = night ? 78 + static_cast<int>(stroke.green) : shade_of(mood.key.green);
    const int blue = night ? 114 + static_cast<int>(stroke.blue) : shade_of(mood.key.blue);
    // Encode mood corner strength into the cache key alongside the centre RGB.
    const int corner_code = static_cast<int>(std::clamp(mood.corners, 0.08f, 0.60f) * 256.0f);
    const int key_r = red + (corner_code << 12);
    if (key_r != base_red_ || green != base_green_ || blue != base_blue_) {
        base_red_ = key_r;
        base_green_ = green;
        base_blue_ = blue;
        // Match desktop mood.corners vignette gently without crushing red/green into electric blue on side walls.
        const int max_loss = std::clamp(static_cast<int>(mood.corners * 256.0f * 1.15f), 40, 132);
        const auto shade_at = [&](int x, int y) {
            const int dist = (x * x + y * y) / 56;
            const int loss = std::min(max_loss, dist);
            const int loss_b = loss * 15 / 16;
            return rgb(red * (256 - loss) >> 8, green * (256 - loss) >> 8, blue * (256 - loss_b) >> 8);
        };
        for (int row = 0; row < kDown; ++row) {
            const int y = 2 * row + 1 - kDown;
            for (int column = 0; column < kAcross; ++column) {
                base_[row][column] = shade_at(2 * column + 1 - kAcross, y);
            }
            for (int i = 0; i < kPadCols; ++i) {
                base_wings_[0][row][i] = shade_at(2 * (i - kPadCols) + 1 - kAcross, y);
                base_wings_[1][row][i] = shade_at(2 * (kAcross + i) + 1 - kAcross, y);
            }
        }
    }
    std::memcpy(light, base_, sizeof light);
    std::memcpy(wings, base_wings_, sizeof wings);
}

// Light goes to zero at the rim. Only the part of its disc inside the padded field costs anything, including for a lamp in a neighbouring room.
void MiniatureLight::lamp(int x, int y, int radius, int red, int green, int blue) {
    if (radius <= 0 || x + radius < -kPad || y + radius < 0 || x - radius >= kWidth + kPad || y - radius >= kHeight) return;
    const int square = radius * radius, reciprocal = (1 << 20) / square;
    const auto floor_div = [](int v) { return v >= 0 ? v / kStep : -((-v + kStep - 1) / kStep); };
    const int left = std::max(-kPadCols, floor_div(x - radius));
    const int right = std::min(kAcross + kPadCols, floor_div(x + radius) + 1);
    const int top = std::max(0, (y - radius) / kStep), bottom = std::min(kDown, (y + radius) / kStep + 1);
    const auto apply_span = [&](uint32_t* dst, int col_from, int col_to, int dy_sq) {
        for (int column = col_from; column < col_to; ++column, ++dst) {
            const int dx = kStep * column + kStep / 2 - x, rest = dy_sq - dx * dx;
            if (rest <= 0) continue;
            const int distance = (rest * reciprocal) >> 12, amount = (distance * distance) >> 8;
            const uint32_t at = *dst;
            *dst = rgb(channel(at, 0) + ((red * amount) >> 8), channel(at, 8) + ((green * amount) >> 8), channel(at, 16) + ((blue * amount) >> 8));
        }
    };
    const int mid_l = std::max(0, left), mid_r = std::min(kAcross, right);
    for (int row = top; row < bottom; ++row) {
        const int dy = kStep * row + kStep / 2 - y;
        const int dy_sq = square - dy * dy;
        if (dy_sq <= 0) continue;
        if (left < 0) apply_span(&wings[0][row][left + kPadCols], left, std::min(0, right), dy_sq);
        if (mid_l < mid_r) apply_span(&light[row][mid_l], mid_l, mid_r, dy_sq);
        if (right > kAcross) apply_span(&wings[1][row][std::max(0, left - kAcross)], std::max(kAcross, left), right, dy_sq);
    }
}

// A patch of blue shade on the floor where a raised edge keeps out the main light.
void MiniatureLight::shade(int x, int y, int width, int height, int amount) {
    const auto floor_div = [](int v) { return v >= 0 ? v / kStep : -((-v + kStep - 1) / kStep); };
    const int left = std::max(-kPadCols, floor_div(x + kStep / 2));
    const int right = std::min(kAcross + kPadCols, floor_div(x + width + kStep / 2));
    if (left >= right) return;
    const int bottom = std::min(kDown, (y + height + kStep / 2) / kStep);
    const int keep = 256 - amount, keep_b = 256 - amount / 2;
    const auto darken = [keep, keep_b](uint32_t* dst, int count) {
        for (int i = 0; i < count; ++i) {
            const uint32_t at = dst[i];
            dst[i] = rgb(channel(at, 0) * keep >> 8, channel(at, 8) * keep >> 8, channel(at, 16) * keep_b >> 8);
        }
    };
    const int mid_l = std::max(0, left), mid_r = std::min(kAcross, right);
    for (int row = std::max(0, (y + kStep / 2) / kStep); row < bottom; ++row) {
        if (left < 0) darken(&wings[0][row][left + kPadCols], std::min(0, right) - left);
        if (mid_l < mid_r) darken(&light[row][mid_l], mid_r - mid_l);
        if (right > kAcross) {
            const int r_from = std::max(kAcross, left);
            darken(&wings[1][row][r_from - kAcross], right - r_from);
        }
    }
}

// Let the ends of the model recede into shade, even as the last row of tiles scrolls out of sight.
void MiniatureLight::edges() {
    constexpr int kFade[] = {104, 152, 192, 220, 238, 248};
    const auto fade_pixel = [](uint32_t& pixel, int keep) {
        pixel = rgb(channel(pixel, 0) * keep >> 8, channel(pixel, 8) * keep >> 8, channel(pixel, 16) * std::min(256, keep + 8) >> 8);
    };
    for (int row = 0; row < 6; ++row) {
        const int keep = kFade[row];
        for (const int at : {row, kDown - row - 1}) {
            for (auto& pixel : light[at]) fade_pixel(pixel, keep);
            for (int side : {0, 1}) {
                for (auto& pixel : wings[side][at]) fade_pixel(pixel, keep);
            }
        }
    }
}

uint32_t MiniatureLight::sample(float x, float y) const {
    const float fx = std::clamp((x + static_cast<float>(kPad)) * 4.0f - 8.0f, 0.0f, static_cast<float>((kTotalAcross - 1) * 16));
    const float fy = std::clamp(y * 4.0f - 8.0f, 0.0f, static_cast<float>((kDown - 1) * 16));
    const int sx = static_cast<int>(fx + 0.5f), sy = static_cast<int>(fy + 0.5f);
    const int c0 = (sx >> 4) - kPadCols, tx = sx & 15;
    const int r0 = sy >> 4, ty = sy & 15;
    const int c1 = std::min(kAcross + kPadCols - 1, c0 + 1), r1 = std::min(kDown - 1, r0 + 1);
    const auto mix16 = [](uint32_t a, uint32_t b, uint32_t w) -> uint32_t {
        constexpr uint32_t rb = 0x00ff00ffu, g = 0x0000ff00u;
        const uint32_t iw = 16u - w;
        const uint32_t both = ((a & rb) * iw + (b & rb) * w + 0x00080008u) >> 4;
        const uint32_t green = ((a & g) * iw + (b & g) * w + 0x00000800u) >> 4;
        return 0xff000000u | (both & rb) | (green & g);
    };
    return mix16(mix16(cell(r0, c0), cell(r0, c1), static_cast<uint32_t>(tx)),
                 mix16(cell(r1, c0), cell(r1, c1), static_cast<uint32_t>(tx)), static_cast<uint32_t>(ty));
}

// Stretch the field by four with bilinear sampling at pixel centres. Between two samples the weights are
// 1, 3, 5 and 7 eighths. Red and blue have room for the intermediate sums in their separate halfwords.
void MiniatureLight::illuminate(int row, uint32_t* pixels) const {
    static_assert(kStep == 4);
    const int next = (row + 2) / 4;
    const auto* above = light[std::max(0, next - 1)];
    const auto* below = light[std::min(kDown - 1, next)];
    uint32_t field[kAcross + 2];
    const uint32_t wy = static_cast<uint32_t>((row + 2) % 4 * 2 + 1);
    for (int i = 0; i < kAcross; ++i) field[i + 1] = mix_eighths(above[i], below[i], wy);
    field[0] = field[1];
    field[kAcross + 1] = field[kAcross];
    for (int x = 0; x < kWidth; ++x) {
        const int left = (x + 2) / 4;
        const uint32_t amount = mix_eighths(field[left], field[left + 1], static_cast<uint32_t>((x + 2) % 4 * 2 + 1));
        const uint32_t source = pixels[x];
        const auto lit = [source, amount](int shift) {
            const uint32_t product = ((source >> shift) & 255) * ((amount >> shift) & 255);
            return std::min<uint32_t>(product >> 7, 255) << shift;  // Half the range is for highlights.
        };
        pixels[x] = (source & 0xff000000u) | lit(0) | lit(8) | lit(16);
    }
}

void MiniatureLight::illuminate(int row, uint32_t* pixels, int margin) const {
    if (margin <= 0) return illuminate(row, pixels);
    static_assert(kStep == 4);
    const int next = (row + 2) / 4;
    const int r0 = std::max(0, next - 1), r1 = std::min(kDown - 1, next);
    const uint32_t wy = static_cast<uint32_t>((row + 2) % 4 * 2 + 1);
    uint32_t field[kTotalAcross + 2];
    for (int i = 0; i < kTotalAcross; ++i) {
        const int col = i - kPadCols;
        field[i + 1] = mix_eighths(cell(r0, col), cell(r1, col), wy);
    }
    field[0] = field[1];
    field[kTotalAcross + 1] = field[kTotalAcross];
    const int total = kWidth + 2 * margin;
    const int shift_x = kPad - margin;
    for (int x = 0; x < total; ++x) {
        const int px = x + shift_x;
        const int left = (px + 2) / 4;
        const uint32_t amount = mix_eighths(field[left], field[left + 1], static_cast<uint32_t>((px + 2) % 4 * 2 + 1));
        const uint32_t source = pixels[x];
        const auto lit = [source, amount](int shift) {
            const uint32_t product = ((source >> shift) & 255) * ((amount >> shift) & 255);
            return std::min<uint32_t>(product >> 7, 255) << shift;
        };
        pixels[x] = (source & 0xff000000u) | lit(0) | lit(8) | lit(16);
    }
}

}  // namespace beyond
