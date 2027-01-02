#include "view/miniature.h"

#if defined(__3DS__)

#if defined(__arm__)
#include <3ds.h>
#include <malloc.h>
#endif

#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

#include "core/stopwatch.h"
#include "draw/sdl_flat.h"
#include "view/read.h"
#include "view/door_leaves.h"
#include "view/door_opening.h"
#include "view/flora.h"
#include "view/forest_trees.h"
#include "view/hall.h"
#include "view/hedges.h"
#include "view/lake_life.h"
#include "view/lighting.h"
#include "view/modeller.h"
#include "view/mood.h"
#include "view/openings.h"
#include "view/paint_box.h"
#include "view/room_picture.h"
#include "view/season_leaves.h"
#include "view/snow.h"
#include "view/solids.h"
#include "view/storey_colours.h"
#include "view/sunlight.h"
#include "view/things.h"
#include "view/tones.h"
#include "view/wall_pictures.h"
#include "view/wall_styles.h"
#include "view/window_light.h"
#include "view/wood.h"
#include "view/wood_grain.h"
#include "view/wood_stock.h"
#include "world/world.h"

namespace beyond {

namespace {

// The same room meshes and their flat pictures as on the other screens. Here the eye is fixed, so the static
// triangles need be sampled only once. Store them in coordinates on the floor, then the lens can keep moving.
constexpr int kNarrow = 384, kWide = 640;
constexpr float kPitch = 0.75f;

// Packed into the top 8 bits (alpha) of Land::colours_ before the deferred lighting pass, then reset to 0xff.
// Zero extra RAM: bits 0..3 = normal bucket, bit 4 = no shadow/sun, bit 5 = upright wall, bit 6 = wall top, bit 7 = written.
constexpr uint32_t kFlagWritten = 0x80u;
constexpr uint32_t kFlagWallTop = 0x40u;
constexpr uint32_t kFlagUpright = 0x20u;
constexpr uint32_t kFlagNoShadow = 0x10u;

constexpr float kBucketNormals[9][3] = {
    {0.0f, 0.0f, 1.0f},     // 0: level up
    {0.0f, 0.94f, 0.34f},   // 1: north wall facing south
    {0.94f, 0.0f, 0.34f},   // 2: west wall facing east
    {-0.94f, 0.0f, 0.34f},  // 3: east wall facing west
    {0.0f, -0.94f, 0.34f},  // 4: south wall facing north
    {0.0f, 0.55f, 0.83f},   // 5: sloped south
    {0.55f, 0.0f, 0.83f},   // 6: sloped east
    {-0.55f, 0.0f, 0.83f},  // 7: sloped west
    {0.0f, -0.55f, 0.83f},  // 8: sloped north
};

struct Sample {
    float x, y, z;
    float u, v;
    float lr, lg, lb;
};

inline float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }

inline float smoothstep(float a, float b, float x) {
    const float t = clamp01((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

inline float fractf(float x) { return x - std::floor(x); }

inline float mixf(float a, float b, float t) { return a + (b - a) * t; }

inline Colour mixc(const Colour& a, const Colour& b, float t) {
    return {mixf(a.red, b.red, t), mixf(a.green, b.green, t), mixf(a.blue, b.blue, t)};
}

inline Colour both(const Colour& a, const Colour& b) { return {a.red * b.red, a.green * b.green, a.blue * b.blue}; }

inline float luma(const Colour& c) { return 0.30f * c.red + 0.59f * c.green + 0.11f * c.blue; }

// Fast ARM11 VFP-friendly math (eliminates slow libm sinf/expf/hypotf/double-sin calls in per-pixel bake loops).
inline float fast_hypot(float a, float b) { return std::sqrt(a * a + b * b); }

inline float fast_sin(float x) {
    constexpr float kInvTwoPi = 0.15915494309189535f;
    constexpr float kTwoPi = 6.2831853071795865f;
    x -= std::floor(x * kInvTwoPi + 0.5f) * kTwoPi;
    constexpr float kB = 1.2732395447351628f;
    constexpr float kC = -0.4052847345693511f;
    const float y = kB * x + kC * x * std::fabs(x);
    return 0.225f * (y * std::fabs(y) - y) + y;
}

inline float fast_exp_neg(float x) {
    if (x <= 0.0f) return 1.0f;
    if (x >= 10.0f) return 0.0f;
    return 1.0f / (1.0f + x * (1.0f + x * (0.5f + x * (0.16666667f + 0.04166667f * x))));
}

inline float fast_lake_clear(float along) { return 0.675f + 0.325f * fast_sin(std::fabs(along) * 0.072f + 0.35f); }

inline float fast_opening_outside(const Opening& op, float arch_h, float across, float down) {
    const float half = op.shape.half - (op.bend.within > 0.0f ? op.bend.narrows * clamp01(1.0f - (op.shape.tall - down) / op.bend.within) : 0.0f);
    const float aside = std::fabs(op.bend.sways != 0.0f ? across - op.bend.sways * fast_sin(0.095f * down + 0.6f) : across);
    const float corner = aside - half + op.round, up = arch_h - op.shape.tall - down;
    return std::min(corner, up) > 0.0f ? fast_hypot(corner, up) - op.round : std::max(aside - half, std::fabs(down) - op.shape.tall);
}

inline float fast_wall_past(const LightWall& w, float x, float y, float z, float back_x, float back_y) {
    const float a = (x - w.left) * back_x, b = (x - w.right) * back_x;
    const float c = (y - w.top) * back_y, d = (y - w.bottom) * back_y;
    const float enters = std::max(std::min(a, b), std::min(c, d));
    const float leaves = std::min(std::max(a, b), std::max(c, d));
    if (enters >= leaves) return 1.0f;
    const float kept = clamp01(std::min(leaves - enters, w.high - z - enters) / (2.0f + 0.12f * std::max(enters, 0.0f)));
    return 1.0f - kept * clamp01(2.0f * enters + 0.6f);
}

// Smooth highlight roll-off matching shaders.h kShoulder while leaving crisp room for bright highlights.
inline float shoulder_one(float v) {
    if (v <= 0.72f) return std::max(v, 0.0f);
    return 0.72f + 0.28f * (1.0f - fast_exp_neg((v - 0.72f) * 3.2f));
}

inline uint32_t pack_rgb_flags(float r, float g, float b, uint32_t flags) {
    const auto byte = [](float v) { return static_cast<uint32_t>(std::clamp(v * 255.0f + 0.5f, 0.0f, 255.0f)); };
    return (flags << 24) | byte(r) | (byte(g) << 8) | (byte(b) << 16);
}

inline uint32_t pack_rgb(float r, float g, float b) { return pack_rgb_flags(r, g, b, 0xffu); }

inline uint32_t lit(uint32_t ink, int light) {
    if (light <= 0) return 0xff000000u;
    const uint32_t scale = static_cast<uint32_t>(light);
    const uint32_t r = std::min<uint32_t>(((ink & 255u) * scale) >> 8, 255u);
    const uint32_t g = std::min<uint32_t>((((ink >> 8) & 255u) * scale) >> 8, 255u);
    const uint32_t b = std::min<uint32_t>((((ink >> 16) & 255u) * scale) >> 8, 255u);
    return 0xff000000u | r | (g << 8) | (b << 16);
}

inline uint32_t lit_rgb_i(uint32_t ink, int lr, int lg, int lb, uint32_t fl_shifted) {
    const uint32_t r = lr <= 0 ? 0u : std::min<uint32_t>(((ink & 255u) * static_cast<uint32_t>(lr)) >> 8, 255u);
    const uint32_t g = lg <= 0 ? 0u : std::min<uint32_t>((((ink >> 8) & 255u) * static_cast<uint32_t>(lg)) >> 8, 255u);
    const uint32_t b = lb <= 0 ? 0u : std::min<uint32_t>((((ink >> 16) & 255u) * static_cast<uint32_t>(lb)) >> 8, 255u);
    return fl_shifted | r | (g << 8) | (b << 16);
}

inline uint32_t normal_flags(float nx, float ny, float nz, bool wall_top, bool no_shadow) {
    uint32_t idx = 0;
    if (nz < 0.90f) {
        const bool steep = nz < 0.58f;
        if (std::fabs(ny) >= std::fabs(nx)) idx = (ny >= 0.0f) ? (steep ? 1u : 5u) : (steep ? 4u : 8u);
        else idx = (nx >= 0.0f) ? (steep ? 2u : 6u) : (steep ? 3u : 7u);
    }
    uint32_t f = kFlagWritten | idx;
    if (nz < 0.55f) f |= kFlagUpright;
    if (wall_top) f |= kFlagWallTop;
    if (no_shadow) f |= kFlagNoShadow;
    return f;
}

void land_anchor(const RoomModel& room, float left, float top, float& out_x, float& out_y, int& out_w, int& out_rows) {
    out_w = room.right - room.left > kNarrow - 112 ? kWide : kNarrow;
    out_rows = room.place.rows > 30 ? 512 : 256;
    const auto start = [](float view, double begin, double end, float size, float camera) {
        const float span = size - camera, width = static_cast<float>(end - begin);
        if (width <= size - 112) return static_cast<float>(begin) - (size - width) / 2.0f;
        const float step = std::max(span - 94.0f, 8.0f);
        return (std::floor(view / step) + 0.5f) * step - span / 2.0f;
    };
    out_x = start(left, room.left, room.right, static_cast<float>(out_w), 256.0f);
    out_y = start(top, room.top, room.bottom, static_cast<float>(out_rows) / kPitch, 224.0f);
}

void calm_down_plant(float* colours, float much) {
    float middle[3] = {};
    for (int i = 0; i < kColoursOfPlant * 4; ++i) {
        if (i % 4 < 3) middle[i % 4] += colours[i] / kColoursOfPlant;
    }
    const float grey = middle[0] * 0.3f + middle[1] * 0.6f + middle[2] * 0.1f;
    for (int i = 0; i < kColoursOfPlant * 4; ++i) {
        if (i % 4 < 3) colours[i] += (middle[i % 4] + (grey - middle[i % 4]) * much - colours[i]) * much;
    }
}

// --- Shared window / stained-glass / lake math (mirroring jewel_shaders.h, window_shaders.h, lake_shaders.h) ---

inline float from_line(float ax, float ay, float fx, float fy, float tx, float ty) {
    const float wx = tx - fx, wy = ty - fy, ox = ax - fx, oy = ay - fy;
    const float h = clamp01((ox * wx + oy * wy) / (wx * wx + wy * wy));
    return fast_hypot(ox - wx * h, oy - wy * h);
}

// jewel_in from jewel_shaders.h: returns {hue, signed distance to stone edge (<0 inside)}.
inline std::pair<float, float> jewel_in(float ax, float ay, float sx, float sy) {
    const float ox = std::fabs(ax) * (13.0f / sx), oy = ay * (7.0f / sy);
    const float asx = std::fabs(ox - 9.5f) - 1.05f, asy = std::fabs(oy + 0.5f) - 1.05f;
    const float blossom = fast_hypot(ox, oy + 1.0f) - 2.05f;
    const float drop = std::max(std::fabs(oy - 4.55f) - 1.35f, ox - 1.1f - 0.55f * std::min(oy - 3.2f, 1.4f));
    const float orange = std::min(std::min(blossom, drop), from_line(ox, oy, 7.8f, -4.4f, 10.1f, -3.6f) - 0.62f);
    const float arch = std::max(std::fabs(fast_hypot(ox * 1.18f, (oy + 0.6f) * 1.18f) - 5.05f) - 0.95f, oy + 1.0f);
    const float violet = std::min(arch, fast_hypot(std::max(asx, 0.0f), std::max(asy, 0.0f)) + std::min(std::max(asx, asy), 0.0f) - 0.45f);
    const float red = from_line(ox, oy, 5.2f, 0.75f, 3.0f, 2.45f) - 0.85f;
    const float green = std::max(std::fabs(fast_hypot(ox - 1.2f, oy * 1.05f + 1.68f) - 8.1f) - 1.0f, std::max(2.0f - oy, 4.0f - ox));
    float hue = 0.10f, dist = orange;
    if (violet < dist) { hue = 0.90f; dist = violet; }
    if (red < dist) { hue = 0.35f; dist = red; }
    if (green < dist) { hue = 0.65f; dist = green; }
    return {hue, dist};
}

inline float past_jewel(float ay, float sy, float edge, float soft) {
    const float down = std::clamp(ay / sy, -1.0f, 1.0f), blur = 0.84f + 0.48f * soft;
    return (0.39f + 0.22f * down) * (1.0f - smoothstep(-blur, blur, edge - 0.08f));
}

inline float water_light(float ax, float ay) {
    const float a = fast_sin(ax * 0.48f + ay * 0.17f + 0.35f);
    const float b = fast_sin(ay * 0.53f - ax * 0.15f - 0.25f);
    return 0.64f + 0.53f * (1.0f - smoothstep(0.0f, 0.65f, std::fabs(a + b)));
}

inline Colour on_blue(float hue) {
    const Colour warm = mixc({9.8f, 2.45f, 0.04f}, {14.5f, 0.16f, 0.06f}, smoothstep(0.10f, 0.35f, hue));
    const Colour cold = mixc({0.05f, 1.52f, 0.20f}, {1.35f, 0.13f, 1.18f}, smoothstep(0.65f, 0.90f, hue));
    return mixc(warm, cold, smoothstep(0.35f, 0.65f, hue));
}

inline Colour jewel_stone_rgb(float hue) {
    if (hue < 0.2f) return {0.97f, 0.66f, 0.16f};
    if (hue < 0.5f) return {0.85f, 0.09f, 0.09f};
    if (hue < 0.8f) return {0.09f, 0.63f, 0.16f};
    return {0.41f, 0.31f, 0.97f};
}

inline float past_edge(float outside, float soft) { return clamp01(0.5f - outside / (2.0f * std::max(soft, 0.01f))); }

inline float past_bar(float away, float wide, float soft) {
    const float s = std::max(soft, 0.01f);
    return 1.0f - std::clamp(wide + s - std::fabs(away), 0.0f, 2.0f * std::min(wide, s)) / (2.0f * s);
}

inline float past_bars(float at, float apart, float wide, float soft) {
    if (apart <= 0.0f || wide <= 0.0f) return 1.0f;
    return past_bar((fractf(at / apart + 0.5f) - 0.5f) * apart, wide, soft);
}

inline float box_in(float ax, float ay, float wx, float wy, float corner) {
    const float ox = std::fabs(ax) - wx, oy = std::fabs(ay) - wy;
    return std::max(std::max(ox, oy), (ox + oy + corner) * 0.7071f);
}

inline float arch_of(float ax, float ay, float wx, float wy, float begins, float foot) {
    const float aside = std::fabs(ax);
    const float top = ay < begins ? fast_hypot(aside + wy, ay - begins) - wx - wy : aside - wx;
    return std::max(top, ay - foot);
}

inline float window_edge_of(RoomWindow::Style style, float ax, float ay, float half, float tall, const Opening* op, float op_arch = 0.0f) {
    if (op) return fast_opening_outside(*op, op_arch, ax, ay);
    if (style == RoomWindow::kStained) {
        const float corner = ay > 0.0f ? 6.8f : 0.8f;
        const float ox = std::fabs(ax) - half + corner, oy = std::fabs(ay) - tall + corner;
        return fast_hypot(std::max(ox, 0.0f), std::max(oy, 0.0f)) + std::min(std::max(ox, oy), 0.0f) - corner;
    }
    switch (style) {
        case RoomWindow::kLattice: return box_in(ax, ay, half, tall, 3.4f);
        case RoomWindow::kArched: return arch_of(ax, ay, half, 0.0f, half - tall, tall);
        case RoomWindow::kBarred: return box_in(ax, ay, half, tall, ay > 0.0f ? 4.6f : 0.8f);
        case RoomWindow::kPointed: return arch_of(ax, ay, half, half, half * 1.732f - tall, tall);
        case RoomWindow::kSlit:
        case RoomWindow::kTall: return arch_of(ax, ay, half, 0.0f, half - tall, tall);
        default: return fast_hypot(ax, ay) - half;
    }
}

inline float past_lead_lake(float ax, float ay, float soft, const Opening& op, float op_arch) {
    const float outside = fast_opening_outside(op, op_arch, ax, ay);
    if (outside >= 1.0f) return 0.0f;
    const float along = std::min(std::fabs(ax), std::fabs(std::fabs(ax) - op.upright.apart));
    const float across = std::fabs(std::fabs(ay) - op.level.apart * 0.5f);
    const float high = op.shape.tall - ay;
    const float sway = high * 0.11f * fast_sin(0.35f + ax * 0.05f);
    const float reed = std::fabs(fast_sin(0.52f * (ax - sway) + 0.8f * fast_sin(0.22f * ax)));
    const float tip = 21.0f + 13.0f * fast_sin(ax * 0.36f);
    const float shade = (1.0f - smoothstep(tip - 8.0f, tip, high)) * (1.0f - smoothstep(0.0f, 0.86f, reed + high * 0.013f));
    return (0.72f - 0.40f * shade) * (1.0f - smoothstep(-3.8f, 1.0f, outside)) *
           past_bar(along, op.upright.half * 4.2f, soft) * past_bar(across, op.level.half * 5.2f, soft);
}

inline float passes_window(RoomWindow::Style style, float ax, float ay, float half, float tall, float soft, const Opening* op, float op_arch = 0.0f) {
    if (style == RoomWindow::kStained) return past_jewel(ay, tall, jewel_in(ax, ay, half, tall).second, soft);
    if (style == RoomWindow::kLake && op) return past_lead_lake(ax, ay, soft, *op, op_arch);
    if (op) {
        const float wide = 1.0f + 0.6f * clamp01(2.5f * soft - 0.4f);
        const float cut_y = op->has_middle ? 0.0f : op->upright.apart * 0.5f;
        return past_edge(fast_opening_outside(*op, op_arch, ax, ay), soft) * past_bars(ax - cut_y, op->upright.apart, op->upright.half * wide, soft) *
               past_bars(ay - tall, op->level.apart, op->level.half * wide, soft);
    }
    if (style == RoomWindow::kArched) {
        const float lights = std::min(arch_of(std::fabs(ax) - 3.5f, ay, 2.8f, 0.0f, -2.2f, tall - 0.9f), fast_hypot(ax, ay + 7.6f) - 2.9f);
        return past_edge(lights, soft) * past_bars(ay - 1.4f, 4.6f, 0.28f, soft);
    }
    const float out_d = window_edge_of(style, ax, ay, half, tall, nullptr);
    if (style == RoomWindow::kTall) {
        const float wide = 1.0f + 0.6f * clamp01(2.5f * soft - 0.4f);
        return past_edge(out_d + 0.5f, soft) * past_bar(std::fabs(ax) - 4.0f, 0.7f * wide, soft) * past_bars(ay - tall, 9.5f, 0.38f * wide, soft);
    }
    float much = past_edge(out_d, soft);
    if (style == RoomWindow::kLattice) {
        const float wide = 1.0f + 0.6f * std::min(soft * 2.0f, 1.0f);
        much *= past_bars(ax + ay * 0.771f, 5.4f, 0.37f * wide, soft * 1.26f) * past_bars(ax - ay * 0.771f, 5.4f, 0.37f * wide, soft * 1.26f);
        return much * past_bar(ax, 0.78f * wide, soft) * past_bar(ay, 0.62f * wide, soft);
    }
    if (style == RoomWindow::kBarred) return much * past_bar(std::fabs(ax) - 4.0f, 1.0f, soft) * past_bar(std::fabs(ay - 1.4f) - 2.8f, 0.7f, soft);
    if (style == RoomWindow::kPointed) return much * past_bar(ax, 0.36f, soft) * past_bars(ay - 1.0f, 5.2f, 0.32f, soft);
    if (style == RoomWindow::kSlit) return much * past_bar(ay - 1.0f, 0.5f, soft);
    return much;
}

inline float lake_random(float v) { return fractf(fast_sin(v * 12.9898f) * 437.5453f); }

inline float weed_in(float across, float high, float apart, float tallest, float row) {
    const float bends = high * high / tallest * 0.30f;
    const float sways = bends * (0.26f + 0.15f * fast_sin(across * 0.045f + row * 2.0f)) + 0.5f * fast_sin(high * 0.17f + across * 0.05f + row * 3.0f);
    const float place = (across - sways) / apart, cell = std::floor(place);
    const float own = lake_random(cell + row * 17.0f), other = fractf(own * 7.3f);
    const float clump = smoothstep(-0.35f, 0.65f, fast_sin(cell * 0.83f * apart / 5.0f + row * 2.1f) + 0.6f * fast_sin(cell * 0.31f + row * 1.3f));
    const float height = tallest * clump * (0.63f + 0.37f * own);
    if (height < 1.2f) return 0.0f;
    const float left = 1.0f - high / height;
    if (left <= 0.0f) return 0.0f;
    const float half_wide = (0.35f + 1.05f * other * other) * std::min(std::sqrt(left) * 2.4f, 1.0f);
    const float aside = std::fabs(place - cell - 0.5f - 0.5f * (other - 0.5f)) * apart;
    return 1.0f - smoothstep(half_wide - 0.3f, half_wide + 0.3f, aside);
}

// Mirrors window_drawing.cpp kLooks (before area tone).
struct SimpleWindowLook {
    Colour frame, low, high, low_aside, high_aside, iron;
};

SimpleWindowLook simple_window_look(RoomWindow::Style style, bool snows) {
    switch (style) {
        case RoomWindow::kLattice:
            if (snows) return {{0.66f, 0.43f, 0.24f}, {1.00f, 0.86f, 0.64f}, {0.46f, 0.57f, 0.80f}, {0.56f, 0.66f, 0.86f}, {0.36f, 0.46f, 0.70f}, {}};
            return {{0.66f, 0.43f, 0.24f}, {1.42f, 1.00f, 0.52f}, {1.12f, 0.70f, 0.46f}, {0.62f, 0.64f, 0.86f}, {0.36f, 0.42f, 0.68f}, {}};
        case RoomWindow::kArched:
            return {{0.58f, 0.54f, 0.46f}, {0.62f, 0.80f, 1.02f}, {0.34f, 0.48f, 0.70f}, {0.36f, 0.48f, 0.66f}, {0.20f, 0.28f, 0.44f}, {}};
        case RoomWindow::kBarred:
            return {{0.46f, 0.47f, 0.56f}, {0.012f, 0.013f, 0.018f}, {0.006f, 0.007f, 0.010f}, {0.012f, 0.013f, 0.018f}, {0.006f, 0.007f, 0.010f}, {0.52f, 0.53f, 0.62f}};
        case RoomWindow::kStained:
            return {{0.52f, 0.57f, 0.92f}, {0.98f, 1.10f, 1.06f}, {0.78f, 0.98f, 1.04f}, {0.60f, 0.76f, 0.80f}, {0.42f, 0.58f, 0.66f}, {}};
        case RoomWindow::kPointed:
            return {{0.50f, 0.47f, 0.60f}, {0.78f, 0.64f, 1.18f}, {0.46f, 0.34f, 0.82f}, {0.42f, 0.34f, 0.72f}, {0.26f, 0.19f, 0.50f}, {}};
        case RoomWindow::kSlit:
            return {{0.44f, 0.44f, 0.48f}, {0.88f, 1.00f, 1.14f}, {0.58f, 0.72f, 0.94f}, {0.54f, 0.64f, 0.78f}, {0.36f, 0.45f, 0.60f}, {}};
        case RoomWindow::kTall:
            return {{0.60f, 0.56f, 0.49f}, {1.45f, 1.80f, 2.40f}, {0.50f, 0.78f, 1.30f}, {0.60f, 0.78f, 1.05f}, {0.32f, 0.44f, 0.70f}, {}};
        default: {
            const Opening* op = opening_of(style);
            if (op) return {op->stone, op->low, op->high, op->low * 0.6f, op->high * 0.6f, {}};
            return {{0.50f, 0.50f, 0.50f}, {0.7f, 0.8f, 0.9f}, {0.4f, 0.5f, 0.6f}, {0.4f, 0.5f, 0.6f}, {0.25f, 0.35f, 0.45f}, {}};
        }
    }
}

class Land {
public:
    static constexpr int kBand = 32;  // 32-row bands (~80 KiB each at width=640) avoid >1 MiB contiguous buffers

    Land(RoomModels& rooms, const RoomModel& room, const TiltedCamera& camera, World& world, Things& things,
         float left, float top, int width, int rows, bool dark, bool rain, int wall_light_obj)
        : rooms_(rooms), room_(room), world_(world), things_(things), eye_(camera.eye()), lean_(camera.lean()),
          left_(left), top_(top), width_(width), rows_(rows), dark_(dark), rain_(rain), wall_light_obj_(wall_light_obj),
          tone_(room.floor == 0 ? plain_tone() : room.is_house && room.floor == 6 ? tone_of_a_house() : room.snows ? tone_of_the_winter() : tone_of(room.floor)),
          variety_(room.relief.wall_kind >= 0 ? stone_variety(room.relief.wall_kind) : StoneVariety{}),
          wall_rough_(room.relief.wall_kind >= 0 ? wall_roughness(room.relief.wall_kind) : 0.0f),
          wall_swept_(room.relief.wall_kind >= 0 ? wall_swept(room.relief.wall_kind) : 0.0f),
          wall_growth_(room.relief.wall_kind >= 0 ? wall_growth(room.relief.wall_kind) : WallGrowth{}),
          trees_(plants_end() ? all_trees(room.floor) : std::vector<Tree>{}) {
        eye_.x += left + static_cast<float>(width - 256) / 2.0f;
        eye_.y += top + static_cast<float>(rows) / (2.0f * kPitch) - 112.0f;
        setup_lighting();
        build_palettes();
    }

    void ensure_buffers() {
        if (!colours_.empty()) return;
        const uint32_t bg = room_.floor == 0 ? 0x00101c11u : 0x00090605u;  // alpha 0 = untouched background
        const size_t bands = static_cast<size_t>((rows_ + kBand - 1) / kBand);
        colours_.reserve(bands);
        depth_.reserve(bands);
        for (int y = 0; y < rows_; y += kBand) {
            const size_t count = static_cast<size_t>(std::min(kBand, rows_ - y)) * static_cast<size_t>(width_);
            auto cband = std::make_unique<uint32_t[]>(count);
            std::fill_n(cband.get(), count, bg);
            colours_.push_back(std::move(cband));
            auto dband = std::make_unique<float[]>(count);
            std::fill_n(dband.get(), count, -10000.0f);
            depth_.push_back(std::move(dband));
        }
    }

    // One finite piece of the very same bake, whether the next room is close or already on screen.
    bool advance(std::vector<PassagePicture>& passages) {
        const Rectangle seen{left_ - 64.0f, top_ - 64.0f, left_ + static_cast<float>(width_) + 64.0f, top_ + static_cast<float>(rows_) / kPitch + 96.0f};
        const size_t body_start = plants_end(), body_stop = bodies_end(), wood_stop = wood_end();
        // Run all relief parts first so room_.relief can be freed before scenery/overhead RoomPictures run,
        // and defer allocating Land's 2.5 MiB colour/depth bands until after the first RoomPicture finishes Outlines/OwnTones.
        constexpr int kOrder[] = {Atlas::kLower, Atlas::kUpper, Atlas::kHigher, Atlas::kRoof,
                                  RoomPicture::kStones, Atlas::kScenery, Atlas::kOverhead, RoomPicture::kRampart};
        static_assert(std::size(kOrder) == RoomPicture::kParts);
        if (part_ < RoomPicture::kParts) {
            const int part = kOrder[part_];
            if (work_ == RoomPicture::kLay) {
                if (part == Atlas::kScenery) {
                    if (room_.relief.meadow) draw_meadow_roofs();
                    rooms_.release_relief_bake(room_);
                }
                const auto side = RoomPicture::side_in(room_, part, seen);
                bool laid = false;
                if (side.columns && side.rows) {
                    paper_ = std::make_unique<RoomPicture>();
                    laid = paper_->lay(rooms_, room_, part, side);
                }
                if (part == Atlas::kLower || part == Atlas::kUpper) rooms_.release_ground_picture(room_, part == Atlas::kUpper);
                if (laid) ++work_;
                else {
                    paper_.reset();
                    ++part_;
                }
                return true;
            }
            if (work_ < RoomPicture::kSteps) {
                paper_->go_on(work_++);
                return true;
            }
            auto printed = std::move(paper_);
            RoomPicture& page = *printed;
            ++part_;
            work_ = RoomPicture::kLay;
            if (tone_.much > 0) tone_page(page);
            ensure_buffers();
            page_ = &page;
            page_stride_ = static_cast<int>(page.stride());
            page_height_ = page_stride_ > 0 ? static_cast<int>(page.colours.size()) / page_stride_ : 0;
            origin_x_ = static_cast<float>((page.side().column - 1) * kTile + (part < Atlas::kPlaces ? room_.left : 0));
            origin_y_ = static_cast<float>((page.side().row - 1) * kTile + (part < Atlas::kPlaces ? room_.top : 0));
            if (part == RoomPicture::kRampart) {
                const Props& props = room_.props;
                breach_ = props.between(Props::kBreach, props.y, props.y + props.rows * Props::kRow);
                // Standing draws the breach over a complete wall. Keep that small group separate.
                for (size_t i = body_start; i + 3 < body_stop; i += 4) {
                    if (i / 4 >= breach_.first && i / 4 < breach_.first + breach_.count) continue;
                    rampart_face(props.quad_at(i));
                }
                if (breach_.count) paper_ = std::move(printed);
                return true;
            }
            if (part == Atlas::kScenery || part == Atlas::kOverhead) {
                for (size_t i = body_start; i + 3 < body_stop; i += 4) {
                    const auto* quad = room_.props.quad_at(i);
                    const bool told = WoodGrain::is_told(*quad);
                    const Corner bare = told ? WoodGrain::without(*quad) : *quad;
                    if (bare.u >= Props::kOnCanvas - 8192 || (bare.u >= Props::kOverhead / 2) != (part == Atlas::kOverhead)) continue;
                    if ((quad->colour >> 24 & 31) == Matter::kShade) continue;
                    const float u_off = part == Atlas::kOverhead ? Props::kOverhead : 0.0f;
                    const float v_off = std::floor(bare.v / static_cast<float>(Modeller::kPlain)) * static_cast<float>(Modeller::kPlain);
                    face(quad, false, u_off, v_off, told);
                }
                return true;
            }
            for (const auto& place : room_.relief.parts) {
                if (place.above) continue;
                const int source = place.pass <= Relief::kLower ? Atlas::kLower : place.pass <= Relief::kBetween ? Atlas::kUpper :
                                   place.pass == Relief::kHigher ? Atlas::kHigher : Atlas::kRoof;
                if (part != source && part < Atlas::kPlaces) continue;
                for (size_t i = place.first; i < place.first + place.count; ++i) {
                    const Corner* quad = room_.relief.quad_at(i * 4);
                    const int kind = static_cast<int>(std::floor((quad->u + 16384.0f) / Relief::kBeside));
                    if ((kind < 8 && (kind & 1) ? static_cast<int>(RoomPicture::kStones) : source) != part) continue;
                    const float matter = std::floor((quad->v + 1024.0f) / Relief::kMatter);
                    if (kind >= 4 && kind < 8) {
                        face_plain(quad, kind, matter);
                    } else {
                        face(quad, true, static_cast<float>(kind) * Relief::kBeside, matter * Relief::kMatter, false);
                    }
                }
            }
            return true;
        }
        page_ = nullptr;
        if (lighting_row_ < 0) {
            // A whole storey can contain thousands of faces. Stop between groups, before lighting
            // any row, so the order and depth tests stay identical to a one-shot bake.
            constexpr size_t kCorners = 384 * 4;
            if (!solid_at_) {
                rooms_.release_relief_bake(room_);
                ensure_buffers();
                solid_at_ = body_start;
            }
            const size_t storey_end = body_stop + room_.storey.corners.size();
            const size_t end = storey_end + (wood_stop - body_stop);
            const size_t until = std::min(solid_at_ + kCorners, end);
            while (solid_at_ < std::min(body_stop, until)) {
                const auto* quad = room_.props.quad_at(solid_at_);
                if (StoreyColour::is_known(*quad)) solid(quad, StoreyColour::of(*quad));
                solid_at_ += 4;
            }
            while (solid_at_ < std::min(storey_end, until)) {
                const auto* quad = &room_.storey.corners[solid_at_ - body_stop];
                if (!StoreyColour::runs(*quad)) solid(quad, StoreyColour::told_by(*quad));
                solid_at_ += 4;
            }
            if (solid_at_ < until) {
                draw_wood(body_stop + solid_at_ - storey_end, body_stop + until - storey_end);
                solid_at_ = until;
            }
            if (solid_at_ < end) return true;
            if (body_start) foliage(body_start);
            draw_wall_lights();
            lighting_row_ = 0;
            return true;
        }
        if (lighting_row_ < rows_) {
            const int end = std::min(lighting_row_ + 16, rows_);
            apply_deferred_lighting(lighting_row_, end);
            lighting_row_ = end;
            return true;
        }
        if (lighting_row_ == rows_) {
            // Glass, lava and windows come after shadows to keep their own light.
            if (!room_.storey.water.empty()) draw_lake_glass();
            if (room_.lava.right > room_.lava.left && room_.lava.bottom > room_.lava.top) draw_lava();
            if (!room_.windows.all.empty()) draw_windows();
            if (breach_.count) draw_breach(*paper_, breach_, passages);
            ++lighting_row_;
            return true;
        }
        if (passage_ < room_.doorways.size()) {
            draw_passage(room_.doorways[passage_++], passages);
            return true;
        }
        // Clear all alpha bytes to 0xff before upload.
        for (int y = 0; y < rows_; ++y) {
            uint32_t* crow = colour_row(y);
            for (int x = 0; x < width_; ++x) crow[x] |= 0xff000000u;
        }
        std::vector<std::unique_ptr<float[]>>().swap(depth_);
        std::vector<Tree>().swap(trees_);
        std::vector<Picture>().swap(plants_);
        return false;
    }

    void upload_and_release(Graphics& graphics, int texture) {
        for (int y = 0; y < rows_; y += kBand) {
            const int count = std::min(kBand, rows_ - y);
            auto& band = colours_[static_cast<size_t>(y / kBand)];
            graphics.fill_texture(texture, y, count, band.get());
            band.reset();
        }
        std::vector<std::unique_ptr<uint32_t[]>>().swap(colours_);
    }

private:
    uint32_t* colour_row(int y) { return colours_[static_cast<size_t>(y / kBand)].get() + static_cast<size_t>(y % kBand) * static_cast<size_t>(width_); }
    float* depth_row(int y) { return depth_[static_cast<size_t>(y / kBand)].get() + static_cast<size_t>(y % kBand) * static_cast<size_t>(width_); }

    Sample project(float x, float y, float z) const {
        const float toward = eye_.z / std::max(eye_.z - z, 1.0f);
        return {eye_.x + (x - eye_.x) * toward - left_, (eye_.y + (y - eye_.y) * toward - top_) * kPitch, z, 0, 0, 0, 0, 0};
    }

    void include(Area& area, const Sample& point) const {
        const int x = static_cast<int>(std::floor(point.x)), y = static_cast<int>(std::floor(point.y));
        const int right = std::clamp(std::max(area.x + area.width, x + 2), 0, width_);
        const int bottom = std::clamp(std::max(area.y + area.height, y + 2), 0, rows_);
        area.x = std::clamp(std::min(area.width ? area.x : width_, x - 1), 0, width_);
        area.y = std::clamp(std::min(area.height ? area.y : rows_, y - 1), 0, rows_);
        area.width = right - area.x;
        area.height = bottom - area.y;
    }

    void capture(PassagePicture& part, PassagePicture::State state) {
        const Area& a = part.area;
        auto& pixels = part.pixels[state];
        pixels.resize(static_cast<size_t>(a.width * a.height));
        for (int y = 0; y < a.height; ++y) {
            const uint32_t* row = colour_row(a.y + y) + a.x;
            for (int x = 0; x < a.width; ++x) pixels[static_cast<size_t>(y * a.width + x)] = row[x] | 0xff000000u;
        }
    }

    void rampart_face(const Corner* quad) {
        if (quad->u < Props::kOnCanvas + Atlas::kRampart || quad->v < Atlas::kRoofsTop || quad->v >= Atlas::kCells) return;
        face(quad, false, Props::kOnCanvas + Atlas::kRampart, Atlas::kRoofsTop, false);
    }

    void draw_breach(const RoomPicture& page, Props::Range breach, std::vector<PassagePicture>& passages) {
        PassagePicture part;
        const auto quad_at = [&](uint32_t i) { return room_.props.quad_at((breach.first + i) * 4); };
        for (uint32_t i = 0; i < breach.count; ++i) {
            const auto* quad = quad_at(i);
            for (int j = 0; j < 4; ++j) include(part.area, project(quad[j].x, quad[j].y, quad[j].z));
        }
        if (!part.area.width || !part.area.height) return;
        capture(part, PassagePicture::kWall);
        page_ = &page;
        for (uint32_t i = 0; i < breach.count; ++i) rampart_face(quad_at(i));
        page_ = nullptr;
        capture(part, PassagePicture::kOpen);
        part.shown = PassagePicture::kOpen;
        passages.push_back(std::move(part));
    }

    size_t group_stride() const { return static_cast<size_t>(room_.props.rows) * Props::kGroups; }

    size_t plants_end() const {
        const auto& props = room_.props;
        const size_t stride = group_stride();
        return props.rows && props.starts.size() > stride ? static_cast<size_t>(props.starts[stride]) * 4 : 0;
    }

    size_t bodies_end() const {
        const auto& props = room_.props;
        const size_t stride = group_stride();
        return props.rows && props.starts.size() > 2 * stride ? static_cast<size_t>(props.starts[2 * stride]) * 4 : props.corner_count();
    }

    size_t wood_end() const {
        const auto& props = room_.props;
        const size_t stride = group_stride();
        return props.rows && props.starts.size() > 3 * stride ? static_cast<size_t>(props.starts[3 * stride]) * 4 : props.corner_count();
    }

    void setup_lighting() {
        mood_ = rain_ ? mood_of_the_rain()
                      : room_.is_house && room_.floor == 6 ? mood_of_a_house()
                      : room_.snows ? mood_of_the_winter()
                      : mood_of(room_.floor);
        if (room_.hall) mood_ = room_.hall->in(mood_);
        const Mood raw_mood = mood_;
        wlight_ = light_through(room_.windows);
        opening_ = opening_through(room_.windows);
        sun_info_ = room_.snows && room_.place.is_outdoors ? Lighting::kWinter : Lighting::sun_on(room_.floor, rain_);
        if (opening_ && room_.hall && room_.hall->windows == RoomWindow::kLake) {
            const bool narrow = room_.right - room_.left <= 320.0;
            mood_.key = mood_.key * (narrow ? 0.78f : 0.90f);
            mood_.ambient = mood_.ambient * (narrow ? 0.74f : 0.86f);
        }
        if (room_.relief.meadow) {
            mood_.key = mood_.key * 0.52f;
        }
        if (!dark_) {
            mood_.ambient = mood_.ambient * wlight_.around;
        } else {
            // In dark rooms MiniatureLight dims the room and provides dynamic torch/lantern pools; keep baked base clean and readable.
            mood_.ambient = {0.42f, 0.42f, 0.44f};
            mood_.key = {0.50f, 0.50f, 0.52f};
            mood_.exposure = 1.0f;
            mood_.panes = 0.0f;
        }
        // Setup projected sunlight (exact mirror of Lighting::find_light).
        if (!dark_ && !rain_ && room_.relief.walls && !room_.relief.meadow && !room_.windows.all.empty()) {
            const float cx = left_ + static_cast<float>(width_) * 0.5f;
            const float cy = top_ + static_cast<float>(rows_) / (2.0f * kPitch);
            const Rectangle bounds{static_cast<float>(room_.left), static_cast<float>(room_.top),
                                   static_cast<float>(room_.right), static_cast<float>(room_.bottom)};
            const float pool = mixf(mood_.pool * wlight_.pool, 1.0f, room_.windows.is_soft ? 0.37f : 0.0f);
            sun_ = sunlight_of(room_.windows, bounds, pool, cx, cy);
            below_ = sunlight_below(room_.windows, cx, cy);
            if (opening_) {
                sun_rgb_ = wlight_.hue * wlight_.strong;
                if (raw_mood.panes > 0.0f && below_.has_sun()) {
                    Colour b = both(raw_mood.sun * raw_mood.panes, mood_.key);
                    if (room_.hall && room_.hall->windows == RoomWindow::kLake) {
                        const bool overlap = room_.right - room_.left > 320.0;
                        const float white = (overlap ? 1.65f : 1.20f) * luma(b);
                        below_rgb_ = {white, white, white};
                    } else {
                        below_rgb_ = b;
                    }
                }
            } else if (raw_mood.panes > 0.0f) {
                sun_rgb_ = both(both(mood_.key, mood_.sun), wlight_.hue) * (raw_mood.panes * wlight_.strong);
            }
            if (sun_.has_sun()) {
                const float len = std::sqrt(sun_.across * sun_.across + sun_.down * sun_.down + 1.0f);
                sun_way_[0] = -sun_.across / len;
                sun_way_[1] = -sun_.down / len;
                sun_way_[2] = 1.0f / len;
                for (int i = 0; i < sun_.count; ++i) {
                    const RoomWindow& w = sun_.panes[i].window;
                    if (w.style == RoomWindow::kStained || w.style == RoomWindow::kLake) {
                        const double axis = w.side == WallFrame::kNorth ? w.middle.x : w.middle.y;
                        sun_.panes[i].daylight = LakeLife::clear(axis);
                    }
                }
            }
            if (below_.has_sun()) {
                const float len = std::sqrt(below_.across * below_.across + below_.down * below_.down + 1.0f);
                below_way_[0] = -below_.across / len;
                below_way_[1] = -below_.down / len;
                below_way_[2] = 1.0f / len;
                for (int i = 0; i < below_.count; ++i) {
                    const RoomWindow& w = below_.panes[i].window;
                    const double axis = w.side == WallFrame::kNorth ? w.middle.x : w.middle.y;
                    below_.panes[i].daylight = LakeLife::clear(axis);
                }
            }
        }
        // Cast-shadow slant direction (aligns with window light when present, else sun_info_).
        if (!dark_ && !rain_) {
            if (sun_.has_sun() && (std::fabs(sun_.across) + std::fabs(sun_.down) > 0.05f)) {
                shadow_dx_ = std::clamp(sun_.across * 0.50f, -0.65f, 0.65f);
                shadow_dy_ = std::clamp(sun_.down * 0.50f, -0.55f, 0.65f);
            } else if (room_.relief.walls && !room_.relief.meadow) {
                shadow_dx_ = 0.34f;
                shadow_dy_ = 0.24f;
            } else {
                shadow_dx_ = std::clamp(sun_info_.fall.across * 0.72f, -0.75f, 0.75f);
                shadow_dy_ = std::clamp(sun_info_.fall.down * 0.72f, -0.55f, 0.65f);
            }
        }
        // Precompute base level light (for deferred albedo recovery).
        const float kdot = std::max(sun_info_.from[2], 0.0f);
        const Colour lvl = limited_light(mood_.ambient + mood_.key * kdot);
        base_level_luma_ = std::max(luma(lvl), 0.35f);
    }

    Colour limited_light(const Colour& c) const {
        const float top = std::max({c.red, c.green, c.blue});
        const float scale = mood_.exposure / (1.0f + 0.72f * std::max(top - 1.0f, 0.0f));
        return c * scale;
    }

    // Shared Mood + KeyFrom + Dusk directional lighting for surfaces (before deferred cast shadow & sunlight).
    Colour surface_light(float nx, float ny, float nz, float open, bool wall_top, bool upright_boost) const {
        const float oc = clamp01(open);
        const float crev = (1.0f - oc) * (1.0f - oc);
        const Colour dusk_mix = mixc({1.0f, 1.0f, 1.0f}, mood_.dusk, crev * 0.75f);
        const float upright = 1.0f - smoothstep(0.85f, 0.97f, nz);
        const float wall_lift = std::min(1.0f + std::max(mood_.walls - 1.0f, 0.0f) * 0.42f, 2.15f);
        const float raised = upright_boost ? mixf(1.0f, 1.18f * wall_lift, upright) : 1.0f;
        float amb_mul = oc * raised;
        float key_mul = mixf(oc, 1.0f, 0.5f);
        if (wall_top) {
            amb_mul *= 0.45f;
            key_mul *= 0.25f + 0.30f * upright;
        }
        const float ndl = std::max(nx * sun_info_.from[0] + ny * sun_info_.from[1] + nz * sun_info_.from[2], 0.0f);
        const float back = std::max(ny, 0.0f) * sun_info_.back;
        const Colour amb = both(mood_.ambient, dusk_mix) * amb_mul;
        const Colour key = mood_.key * ((ndl + back) * key_mul);
        Colour total = limited_light(amb + key);
        // Scale by 0.94 to match desktop exposure while leaving headroom before deferred sunlight + shoulder().
        return total * 0.94f;
    }

    void build_palettes() {
        float colours[kPlantColours * kColoursOfPlant * 4] = {};
        for (int i = 0; i < kPlantColours * kColoursOfPlant; ++i) {
            std::copy(std::begin(kPlantPalette[i]), std::end(kPlantPalette[i]), colours + i * 4);
            colours[i * 4 + 3] = kPlantWidths[i / kColoursOfPlant];
        }
        const Flora& flora = flora_of(room_.floor);
        for (const Flora::Tint& tint : flora.tints) {
            for (int i = 0; i < kColoursOfPlant && tint.width > 0; ++i) {
                float* const to = colours + (tint.colours * kColoursOfPlant + i) * 4;
                std::copy(std::begin(tint.shades[i]), std::end(tint.shades[i]), to);
                to[3] = tint.width;
            }
        }
        for (int plant = 0; plant < kPlantColours && flora.calm > 0; ++plant) calm_down_plant(colours + plant * kColoursOfPlant * 4, flora.calm);
        colour_season(room_.season, colours);
        for (int i = 0; i < 3 && room_.snows; ++i) {
            std::copy(std::begin(kSnowOnLeaves[i]), std::end(kSnowOnLeaves[i]), colours + (kWhiteColours * kColoursOfPlant + i) * 4);
        }
        constexpr Family kBlossoms{0.5f, 1.15f, 1}, kOthers{0.65f, 1.15f, 1};
        for (int i = 0; i < kPlantColours * kColoursOfPlant; ++i) {
            const int plant = i / kColoursOfPlant;
            const bool blooms = plant == kPinkColours || plant == kRedColours || plant == kYellowColours || plant == kVioletColours || plant == kWhiteColours;
            const float* from = colours + i * 4;
            const Colour there = toned(tone_, {from[0], from[1], from[2]}, blooms ? kBlossoms : kOthers);
            plant_palette_[i][0] = there.red;
            plant_palette_[i][1] = there.green;
            plant_palette_[i][2] = there.blue;
        }
        constexpr struct {
            Colour colour;
            Matter::Kind like;
        } kWood[] = {{{0.228f, 0.160f, 0.108f}, Matter::kWood}, {{0.700f, 0.495f, 0.297f}, Matter::kWood}, {{0.985f, 0.778f, 0.495f}, Matter::kWood},
                     {{0.275f, 0.375f, 0.135f}, Matter::kLeaves}, {{0.150f, 0.118f, 0.092f}, Matter::kWood}, {{0.560f, 0.610f, 0.500f}, Matter::kWood}};
        constexpr Colour kSnow{0.84f, 0.80f, 0.68f};
        for (size_t i = 0; i < std::size(kWood); ++i) {
            const Colour there = room_.snows && kWood[i].like == Matter::kLeaves ? kSnow : toned(tone_, kWood[i].colour, kWood[i].like);
            wood_palette_[i][0] = there.red;
            wood_palette_[i][1] = there.green;
            wood_palette_[i][2] = there.blue;
        }
    }

    void tone_page(RoomPicture& page) const {
        constexpr float kInv = 1.0f / 255.0f;
        for (size_t y = 0; y < page.colours.rows; ++y) {
            uint32_t* const row = page.colours.row(y);
            for (size_t x = 0; x < page.colours.stride; ++x) {
                uint32_t& pixel = row[x];
                if (!(pixel >> 24)) continue;
                const Colour there = toned(tone_, {static_cast<float>(pixel & 255u) * kInv, static_cast<float>((pixel >> 8) & 255u) * kInv,
                                                   static_cast<float>((pixel >> 16) & 255u) * kInv});
                pixel = (pixel & 0xff000000u) | (pack_rgb(there.red, there.green, there.blue) & 0x00ffffffu);
            }
        }
    }

    // Outdoor cliff tops & rocks (e.g. Village snowy/grassy cliffs) skipped by kStones when room_.relief.meadow is true.
    void draw_meadow_roofs() {
        ensure_buffers();
        page_ = nullptr;
        leaves_ = nullptr;
        for (const auto& place : room_.relief.parts) {
            if (place.above) continue;
            for (size_t i = place.first; i < place.first + place.count; ++i) {
                const Corner* quad = room_.relief.quad_at(i * 4);
                const int kind = static_cast<int>(std::floor((quad->u + 16384.0f) / Relief::kBeside));
                if (!(kind < 8 && (kind & 1))) continue;
                const bool plain = (kind / 2) >= 2;
                const float matter = std::floor((quad->v + 1024.0f) / Relief::kMatter);
                const float dx = quad->u - static_cast<float>(kind) * Relief::kBeside;
                const float dy = quad->v - matter * Relief::kMatter;
                // Average face normal for albedo choice (matches relief_shaders.h picture()).
                float nz = 0;
                for (int k = 0; k < 4; ++k) {
                    const float ax = (static_cast<float>(quad[k].colour & 255u) - 128.0f) * (1.0f / 127.0f);
                    const float ay = (static_cast<float>((quad[k].colour >> 8) & 255u) - 128.0f) * (1.0f / 127.0f);
                    nz += std::sqrt(std::max(1.0f - ax * ax - ay * ay, 0.0f));
                }
                nz *= 0.25f;
                Colour albedo;
                if (plain) {
                    // rock() from relief_shaders.h
                    const float t = dy < 1.0f ? dx : 3.5f;
                    albedo = t < 1.0f ? Colour{0.125f, 0.125f, 0.125f}
                           : t < 2.0f ? Colour{0.188f, 0.220f, 0.188f}
                           : t < 3.0f ? Colour{0.376f, 0.314f, 0.188f}
                           : t < 4.0f ? Colour{0.565f, 0.471f, 0.314f}
                                      : Colour{0.753f, 0.690f, 0.533f};
                    if (room_.snows) {
                        const float lies = smoothstep(0.70f, 0.76f, nz);
                        albedo = mixc(albedo, {0.68f, 0.72f, 0.80f}, lies);
                    }
                } else {
                    Colour turf = room_.snows ? Colour{0.49f, 0.54f, 0.64f} : Colour{0.29f, 0.61f, 0.28f};
                    if (!room_.snows && room_.season.kind == Season::kAutumn) turf = mixc(turf, {0.245f, 0.270f, 0.110f}, room_.season.far);
                    else if (!room_.snows && room_.season.kind == Season::kSpring) turf = mixc(turf, {0.19f, 0.37f, 0.17f}, room_.season.far);
                    albedo = mixc({0.30f, 0.22f, 0.16f}, turf, smoothstep(0.20f, 0.40f, nz));
                }
                if (tone_.much > 0) albedo = toned(tone_, albedo, plain ? Matter::kStone : Matter::kGrass);
                paint_ = pack_rgb(albedo.red, albedo.green, albedo.blue);
                // Pass ground = true (with kTrodden sentinel u) so relief vertices never trigger kIsCard Y-shift.
                face(quad, true, Relief::kTrodden, 0.0f, false);
            }
        }
    }

    // Bake closed/locked 3D door leaves during the Atlas::kOverhead pass so locked doors show their real planks, iron bands and golden keyhole.
    // Project the paving up to the skirting. At a side wall the floor of the way is otherwise only a few samples wide.
    void threshold(const Doorway& dw, PassagePicture& part, PassagePicture::State state) {
        const Door& door = dw.door;
        const auto foot = dw.frame.at(16, Door::kDeep, 0);
        const float ax = static_cast<float>(door.across), ay = static_cast<float>(door.down);
        const float z = static_cast<float>(foot.z);
        const auto at = project(static_cast<float>(foot.x), static_cast<float>(foot.y), z);
        const bool lit = state == PassagePicture::kOpen;
        const float half = static_cast<float>(gate_cut(door.scale()));
        const float end = 12;
        if (state == PassagePicture::kWall) {
            for (float side : {-half, half}) {
                include(part.area, project(static_cast<float>(foot.x) + ay * side - ax * end,
                                           static_cast<float>(foot.y) + ax * side - ay * end, z));
            }
            return;
        }
        if (state == PassagePicture::kDim || dw.look != DoorLook::kFramed || dark_) return;
        const auto& a = part.area;
        const float zoom = (eye_.z - z) / eye_.z;
        const Colour paving = floor_at(foot, door);
        for (int y = a.y; y < a.y + a.height; ++y) {
            auto* row = colour_row(y);
            const float dy = (static_cast<float>(y) + 0.5f - at.y) * zoom / kPitch;
            for (int x = a.x; x < a.x + a.width; ++x) {
                const float dx = (static_cast<float>(x) + 0.5f - at.x) * zoom;
                const float along = std::fabs(ay * dx + ax * dy), into = -ax * dx - ay * dy;
                if (along > half || into < 0 || into > end || depth_row(y)[x] > z + 4.5f) continue;
                const float trim = smoothstep(0, 3, half - along);
                const uint32_t ink = row[x];
                const Colour before{static_cast<float>(ink & 255) / 255, static_cast<float>(ink >> 8 & 255) / 255, static_cast<float>(ink >> 16 & 255) / 255};
                const float glint = 1 - smoothstep(0, 2.5f, into);
                const float light = lit ? (dw.frame.is_low() ? 1.05f : 0.74f) : 0.16f;
                const Colour sill = paving * (light + 0.55f * glint) + Colour{0.20f, 0.17f, 0.12f} * glint;
                const Colour there = mixc(before, sill, trim * (1 - smoothstep(2, lit ? end : 4, into)));
                row[x] = pack_rgb(there.red, there.green, there.blue);
            }
        }
    }

    // Follow the same ray as the way shader, from the eye through the cut in the wall to the paving or either jamb.
    void draw_way(const Doorway& dw, const Sample& a, const Sample& b, const Sample& c, bool lit) {
        const EdgeSetup e = setup_triangle(a, b, c, width_, rows_);
        if (!e.valid) return;
        const Door& door = dw.door;
        const auto foot = dw.frame.at(16, Door::kDeep, 0);
        const float side = static_cast<float>(door.across ? door.y : door.x);
        const float out = static_cast<float>(foot.x * door.across + foot.y * door.down);
        const float floor = static_cast<float>(foot.z);
        const float eye_out = static_cast<float>(door.across) * eye_.x + static_cast<float>(door.down) * eye_.y;
        const float eye_along = door.across ? eye_.y : eye_.x;
        const float end = std::max(4.0f, static_cast<float>(dw.lintel.out - out + (dw.lintel.out - eye_out) *
                                        (dw.lintel.up - floor) / std::max(1.0, eye_.z - dw.lintel.up)));
        const Rectangle cut = DoorOpening::bounds(dw, false);
        const bool stairs = dw.look == DoorLook::kExit || (door.status == Door::kEntrance && dw.look == DoorLook::kFramed);
        const float falls = stairs ? 0.5f : 0;
        const uint32_t stone = wall_colour(dw.kind, 2);
        const Colour wall{static_cast<float>(stone >> 16 & 255) / 255, static_cast<float>(stone >> 8 & 255) / 255, static_cast<float>(stone & 255) / 255};
        const Colour paving = floor_at(foot, door);
        for (int y = e.y0; y < e.y1; ++y) {
            const float dx = static_cast<float>(e.x0) + 0.5f - a.x, dy = static_cast<float>(y) + 0.5f - a.y;
            float s = dx * e.ds_dx + dy * e.ds_dy, t = dx * e.dt_dx + dy * e.dt_dy;
            int first = 0, last = 0;
            if (!span_of(e, s, t, first, last)) continue;
            s += static_cast<float>(first - e.x0) * e.ds_dx;
            t += static_cast<float>(first - e.x0) * e.dt_dx;
            auto* heights = depth_row(y);
            auto* pixels = colour_row(y);
            for (int x = first; x <= last; ++x, s += e.ds_dx, t += e.dt_dx) {
                const float z = a.z + (b.z - a.z) * s + (c.z - a.z) * t;
                if (heights[x] > z + (dw.is_turned() ? 4.65f : 2.4f)) continue;  // leave the relief of the posts and beam in front
                const float along = a.u + (b.u - a.u) * s + (c.u - a.u) * t;
                const float from = a.v + (b.v - a.v) * s + (c.v - a.v) * t;
                const float turn = side + along - eye_along, leads = from - eye_out;
                const float to_floor = (floor - falls * (from - out) - z) / std::min(z - eye_.z + falls * leads, -0.001f);
                const float to_side = ((turn < 0 ? cut.left : cut.right) - along) / (turn < 0 ? turn - 0.001f : turn + 0.001f);
                const float distance = std::min(to_floor, to_side);
                const float deep = std::max(from - out + leads * distance, 0.0f);
                const float across = along + turn * distance;
                const bool ground = to_floor < to_side;
                const float corner = ground ? std::min(across - cut.left, cut.right - across) : z - floor + (z - eye_.z) * distance;
                const float open = 0.45f + 0.55f * smoothstep(0, 5, corner);
                const float part = clamp01(deep / end), row = lit ? part : 1 - part;
                const float shade = mixf(0.11f, 0.24f, smoothstep(0.48f, 0.64f, row)) + smoothstep(0.83f, 0.92f, row) * (ground ? 1.0f : 0.4f);
                // Keep the near sill in shade. Only a visibly lit room can send light back along its paving.
                const float sill = lit && ground ? mixf(dw.frame.is_low() ? 0.92f : 0.59f, 1.24f, smoothstep(0, 1, part)) : 0;
                Colour colour = (ground ? paving : wall) * (std::max(shade, sill) * open);
                if (lit && !ground) colour = mixc(colour, paving * (0.32f + 0.6f * part), 0.72f);
                if (stairs && ground) {
                    const bool ahead = door.down > 0;
                    const bool right = (door.down > door.across) != (door.status == Door::kEntrance);
                    const float u = (right ? cut.right - across : across - cut.left) + (ahead ? 14.0f : 1.0f);
                    const float v = deep + (ahead ? 0.0f : 1.5f), turns = ahead ? 0.11f : 0.42f;
                    const float step = std::atan2(v, u) / turns;
                    const float edge = smoothstep(0.72f, 0.90f, fractf(step));
                    colour = wall * ((0.40f + 0.60f * smoothstep(0.05f, 0.45f, fractf(step)) + edge * 0.7f) *
                                     std::exp2((ahead ? -0.2f : -0.8f) * std::floor(step)));
                }
                pixels[x] = pack_rgb(colour.red, colour.green, colour.blue);
                // The wall behind a leaf has been cut away, including its depth.
                heights[x] = -10000.0f;
            }
        }
    }

    Colour floor_at(const WallFrame::Place& foot, const Door& door) {
        // The first two tiles include the dark skirting. Sample the doorway's own floor just beyond it.
        const auto sample = project(static_cast<float>(foot.x - 19 * door.across), static_cast<float>(foot.y - 19 * door.down), static_cast<float>(foot.z));
        const int x = std::clamp(static_cast<int>(sample.x), 1, width_ - 2), y = std::clamp(static_cast<int>(sample.y), 1, rows_ - 2);
        Colour paving{};
        for (int j = -1; j <= 1; ++j) {
            for (int i = -1; i <= 1; ++i) {
                const uint32_t ink = colour_row(y + j)[x + i];
                paving = paving + Colour{static_cast<float>(ink & 255), static_cast<float>(ink >> 8 & 255), static_cast<float>(ink >> 16 & 255)};
            }
        }
        return paving * (1.0f / (9 * 255));
    }

    void draw_leaf(const Doorway& dw, const std::vector<Corner>& corners, bool locked) {
        // The game normally paints only the current leaf. Read its other variant from those same eight tiles.
        RoomPicture leaf;
        leaf.colours.assign_rows(32, 32, 0);
        leaf.tones.assign_rows(32, 32, OwnTones::kSame);
        const int columns = dw.is_turned() ? 2 : 4;
        const int left = dw.frame.side() == WallFrame::kWest ? kTile : 0;
        const int top = dw.frame.side() == WallFrame::kNorth ? kTile : 0;
        for (int i = 0; i < 8; ++i) {
            const int column = i % columns, row = i / columns;
            const auto tile = static_cast<uint32_t>(DoorOpening::leaf_tile(dw, locked, column, row));
            for (int y = 0; y < kTile; ++y) {
                auto* to = leaf.colours.row(static_cast<size_t>(top + row * kTile + y)) + left + column * kTile;
                for (int x = 0; x < kTile; ++x) to[x] = rooms_.pictures().pixel(tile, x, y);
            }
        }
        page_ = &leaf;
        page_stride_ = page_height_ = 32;
        origin_x_ = static_cast<float>(dw.door.x);
        origin_y_ = static_cast<float>(dw.door.y);
        for (size_t i = 0; i + 3 < corners.size(); i += 4) {
            const Corner* q = &corners[i];
            const auto m = static_cast<Matter::Kind>(q->colour >> 24 & 31);
            if (m == Matter::kShade) continue;
            if (StoreyColour::is_known(*q)) {
                page_ = nullptr;
                solid(q, StoreyColour::of(*q));
                page_ = &leaf;
            } else {
                const bool told = WoodGrain::is_told(*q);
                const Corner bare = told ? WoodGrain::without(*q) : *q;
                const float v_off = std::floor(bare.v / static_cast<float>(Modeller::kPlain)) * static_cast<float>(Modeller::kPlain);
                // Keep the bevel of the keyhole legible on a side wall where the lock is only a few pixels wide.
                solid_gain_ = m == Matter::kGold ? 2.65f : m == Matter::kWood ? 0.68f : 1.0f;
                solid_lit_ = m == Matter::kGold ? 0.85f : 0;
                face(q, false, 0, v_off, told);
                solid_gain_ = 1;
                solid_lit_ = 0;
            }
        }
        page_ = nullptr;
    }

    void draw_passage(const Doorway& dw, std::vector<PassagePicture>& passages) {
        if (!dw.on_wall) return;
        PassagePicture part;
        part.id = dw.door.id;
        const Rectangle cut = DoorOpening::bounds(dw, false);
        Sample points[4];
        for (int i = 0; i < 4; ++i) {
            const auto p = dw.frame.at(i % 2 ? cut.right : cut.left, i / 2 ? cut.bottom : cut.top, 0);
            auto& sample = points[i];
            sample = project(static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z));
            sample.u = static_cast<float>(dw.door.aside_of(p.x, p.y));
            sample.v = static_cast<float>(p.x * dw.door.across + p.y * dw.door.down);
            include(part.area, sample);
        }
        if (!part.area.width || !part.area.height) return;
        threshold(dw, part, PassagePicture::kWall);
        const bool framed = dw.look == DoorLook::kFramed;
        std::vector<Corner> shutter, lock;
        if (framed) {
            ModelSpace space = leaf_space(dw.frame);
            if (dw.door.gate) space = space.sized({16, DoorLeaf::kHigh, 1.6}, dw.door.scale());
            for (auto* corners : {&shutter, &lock}) {
                Modeller model(space, false, *corners);
                build_door_leaf(model, {dw.kind, corners == &lock ? DoorLeaf::kLocked : DoorLeaf::kShutter, dw.frame.looks()});
                for (const auto& q : *corners) include(part.area, project(q.x, q.y, q.z));
            }
        }
        const Area& a = part.area;
        std::vector<float> depth(static_cast<size_t>(a.width * a.height));
        for (int y = 0; y < a.height; ++y) std::copy_n(depth_row(a.y + y) + a.x, a.width, depth.data() + y * a.width);
        capture(part, PassagePicture::kWall);
        const auto restore = [&] {
            for (int y = 0; y < a.height; ++y) {
                std::copy_n(depth.data() + y * a.width, a.width, depth_row(a.y + y) + a.x);
                std::copy_n(part.pixels[PassagePicture::kWall].data() + y * a.width, a.width, colour_row(a.y + y) + a.x);
            }
        };
        for (auto state : {PassagePicture::kOpen, PassagePicture::kDim, PassagePicture::kShut, PassagePicture::kLocked}) {
            if (!framed && state >= PassagePicture::kShut) break;
            draw_way(dw, points[0], points[1], points[3], state == PassagePicture::kOpen);
            draw_way(dw, points[3], points[2], points[0], state == PassagePicture::kOpen);
            if (state >= PassagePicture::kShut) draw_leaf(dw, state == PassagePicture::kLocked ? lock : shutter, state == PassagePicture::kLocked);
            threshold(dw, part, state);
            capture(part, state);
            restore();
        }
        passages.push_back(std::move(part));
    }

    // Bake 3D wall sconce plates, brackets, iron bowls and ember beds for ALL oWallLight instances in this room (awake and asleep).
    void draw_wall_lights() {
        if (wall_light_obj_ < 0) return;
        std::vector<Corner> corners;
        const auto bake_one = [&](Instance& instance) {
            if (!instance.visible || instance.image_alpha <= 0.05f) return;
            const auto* const own = world_.layers.find(instance.lies_on);
            if (!own) return;
            Stand stand;
            if (!things_.find_stand(instance, *own, stand) || !stand.hung || !stand.hung->is_light()) return;
            const Things::Size sz = things_.size_of(instance);
            WallFrame frame;
            if (rooms_.find_hung(*stand.hung, instance.x - sz.left, instance.y - sz.top, frame) != &room_) return;
            corners.clear();
            stand.hung->add_faces(frame, stand.hung->shape_of(frame, room_.relief.wall_kind), false, corners);
            for (size_t i = 0; i + 3 < corners.size(); i += 4) {
                const Corner* q = &corners[i];
                const auto matter = static_cast<Matter::Kind>(q->colour >> 24 & 31);
                if (matter == Matter::kShade) continue;
                if (matter == Matter::kFire) {
                    // Glowing coals inside the iron bowl (kCoals / kBurning).
                    paint_ = pack_rgb(0.96f, 0.44f, 0.10f);
                    draw_emissive_quad(q);
                } else if (StoreyColour::is_known(*q)) {
                    solid(q, StoreyColour::of(*q), true);
                } else {
                    const StoreyColour fallback = matter == Matter::kIron ? StoreyColour{0.42, 0.43, 0.48, 0} : StoreyColour{0.48, 0.44, 0.40, 0};
                    solid(q, fallback, false);
                }
            }
        };
        world_.lists.each_awake(wall_light_obj_, bake_one);
        world_.lists.each_asleep([&](Instance& instance) {
            if (world_.lists.is_a(instance.object, wall_light_obj_)) bake_one(instance);
        });
    }

    void draw_emissive_quad(const Corner* quad) {
        Sample points[4];
        float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
        for (size_t i = 0; i < 4; ++i) {
            const auto& p = quad[i];
            const float toward = eye_.z / std::max(eye_.z - p.z, 1.0f);
            const float x = eye_.x + (p.x - eye_.x) * toward - left_;
            const float y = (eye_.y + (p.y - eye_.y) * toward - top_) * kPitch;
            points[i] = {x, y, p.z, 0, 0, 1.0f, 1.0f, 1.0f};
            min_x = std::min(min_x, x);
            max_x = std::max(max_x, x);
            min_y = std::min(min_y, y);
            max_y = std::max(max_y, y);
        }
        if (max_x < 0 || min_x >= static_cast<float>(width_) || max_y < 0 || min_y >= static_cast<float>(rows_)) return;
        flags_ = kFlagWritten | kFlagNoShadow;
        fill_solid(points[0], points[1], points[2]);
        fill_solid(points[2], points[3], points[0]);
    }

    uint32_t wood_colour(const Corner& first) const {
        const WoodKind kind = kind_of_wood(first);
        const float up = static_cast<float>((first.colour >> 16) & 255u) * (1.0f / 255.0f);
        float rgb[3];
        if (kind == WoodKind::kCut) {
            std::copy_n(wood_palette_[2], 3, rgb);
        } else if (kind == WoodKind::kSoil) {
            std::copy_n(wood_palette_[4], 3, rgb);
        } else if (kind == WoodKind::kFungus) {
            std::copy_n(wood_palette_[5], 3, rgb);
        } else if (kind == WoodKind::kDark) {
            for (int c = 0; c < 3; ++c) rgb[c] = wood_palette_[0][c] * 0.45f;
        } else if (kind == WoodKind::kBlade) {
            rgb[0] = 0.24f, rgb[1] = 0.50f, rgb[2] = 0.20f;
        } else {
            const float moss = static_cast<float>((static_cast<uint32_t>(first.u) >> 20) & 15u) * (0.55f / 15.0f);
            const float tone = 0.30f + 0.55f * up;
            for (int c = 0; c < 3; ++c) {
                const float bark = wood_palette_[0][c] + (wood_palette_[1][c] - wood_palette_[0][c]) * tone;
                rgb[c] = bark + (wood_palette_[3][c] - bark) * moss;
            }
        }
        const float shade = 0.55f + 0.45f * up;
        return pack_rgb(rgb[0] * shade, rgb[1] * shade, rgb[2] * shade);
    }

    // PlantPage projects each variety once. Here the nets can sample the same trees with a
    // small buffer that holds only the varieties visible in this room.
    struct Leaves {
        int width = 0, height = 0;
        std::vector<uint32_t> ink;
    };
    void grow(const std::vector<Corner>& corners, const Tree& tree, PlantPicture picture, Leaves& leaves) {
        const PlantSight sight;
        const auto& cell = kPlantCells[picture];
        leaves.width = cell.width;
        leaves.height = cell.height;
        leaves.ink.assign(static_cast<size_t>(cell.width * cell.height), 0);
        std::vector<float> depths(leaves.ink.size(), -10000.0f);
        const float left = static_cast<float>(tree.middle) - static_cast<float>(cell.width) / 2.0f;
        const float top = static_cast<float>(above_middle(tree, picture, sight));
        const float cosine = static_cast<float>(sight.cosine), sine = static_cast<float>(sight.sine);
        for (size_t i = 0; i + 3 < corners.size(); i += 4) {
            const auto& first = corners[i];
            uint32_t ink = 0;
            if (is_wood(first)) {
                if (kind_of_wood(first) == WoodKind::kPlain) continue;
                ink = wood_colour(first);
            } else {
                const auto kind = static_cast<PlantShape>(first.colour >> 24 & 7);
                const auto which = static_cast<unsigned>(first.colour >> 27) % kPlantColours;
                const float* s0 = plant_palette_[which * kColoursOfPlant];
                const float* s1 = plant_palette_[which * kColoursOfPlant + 1];
                const float* s2 = plant_palette_[which * kColoursOfPlant + 2];
                const float shine = static_cast<float>((static_cast<int>(first.u) >> 7) & 63) * (1.0f / 63.0f);
                const float up = static_cast<float>((first.colour >> 16) & 255u) * (1.0f / 255.0f);
                if (kind == PlantShape::kHollow) {
                    ink = pack_rgb(s0[0] * 0.48f, s0[1] * 0.48f, s0[2] * 0.48f);
                } else {
                    const float light = clamp01(0.65f * up + 0.55f * shine - 0.22f);
                    const float shade = 0.62f + 0.38f * up;
                    float rgb[3];
                    if (light < 0.5f) {
                        const float k = light * 2.0f;
                        for (int c = 0; c < 3; ++c) rgb[c] = (s0[c] + (s1[c] - s0[c]) * k) * shade;
                    } else {
                        const float k = (light - 0.5f) * 2.0f;
                        for (int c = 0; c < 3; ++c) rgb[c] = (s1[c] + (s2[c] - s1[c]) * k) * shade;
                    }
                    ink = pack_rgb(rgb[0], rgb[1], rgb[2]);
                }
            }
            Sample points[4];
            for (int j = 0; j < 4; ++j) {
                const auto& p = corners[i + static_cast<size_t>(j)];
                points[j] = {p.x - left, top + p.y * cosine - p.z * sine, p.y * sine + p.z * cosine, 0, 0, 1.0f, 1.0f, 1.0f};
            }
            fill_flat(points[0], points[1], points[2], ink, leaves.ink, depths, cell.width, cell.height);
            fill_flat(points[2], points[3], points[0], ink, leaves.ink, depths, cell.width, cell.height);
        }
    }

    void draw_wood(size_t first, size_t stop) {
        leaves_ = nullptr;
        for (size_t i = first; i + 3 < stop; i += 4) {
            const auto* quad = room_.props.quad_at(i);
            if (!is_wood(*quad) || kind_of_wood(*quad) == WoodKind::kPlain) continue;
            paint_ = wood_colour(*quad);
            const float high = is_aloft(*quad) ? static_cast<float>(WoodCorner::kAloft) : 0.0f;
            Sample points[4];
            float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
            float avg_nx = 0, avg_ny = 0, avg_nz = 0;
            for (size_t j = 0; j < 4; ++j) {
                const auto& p = quad[j];
                const float px = p.x + lean_.x * high, py = p.y + lean_.y * high, pz = p.z + lean_.z * high;
                const float across = (static_cast<float>(p.colour & 255u) - 128.0f) * (1.0f / 127.0f);
                const float along = (static_cast<float>((p.colour >> 8) & 255u) - 128.0f) * (1.0f / 127.0f);
                const float nz = std::sqrt(std::max(1.0f - across * across - along * along, 0.0f));
                const float up = static_cast<float>((p.colour >> 16) & 255u) * (1.0f / 255.0f);
                avg_nx += across; avg_ny += along; avg_nz += nz;
                const float toward = eye_.z / std::max(eye_.z - pz, 1.0f);
                const float x = eye_.x + (px - eye_.x) * toward - left_;
                const float y = (eye_.y + (py - eye_.y) * toward - top_) * kPitch;
                const Colour sl = surface_light(across, along, nz, up, false, false);
                points[j] = {x, y, pz, 0, 0, sl.red, sl.green, sl.blue};
                min_x = std::min(min_x, x);
                max_x = std::max(max_x, x);
                min_y = std::min(min_y, y);
                max_y = std::max(max_y, y);
            }
            if (max_x < 0 || min_x >= static_cast<float>(width_) || max_y < 0 || min_y >= static_cast<float>(rows_)) continue;
            flags_ = normal_flags(avg_nx * 0.25f, avg_ny * 0.25f, avg_nz * 0.25f, false, false);
            fill_solid(points[0], points[1], points[2]);
            fill_solid(points[2], points[3], points[0]);
        }
    }

    void foliage(size_t stop) {
        const PlantSight sight;
        for (size_t i = 0; i < stop; i += 4) {
            const auto* quad = room_.props.quad_at(i);
            if (quad->v < 0) {
                blades(*quad);
                continue;
            }
            if ((quad->colour >> 24 & 7) != static_cast<unsigned>(PlantShape::kPicture) || quad->colour >> 27 >= kPlantPictures) continue;
            const auto picture = static_cast<PlantPicture>(quad->colour >> 27);
            const unsigned variant = static_cast<unsigned>(quad->u) >> 7 & 63;
            auto at = std::find_if(plants_.begin(), plants_.end(), [&](const Picture& p) { return p.picture == picture && p.variant == variant; });
            if (at == plants_.end()) {
                const auto tree = std::find_if(trees_.begin(), trees_.end(), [&](const Tree& t) { return t.picture == picture || (t.has_foot() && t.foot == picture); });
                leaves_ = nullptr;
                if (picture == kHedgePicture) {
                    at = plants_.insert(at, {picture, variant, {}});
                    grow(grow_hedge_picture(static_cast<int>(variant), room_.snows, room_.season), {}, picture, at->leaves);
                } else if (tree != trees_.end()) {
                    at = plants_.insert(at, {picture, variant, {}});
                    Tree small = with_large_leaves(*tree);
                    small.snows = room_.snows;
                    small.season = room_.season;
                    if (small.has_foot() && small.foot == picture && small.trunk > 0) {
                        std::vector<Corner> foot = WoodStock::all().wood(trunk_on_picture(small, static_cast<int>(variant)), sight);
                        if (small.snows) clear_grass(foot);
                        set_bark(foot, small.bark);
                        if (small.kind > Tree::kFlowers) open_top(foot);
                        grow(foot, small, picture, at->leaves);
                    } else if (small.picture == picture) {
                        small.trunk = 0;
                        small.tub = 0;
                        const Plant plant = grow_tree(small, static_cast<int>(variant), sight);
                        grow(plant.crown, small, picture, at->leaves);
                    } else {
                        const Plant plant = grow_tree(small, static_cast<int>(variant), sight);
                        grow(plant.foot, small, picture, at->leaves);
                    }
                } else continue;
            }
            leaves_ = &at->leaves;
            face(quad, false, 0, 0, false);
        }
        leaves_ = nullptr;
    }

    void blades(const Corner& p) {
        const auto size = static_cast<unsigned>(p.u);
        const float h = static_cast<float>(size >> 6 & 127) / 8.0f;
        const float wide = static_cast<float>(size & 63) / 8.0f;
        const float toward = eye_.z / std::max(eye_.z - p.z, 1.0f);
        const float x = eye_.x + (p.x - eye_.x) * toward - left_;
        const float y = (eye_.y + (p.y - eye_.y) * toward - top_) * kPitch;
        if (x + wide < 0 || x - wide >= static_cast<float>(width_) || y < 0 || y - h > static_cast<float>(rows_)) return;
        const float lean = (static_cast<float>(p.colour >> 16 & 255) - 128.0f) / 16.0f;
        const uint32_t shade = (p.colour & 255) / 3;
        const bool flower = (p.colour >> 24 & 7) == MeadowCard::kPetals;
        paint_ = flower ? 0xffb6dbffu : 0xff4c8b24u + shade + ((shade / 2) << 8);
        const float open = static_cast<float>(p.colour >> 8 & 255) * (1.0f / 255.0f);
        const Colour sl = surface_light(0.0f, 0.2f, 0.98f, open, false, false);
        leaves_ = nullptr;
        flags_ = kFlagWritten;
        for (int k = -1; k <= 1; ++k) {
            const float dx = static_cast<float>(k) * wide * 0.44f;
            const Sample a{x + dx - 0.65f, y, p.z + 1, 0, 0, sl.red * 0.72f, sl.green * 0.72f, sl.blue * 0.72f};
            const Sample b{x + dx + 0.65f, y, p.z + 1, 0, 0, sl.red * 0.95f, sl.green * 0.95f, sl.blue * 0.95f};
            const Sample c{x + 2 * dx + lean, y - h * (k ? 0.73f : 1.0f), p.z + h, 0, 0, sl.red * 1.28f, sl.green * 1.28f, sl.blue * 1.28f};
            fill_solid(a, b, c);
        }
    }

    void solid(const Corner* quad, const StoreyColour& colour, bool check_flames = false) {
        const auto matter = static_cast<Matter::Kind>(quad->colour >> 24 & 31);
        if (matter == Matter::kShade) return;
        Colour base{static_cast<float>(colour.red), static_cast<float>(colour.green), static_cast<float>(colour.blue)};
        // StoreyColour allows values up to 2.0 on lit ledges (own_stone); preserve luminance gain when toning.
        const float gain = std::max({base.red, base.green, base.blue, 1.0f});
        Colour there = tone_.much > 0 ? toned(tone_, base * (1.0f / gain), matter) * gain : base;
        if (check_flames && quad->u >= Props::kOnCanvas) {
            // beside_flames() from stone_shaders.h: bright warm stone behind sconce flames.
            const float mark = std::fmod(quad->u - Props::kOnCanvas, static_cast<float>(PaintBox::kField));
            if (std::fabs(mark - 3.0f) < 0.45f) {
                const float much = clamp01(1.25f * mark - 3.25f);
                const float g = luma(there);
                there = mixc(there, {g * 1.15f, g * 0.96f, g * 0.72f}, 0.8f * much) * (1.0f + 1.45f * much);
            }
        }
        // Store base color up to 1.0 and pass any over-1.0 gain through vertex lighting so own_stone highlights stay crisp.
        const float peak = std::max({there.red, there.green, there.blue, 1.0f});
        paint_ = pack_rgb(there.red / peak, there.green / peak, there.blue / peak);
        solid_gain_ = peak;
        solid_lit_ = static_cast<float>(colour.lit);
        face(quad, false, 0, 0, false);
        solid_gain_ = 1.0f;
        solid_lit_ = 0.0f;
    }

    // Specialized rasterizer for WallCourses plain stone quads (drawn.w >= 2, kind in [4, 7]):
    // evaluates shared is_edge(), is_top(), from_above(), hue_of_stone(), worked_stone() joints & pale edges,
    // out_of_pit(), and kSnowOnStone.
    void face_plain(const Corner* quad, int kind, float matter) {
        const bool roof = (kind & 1) != 0;
        const bool in_pit = ((kind / 2) & 1) != 0;
        const float u_off = static_cast<float>(kind) * Relief::kBeside;
        const float v_off = matter * Relief::kMatter;
        float avg_dx = 0.0f, avg_dy = 0.0f, avg_wx = 0.0f, avg_wy = 0.0f, avg_z = 0.0f, avg_nx = 0.0f, avg_ny = 0.0f, avg_nz = 0.0f, avg_open = 0.0f, avg_sy = 0.0f;
        for (int i = 0; i < 4; ++i) {
            const auto& p = quad[i];
            avg_dx += p.u - u_off;
            avg_dy += p.v - v_off;
            avg_wx += p.x;
            avg_wy += p.y;
            avg_z += p.z;
            const float ax = (static_cast<float>(p.colour & 255u) - 128.0f) * (1.0f / 127.0f);
            const float ay = (static_cast<float>((p.colour >> 8) & 255u) - 128.0f) * (1.0f / 127.0f);
            avg_nx += ax;
            avg_ny += ay;
            avg_nz += std::sqrt(std::max(1.0f - ax * ax - ay * ay, 0.0f));
            avg_open += static_cast<float>((p.colour >> 16) & 255u) * (1.0f / 255.0f);
            avg_sy += static_cast<float>((p.colour >> 24) & 255u) * (1.0f / 255.0f);
        }
        avg_dx *= 0.25f; avg_dy *= 0.25f; avg_wx *= 0.25f; avg_wy *= 0.25f; avg_z *= 0.25f;
        avg_nx *= 0.25f; avg_ny *= 0.25f; avg_nz *= 0.25f;
        avg_open *= 0.25f; avg_sy *= 0.25f;

        const float base_x = std::floor(avg_dx), base_y = std::floor(avg_dy);
        const int iu = static_cast<int>(base_x - origin_x_), iv = static_cast<int>(base_y - origin_y_);
        if (static_cast<unsigned>(iu) >= static_cast<unsigned>(page_stride_) || static_cast<unsigned>(iv) >= static_cast<unsigned>(page_height_)) return;
        const uint32_t texel = page_->colours.row(static_cast<size_t>(iv))[iu];
        if (!(texel >> 24)) return;
        const float ptone = static_cast<float>(page_->tones.row(static_cast<size_t>(iv))[iu]) * (1.0f / 128.0f);

        const bool is_edge = std::fabs(avg_sy - 0.46f) < 0.05f;
        const bool is_ledge = roof && std::fabs(base_x - 7.0f) < 0.5f;
        const bool is_row = roof && (std::fabs(base_x - 5.0f) < 1.5f || base_x > 8.0f);
        const bool is_top = roof && !in_pit && (avg_z > 2.0f || avg_z < -2.0f) && !is_edge && !is_ledge && !is_row;
        const float is_pale = std::fabs(base_x - 2.0f) < 0.5f ? 1.0f : 0.0f;

        constexpr float kInv = 1.0f / 255.0f;
        Colour col{static_cast<float>(texel & 255u) * kInv * ptone,
                   static_cast<float>((texel >> 8) & 255u) * kInv * ptone,
                   static_cast<float>((texel >> 16) & 255u) * kInv * ptone};

        // Per-stone hue variation & brick boost (kOnStone / hue_of_stone).
        const float stone_id = std::floor(avg_sy * 255.0f + 0.5f);
        const bool is_stone = avg_sy >= 0.53f && avg_sy <= 0.986f;
        const bool is_brick = !roof && room_.relief.wall_kind >= 0 && avg_sy > 0.53f && avg_sy < 0.71f;
        const float d0 = (fractf(stone_id * 0.6180340f) * 2.0f - 1.0f) * (is_stone ? 1.0f : 0.0f);
        const float d1 = (fractf(stone_id * 0.7548777f) * 2.0f - 1.0f) * (is_stone ? 1.0f : 0.0f);
        const auto ch = [](float whole, float one, float other, float x0, float x1) {
            return whole * (1.0f + one * x0 + other * x1);
        };
        col.red *= ch(variety_.whole[0], variety_.one[0], variety_.other[0], d0, d1);
        col.green *= ch(variety_.whole[1], variety_.one[1], variety_.other[1], d0, d1);
        col.blue *= ch(variety_.whole[2], variety_.one[2], variety_.other[2], d0, d1);
        if (is_brick) col = col * 1.45f;
        if (wall_growth_.much > 0.01f && !is_edge) {
            const float damp = fast_sin(avg_wx * 0.13f + 1.7f * fast_sin(avg_wy * 0.11f + avg_z * 0.09f)) *
                               fast_sin(avg_wy * 0.17f - avg_z * 0.12f + 1.3f * fast_sin(avg_wx * 0.08f));
            const float grown = smoothstep(0.20f, 0.65f, 0.45f * damp + 0.35f) * wall_growth_.much * (roof && variety_.loose > 0.0f ? 0.4f : 1.0f);
            if (grown > 0.01f) {
                const float g = luma(col);
                col = mixc(col, Colour{wall_growth_.red, wall_growth_.green, wall_growth_.blue} * g, grown);
            }
        }

        // Top / edge / crevice tone (kTop / kReliefFull).
        if (roof) {
            const float level = smoothstep(0.85f, 0.97f, avg_nz);
            const float left_there = is_ledge ? 0.75f : is_edge ? 1.45f * avg_open : 0.44f + 0.50f * avg_open;
            col = col * ((1.0f + 0.40f * (1.0f - level) * smoothstep(0.3f, 0.6f, avg_nz)) * left_there);
            if (is_edge) col = col * (1.0f - 0.42f * smoothstep(1.0f, 2.6f, avg_z - 34.0f));
        } else {
            // into_the_deep(open)
            col = col * (0.28f + 0.72f * smoothstep(0.06f, 0.40f, avg_open));
        }

        // from_above() dust / worn pale upper ledges & room lip (stone_shaders.h).
        if (!is_top) {
            const float high_val = clamp01(std::max(avg_z, 0.0f) * (1.0f / 34.0f));
            const float of_h = high_val * high_val;
            const float comes = std::max(of_h, smoothstep(0.62f, 1.0f, avg_open)) * mixf(0.6f, 1.0f, smoothstep(0.94f, 1.0f, avg_open));
            const float up_w = is_edge ? is_pale : avg_nz;
            const float much = smoothstep(0.35f, 0.85f, up_w) * (is_edge ? is_pale : comes) * (1.0f - wall_swept_);
            if (much > 0.005f) {
                const float g = luma(col);
                col = mixc(col, {g, g, g}, 0.40f * much) * (1.0f + 0.74f * much);
            }
        }
        if (room_.snows && !room_.relief.indoors) {
            const float level = roof ? 0.70f : 0.56f;
            const float lies = smoothstep(level, level + 0.06f, avg_nz);
            col = mixc(col, {0.68f, 0.72f, 0.80f}, lies);
        }

        const float peak = std::max({col.red, col.green, col.blue, 1.0f});
        paint_ = pack_rgb(col.red / peak, col.green / peak, col.blue / peak);

        Sample points[4];
        float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
        for (size_t i = 0; i < 4; ++i) {
            const auto& p = quad[i];
            const float ax = (static_cast<float>(p.colour & 255u) - 128.0f) * (1.0f / 127.0f);
            const float ay = (static_cast<float>((p.colour >> 8) & 255u) - 128.0f) * (1.0f / 127.0f);
            const float nz = std::sqrt(std::max(1.0f - ax * ax - ay * ay, 0.0f));
            const float open = static_cast<float>((p.colour >> 16) & 255u) * (1.0f / 255.0f);
            const float fades = in_pit ? clamp01(1.8f + p.z / 24.0f) : 1.0f;
            const Colour sl = surface_light(ax, ay, nz, open, is_top, true) * (peak * fades);
            const float toward = eye_.z / std::max(eye_.z - p.z, 1.0f);
            const float sx = eye_.x + (p.x - eye_.x) * toward - left_;
            const float sy = (eye_.y + (p.y - eye_.y) * toward - top_) * kPitch;
            const float fu = clamp01(((p.u - u_off - base_x) - 0.04f) * (1.0f / 0.92f));
            const float fv = clamp01(((p.v - v_off - base_y) - 0.04f) * (1.0f / 0.92f));
            points[i] = {sx, sy, p.z, fu, fv, sl.red, sl.green, sl.blue};
            min_x = std::min(min_x, sx);
            max_x = std::max(max_x, sx);
            min_y = std::min(min_y, sy);
            max_y = std::max(max_y, sy);
        }
        if (max_x < 0 || min_x >= static_cast<float>(width_) || max_y < 0 || min_y >= static_cast<float>(rows_)) return;

        flags_ = normal_flags(avg_nx, avg_ny, avg_nz, is_top, false);
        const bool crown = roof && !is_ledge;
        const float loose = is_stone && variety_.loose > 0.0f ? variety_.loose * fractf(fractf(stone_id * 0.6180340f) * 5.0f) : 0.0f;
        fill_plain(points[0], points[1], points[2], crown, is_brick, is_edge, loose);
        fill_plain(points[2], points[3], points[0], crown, is_brick, is_edge, loose);
    }

    void face(const Corner* quad, bool ground, float u, float v, bool unwrap_wood) {
        Sample points[4];
        float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
        float avg_nx = 0.0f, avg_ny = 0.0f, avg_nz = 0.0f;
        bool any_card = false;
        const bool roof = ground && u < Relief::kTrodden && (static_cast<int>(std::floor((u + 16384.0f) / Relief::kBeside)) & 1) != 0;
        const bool in_pit = ground && u < Relief::kTrodden && ((static_cast<int>(std::floor((u + 16384.0f) / Relief::kBeside)) / 2) & 1) != 0;
        for (size_t i = 0; i < 4; ++i) {
            const auto& p = quad[i];
            const float across = (static_cast<float>(p.colour & 255u) - 128.0f) * (1.0f / 127.0f);
            const float along = (static_cast<float>((p.colour >> 8) & 255u) - 128.0f) * (1.0f / 127.0f);
            const float nz = std::sqrt(std::max(1.0f - across * across - along * along, 0.0f));
            const float open = static_cast<float>((p.colour >> 16) & 255u) * (1.0f / 255.0f);
            const bool card = !ground && !leaves_ && (p.colour >> 24 & kIsCard);
            any_card = any_card || card;
            const float shade_y = ground && u < Relief::kTrodden ? static_cast<float>(p.colour >> 24) * (1.0f / 255.0f) : 1.0f;
            const bool is_edge = ground && std::fabs(shade_y - 0.46f) < 0.05f;
            const float dim = ground && u < Relief::kTrodden ? (is_edge ? 1.0f : shade_y) : 1.0f;
            const float fades = in_pit ? clamp01(1.8f + p.z / 24.0f) : 1.0f;
            avg_nx += across; avg_ny += along; avg_nz += nz;

            float px = p.x, py = p.y, pz = p.z;
            if (leaves_) {
                const auto at = static_cast<unsigned>(p.u);
                const float high = static_cast<float>((at >> 13) & 127u);
                px += lean_.x * high;
                py += lean_.y * high;
                pz += lean_.z * high;
                const float toward = eye_.z / std::max(eye_.z - pz, 1.0f);
                const float x = eye_.x + (px - eye_.x) * toward;
                const float y = eye_.y + (py - eye_.y) * toward;
                const float row = static_cast<float>((at >> 3) & 15u) * (1.0f / 15.0f);
                const Colour sl = surface_light(0.0f, 0.0f, 1.0f, 0.65f + 0.35f * open, false, false);
                points[i] = {x - left_, (y - top_) * kPitch, pz,
                             static_cast<float>((at & 7u) * static_cast<unsigned>(leaves_->width)) * (1.0f / 6.0f),
                             row * static_cast<float>(leaves_->height), sl.red, sl.green, sl.blue};
            } else {
                const float toward = eye_.z / std::max(eye_.z - pz, 1.0f);
                const float x = eye_.x + (px - eye_.x) * toward;
                const float y = eye_.y + (py - eye_.y) * toward;
                Colour sl;
                if (card) {
                    sl = surface_light(0.0f, 0.25f, 0.96f, 0.95f, false, false);
                } else {
                    const bool is_top = roof && !in_pit && pz > 2.0f && !is_edge;
                    sl = surface_light(across, along, nz, open, is_top, !ground || roof) * (dim * fades * solid_gain_);
                    if (solid_lit_ > 0.01f) {
                        sl = sl + Colour{0.25f, 0.28f, 0.30f} * solid_lit_;
                    }
                }
                const Corner uv = unwrap_wood ? WoodGrain::without(p) : p;
                points[i] = {x - left_, (y - top_) * kPitch - (card ? open * 255.0f : 0.0f), pz,
                             uv.u - u - origin_x_, uv.v - v - origin_y_, sl.red, sl.green, sl.blue};
            }
            min_x = std::min(min_x, points[i].x);
            max_x = std::max(max_x, points[i].x);
            min_y = std::min(min_y, points[i].y);
            max_y = std::max(max_y, points[i].y);
        }
        if (max_x < 0 || min_x >= static_cast<float>(width_) || max_y < 0 || min_y >= static_cast<float>(rows_)) return;
        const bool is_top = roof && !in_pit && (quad[0].z > 2.0f) && std::fabs(static_cast<float>(quad[0].colour >> 24) * (1.0f / 255.0f) - 0.46f) >= 0.05f;
        flags_ = normal_flags(avg_nx * 0.25f, avg_ny * 0.25f, avg_nz * 0.25f, is_top, any_card);
        if (leaves_) {
            fill_leaves(points[0], points[1], points[2]);
            fill_leaves(points[2], points[3], points[0]);
        } else if (page_) {
            fill_page(points[0], points[1], points[2]);
            fill_page(points[2], points[3], points[0]);
        } else {
            fill_solid(points[0], points[1], points[2]);
            fill_solid(points[2], points[3], points[0]);
        }
    }

    // --- Deferred lighting pass: cast shadows + projected window light (lake caustics, stained glass, leaded panes) + shoulder ---
    void apply_deferred_lighting(int row_begin, int row_end) {
        const bool do_shadows = !dark_ && !rain_;
        const bool has_sun = !dark_ && !rain_ && sun_.has_sun() && (sun_rgb_.red + sun_rgb_.green + sun_rgb_.blue > 0.005f);
        const bool has_below = !dark_ && !rain_ && below_.has_sun() && (below_rgb_.red + below_rgb_.green + below_rgb_.blue > 0.005f);
        const bool is_lake_sun = has_sun && sun_.style == RoomWindow::kLake && !sun_.rows.empty();
        const Opening* const sun_op = has_sun ? opening_of(sun_.style) : nullptr;
        const float sun_op_arch = sun_op ? sun_op->arch() : 0.0f;
        const RoomWindow::Shape sun_shape = has_sun ? shape_of(sun_.style) : RoomWindow::Shape{};
        const RoomWindow::Shape below_shape = has_below ? shape_of(below_.style) : RoomWindow::Shape{};
        const float sun_fades = sun_op ? sun_op->light.fades * 0.01f : 0.0f;
        const float max_fallen = sun_fades > 0.0f ? (1.0f / sun_fades) : 1e9f;
        const float sun_spread = wlight_.spread;
        const float inv_eye_z = 1.0f / eye_.z;
        const float inv_pitch = 1.0f / kPitch;
        const float inv_base_luma = 1.0f / base_level_luma_;
        constexpr float kInv255 = 1.0f / 255.0f;
        constexpr float kThin = 0.0003f;

        // Flat row pointer table (<=512 rows = 2 KiB on stack) eliminates div/mod/vector lookups in shadow taps.
        const float* d_rows[512]{};
        for (int ry = 0; ry < rows_; ++ry) d_rows[ry] = depth_row(ry);
        const int max_x = width_ - 1, max_y = rows_ - 1;

        // Precompute shadow tap offsets in Land pixel coordinates.
        constexpr float kTapH[5] = {4.0f, 9.0f, 15.0f, 23.0f, 33.0f};
        int tap_dx[5]{}, tap_dy[5]{};
        for (int t = 0; t < 5; ++t) {
            tap_dx[t] = static_cast<int>(std::lround(-shadow_dx_ * kTapH[t]));
            tap_dy[t] = static_cast<int>(std::lround(-shadow_dy_ * kTapH[t] * kPitch));
        }
        const float shadow_scale = room_.relief.meadow ? 0.44f : 0.42f;
        const float dusk_r = std::clamp(mood_.dusk.red, 0.78f, 1.15f);
        const float dusk_g = std::clamp(mood_.dusk.green, 0.85f, 1.10f);
        const float dusk_b = std::clamp(mood_.dusk.blue, 0.95f, 1.25f);

        // Precompute per-row lake projection constants & bay clear cache outside pixel loop.
        struct LakeRowPrep {
            bool north;
            float wall, first, inv_pitch, sign_inv_down, back_x, back_y, strength;
            int count;
            float day[32];
        };
        LakeRowPrep lake_rows[Sunlight::kRows]{};
        int lake_row_count = 0;
        if (is_lake_sun && sun_op) {
            const float inv_down = 1.0f / sun_.down;
            for (const Sunlight::Row& row : sun_.rows) {
                if (lake_row_count >= Sunlight::kRows) break;
                LakeRowPrep& lp = lake_rows[lake_row_count++];
                lp.north = row.side == WallFrame::kNorth;
                const float sign_w = row.side == WallFrame::kEast ? -1.0f : 1.0f;
                lp.wall = row.wall;
                lp.first = row.first;
                lp.inv_pitch = 1.0f / row.pitch;
                lp.sign_inv_down = sign_w * inv_down;
                const float falls_x = lp.north ? sun_.across : sign_w * sun_.down;
                const float falls_y = lp.north ? sun_.down : sun_.across;
                lp.back_x = 1.0f / (falls_x + kThin);
                lp.back_y = 1.0f / (falls_y + kThin);
                lp.strength = lp.north ? 0.92f : 0.54f;
                lp.count = std::min(row.count, 32);
                for (int bi = 0; bi < lp.count; ++bi) lp.day[bi] = fast_lake_clear(row.first + static_cast<float>(bi) * row.pitch);
            }
        }
        const float lake_pane_z = is_lake_sun ? sun_.panes[0].z : 0.0f;
        const float lake_half_p1 = sun_op ? sun_op->shape.half + 1.0f : 0.0f;
        const float lake_span = sun_op ? (2.0f * sun_op->shape.half + 2.0f) : 0.0f;
        const float sun_inv_way_z = has_sun ? (1.0f / sun_way_[2]) : 1.0f;
        const float below_inv_way_z = has_below ? (1.0f / below_way_[2]) : 1.0f;
        const float sun_back_x = 1.0f / (sun_.across + kThin), sun_back_y = 1.0f / (sun_.down + kThin);
        const float below_back_x = 1.0f / (below_.across + kThin), below_back_y = 1.0f / (below_.down + kThin);

        // Precompute per-pane & union conservative world XY bounds for fast rejection.
        struct PaneBox { float x0, x1, y0, y1; };
        PaneBox sun_box[Sunlight::kMost]{}, below_box[Sunlight::kMost]{};
        PaneBox sun_all{1e9f, -1e9f, 1e9f, -1e9f}, below_all{1e9f, -1e9f, 1e9f, -1e9f};
        if (has_sun && !is_lake_sun) {
            for (int i = 0; i < sun_.count; ++i) {
                const auto& p = sun_.panes[i];
                const float r = std::max(sun_shape.half, sun_shape.tall) * (1.0f + sun_.near * 96.0f) + 42.0f;
                sun_box[i] = {p.x - r - std::fabs(sun_.across) * 48.0f, p.x + r + std::fabs(sun_.across) * 48.0f,
                              p.y - r - std::fabs(sun_.down) * 48.0f, p.y + r + std::fabs(sun_.down) * 48.0f};
                sun_all.x0 = std::min(sun_all.x0, sun_box[i].x0); sun_all.x1 = std::max(sun_all.x1, sun_box[i].x1);
                sun_all.y0 = std::min(sun_all.y0, sun_box[i].y0); sun_all.y1 = std::max(sun_all.y1, sun_box[i].y1);
            }
        }
        bool below_has_east = false;
        if (has_below) {
            for (int i = 0; i < below_.count; ++i) {
                const auto& p = below_.panes[i];
                if (p.window.style == RoomWindow::kStained && p.window.side == WallFrame::kEast) below_has_east = true;
                const float r = std::max(below_shape.half, below_shape.tall) + 34.0f;
                below_box[i] = {p.x - r - std::fabs(below_.across) * 48.0f, p.x + r + std::fabs(below_.across) * 48.0f,
                                p.y - r - std::fabs(below_.down) * 48.0f, p.y + r + std::fabs(below_.down) * 48.0f};
                below_all.x0 = std::min(below_all.x0, below_box[i].x0); below_all.x1 = std::max(below_all.x1, below_box[i].x1);
                below_all.y0 = std::min(below_all.y0, below_box[i].y0); below_all.y1 = std::max(below_all.y1, below_box[i].y1);
            }
        }

        for (int y = row_begin; y < row_end; ++y) {
            uint32_t* const crow = colour_row(y);
            const float* const drow = d_rows[y];
            const float py_plane = static_cast<float>(y) * inv_pitch + top_ - eye_.y;
            const float* const dn_row = d_rows[y >= 3 ? y - 3 : 0];
            const float* tap_rows[5]{};
            for (int t = 0; t < 5; ++t) tap_rows[t] = d_rows[std::clamp(y + tap_dy[t], 0, max_y)];
            for (int x = 0; x < width_; ++x) {
                const uint32_t px = crow[x];
                const uint32_t flags = px >> 24;
                if (!(flags & kFlagWritten)) continue;
                float r = static_cast<float>(px & 255u) * kInv255;
                float g = static_cast<float>((px >> 8) & 255u) * kInv255;
                float b = static_cast<float>((px >> 16) & 255u) * kInv255;
                if (flags & kFlagNoShadow) {
                    if (r > 0.72f || g > 0.72f || b > 0.72f) crow[x] = pack_rgb_flags(shoulder_one(r), shoulder_one(g), shoulder_one(b), flags);
                    continue;
                }
                const float z = drow[x];
                const bool wall_top = (flags & kFlagWallTop) != 0;
                const bool upright = (flags & kFlagUpright) != 0;
                const uint32_t nidx = std::min<uint32_t>(flags & 15u, 8u);
                const float nx = kBucketNormals[nidx][0], ny = kBucketNormals[nidx][1], nz = kBucketNormals[nidx][2];

                // 1) Cast shadows from stairs, parapets, walls & props via fast 5-tap depth-height march + subtle crevice AO.
                if (do_shadows && !wall_top) {
                    float occ = 0.0f;
                    for (int t = 0; t < 5; ++t) {
                        const int tx = std::clamp(x + tap_dx[t], 0, max_x);
                        if (tap_rows[t][tx] - z > kTapH[t] * 0.72f + 1.5f) {
                            occ = std::max(occ, t < 2 ? 0.90f : t < 4 ? 0.78f : 0.62f);
                            if (t < 2) break;
                        }
                    }
                    // Subtle contact crease right below walls/steps.
                    const float dn = dn_row[x] - z;
                    const float dw = drow[x >= 3 ? x - 3 : 0] - z;
                    const float crease = smoothstep(4.0f, 16.0f, std::max(dn, dw)) * (upright ? 0.14f : 0.24f);
                    const float shade = std::min(1.0f, occ * (upright ? 0.42f : 0.85f) + crease);
                    if (shade > 0.01f) {
                        const float keep = 1.0f - shade * shadow_scale;
                        const float dt = shade * 0.35f;
                        r *= keep * mixf(1.0f, dusk_r, dt);
                        g *= keep * mixf(1.0f, dusk_g, dt);
                        b *= keep * mixf(1.0f, dusk_b, dt);
                    }
                }

                // 2) Projected window light (Water Temple lake caustics + stained-glass tapestry + dungeon leaded windows).
                if ((has_sun || has_below) && !wall_top) {
                    const float inv_toward = std::max(eye_.z - z, 1.0f) * inv_eye_z;
                    const float wx = eye_.x + (static_cast<float>(x) + left_ - eye_.x) * inv_toward;
                    const float wy = eye_.y + py_plane * inv_toward;
                    const float least = upright ? 2.6f : 0.35f;
                    Colour add_sun{0.0f, 0.0f, 0.0f};

                    if (is_lake_sun && sun_op) {
                        float lake_all = 0.0f;
                        for (int ri = 0; ri < lake_row_count; ++ri) {
                            const LakeRowPrep& lp = lake_rows[ri];
                            const float fallen = ((lp.north ? wy : wx) - lp.wall) * lp.sign_inv_down;
                            if (fallen <= 7.0f || fallen >= max_fallen) continue;
                            const float below_y = lake_pane_z - fallen - z;
                            if (std::fabs(below_y) > 46.0f) continue;
                            const float along = (lp.north ? wx : wy) - sun_.across * fallen;
                            const float bay = (along - lp.first) * lp.inv_pitch;
                            const int idx = std::clamp(static_cast<int>(std::floor(bay + 0.5f)), 0, lp.count - 1);
                            const float aside = (bay - static_cast<float>(idx)) * lake_span;
                            if (std::fabs(aside) > lake_half_p1) continue;
                            const float soft = least + sun_spread * fallen;
                            const float pl = past_lead_lake(aside, below_y, soft, *sun_op, sun_op_arch);
                            if (pl <= 0.005f) continue;
                            float past = 1.0f;
                            for (int w = 0; w < sun_.standing; ++w) {
                                past *= fast_wall_past(sun_.walls[w], wx, wy, z, lp.back_x, lp.back_y);
                                if (past <= 0.01f) break;
                            }
                            if (past <= 0.01f) continue;
                            const float wet = least < 2.0f ? std::clamp(2.35f * water_light(along * 0.24f, below_y * 0.24f) - 0.65f, 0.35f, 1.95f) : 1.0f;
                            const float strength = smoothstep(7.0f, 27.0f, fallen) * lp.strength;
                            const float fade = 1.0f - sun_fades * fallen;
                            lake_all += past * strength * lp.day[idx] * pl * wet * fade;
                        }
                        if (lake_all > 0.005f) {
                            const float facing = std::min(std::max(nx * sun_way_[0] + ny * sun_way_[1] + nz * sun_way_[2], 0.0f) * sun_inv_way_z,
                                                          mixf(0.55f, 1.45f, smoothstep(0.30f, 0.75f, nz)));
                            add_sun = add_sun + sun_rgb_ * (lake_all * facing * 0.96f);
                        }
                    } else if (has_sun) {
                        const float on_x = wx + sun_.across * z, on_y = wy + sun_.down * z;
                        if (on_x >= sun_all.x0 && on_x <= sun_all.x1 && on_y >= sun_all.y0 && on_y <= sun_all.y1) {
                            Colour all{0.0f, 0.0f, 0.0f};
                            float bx_w = sun_back_x, by_w = sun_back_y;
                            for (int i = 0; i < sun_.count; ++i) {
                                if (on_x < sun_box[i].x0 || on_x > sun_box[i].x1 || on_y < sun_box[i].y0 || on_y > sun_box[i].y1) continue;
                                const auto& p = sun_.panes[i];
                                const float way_x = on_x - p.x, way_y = on_y - p.y;
                                float px_l = way_x * p.turn[0] + way_y * p.turn[1];
                                float py_l = way_x * p.turn[2] + way_y * p.turn[3];
                                const float fallen = p.z + py_l * p.rise - z;
                                if (fallen < 0.5f || fallen >= max_fallen) continue;
                                const float grown = 1.0f + sun_.near * fallen;
                                const float inv_grown = sun_.near > 0.0f ? (1.0f / grown) : 1.0f;
                                const float soft = (least + sun_spread * fallen) * inv_grown;
                                px_l *= inv_grown;
                                py_l *= inv_grown;
                                if (std::fabs(px_l) - sun_shape.half > soft || std::fabs(py_l) - sun_shape.tall > soft) continue;
                                float fade = 1.0f - sun_fades * fallen;
                                if (sun_fades > 0.0f) fade *= clamp01(0.12f * fallen - 1.0f);
                                if (fade <= 0.004f) continue;
                                const float pass = passes_window(sun_.style, px_l, py_l, sun_shape.half, sun_shape.tall, soft, sun_op, sun_op_arch);
                                if (pass <= 0.004f) continue;
                                Colour stain{1.0f, 1.0f, 1.0f};
                                if (sun_.style == RoomWindow::kStained) {
                                    const auto st = jewel_in(px_l, py_l, sun_shape.half, sun_shape.tall);
                                    stain = on_blue(st.first) * water_light(px_l, py_l);
                                } else if (sun_op && sun_op->panes.others > 0.0f) {
                                    const float cut_y = sun_op->has_middle ? 0.0f : sun_op->upright.apart * 0.5f;
                                    const float cx_p = std::floor((px_l - cut_y) / std::max(sun_op->upright.apart, 1.0f));
                                    const float cy_p = std::floor((py_l - sun_shape.tall) / std::max(sun_op->level.apart, 1.0f));
                                    const float hash = fractf(fast_sin(cx_p * 12.9f + cy_p * 78.2f + 1.0f) * 437.5f);
                                    if (hash < sun_op->panes.others) stain = sun_op->panes.colour;
                                }
                                all = all + stain * (p.daylight * pass * fade);
                                if (sun_.near > 0.0f) {
                                    const float mx = static_cast<float>(p.window.middle.x), my = static_cast<float>(p.window.middle.y);
                                    const float g2 = 1.0f + sun_.near * (p.z - z);
                                    bx_w = g2 / (sun_.across + sun_.near * (wx - mx) + kThin * g2);
                                    by_w = g2 / (sun_.down + sun_.near * (wy - my) + kThin * g2);
                                }
                            }
                            if (all.red + all.green + all.blue > 0.005f) {
                                float past = 1.0f;
                                for (int w = 0; w < sun_.standing; ++w) past *= fast_wall_past(sun_.walls[w], wx, wy, z, bx_w, by_w);
                                const float facing = std::min(std::max(nx * sun_way_[0] + ny * sun_way_[1] + nz * sun_way_[2], 0.0f) * sun_inv_way_z,
                                                              mixf(0.55f, 1.45f, smoothstep(0.30f, 0.75f, nz)));
                                add_sun = add_sun + both(all, sun_rgb_) * (past * facing * 0.72f);
                            }
                        }
                    }

                    if (has_below) {
                        const float on_x = wx + below_.across * z, on_y = wy + below_.down * z;
                        if (on_y >= below_all.y0 && on_y <= below_all.y1 && (below_has_east || (on_x >= below_all.x0 && on_x <= below_all.x1))) {
                            Colour all{0.0f, 0.0f, 0.0f};
                            for (int i = 0; i < below_.count; ++i) {
                                const auto& p = below_.panes[i];
                                const bool east = p.window.style == RoomWindow::kStained && p.window.side == WallFrame::kEast;
                                const float ox = east ? wx - below_.across * z : on_x;
                                if (ox < below_box[i].x0 || ox > below_box[i].x1 || on_y < below_box[i].y0 || on_y > below_box[i].y1) continue;
                                const float way_x = ox - p.x, way_y = on_y - p.y;
                                const float px_l = way_x * p.turn[0] + way_y * p.turn[1];
                                const float py_l = way_x * p.turn[2] + way_y * p.turn[3];
                                const float fallen = p.z + py_l * p.rise - z;
                                if (fallen <= 0.5f) continue;
                                const float soft = least + 0.009f * fallen;
                                if (std::fabs(px_l) - below_shape.half > soft || std::fabs(py_l) - below_shape.tall > soft) continue;
                                const auto st = jewel_in(px_l, py_l, below_shape.half, below_shape.tall);
                                const float pj = past_jewel(py_l, below_shape.tall, st.second, soft);
                                if (pj <= 0.004f) continue;
                                all = all + on_blue(st.first) * (std::fabs(p.daylight) * water_light(px_l, py_l) * pj);
                            }
                            if (all.red + all.green + all.blue > 0.005f) {
                                float past = 1.0f;
                                for (int w = 0; w < below_.standing; ++w) past *= fast_wall_past(below_.walls[w], wx, wy, z, below_back_x, below_back_y);
                                const float facing = std::min(std::max(nx * below_way_[0] + ny * below_way_[1] + nz * below_way_[2], 0.0f) * below_inv_way_z,
                                                              mixf(0.55f, 1.50f, smoothstep(0.30f, 0.75f, nz)));
                                add_sun = add_sun + both(all, below_rgb_) * (past * facing * 0.74f);
                            }
                        }
                    }

                    if (add_sun.red + add_sun.green + add_sun.blue > 0.004f) {
                        // Recover approximate surface albedo so projected coloured light multiplies surface pigment naturally.
                        const float ar = std::min(r * inv_base_luma, 1.25f);
                        const float ag = std::min(g * inv_base_luma, 1.25f);
                        const float ab = std::min(b * inv_base_luma, 1.25f);
                        // on_warm() from window_shaders.h prevents cold storm light turning warm cloth/stone purple/green.
                        const float warm_w = smoothstep(0.22f, 0.50f, 1.0f - ab / std::max(ar, 0.01f));
                        add_sun.red += add_sun.red * wlight_.on_warm.red * warm_w;
                        add_sun.green += add_sun.green * wlight_.on_warm.green * warm_w;
                        add_sun.blue += add_sun.blue * wlight_.on_warm.blue * warm_w;
                        r += ar * add_sun.red;
                        g += ag * add_sun.green;
                        b += ab * add_sun.blue;
                    }
                }

                // 3) Smooth highlight roll-off (shoulder) and pack back.
                crow[x] = pack_rgb_flags(shoulder_one(r), shoulder_one(g), shoulder_one(b), flags);
            }
        }
    }

    // --- 3D Lake Glass behind temple arches (lake_panes.h / lake_shaders.h) ---
    void draw_lake_glass() {
        const auto& water = room_.storey.water;
        const float open_room = dark_ ? 0.0f : 1.0f;
        for (size_t i = 0; i + 3 < water.size(); i += 4) {
            const Corner* q = &water[i];
            const float face_x = std::floor(static_cast<float>(q->colour & 255u) * (2.008f / 255.0f) + 0.5f) - 1.0f;
            const float face_y = 1.0f - std::fabs(face_x);
            const float right_x = face_y, right_y = -face_x;
            const float half = std::max(static_cast<float>((q->colour >> 8) & 255u) * 0.25f, 1.0f);
            const float own = static_cast<float>((q->colour >> 16) & 255u) * (1.0f / 255.0f);
            const float axis_along = std::fabs(q->x * right_x + q->y * right_y - q->u);
            const float clear = LakeLife::clear(axis_along);

            Sample pts[4];
            float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
            for (int k = 0; k < 4; ++k) {
                const auto& p = q[k];
                const float toward = eye_.z / std::max(eye_.z - p.z, 1.0f);
                const float sx = eye_.x + (p.x - eye_.x) * toward - left_;
                const float sy = (eye_.y + (p.y - eye_.y) * toward - top_) * kPitch;
                const float along = p.x * right_x + p.y * right_y;
                pts[k] = {sx, sy, p.z, p.u, p.v, along, p.x, p.y};
                min_x = std::min(min_x, sx); max_x = std::max(max_x, sx);
                min_y = std::min(min_y, sy); max_y = std::max(max_y, sy);
            }
            if (max_x < 0 || min_x >= static_cast<float>(width_) || max_y < 0 || min_y >= static_cast<float>(rows_)) continue;
            const auto fill_tri = [&](const Sample& a, const Sample& b, const Sample& c) {
                const EdgeSetup e = setup_triangle(a, b, c, width_, rows_);
                if (!e.valid) return;
                const float bz = b.z - a.z, cz = c.z - a.z;
                const float bu = b.u - a.u, cu = c.u - a.u, bv = b.v - a.v, cv = c.v - a.v;
                const float ba = b.lr - a.lr, ca = c.lr - a.lr;
                const float bxw = b.lg - a.lg, cxw = c.lg - a.lg, byw = b.lb - a.lb, cyw = c.lb - a.lb;
                const float dz_dx = bz * e.ds_dx + cz * e.dt_dx;
                const float du_dx = bu * e.ds_dx + cu * e.dt_dx, dv_dx = bv * e.ds_dx + cv * e.dt_dx;
                const float da_dx = ba * e.ds_dx + ca * e.dt_dx;
                const float dxw_dx = bxw * e.ds_dx + cxw * e.dt_dx, dyw_dx = byw * e.ds_dx + cyw * e.dt_dx;
                const float dx0 = static_cast<float>(e.x0) + 0.5f - a.x;
                float s_row = dx0 * e.ds_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.ds_dy;
                float t_row = dx0 * e.dt_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.dt_dy;
                for (int y = e.y0; y < e.y1; ++y, s_row += e.ds_dy, t_row += e.dt_dy) {
                    int start = 0, end = 0;
                    if (!span_of(e, s_row, t_row, start, end)) continue;
                    const float kf = static_cast<float>(start - e.x0);
                    const float s = s_row + kf * e.ds_dx, t = t_row + kf * e.dt_dx;
                    float z = a.z + bz * s + cz * t;
                    float u = a.u + bu * s + cu * t, v = a.v + bv * s + cv * t;
                    float along = a.lr + ba * s + ca * t;
                    float wx = a.lg + bxw * s + cxw * t, wy = a.lb + byw * s + cyw * t;
                    uint32_t* crow = colour_row(y);
                    float* drow = depth_row(y);
                    for (int x = start; x <= end; ++x, z += dz_dx, u += du_dx, v += dv_dx, along += da_dx, wx += dxw_dx, wy += dyw_dx) {
                        // Glass sits behind piers/arches/mullions in room_.storey.corners.
                        if (z - 0.02f < drow[x]) continue;
                        drow[x] = z;
                        Colour col;
                        if (dark_) {
                            // kLakeSilt (dark room kelp & silt against glass).
                            const float wave = fast_sin(0.17f * v + 0.14f * along);
                            const float bent = along - v * (0.18f + 0.13f * fast_sin(along * 0.097f)) + 0.85f * wave;
                            const float fold = fast_sin(1.23f * bent + 0.91f * fast_sin(0.46f * bent));
                            const float blade = smoothstep(-0.74f, -0.28f, fold);
                            col = mixc({0.020f, 0.18f, 0.14f}, {0.012f, 0.09f, 0.07f}, blade);
                        } else {
                            // kLakeLook (lit room underwater view: cyan-teal gradient, slanted rays, rippled bed, kelp rows).
                            const float on_z = u * 2.0f / half;
                            const float pane = lake_random(std::floor(on_z + 0.01f) + 7.0f * std::floor(v * (1.0f / 22.0f)) + own * 31.0f);
                            const float up = v + (pane - 0.5f) * 1.6f;
                            const float place = along + (lake_random(pane * 7.0f) - 0.5f) * 1.6f;
                            float rx = (wx - eye_.x) * right_x + (wy - eye_.y) * right_y;
                            float ry = z - eye_.z;
                            float rz = -((wx - eye_.x) * face_x + (wy - eye_.y) * face_y);
                            const float rlen = std::max(std::sqrt(rx * rx + ry * ry + rz * rz), 0.01f);
                            const float inv_rlen = 1.0f / rlen;
                            rx *= inv_rlen; ry *= inv_rlen; rz *= inv_rlen;
                            const float falls = std::max(-ry, 0.05f), ahead = std::max(rz, 0.05f);
                            constexpr float kDepth = 64.0f;
                            const float far = (up + kDepth) / falls, deep = far * ahead, across = place + far * rx;
                            const float seen_bed = fast_exp_neg(far * 0.029f);
                            const float ripples = fast_sin(deep * 0.95f + 1.6f * fast_sin(across * 0.09f) + 0.6f * fast_sin(across * 0.31f));
                            const float net = std::max(fast_sin(across * 0.19f + 1.7f * fast_sin(deep * 0.11f)) *
                                                       fast_sin(deep * 0.23f - across * 0.07f), 0.0f) * 0.30f;
                            const Colour bed = Colour{0.23f, 0.43f, 0.45f} * (0.77f + 0.14f * ripples + net);
                            const float high = smoothstep(-8.0f, 64.0f, up);
                            const float slant = place * 0.9f + up * 0.42f;
                            const float rays = std::max(fast_sin(slant * 0.105f) * 0.6f + fast_sin(slant * 0.043f) * 0.5f + 0.12f, 0.0f);
                            Colour water_c = mixc({0.012f, 0.105f, 0.165f}, {0.26f, 0.91f, 1.07f}, high) + Colour{0.31f, 0.51f, 0.49f} * (rays * rays * high);
                            water_c = water_c * mixf(0.44f, 1.0f, open_room);
                            col = mixc(water_c, bed, seen_bed);
                            // Two kelp rows behind the glass (LAKE_ROWS = 2, matching SMALL).
                            const float inv_ahead = 1.0f / ahead;
                            for (int wr = 1; wr >= 0; --wr) {
                                const float row_f = static_cast<float>(wr);
                                const float behind = 5.0f + row_f * 13.0f, to = behind * inv_ahead, there = up - falls * to;
                                const float much = weed_in(place + rx * to, there + kDepth, 3.4f - row_f * 0.4f, kDepth + 38.0f - row_f * 3.0f + 43.0f * (1.0f - clear), row_f);
                                if (much > 0.01f) {
                                    const Colour leaf = mixc({0.004f, 0.043f, 0.059f}, {0.037f, 0.31f, 0.20f}, smoothstep(-6.0f, 38.0f, there));
                                    col = mixc(col, mixc(water_c, leaf, fast_exp_neg(to * 0.019f)), much * 0.93f);
                                }
                            }
                            col = col * ((0.90f + 0.20f * pane) * mixf(clear, 1.0f, 0.26f + 0.54f * high) * 1.28f);
                            // Subtle dark leadwork lines at arch mullion spacing (8.5 wide, 22 high) + pale gleam.
                            const float lx = std::min(std::fabs(u), std::fabs(std::fabs(u) - 8.5f));
                            const float ly = std::fabs(fractf(v * (1.0f / 22.0f) + 0.5f) - 0.5f) * 22.0f;
                            if (lx < 0.60f || ly < 0.55f) col = col * 0.34f;
                        }
                        crow[x] = pack_rgb(shoulder_one(col.red), shoulder_one(col.green), shoulder_one(col.blue));
                    }
                }
            };
            fill_tri(pts[0], pts[1], pts[2]);
            fill_tri(pts[2], pts[3], pts[0]);
        }
    }

    // --- Self-luminous molten lava pool (room_.lava, e.g. Mines floor 10) depth-tested beneath bridges & cliff banks ---
    void draw_lava() {
        const Rectangle& lv = room_.lava;
        const float lz = static_cast<float>(kLowerFloor) - 2.0f;
        const float lx[4] = {lv.left, lv.right, lv.right, lv.left};
        const float ly[4] = {lv.top, lv.top, lv.bottom, lv.bottom};
        Sample pts[4];
        float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
        const float toward = eye_.z / std::max(eye_.z - lz, 1.0f);
        for (int k = 0; k < 4; ++k) {
            const float sx = eye_.x + (lx[k] - eye_.x) * toward - left_;
            const float sy = (eye_.y + (ly[k] - eye_.y) * toward - top_) * kPitch;
            pts[k] = {sx, sy, lz, lx[k], ly[k], 1.0f, 1.0f, 1.0f};
            min_x = std::min(min_x, sx); max_x = std::max(max_x, sx);
            min_y = std::min(min_y, sy); max_y = std::max(max_y, sy);
        }
        if (max_x < 0 || min_x >= static_cast<float>(width_) || max_y < 0 || min_y >= static_cast<float>(rows_)) return;
        const auto fill_lava = [&](const Sample& a, const Sample& b, const Sample& c) {
            const EdgeSetup e = setup_triangle(a, b, c, width_, rows_);
            if (!e.valid) return;
            const float bu = b.u - a.u, cu = c.u - a.u, bv = b.v - a.v, cv = c.v - a.v;
            const float du_dx = bu * e.ds_dx + cu * e.dt_dx, dv_dx = bv * e.ds_dx + cv * e.dt_dx;
            const float dx0 = static_cast<float>(e.x0) + 0.5f - a.x;
            float s_row = dx0 * e.ds_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.ds_dy;
            float t_row = dx0 * e.dt_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.dt_dy;
            for (int y = e.y0; y < e.y1; ++y, s_row += e.ds_dy, t_row += e.dt_dy) {
                int start = 0, end = 0;
                if (!span_of(e, s_row, t_row, start, end)) continue;
                const float kf = static_cast<float>(start - e.x0);
                const float s = s_row + kf * e.ds_dx, t = t_row + kf * e.dt_dx;
                float wx = a.u + bu * s + cu * t, wy = a.v + bv * s + cv * t;
                uint32_t* crow = colour_row(y);
                float* drow = depth_row(y);
                for (int x = start; x <= end; ++x, wx += du_dx, wy += dv_dx) {
                    if (lz < drow[x]) continue;
                    drow[x] = lz;
                    const float w1 = fast_sin(wx * 0.14f + 1.4f * fast_sin(wy * 0.11f));
                    const float w2 = fast_sin(wy * 0.17f - 1.3f * fast_sin(wx * 0.09f));
                    const float crack = 1.0f - smoothstep(0.0f, 0.72f, std::fabs(w1 + w2));
                    const float glow = clamp01(0.45f + 0.30f * fast_sin(wx * 0.05f + wy * 0.04f) + 0.55f * crack);
                    Colour col = mixc({0.42f, 0.05f, 0.01f}, {0.98f, 0.28f, 0.03f}, smoothstep(0.15f, 0.65f, glow));
                    col = mixc(col, {1.00f, 0.78f, 0.16f}, smoothstep(0.62f, 0.98f, glow));
                    crow[x] = pack_rgb(shoulder_one(col.red), shoulder_one(col.green), shoulder_one(col.blue));
                }
            }
        };
        fill_lava(pts[0], pts[1], pts[2]);
        fill_lava(pts[2], pts[3], pts[0]);
    }

    // --- 3D Recessed Wall & Tall Windows (window_drawing.cpp / tall_windows.cpp / window_shaders.h) ---
    void draw_windows() {
        for (const RoomWindow& window : room_.windows.all) {
            if (window.is_above() || window.side == WallFrame::kSouth) continue;
            const Opening* const op = opening_of(window.style);
            const float op_arch = op ? op->arch() : 0.0f;
            const bool is_tall = RoomWindow::is_tall(window.style);
            if (is_tall && op && op->by_storey) continue;  // built by storey (e.g. LakePanes / Basement / Prison)
            if (!is_tall && !window.drawn && dark_) continue;

            const RoomWindow::Shape& shape = body_of(window.style);
            const bool is_aside = window.side == WallFrame::kWest || window.side == WallFrame::kEast;
            const float beside = window.style == RoomWindow::kLattice ? 4.0f : 2.0f;
            const float rx = shape.half + shape.frame + beside;
            const float ry = shape.tall + shape.frame + beside;
            const float deep_len = is_aside ? shape.deep * 0.45f : shape.deep;
            const RoomWindow::Way mid = is_tall ? window.middle : window.at(0.0, static_cast<double>(shape.below - shape_of(window.style).below), 0.0);

            const SimpleWindowLook look = simple_window_look(window.style, room_.snows);
            const Colour frame_col = toned(tone_, look.frame * (dark_ ? 0.85f : 1.0f));
            const float glass_bright = dark_ ? 0.0f : (window.style == RoomWindow::kStained ? 1.05f : 1.0f);
            const Colour sky_low = (window.sunny ? look.low : look.low_aside) * glass_bright;
            const Colour sky_high = (window.sunny ? look.high : look.high_aside) * glass_bright;
            const float seed = std::fmod(static_cast<float>(window.middle.x * 0.37 + window.middle.y * 0.11), 6.0f);
            const bool stained = window.style == RoomWindow::kStained;
            const bool has_iron = look.iron.red > 0.0f;
            const float through_glass = stained ? LakeLife::clear(window.side == WallFrame::kNorth ? window.middle.x : window.middle.y) : 1.0f;
            const Colour wall_lit = surface_light(static_cast<float>(window.out.x), static_cast<float>(window.out.y),
                                                  static_cast<float>(window.out.z), 0.88f, false, true);

            const float sx_c[4] = {-rx, rx, rx, -rx}, sy_c[4] = {-ry, -ry, ry, ry};
            Sample pts[4];
            float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
            for (int k = 0; k < 4; ++k) {
                const float wx = static_cast<float>(mid.x + window.along.x * sx_c[k] + window.down.x * sy_c[k]);
                const float wy = static_cast<float>(mid.y + window.along.y * sx_c[k] + window.down.y * sy_c[k]);
                const float wz = static_cast<float>(mid.z + window.along.z * sx_c[k] + window.down.z * sy_c[k]);
                const float toward = eye_.z / std::max(eye_.z - wz, 1.0f);
                const float px = eye_.x + (wx - eye_.x) * toward - left_;
                const float py = (eye_.y + (wy - eye_.y) * toward - top_) * kPitch;
                pts[k] = {px, py, wz, sx_c[k], sy_c[k], wx, wy, wz};
                min_x = std::min(min_x, px); max_x = std::max(max_x, px);
                min_y = std::min(min_y, py); max_y = std::max(max_y, py);
            }
            if (max_x < 0 || min_x >= static_cast<float>(width_) || max_y < 0 || min_y >= static_cast<float>(rows_)) continue;

            const auto fill_win = [&](const Sample& a, const Sample& b, const Sample& c) {
                const EdgeSetup e = setup_triangle(a, b, c, width_, rows_);
                if (!e.valid) return;
                const float bz = b.z - a.z, cz = c.z - a.z;
                const float bu = b.u - a.u, cu = c.u - a.u, bv = b.v - a.v, cv = c.v - a.v;
                const float bxw = b.lr - a.lr, cxw = c.lr - a.lr, byw = b.lg - a.lg, cyw = c.lg - a.lg, bzw = b.lb - a.lb, czw = c.lb - a.lb;
                const float dz_dx = bz * e.ds_dx + cz * e.dt_dx;
                const float du_dx = bu * e.ds_dx + cu * e.dt_dx, dv_dx = bv * e.ds_dx + cv * e.dt_dx;
                const float dxw_dx = bxw * e.ds_dx + cxw * e.dt_dx, dyw_dx = byw * e.ds_dx + cyw * e.dt_dx, dzw_dx = bzw * e.ds_dx + czw * e.dt_dx;
                const float dx0 = static_cast<float>(e.x0) + 0.5f - a.x;
                float s_row = dx0 * e.ds_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.ds_dy;
                float t_row = dx0 * e.dt_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.dt_dy;
                constexpr float kInv255 = 1.0f / 255.0f;
                for (int y = e.y0; y < e.y1; ++y, s_row += e.ds_dy, t_row += e.dt_dy) {
                    int start = 0, end = 0;
                    if (!span_of(e, s_row, t_row, start, end)) continue;
                    const float kf = static_cast<float>(start - e.x0);
                    const float s = s_row + kf * e.ds_dx, t = t_row + kf * e.dt_dx;
                    float z = a.z + bz * s + cz * t;
                    float ox = a.u + bu * s + cu * t, oy = a.v + bv * s + cv * t;
                    float wx = a.lr + bxw * s + cxw * t, wy = a.lg + byw * s + cyw * t, wz = a.lb + bzw * s + czw * t;
                    uint32_t* crow = colour_row(y);
                    float* drow = depth_row(y);
                    for (int x = start; x <= end; ++x, z += dz_dx, ox += du_dx, oy += dv_dx, wx += dxw_dx, wy += dyw_dx, wz += dzw_dx) {
                        // Small polygon offset (+2.5) embeds window cleanly on wall while letting props/columns in front occlude it.
                        if (z + 2.5f < drow[x]) continue;
                        const float edge = window_edge_of(window.style, ox, oy, shape.half, shape.tall, op, op_arch);
                        if (edge > shape.frame) {
                            // Soft recess shade on surrounding wall stone.
                            const float sh = 0.36f * (1.0f - smoothstep(0.0f, 1.8f, edge - shape.frame)) * smoothstep(-shape.tall, shape.tall, oy + 3.0f);
                            if (sh > 0.01f) {
                                const uint32_t dst = crow[x];
                                const float keep = 1.0f - sh;
                                crow[x] = pack_rgb(static_cast<float>(dst & 255u) * kInv255 * keep,
                                                   static_cast<float>((dst >> 8) & 255u) * kInv255 * keep,
                                                   static_cast<float>((dst >> 16) & 255u) * kInv255 * keep);
                            }
                            continue;
                        }
                        Colour col{0.0f, 0.0f, 0.0f};
                        if (edge > 0.0f) {
                            // Molded frame + golden sill on Water Temple stained-glass windows.
                            const float part = edge / std::max(shape.frame, 0.1f);
                            const float groove = 1.0f - smoothstep(0.0f, 0.12f, std::fabs(part - 0.42f));
                            const bool gold_sill = stained && edge < 0.95f && oy > shape.tall && std::fabs(ox) < shape.half - 5.0f;
                            const Colour base = gold_sill ? Colour{0.84f, 0.58f, 0.16f} : frame_col;
                            const float slope_lit = oy < 0.0f ? 0.85f : 1.15f;
                            col = both(base, wall_lit) * ((1.0f - 0.30f * groove) * slope_lit);
                        } else {
                            // Ray march 3 steps into the window recess.
                            const float rvx = wx - eye_.x, rvy = wy - eye_.y, rvz = wz - eye_.z;
                            const float wa = static_cast<float>(rvx * window.along.x + rvy * window.along.y + rvz * window.along.z);
                            const float wd = static_cast<float>(rvx * window.down.x + rvy * window.down.y + rvz * window.down.z);
                            const float wi = std::max(static_cast<float>(-(rvx * window.out.x + rvy * window.out.y + rvz * window.out.z)), 0.15f);
                            const float gx = wa / wi, gy = wd / wi;
                            float side_d = deep_len, deep_hit = deep_len;
                            for (int st = 1; st <= 3; ++st) {
                                const float here = deep_len * static_cast<float>(st) * (1.0f / 3.0f);
                                const float out_there = window_edge_of(window.style, ox + gx * here, oy + gy * here, shape.half, shape.tall, op, op_arch);
                                if (out_there > 0.0f) {
                                    side_d = here - (deep_len / 3.0f) * clamp01(out_there / std::max((std::fabs(gx) + std::fabs(gy)) * (deep_len / 3.0f), 0.05f));
                                    deep_hit = -1.0f;
                                    break;
                                }
                            }
                            const float atx = ox + gx * side_d, aty = oy + gy * side_d;
                            if (deep_hit < 0.0f) {
                                // Recessed stone jamb catching glass light.
                                const Colour sky_mid = mixc(sky_low, sky_high, 0.4f);
                                col = both(frame_col * 0.65f, wall_lit) + both(frame_col, sky_mid) * (0.28f + 0.52f * side_d / std::max(deep_len, 0.1f));
                            } else if (stained) {
                                // Water Temple jewel mosaic: orange blossom, red petals, green leaves, violet arch in dark blue metal.
                                const auto st = jewel_in(atx, aty, shape.half, shape.tall);
                                const Colour stone = jewel_stone_rgb(st.first);
                                const float up_t = clamp01(0.5f - 0.5f * aty / shape.tall);
                                const Colour jsky = mixc(sky_low, sky_high, up_t);
                                const float jmix = past_edge(st.second - 0.16f, 0.65f);
                                const Colour metal = both({0.11f, 0.13f, 0.37f}, wall_lit) * 0.85f;
                                const Colour lit_stone = both(stone, jsky) * (through_glass * (0.45f + 1.00f * water_light(atx, aty)) * 1.85f) +
                                                         both(stone * 0.26f, wall_lit);
                                col = mixc(metal, lit_stone, jmix);
                                if (dark_) col = mixc(metal, Colour{0.10f, 0.11f, 0.18f}, jmix);
                            } else {
                                // Leaded / barred / storm / lancet glass.
                                const float soft = 0.26f;
                                const float glass = passes_window(window.style, atx, aty, shape.half, shape.tall, soft, op, op_arch);
                                const float up_t = clamp01(0.5f - 0.5f * aty / shape.tall);
                                const float cell_x = window.style == RoomWindow::kLattice ? std::floor((atx + aty * 0.771f) / 5.4f) : std::floor(atx / 7.0f + 0.5f);
                                const float cell_y = window.style == RoomWindow::kLattice ? std::floor((atx - aty * 0.771f) / 5.4f) : std::floor((aty - 1.0f) / 5.2f + 0.5f);
                                const float own = fractf(fast_sin(cell_x * 12.9898f + cell_y * 78.233f + seed) * 437.5453f);
                                Colour seen = mixc(sky_low, sky_high, clamp01(up_t + 0.35f * (own - 0.5f))) * (0.86f + 0.26f * fractf(own * 7.3f));
                                if (op && op->panes.others > 0.0f) {
                                    const float cut_y = op->has_middle ? 0.0f : op->upright.apart * 0.5f;
                                    const float pcx = std::floor((atx - cut_y) / std::max(op->upright.apart, 1.0f));
                                    const float pcy = std::floor((aty - shape.tall) / std::max(op->level.apart, 1.0f));
                                    if (fractf(fast_sin(pcx * 12.9f + pcy * 78.2f + 1.0f) * 437.5f) < op->panes.others) seen = both(seen, op->panes.colour);
                                }
                                const Colour bar = has_iron ? both(look.iron, wall_lit) * 0.90f : both({0.16f, 0.14f, 0.14f}, wall_lit) * 0.70f;
                                col = dark_ ? mixc(bar, Colour{0.10f, 0.11f, 0.15f}, glass) : mixc(bar, seen, glass);
                                if (window.style == RoomWindow::kLattice) {
                                    const float bx = clamp01((1.0f - std::fabs(atx / 0.78f)) * (0.78f / soft) + 0.5f);
                                    const float by = clamp01((1.0f - std::fabs(aty / 0.62f)) * (0.62f / soft) + 0.5f);
                                    const float oak = std::max(bx, by);
                                    if (oak > 0.01f) col = mixc(col, both(frame_col * 0.78f, wall_lit), oak);
                                }
                            }
                        }
                        drow[x] = std::max(drow[x], z);
                        crow[x] = pack_rgb(shoulder_one(col.red), shoulder_one(col.green), shoulder_one(col.blue));
                    }
                }
            };
            fill_win(pts[0], pts[1], pts[2]);
            fill_win(pts[2], pts[3], pts[0]);
        }
    }

    struct EdgeSetup {
        int x0, y0, x1, y1;
        float ds_dx, ds_dy, dt_dx, dt_dy, dw_dx;
        bool valid;
    };

    static EdgeSetup setup_triangle(const Sample& a, const Sample& b, const Sample& c, int width, int high) {
        const int x0 = std::max(0, static_cast<int>(std::min({a.x, b.x, c.x})));
        const int y0 = std::max(0, static_cast<int>(std::min({a.y, b.y, c.y})));
        const int x1 = std::min(width, static_cast<int>(std::max({a.x, b.x, c.x}) + 1.0f));
        const int y1 = std::min(high, static_cast<int>(std::max({a.y, b.y, c.y}) + 1.0f));
        if (x1 <= x0 || y1 <= y0) return {0, 0, 0, 0, 0, 0, 0, 0, 0, false};
        const float bx = b.x - a.x, by = b.y - a.y, cx = c.x - a.x, cy = c.y - a.y;
        const float cross = bx * cy - by * cx;
        if (std::abs(cross) < 0.001f) return {0, 0, 0, 0, 0, 0, 0, 0, 0, false};
        const float inv = 1.0f / cross;
        const float ds_dx = cy * inv, ds_dy = -cx * inv, dt_dx = -by * inv, dt_dy = bx * inv;
        return {x0, y0, x1, y1, ds_dx, ds_dy, dt_dx, dt_dy, -(ds_dx + dt_dx), true};
    }

    static bool span_of(const EdgeSetup& e, float s0, float t0, int& start, int& end) {
        constexpr float kEps = 0.0001f;
        float lo = 0.0f, hi = static_cast<float>(e.x1 - e.x0 - 1);
        const auto clip = [&](float v, float dv) {
            if (dv > 1e-7f) lo = std::max(lo, (-kEps - v) / dv);
            else if (dv < -1e-7f) hi = std::min(hi, (-kEps - v) / dv);
            else if (v < -kEps) hi = -1.0f;
        };
        clip(s0, e.ds_dx);
        clip(t0, e.dt_dx);
        clip(1.0f - s0 - t0, e.dw_dx);
        const int k0 = static_cast<int>(std::ceil(lo)), k1 = static_cast<int>(std::floor(hi));
        if (k0 > k1) return false;
        start = e.x0 + k0;
        end = e.x0 + k1;
        return true;
    }

    static void fill_flat(const Sample& a, const Sample& b, const Sample& c, uint32_t ink, std::vector<uint32_t>& colour, std::vector<float>& depth, int width, int high) {
        const EdgeSetup e = setup_triangle(a, b, c, width, high);
        if (!e.valid) return;
        const float bz = b.z - a.z, cz = c.z - a.z;
        const float dz_dx = bz * e.ds_dx + cz * e.dt_dx;
        const float dx0 = static_cast<float>(e.x0) + 0.5f - a.x;
        float s_row = dx0 * e.ds_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.ds_dy;
        float t_row = dx0 * e.dt_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.dt_dy;
        for (int y = e.y0; y < e.y1; ++y, s_row += e.ds_dy, t_row += e.dt_dy) {
            int start = 0, end = 0;
            if (!span_of(e, s_row, t_row, start, end)) continue;
            const float k = static_cast<float>(start - e.x0);
            float z = a.z + bz * (s_row + k * e.ds_dx) + cz * (t_row + k * e.dt_dx);
            uint32_t* crow = &colour[static_cast<size_t>(y * width)];
            float* drow = &depth[static_cast<size_t>(y * width)];
            for (int x = start; x <= end; ++x, z += dz_dx) {
                if (z + 0.01f >= drow[x]) {
                    drow[x] = z;
                    crow[x] = ink;
                }
            }
        }
    }

    void fill_solid(const Sample& a, const Sample& b, const Sample& c) {
        const EdgeSetup e = setup_triangle(a, b, c, width_, rows_);
        if (!e.valid) return;
        const float bz = b.z - a.z, cz = c.z - a.z;
        const float br = b.lr - a.lr, cr = c.lr - a.lr, bg = b.lg - a.lg, cg = c.lg - a.lg, bb = b.lb - a.lb, cb = c.lb - a.lb;
        const float dz_dx = bz * e.ds_dx + cz * e.dt_dx;
        const int dlr = static_cast<int>((br * e.ds_dx + cr * e.dt_dx) * 65536.0f);
        const int dlg = static_cast<int>((bg * e.ds_dx + cg * e.dt_dx) * 65536.0f);
        const int dlb = static_cast<int>((bb * e.ds_dx + cb * e.dt_dx) * 65536.0f);
        const float dx0 = static_cast<float>(e.x0) + 0.5f - a.x;
        float s_row = dx0 * e.ds_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.ds_dy;
        float t_row = dx0 * e.dt_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.dt_dy;
        const uint32_t ink = paint_, fl_shifted = flags_ << 24;
        for (int y = e.y0; y < e.y1; ++y, s_row += e.ds_dy, t_row += e.dt_dy) {
            int start = 0, end = 0;
            if (!span_of(e, s_row, t_row, start, end)) continue;
            const float k = static_cast<float>(start - e.x0);
            const float s = s_row + k * e.ds_dx, t = t_row + k * e.dt_dx;
            float z = a.z + bz * s + cz * t;
            int lr = static_cast<int>((a.lr + br * s + cr * t) * 65536.0f);
            int lg = static_cast<int>((a.lg + bg * s + cg * t) * 65536.0f);
            int lb = static_cast<int>((a.lb + bb * s + cb * t) * 65536.0f);
            uint32_t* crow = colour_row(y);
            float* drow = depth_row(y);
            for (int x = start; x <= end; ++x, z += dz_dx, lr += dlr, lg += dlg, lb += dlb) {
                if (z + 0.01f >= drow[x]) {
                    drow[x] = z;
                    crow[x] = lit_rgb_i(ink, lr >> 8, lg >> 8, lb >> 8, fl_shifted);
                }
            }
        }
    }

    // WallCourses plain stone triangle rasterizer with shared mortar joints & worn upper-edge relief (stone_shaders.h worked_stone).
    void fill_plain(const Sample& a, const Sample& b, const Sample& c, bool crown, bool is_brick, bool is_edge, float loose) {
        const EdgeSetup e = setup_triangle(a, b, c, width_, rows_);
        if (!e.valid) return;
        const float bz = b.z - a.z, cz = c.z - a.z;
        const float bu = b.u - a.u, cu = c.u - a.u, bv = b.v - a.v, cv = c.v - a.v;
        const float br = b.lr - a.lr, cr = c.lr - a.lr, bg = b.lg - a.lg, cg = c.lg - a.lg, bb = b.lb - a.lb, cb = c.lb - a.lb;
        const float dz_dx = bz * e.ds_dx + cz * e.dt_dx;
        const float du_dx = bu * e.ds_dx + cu * e.dt_dx, dv_dx = bv * e.ds_dx + cv * e.dt_dx;
        const int dlr = static_cast<int>((br * e.ds_dx + cr * e.dt_dx) * 65536.0f);
        const int dlg = static_cast<int>((bg * e.ds_dx + cg * e.dt_dx) * 65536.0f);
        const int dlb = static_cast<int>((bb * e.ds_dx + cb * e.dt_dx) * 65536.0f);
        const float dx0 = static_cast<float>(e.x0) + 0.5f - a.x;
        float s_row = dx0 * e.ds_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.ds_dy;
        float t_row = dx0 * e.dt_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.dt_dy;
        const uint32_t ink = paint_, fl_shifted = flags_ << 24;
        const float ledge = crown ? 19.0f : 4.0f;
        const float joint_hi = 0.5f + 0.4f * wall_rough_;
        const float inv_joint_span = 1.0f / (joint_hi + 0.1f);
        for (int y = e.y0; y < e.y1; ++y, s_row += e.ds_dy, t_row += e.dt_dy) {
            int start = 0, end = 0;
            if (!span_of(e, s_row, t_row, start, end)) continue;
            const float k = static_cast<float>(start - e.x0);
            const float s = s_row + k * e.ds_dx, t = t_row + k * e.dt_dx;
            float z = a.z + bz * s + cz * t;
            float u = a.u + bu * s + cu * t, v = a.v + bv * s + cv * t;
            int lr = static_cast<int>((a.lr + br * s + cr * t) * 65536.0f);
            int lg = static_cast<int>((a.lg + bg * s + cg * t) * 65536.0f);
            int lb = static_cast<int>((a.lb + bb * s + cb * t) * 65536.0f);
            uint32_t* crow = colour_row(y);
            float* drow = depth_row(y);
            for (int x = start; x <= end; ++x, z += dz_dx, u += du_dx, v += dv_dx, lr += dlr, lg += dlg, lb += dlb) {
                if (z + 0.01f < drow[x]) continue;
                drow[x] = z;
                if (is_edge) {
                    crow[x] = lit_rgb_i(ink, lr >> 8, lg >> 8, lb >> 8, fl_shifted);
                } else {
                    const float side = (0.5f - std::fabs(u - 0.5f)) * 16.0f;
                    float oz = 0.0f, ow = 0.0f;
                    if (is_brick) {
                        oz = std::min(side, (0.5f - std::fabs(v - 0.5f)) * 8.0f);
                        ow = std::max(oz - 1.0f, 0.0f);
                    } else {
                        const float up = v * 2.0f - 1.0f;
                        const float over = up < 0.0f ? up * 10.0f : up * ledge;
                        oz = std::min(side, std::min((up + 1.0f) * 10.0f, (1.0f - up) * ledge));
                        ow = std::fabs(over);
                    }
                    const float jt = clamp01((oz - loose + 0.1f) * inv_joint_span);
                    const float stone_j = 0.38f + 0.62f * jt * jt * (3.0f - 2.0f * jt);
                    float mod = stone_j;
                    if (ow < 1.6f) {
                        const float et = clamp01((ow - 0.2f) * (1.0f / 1.4f));
                        mod *= 1.0f + 0.22f * (1.0f - et * et * (3.0f - 2.0f * et));
                    }
                    const int mi = static_cast<int>(mod * 256.0f + 0.5f);
                    crow[x] = lit_rgb_i(ink, ((lr >> 8) * mi) >> 8, ((lg >> 8) * mi) >> 8, ((lb >> 8) * mi) >> 8, fl_shifted);
                }
            }
        }
    }

    void fill_leaves(const Sample& a, const Sample& b, const Sample& c) {
        const EdgeSetup e = setup_triangle(a, b, c, width_, rows_);
        if (!e.valid) return;
        const float bz = b.z - a.z, cz = c.z - a.z;
        const float bu = b.u - a.u, cu = c.u - a.u, bv = b.v - a.v, cv = c.v - a.v;
        const float br = b.lr - a.lr, cr = c.lr - a.lr, bg = b.lg - a.lg, cg = c.lg - a.lg, bb = b.lb - a.lb, cb = c.lb - a.lb;
        const float dz_dx = bz * e.ds_dx + cz * e.dt_dx;
        const float du_dx = bu * e.ds_dx + cu * e.dt_dx, dv_dx = bv * e.ds_dx + cv * e.dt_dx;
        const int dlr = static_cast<int>((br * e.ds_dx + cr * e.dt_dx) * 65536.0f);
        const int dlg = static_cast<int>((bg * e.ds_dx + cg * e.dt_dx) * 65536.0f);
        const int dlb = static_cast<int>((bb * e.ds_dx + cb * e.dt_dx) * 65536.0f);
        const float dx0 = static_cast<float>(e.x0) + 0.5f - a.x;
        float s_row = dx0 * e.ds_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.ds_dy;
        float t_row = dx0 * e.dt_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.dt_dy;
        const int lw = leaves_->width, lh = leaves_->height;
        const uint32_t* src = leaves_->ink.data();
        const uint32_t fl_shifted = flags_ << 24;
        for (int y = e.y0; y < e.y1; ++y, s_row += e.ds_dy, t_row += e.dt_dy) {
            int start = 0, end = 0;
            if (!span_of(e, s_row, t_row, start, end)) continue;
            const float k = static_cast<float>(start - e.x0);
            const float s = s_row + k * e.ds_dx, t = t_row + k * e.dt_dx;
            float z = a.z + bz * s + cz * t;
            float u = a.u + bu * s + cu * t, v = a.v + bv * s + cv * t;
            int lr = static_cast<int>((a.lr + br * s + cr * t) * 65536.0f);
            int lg = static_cast<int>((a.lg + bg * s + cg * t) * 65536.0f);
            int lb = static_cast<int>((a.lb + bb * s + cb * t) * 65536.0f);
            uint32_t* crow = colour_row(y);
            float* drow = depth_row(y);
            for (int x = start; x <= end; ++x, z += dz_dx, u += du_dx, v += dv_dx, lr += dlr, lg += dlg, lb += dlb) {
                if (z + 0.01f < drow[x]) continue;
                const int iu = std::clamp(static_cast<int>(u), 0, lw - 1);
                const int iv = std::clamp(static_cast<int>(v), 0, lh - 1);
                const uint32_t ink = src[iv * lw + iu];
                if (!ink) continue;
                drow[x] = z;
                crow[x] = lit_rgb_i(ink, lr >> 8, lg >> 8, lb >> 8, fl_shifted);
            }
        }
    }

    void fill_page(const Sample& a, const Sample& b, const Sample& c) {
        const EdgeSetup e = setup_triangle(a, b, c, width_, rows_);
        if (!e.valid) return;
        const float bz = b.z - a.z, cz = c.z - a.z;
        const float bu = b.u - a.u, cu = c.u - a.u, bv = b.v - a.v, cv = c.v - a.v;
        const float br = b.lr - a.lr, cr = c.lr - a.lr, bg = b.lg - a.lg, cg = c.lg - a.lg, bb = b.lb - a.lb, cb = c.lb - a.lb;
        const float dz_dx = bz * e.ds_dx + cz * e.dt_dx;
        const float du_dx = bu * e.ds_dx + cu * e.dt_dx, dv_dx = bv * e.ds_dx + cv * e.dt_dx;
        const int dlr = static_cast<int>((br * e.ds_dx + cr * e.dt_dx) * 65536.0f);
        const int dlg = static_cast<int>((bg * e.ds_dx + cg * e.dt_dx) * 65536.0f);
        const int dlb = static_cast<int>((bb * e.ds_dx + cb * e.dt_dx) * 65536.0f);
        const float dx0 = static_cast<float>(e.x0) + 0.5f - a.x;
        float s_row = dx0 * e.ds_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.ds_dy;
        float t_row = dx0 * e.dt_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.dt_dy;
        const int pw = page_stride_, ph = page_height_;
        const ColourBands& pcol = page_->colours;
        const ByteBands& ptone = page_->tones;
        const uint32_t fl_shifted = flags_ << 24;
        for (int y = e.y0; y < e.y1; ++y, s_row += e.ds_dy, t_row += e.dt_dy) {
            int start = 0, end = 0;
            if (!span_of(e, s_row, t_row, start, end)) continue;
            const float k = static_cast<float>(start - e.x0);
            const float s = s_row + k * e.ds_dx, t = t_row + k * e.dt_dx;
            float z = a.z + bz * s + cz * t;
            float u = a.u + bu * s + cu * t, v = a.v + bv * s + cv * t;
            int lr = static_cast<int>((a.lr + br * s + cr * t) * 65536.0f);
            int lg = static_cast<int>((a.lg + bg * s + cg * t) * 65536.0f);
            int lb = static_cast<int>((a.lb + bb * s + cb * t) * 65536.0f);
            uint32_t* crow = colour_row(y);
            float* drow = depth_row(y);
            for (int x = start; x <= end; ++x, z += dz_dx, u += du_dx, v += dv_dx, lr += dlr, lg += dlg, lb += dlb) {
                if (z + 0.01f < drow[x]) continue;
                const int iu = static_cast<int>(u), iv = static_cast<int>(v);
                if (static_cast<unsigned>(iu) >= static_cast<unsigned>(pw) || static_cast<unsigned>(iv) >= static_cast<unsigned>(ph)) continue;
                const uint32_t ink = pcol.row(static_cast<size_t>(iv))[iu];
                if (!(ink >> 24)) continue;
                drow[x] = z;
                const int pt = static_cast<int>(ptone.row(static_cast<size_t>(iv))[iu]);
                crow[x] = lit_rgb_i(ink, ((lr >> 8) * pt) >> 7, ((lg >> 8) * pt) >> 7, ((lb >> 8) * pt) >> 7, fl_shifted);
            }
        }
    }

    struct Picture { PlantPicture picture; unsigned variant; Leaves leaves; };
    RoomModels& rooms_;
    const RoomModel& room_;
    World& world_;
    Things& things_;
    TiltedCamera::Way eye_, lean_;
    float left_, top_, origin_x_ = 0, origin_y_ = 0;
    int width_, rows_, page_stride_ = 0, page_height_ = 0;
    bool dark_, rain_;
    int wall_light_obj_;
    Tone tone_;
    Mood mood_{};
    WindowLight wlight_{};
    const Opening* opening_ = nullptr;
    Lighting::Sun sun_info_{};
    Sunlight sun_{}, below_{};
    Colour sun_rgb_{0, 0, 0}, below_rgb_{0, 0, 0};
    float sun_way_[3]{0, 0, 1}, below_way_[3]{0, 0, 1};
    float shadow_dx_ = 0.0f, shadow_dy_ = 0.0f, base_level_luma_ = 0.7f;
    StoneVariety variety_;
    float wall_rough_ = 0.0f, wall_swept_ = 0.0f;
    WallGrowth wall_growth_;
    float plant_palette_[kPlantColours * kColoursOfPlant][3]{};
    float wood_palette_[6][3]{};
    std::vector<std::unique_ptr<uint32_t[]>> colours_;
    std::vector<std::unique_ptr<float[]>> depth_;
    std::vector<Tree> trees_;
    std::vector<Picture> plants_;
    int part_ = 0, work_ = RoomPicture::kLay, lighting_row_ = -1;
    size_t solid_at_ = 0, passage_ = 0;
    Props::Range breach_{};
    std::unique_ptr<RoomPicture> paper_;
    const RoomPicture* page_ = nullptr;
    uint32_t paint_ = 0, flags_ = kFlagWritten;
    float solid_gain_ = 1.0f, solid_lit_ = 0.0f;
    const Leaves* leaves_ = nullptr;
};

}  // namespace

struct Miniature::Preparation {
    std::unique_ptr<RoomBuilder> builder;
    std::unique_ptr<Land> surface;
};

Miniature::Miniature(World& world, Graphics& graphics, Picture& picture, RoomModels& rooms, Things& things, TiltedCamera& camera, Lighting& lighting)
    : world_(world), graphics_(graphics), picture_(picture), rooms_(rooms), things_(things), eye_(camera), lighting_(lighting) {}

Miniature::~Miniature() { release(false); }

void Miniature::discard(Page& page) {
    if (page.texture) graphics_.remove_texture(page.texture);
    if (page.index >= 0) {
        if (const auto* model = rooms_.outline_at(page.index)) rooms_.drop_outline(*model);
    }
    page = {};
}

void Miniature::clear_land() {
    preparation_.reset();
    discard(beside_);
    discard(here_);
    room_ = arriving_ = nullptr;
#if defined(__arm__)
    deferred_room_ = -1;
#endif
    rooms_.clear();
}

bool Miniature::enter() {
    arriving_ = nullptr;
    across_ = along_ = 0;
    crossing_ = moved_ = false;
    const auto& level = rooms_.level();
    if (level.next() < 0 || !world_.room.drawn || level.here() != here_.index) {
        lead_ = 0;
        ready_ = -1;
    }
    if (!world_.room.drawn || !room_ || rooms_.outline_at(here_.index) != room_ || !rooms_.matches_outline(*room_)) clear_land();
    if (beside_.index >= 0) {
        const auto* model = preparation_ && preparation_->builder ? &preparation_->builder->model() : rooms_.outline_at(beside_.index);
        if (!model || !rooms_.matches_outline(*model)) {
            preparation_.reset();
            discard(beside_);
        } else if (level.here() == beside_.index) {
            // A fast walk can beat the preparation. Complete only what remains.
            while (preparation_ && advance()) {}
            if (beside_.texture) std::swap(here_, beside_);
        }
    }
    if (here_.index != level.here()) {
        clear_land();
        for (Layer* layer : world_.layers.all()) {
            if (auto* tiles = world_.layers.tile_map_of(*layer)) tiles->map.clear_blocks();
        }
        room_ = rooms_.outline();
        if (!room_) return false;
        here_.index = room_->index;
    } else room_ = rooms_.current();
    return room_ != nullptr;
}

bool Miniature::advance() {
    auto& task = *preparation_;
    if (task.builder) {
        if (task.builder->step()) return true;
        const RoomModel* model = rooms_.finish_outline(std::move(task.builder));
        auto camera = eye_;
        camera.aim(RoomModels::rim(*model));
        camera.look_at(0, 0);
        land_anchor(*model, left_, top_, beside_.left, beside_.top, beside_.width, beside_.rows);
        beside_.serial = model->serial;
        task.surface = std::make_unique<Land>(rooms_, *model, camera, world_, things_, beside_.left, beside_.top,
                                             beside_.width, beside_.rows, beside_.dark, false, wall_light_obj_);
        return true;
    }
    if (task.surface->advance(beside_.passages)) return true;
    rooms_.release_bake(*rooms_.outline_at(beside_.index));
    beside_.texture = graphics_.add_empty_texture(beside_.width, beside_.rows, false);
    if (beside_.texture) task.surface->upload_and_release(graphics_, beside_.texture);
    preparation_.reset();
    if (!beside_.texture) discard(beside_);
    return false;
}

void Miniature::look_ahead() {
    if (rain_ || floor_ <= 0 || !here_.texture || room_->place.is_outdoors) return;
    const Level& level = rooms_.level();
    const int next = level.next();
    double x = 0, y = 0;
    if (!level.find_player(x, y)) return;
    // The game alone commits to a crossing. Until then only warm a likely doorway, never show it.
    int wanted = -1;
    double best = 88 * 88;
    for (const Door& door : level.doors()) {
        if (door.beyond < 0 || door.beyond == room_->index || door.secret || door.veiled || door.status == Door::kCurtain ||
            door.status == Door::kUnused || door.status == Door::kSecret || (next >= 0 && door.beyond != next)) continue;
        if (door.x < room_->left || door.x >= room_->right || door.y < room_->top || door.y >= room_->bottom) continue;
        const double dx = door.x + Door::kWide / 2 - x, dy = door.y + Door::kWide / 2 - y;
        const double score = (dx * dx + dy * dy) * (door.beyond == beside_.index ? 0.6 : 1.0);
        if (next < 0 && score >= best) continue;
        wanted = door.beyond;
        best = score;
        if (next >= 0) break;
    }
    Level::Room place;
    if ((next < 0 && wanted < 0) || !level.find_room(next >= 0 ? next : wanted, place) || place.is_outdoors || place.is_house) return;
    const double gone = next < 0 ? 0 : RoomModels::way(room_->place, place, left_, top_);
    if (gone > 0) pan(place, static_cast<float>(gone));
    if (wanted < 0) return;
    const bool dark = level.is_dark(wanted) && read_whole(world_.scripts.globals().find("GlobalLighting"), 1);
    // Keep at most one spare, and never start another scrolling field or a forest behind the player's back.
    if (place.columns > 64 || place.rows > 64) return;
    if (wanted != beside_.index || beside_.dark != dark) {
#if defined(__arm__)
        // mallinfo walks the free list. When a room did not fit, try it again after a second,
        // or immediately if the game actually starts through its door.
        if (next < 0 && wanted == deferred_room_ && world_.steps_taken < retry_after_) return;
#endif
        preparation_.reset();
        discard(beside_);
#if defined(__arm__)
        // Keep space for the next sprite sheets and for transient geometry alongside this room.
        const int spare = static_cast<int>(envGetHeapSize()) - mallinfo().uordblks;
        if (spare < 10 * 1024 * 1024 + place.columns * place.rows * 2048) {
            deferred_room_ = wanted;
            retry_after_ = world_.steps_taken + 60;
            return;
        }
        deferred_room_ = -1;
#endif
        auto builder = rooms_.start_outline(wanted);
        if (!builder) return;
        beside_.index = wanted;
        beside_.dark = dark;
        preparation_ = std::make_unique<Preparation>();
        preparation_->builder = std::move(builder);
    }
    if (preparation_) {
        const double until = Stopwatch::now() + (next < 0 ? 0.004 : 0.016);
        while (advance() && Stopwatch::now() < until) {}
    }
    if (gone <= 0) return;
    crossing_ = preparation_ != nullptr;
    if (crossing_) {
        // The game has started through the door. While its clock rests between two steps,
        // keep travelling into the shadow of the gate. The game camera catches up at the far wall.
        lead_ += (72.0f - lead_) * 0.017f;
    } else if (beside_.texture && !beside_.dark && !dark_) {
        arriving_ = rooms_.next();
        if (lead_ > 0 && ready_ < 0) ready_ = world_.steps_taken;
    }
}

int Miniature::reveal() const {
    return ready_ < 0 ? 255 : static_cast<int>(std::clamp<int64_t>((world_.steps_taken - ready_) * 24, 0, 255));
}

void Miniature::pan(const Level::Room& place, float gone) {
    if (place.x >= room_->right || place.right() <= room_->left) {
        across_ = place.x >= room_->right ? 1 : -1;
        seam_ = static_cast<float>(across_ > 0 ? room_->right : room_->left);
    } else {
        along_ = place.y >= room_->bottom ? 1 : -1;
    }
    if (lead_ > 0) {
        const float distance = lead_ * (1 - gone);
        const float dx = distance * static_cast<float>(across_), dy = distance * static_cast<float>(along_);
        left_ += dx;
        top_ += dy;
        moved_ = true;
        before_pan_ = graphics_.matrix(Graphics::kView);
        Matrix view = before_pan_;
        view.at[12] -= dx;
        view.at[13] -= dy;
        graphics_.set_matrix(Graphics::kView, view);
    }
    if (along_) seam_ = down(static_cast<float>(along_ > 0 ? room_->bottom : room_->top) - top_);
}

bool Miniature::in_view(double x, double y) const {
    if (!across_ && !along_ && rooms_.level().next() < 0) return true;
    const auto* room = rooms_.room_at(x, y);
    return room == room_ || (room && room == arriving_ && reveal() >= 144);
}

void Miniature::land_point(double wx, double wy, double wz, float& pre_x, float& screen_y) const {
    const auto& page = arriving_ && rooms_.room_at(wx, wy) == arriving_ ? beside_ : here_;
    float ax = page.left, ay = page.top;
    int pw = page.width, pr = page.rows;
    if (!page.texture || (&page == &here_ && page.serial != serial_)) land_anchor(*room_, left_, top_, ax, ay, pw, pr);
    const TiltedCamera::Way base_eye = eye_.eye();
    const float lex = base_eye.x + ax + static_cast<float>(pw - 256) * 0.5f;
    const float ley = base_eye.y + ay + static_cast<float>(pr) / (2.0f * kPitch) - 112.0f;
    const float toward = base_eye.z / std::max(base_eye.z - static_cast<float>(wz), 1.0f);
    pre_x = lex + (static_cast<float>(wx) - lex) * toward - left_;
    screen_y = down(ley + (static_cast<float>(wy) - ley) * toward - top_, 0.0f);
}

void Miniature::update(Page& page, const RoomModel& model) {
    const auto live = model.doorways.empty() ? std::vector<Door>{} : rooms_.level().doors();
    for (PassagePicture& part : page.passages) {
        auto wanted = PassagePicture::kWall;
        if (part.id < 0) {
            if (!rooms_.level().holes().empty()) wanted = PassagePicture::kOpen;
        } else {
            const auto door = std::find_if(live.begin(), live.end(), [&](const Door& d) { return d.id == part.id; });
            if (door == live.end()) continue;
            if (!door->secret && !door->veiled && door->status != Door::kCurtain && door->status != Door::kUnused) {
                if (door->status == Door::kLocked || door->status == Door::kHalfLocked) wanted = PassagePicture::kLocked;
                else if (door->status == Door::kClosed || door->status == Door::kHalfClosed) wanted = PassagePicture::kShut;
                if (part.pixels[wanted].empty() || wanted == PassagePicture::kWall) {
                    const bool lit = door->lit && door->status == Door::kOpen && !page.dark && rooms_.level().can_show_light(door->beyond) &&
                                     !lighting_.is_lair(door->beyond) && !lighting_.is_camp();
                    wanted = lit ? PassagePicture::kOpen : PassagePicture::kDim;
                }
            }
        }
        if (wanted == part.shown) continue;
        graphics_.fill_texture(page.texture, part.area, part.pixels[wanted].data());
        part.shown = wanted;
    }
}

void Miniature::background() {
    float x = 0, y = 0;
    int page_width = 0, rows = 0;
    land_anchor(*room_, left_, top_, x, y, page_width, rows);
    const bool needs_bake = !here_.texture || here_.serial != serial_ || here_.dark != dark_ || here_.rain != rain_ || here_.left != x || here_.top != y || here_.width != page_width || here_.rows != rows;
    if (needs_bake) {
        here_.passages.clear();
        if (here_.texture) {
            graphics_.remove_texture(std::exchange(here_.texture, 0));
            SdlFlat::before_room(graphics_);
        }
        if (room_->baked_dropped) {
            clear_land();
            room_ = rooms_.outline();
            if (!room_) return;
            serial_ = room_->serial;
        }
        Land surface(rooms_, *room_, eye_, world_, things_, x, y, page_width, rows, dark_, rain_, wall_light_obj_);
        while (surface.advance(here_.passages)) {}
        // Release static room bake meshes and painted floor buffers before allocating `here_.texture` so
        // `here_.texture` lands in freed space and the room retains only live collision/lighting data.
        rooms_.release_bake(*room_);
        here_.texture = graphics_.add_empty_texture(page_width, rows, false);
        if (!here_.texture) {
            SdlFlat::before_room(graphics_);
            here_.texture = graphics_.add_empty_texture(page_width, rows, false);
        }
        if (!here_.texture) return;
        here_.serial = serial_;
        here_.index = room_->index;
        here_.dark = dark_;
        here_.rain = rain_;
        here_.left = x;
        here_.top = y;
        here_.width = page_width;
        here_.rows = rows;
        here_.strips = 0;
        surface.upload_and_release(graphics_, here_.texture);
    }
    update(here_, *room_);
    if (arriving_) update(beside_, *arriving_);
    const auto saved = graphics_.settings();
    graphics_.set_shader(-1);
    graphics_.set_filter(true);
    graphics_.set_blending(false);
    // Widen the ground pass into the spare target margins beside view 1 so the top corners of the
    // tilted perspective projection sample real geometry instead of clamping at x=0 and x=256.
    const int target = graphics_.target();
    const Graphics::Detail detail = graphics_.detail(target);
    const Area logical = graphics_.port();
    const Area port = detail.pixels(logical);
    const Area target_area = detail.pixels({0, 0, graphics_.width(target), graphics_.height(target)});
    margin_ = 0;
    if (detail.across > 0) {
        const float top_w = std::max(0.5f, light_.width_at(0.0f));
        const int need = std::clamp(static_cast<int>(std::ceil(128.0f / top_w - 128.0f)) + 4, 0, MiniatureLight::kPad);
        const int avail = std::min({need, port.x, target_area.width - (port.x + port.width)});
        if (avail > 0) {
            const int logical_pad = static_cast<int>(std::lround(static_cast<float>(avail) / detail.across));
            const Area wide_logical{logical.x - logical_pad, logical.y, logical.width + 2 * logical_pad, logical.height};
            const Area wide_phys = detail.pixels(wide_logical);
            if (wide_phys.x == port.x - avail && wide_phys.width == port.width + 2 * avail) {
                margin_ = avail;
                graphics_.set_view(left_ - static_cast<float>(margin_), top_, static_cast<float>(MiniatureLight::kWidth + 2 * margin_),
                                   static_cast<float>(MiniatureLight::kHeight), wide_logical);
            }
        }
    }
    if (across_ || along_) {
        const auto plain = graphics_.plain();
        auto* v = graphics_.quads(1, plain.texture);
        const float left = left_ - static_cast<float>(margin_), right = left_ + static_cast<float>(MiniatureLight::kWidth + margin_), bottom = top_ + MiniatureLight::kHeight;
        *v++ = {left, top_, 0xff000000u, plain.u, plain.v};
        *v++ = {right, top_, 0xff000000u, plain.u, plain.v};
        *v++ = {right, bottom, 0xff000000u, plain.u, plain.v};
        *v++ = {left, bottom, 0xff000000u, plain.u, plain.v};
    }
    bands(here_);
    if (arriving_) bands(beside_);
    graphics_.set_settings(saved);
}

void Miniature::bands(Page& page) {
    const int strips = page.rows / 4;
    const float world_h = static_cast<float>(page.rows) / kPitch;
    const float inv_strips = 1.0f / static_cast<float>(strips);
    if (page.strips != strips || page.strip_top != top_ || page.strip_scale != light_.scale || page.strip_step != light_.step) {
        page.strips = strips;
        page.strip_top = top_;
        page.strip_scale = light_.scale;
        page.strip_step = light_.step;
        for (int i = 0; i <= strips; ++i) page.strip_y[i] = down(page.top - top_ + world_h * (static_cast<float>(i) * inv_strips));
    }
    const int side = &page == &here_ ? 1 : -1;
    const float l = left_ - static_cast<float>(margin_);
    const float r = left_ + static_cast<float>(MiniatureLight::kWidth + margin_);
    const float x0 = std::max({page.left, l, side * across_ < 0 ? seam_ : l});
    const float x1 = std::min({page.left + static_cast<float>(page.width), r, side * across_ > 0 ? seam_ : r});
    const float top = side * along_ < 0 ? std::max(0.0f, seam_) : 0.0f;
    const float bottom = side * along_ > 0 ? std::min<float>(MiniatureLight::kHeight, seam_) : MiniatureLight::kHeight;
    if (x1 <= x0 || bottom <= top) return;
    int first_strip = 0;
    while (first_strip < strips && page.strip_y[first_strip + 1] <= top) ++first_strip;
    int last_strip = strips;
    while (last_strip > first_strip && page.strip_y[last_strip - 1] >= bottom) --last_strip;
    if (last_strip <= first_strip) return;
    const float u0 = (x0 - page.left) / static_cast<float>(page.width);
    const float u1 = (x1 - page.left) / static_cast<float>(page.width);
    const uint32_t ink = 0xff000000u | (0x010101u * static_cast<uint32_t>(side > 0 ? 255 : reveal()));
    auto* to = graphics_.quads(last_strip - first_strip, page.texture);
    for (int i = first_strip; i < last_strip; ++i) {
        const float a = page.strip_y[i], b = page.strip_y[i + 1];
        const float y0 = top > 0 ? std::max(a, top) : a, y1 = bottom < MiniatureLight::kHeight ? std::min(b, bottom) : b;
        const float v0 = (static_cast<float>(i) + (y0 - a) / (b - a)) * inv_strips;
        const float v1 = (static_cast<float>(i) + (y1 - a) / (b - a)) * inv_strips;
        *to++ = {x0, top_ + y0, ink, u0, v0};
        *to++ = {x1, top_ + y0, ink, u1, v0};
        *to++ = {x1, top_ + y1, ink, u1, v1};
        *to++ = {x0, top_ + y1, ink, u0, v1};
    }
}

// The game's HUD and menu crop remain on the stage. Its sides show the same geometry beyond
// the stage, using the exact same tilted projection, padded light field, haze and edge glows.
bool Miniature::around(const Placing& place, const Rectangle& window) {
    if (!drawn_ || !here_.texture || !place.shown.width || !place.shown.height) return false;
    sides(here_, place, window);
    if (arriving_) sides(beside_, place, window);
    return true;
}

bool Miniature::sides(const Page& page, const Placing& place, const Rectangle& window) {
    const float stage_l = static_cast<float>(place.left);
    const float stage_r = static_cast<float>(place.left + place.shown.width);
    const float stage_t = static_cast<float>(place.top);
    const float stage_b = static_cast<float>(place.top + place.shown.height);
    const float centre = stage_l + static_cast<float>(place.shown.width) * 0.5f;
    const float across = static_cast<float>(place.shown.width) / static_cast<float>(MiniatureLight::kWidth);
    const float high = static_cast<float>(place.shown.height) / static_cast<float>(MiniatureLight::kHeight);
    const bool has_left = window.left < stage_l;
    const bool has_right = window.right > stage_r;
    const bool has_vert = window.top < stage_t || window.bottom > stage_b;
    if (!has_left && !has_right && !has_vert) return true;

    const auto saved = graphics_.settings();
    graphics_.set_shader(-1);
    graphics_.set_filter(true);
    graphics_.set_blending(false);

    if (across_ || along_) {
        const int to = &page == &here_ ? 1 : -1;
        const int split_x = static_cast<int>(std::lround(stage_l + (seam_ - left_) * across));
        const int split_y = static_cast<int>(std::lround(stage_t + seam_ * high));
        const int x0 = to * across_ < 0 ? std::max(0, split_x) : 0;
        const int y0 = to * along_ < 0 ? std::max(0, split_y) : 0;
        const int x1 = to * across_ > 0 ? std::min(split_x, place.window.width) : place.window.width;
        const int y1 = to * along_ > 0 ? std::min(split_y, place.window.height) : place.window.height;
        if (x1 <= x0 || y1 <= y0) {
            graphics_.set_settings(saved);
            return true;
        }
        graphics_.set_clip({x0, y0, x1 - x0, y1 - y0});
    }
    // Reuse the cached vertical strip mapping from background(), clipped cleanly to [0, kHeight].
    constexpr int kMaxBands = 20;
    const int strips = page.strips;
    if (strips < 1) {
        graphics_.set_settings(saved);
        return true;
    }
    const float inv_strips = 1.0f / static_cast<float>(strips);
    const float* const raw_at = page.strip_y;
    float band_at[kMaxBands], band_v[kMaxBands];
    int band_n = 0;
    const float top_at = (window.top - stage_t) / high;
    const float bot_at = (window.bottom - stage_t) / high;
    int first_s = 0;
    while (first_s < strips && raw_at[first_s + 1] <= top_at) ++first_s;
    int last_s = strips;
    while (last_s > first_s && raw_at[last_s - 1] >= bot_at) --last_s;
    const auto interp_v = [&](int idx, float target_at) {
        const float a = raw_at[idx], b = raw_at[idx + 1];
        const float t = (b > a) ? std::clamp((target_at - a) / (b - a), 0.0f, 1.0f) : 0.0f;
        return (static_cast<float>(idx) + t) * inv_strips;
    };
    if (first_s < last_s) {
        if (raw_at[first_s] < top_at) {
            band_at[band_n] = top_at;
            band_v[band_n++] = interp_v(first_s, top_at);
            ++first_s;
        } else if (raw_at[first_s] > top_at) {
            band_at[band_n] = top_at;
            band_v[band_n++] = static_cast<float>(first_s) * inv_strips;
        }
        const int stride = std::max(1, (last_s - first_s + 13) / 14);
        int i = first_s;
        while (i <= last_s && band_n < kMaxBands - 1) {
            if (raw_at[i] >= bot_at) {
                int cut = i;
                while (cut > 0 && raw_at[cut - 1] >= bot_at) --cut;
                band_at[band_n] = bot_at;
                band_v[band_n++] = (cut > 0 && raw_at[cut] > bot_at && raw_at[cut - 1] < bot_at) ? interp_v(cut - 1, bot_at)
                                                                                                  : static_cast<float>(cut) * inv_strips;
                break;
            }
            band_at[band_n] = raw_at[i];
            band_v[band_n++] = static_cast<float>(i) * inv_strips;
            if (i == last_s) break;
            i = std::min(last_s, i + stride);
        }
        if (band_n > 0 && band_at[band_n - 1] < bot_at && band_n < kMaxBands) {
            band_at[band_n] = bot_at;
            band_v[band_n++] = static_cast<float>(last_s) * inv_strips;
        }
    }
    if (band_n < 2) {
        graphics_.set_settings(saved);
        return true;
    }

    const int fade_keep = std::clamp(255 - fade_, 0, 255) * (&page == &here_ ? 255 : reveal()) / 255;
    const auto split_light = [&](uint32_t l, uint32_t& base_ink, uint32_t& over_ink) {
        const auto part = [&](int shift) {
            const int v = static_cast<int>((l >> shift) & 255u) * 2 * fade_keep / 255;
            return std::pair<uint32_t, uint32_t>{static_cast<uint32_t>(std::min(v, 255)) << shift,
                                                 static_cast<uint32_t>(std::clamp(v - 255, 0, 255)) << shift};
        };
        const auto r = part(0), g = part(8), b = part(16);
        base_ink = 0xff000000u | r.first | g.first | b.first;
        over_ink = r.second | g.second | b.second;
    };

    struct SideSpec { float x0, x1; };
    SideSpec sides[3]{};
    int side_count = 0;
    if (has_left) sides[side_count++] = {window.left, stage_l};
    if (has_right) sides[side_count++] = {stage_r, window.right};
    if (has_vert) sides[side_count++] = {stage_l, stage_r};

    constexpr int kCols = 2;
    const int row_quads = band_n - 1;
    struct GridV { float sx, sy, u, v; uint32_t base, over; };
    GridV grid[3][kMaxBands][kCols + 1];
    int over_quads = 0;
    for (int s = 0; s < side_count; ++s) {
        const float x_a = sides[s].x0, x_b = sides[s].x1;
        for (int r = 0; r < band_n; ++r) {
            const float at = band_at[r], v = band_v[r];
            const float at_clamped = std::clamp(at, 0.0f, static_cast<float>(MiniatureLight::kHeight));
            const float sy = stage_t + at * high;
            const float inv_w = 1.0f / (across * light_.width_at(at_clamped));
            for (int c = 0; c <= kCols; ++c) {
                const float sx = x_a + (x_b - x_a) * (static_cast<float>(c) / static_cast<float>(kCols));
                const float x_pre = 128.0f + (sx - centre) * inv_w;
                const float u = std::clamp((left_ - page.left + x_pre) / static_cast<float>(page.width), 0.0f, 1.0f);
                uint32_t base_ink = 0, over_ink = 0;
                split_light(light_.sample(x_pre, at_clamped), base_ink, over_ink);
                grid[s][r][c] = {sx, sy, u, v, base_ink, over_ink};
            }
            if (r > 0) {
                for (int c = 0; c < kCols; ++c) {
                    if (grid[s][r - 1][c].over | grid[s][r - 1][c + 1].over | grid[s][r][c + 1].over | grid[s][r][c].over) ++over_quads;
                }
            }
        }
    }

    const int total_base_quads = side_count * kCols * row_quads;
    Vertex* to = graphics_.quads(total_base_quads, page.texture);
    for (int s = 0; s < side_count; ++s) {
        for (int r = 1; r < band_n; ++r) {
            for (int c = 0; c < kCols; ++c) {
                const GridV &a = grid[s][r - 1][c], &b = grid[s][r - 1][c + 1], &d = grid[s][r][c + 1], &e = grid[s][r][c];
                *to++ = {a.sx, a.sy, a.base, a.u, a.v};
                *to++ = {b.sx, b.sy, b.base, b.u, b.v};
                *to++ = {d.sx, d.sy, d.base, d.u, d.v};
                *to++ = {e.sx, e.sy, e.base, e.u, e.v};
            }
        }
    }

    // Match GPU_TEVSCALE_2 overbright (>1x) only where lamps or bright light push edge light above 127.
    if (over_quads > 0) {
        graphics_.set_blending(true);
        graphics_.set_blend_mode(1);
        Vertex* ov = graphics_.quads(over_quads, page.texture);
        for (int s = 0; s < side_count; ++s) {
            for (int r = 1; r < band_n; ++r) {
                for (int c = 0; c < kCols; ++c) {
                    const GridV &a = grid[s][r - 1][c], &b = grid[s][r - 1][c + 1], &d = grid[s][r][c + 1], &e = grid[s][r][c];
                    if (!(a.over | b.over | d.over | e.over)) continue;
                    *ov++ = {a.sx, a.sy, 0xff000000u | a.over, a.u, a.v};
                    *ov++ = {b.sx, b.sy, 0xff000000u | b.over, b.u, b.v};
                    *ov++ = {d.sx, d.sy, 0xff000000u | d.over, d.u, d.v};
                    *ov++ = {e.sx, e.sy, 0xff000000u | e.over, e.u, e.v};
                }
            }
        }
    }

    // Match the additive depth haze at the top and bottom 34 room rows seamlessly across the stage edges.
    if (fade_keep > 0 && (has_left || has_right)) {
        const auto haze_ink = [&](int row) -> uint32_t {
            const uint32_t h = haze(std::clamp(row, 0, MiniatureLight::kHeight - 1));
            if (!h) return 0;
            const uint32_t r = ((h & 255u) * static_cast<uint32_t>(fade_keep)) / 255u;
            const uint32_t g = (((h >> 8) & 255u) * static_cast<uint32_t>(fade_keep)) / 255u;
            const uint32_t b = (((h >> 16) & 255u) * static_cast<uint32_t>(fade_keep)) / 255u;
            return (r | g | b) ? (0xff000000u | r | (g << 8) | (b << 16)) : 0;
        };
        constexpr int kStepHaze = 12;
        const int margin_sides = (has_left ? 1 : 0) + (has_right ? 1 : 0);
        constexpr int kHazeRows[] = {0, 12, 24, 190, 202, 214};
        int active_haze = 0;
        for (int r0 : kHazeRows) {
            const int r1 = std::min(MiniatureLight::kHeight - 1, r0 + kStepHaze);
            if (haze_ink(r0) || haze_ink(r1)) ++active_haze;
        }
        if (active_haze > 0) {
            graphics_.set_blending(true);
            graphics_.set_blend_mode(1);
            const auto plain = graphics_.plain();
            Vertex* hz = graphics_.quads(active_haze * margin_sides, plain.texture);
            for (int s = 0; s < side_count; ++s) {
                if (sides[s].x0 == stage_l && sides[s].x1 == stage_r) continue;
                for (int r0 : kHazeRows) {
                    const int r1 = std::min(MiniatureLight::kHeight, r0 + kStepHaze);
                    const uint32_t c0 = haze_ink(r0), c1 = haze_ink(std::min(MiniatureLight::kHeight - 1, r1));
                    if (!c0 && !c1) continue;
                    const float y0 = stage_t + static_cast<float>(r0) * high;
                    const float y1 = stage_t + static_cast<float>(r1) * high;
                    const uint32_t k0 = c0 ? c0 : 0xff000000u, k1 = c1 ? c1 : 0xff000000u;
                    *hz++ = {sides[s].x0, y0, k0, plain.u, plain.v};
                    *hz++ = {sides[s].x1, y0, k0, plain.u, plain.v};
                    *hz++ = {sides[s].x1, y1, k1, plain.u, plain.v};
                    *hz++ = {sides[s].x0, y1, k1, plain.u, plain.v};
                }
            }
        }
    }

    // Carry any edge-crossing sconce flames into the 40 px side margins so wall torches never clip at x=0 or x=256.
    if (fade_keep > 0 && flame_count_ > 0 && flame_page_ && (has_left || has_right)) {
        const int step = static_cast<int>((world_.steps_taken / 4) & 63);
        const uint32_t tint = fade_keep == 255 ? 0xffffffffu : (0x00ffffffu | (static_cast<uint32_t>(fade_keep) << 24));
        bool started_flames = false;
        for (size_t i = 0; i < flame_count_; ++i) {
            const FlameSpot& f = flames_[i];
            const float w_scale = light_.width_at(f.y);
            const float fx = 128.0f + (f.pre_x - 128.0f) * w_scale;
            if (fx >= 8.0f && fx <= static_cast<float>(MiniatureLight::kWidth) - 8.0f) continue;
            if (!started_flames) {
                graphics_.set_blending(true);
                graphics_.set_blend_mode(0);
                graphics_.set_filter(true);
                started_flames = true;
            }
            draw_flame(stage_l + fx * across, stage_t + f.y * high, f.tall, step + f.seed, w_scale * across, high, tint);
        }
    }

    // Carry any edge-crossing lamp halos across the stage boundary so flames near the wall never clip sharply.
    if (fade_keep > 0 && count_ > 0 && (has_left || has_right)) {
        bool started_glows = false;
        for (size_t i = 0; i < count_; ++i) {
            const Glow& glow = glows_[i];
            const float gx = 128.0f + (glow.x - 128.0f) * light_.width_at(glow.y);
            if (gx - glow.radius >= 0.0f && gx + glow.radius <= static_cast<float>(MiniatureLight::kWidth)) continue;
            if (!started_glows) {
                graphics_.set_blending(true);
                graphics_.set_blend_mode(1);
                started_glows = true;
            }
            const uint32_t ink = fade_keep == 255 ? glow.ink : lit(glow.ink, fade_keep);
            const float sx = stage_l + gx * across, sy = stage_t + glow.y * high;
            const float sw = glow.radius * 2.0f * across, sh = glow.radius * 2.0f * high;
            spot(sx, sy, sw, sh, ink);
        }
    }

    graphics_.set_settings(saved);
    return true;
}

}  // namespace beyond
#endif
