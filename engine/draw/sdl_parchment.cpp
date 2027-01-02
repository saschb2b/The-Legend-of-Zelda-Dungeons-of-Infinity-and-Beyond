#include "draw/sdl_parchment.h"

#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <new>

namespace beyond::parchment {
namespace {

// Keep the working texture in SDL. It is never given to the chip, never a copy of the screen and at most eight rows high.
template <class Scan>
void draw(SDL_Renderer* renderer, SDL_Rect area, Scan scan) {
    if (area.w < 1 || area.h < 1 || area.w > 1024 || area.h > 1024) return;
    constexpr int rows = 8;
    std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> strip(
        SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, area.w, rows), SDL_DestroyTexture);
    if (!strip || SDL_SetTextureBlendMode(strip.get(), SDL_BLENDMODE_BLEND)) return;
    for (int first = 0; first < area.h; first += rows) {
        const SDL_Rect from{0, 0, area.w, std::min(rows, area.h - first)}, to{area.x, area.y + first, from.w, from.h};
        void* data;
        int pitch;
        if (SDL_LockTexture(strip.get(), nullptr, &data, &pitch)) return;
        for (int y = 0; y < from.h; ++y) {
            auto* row = reinterpret_cast<SDL_Color*>(static_cast<Uint8*>(data) + y * pitch);
            scan(row, first + y);
        }
        SDL_UnlockTexture(strip.get());
        if (SDL_RenderCopy(renderer, strip.get(), &from, &to)) return;
    }
}

Uint8 channel(float value) { return static_cast<Uint8>(std::clamp(value * 255 + 0.5f, 0.0f, 255.0f)); }
float mix(float a, float b, float t) { return a + (b - a) * t; }

// Seed the fibre, wear and pen pressure by the sheet. Interpolate the larger stains on a coarse grid.
int grain(int x, int y) {
    unsigned n = static_cast<unsigned>(x) * 0x9e3779b9u + static_cast<unsigned>(y) * 0x85ebca6bu;
    n = (n ^ (n >> 16)) * 0x7feb352du;
    return static_cast<int>(n >> 24);
}

// Once per sixteen pixels horizontally, interpolate the two ends of the run vertically.
struct Wash {
    int y;
    int cell = std::numeric_limits<int>::min(), left = 0, slope = 0;

    template <bool turned = false>
    float at(int x) {
        const int u = x >> 4;
        if (cell != u) {
            cell = u;
            const int v = y >> 4, b = y & 15;
            const auto corner = [&](int i, int j) { return turned ? grain(j, i) : grain(i, j); };
            const auto end = [&](int i) { return corner(i, v) * (16 - b) + corner(i, v + 1) * b; };
            left = end(u);
            slope = end(u + 1) - left;
        }
        return static_cast<float>(left * 16 + slope * (x & 15)) / 65536;
    }
};

// Folds alternate, with a bright side, a dark side and a thin crease.
float fold(int at, int width, int count) {
    if (!count) return 0;
    const int n = (at * (count + 1) + width / 2) / width;
    if (n < 1 || n > count) return 0;
    const int from = at - n * width / (count + 1);
    if (!from) return -0.095f;
    const float strength = 0.055f * std::max(0.0f, 1 - static_cast<float>(std::abs(from)) / 13);
    return ((n & 1) == (from > 0)) ? strength : -strength;
}

// shd_NovaPlan. In particular known doors and the walls of rooms seen only on a map must remain separate.
// The first three kinds deliberately have zero alpha. They are data, copied with blending off.
SDL_Color sort_pixel(SDL_Color c) {
    if (c.a > 127) {
        if (c.r > 89) return {255, 0, 0, 0};
        if (c.b < 26 && c.g > 89) return {0, 0, 255, 0};
        if (c.b - c.r > 20) {
            if (c.b > 109) return {0, 255, 0, 0};
            if (c.b > 73) return {255, 0, 0, 0};
        } else if (c.r > 51) return {0, 0, 0, 255};
        else if (c.r < 18) return {0, 0, 255, 0};
    }
    return {};
}

// A map is either the game's 256-square surface or the 128-square one filtered down by NovaMap_HalvePlan.
// Visit it in rows with the target switched just once. Restore the caller's clip as SDL forgets it on a switch.
template <class Row>
bool read(SDL_Renderer* renderer, SDL_Texture* source, SDL_Rect area, Row take) {
    SDL_Texture* target = SDL_GetRenderTarget(renderer);
    SDL_Rect clip;
    SDL_RenderGetClipRect(renderer, &clip);
    if (!target || source == target || SDL_SetRenderTarget(renderer, source)) return false;
    bool ok = true;
    SDL_Color row[256];
    for (int y = 0; ok && y < area.h; ++y) {
        const SDL_Rect part{area.x, area.y + y, area.w, 1};
        ok = !SDL_RenderReadPixels(renderer, &part, SDL_PIXELFORMAT_RGBA32, row, part.w * 4) && take(row, part, target);
    }
    if (SDL_SetRenderTarget(renderer, target)) return false;
    SDL_RenderSetClipRect(renderer, clip.w ? &clip : nullptr);
    return ok;
}

}  // namespace

// shd_NovaParchment at panel resolution. Keep its three pigments, area light, folds, painted tabs, worn rim and cast shadow.
void paper(SDL_Renderer* renderer, SDL_Rect page, const Uniform& sheet, const Uniform& look, const Uniform& light, const Uniform& paint) {
    if (page.w <= 0 || page.w > 1024 || page.h <= 0 || page.h > 1024 || light[3] <= 0) return;
    const int seed = static_cast<int>(sheet[3]);
    const int reach = std::clamp(static_cast<int>(look[3] * sheet[2] + 0.5f), 0, 16);
    const int fx = std::clamp(static_cast<int>(look[1]), 0, 3), fy = std::clamp(static_cast<int>(look[2]), 0, 3);
    const float dx = 0.4f / static_cast<float>(page.w), dy = 0.6f / static_cast<float>(page.h);
    const float wear = std::max(0.0f, look[0] * sheet[2]), brown = 1 / std::max(2.0f, 12 * wear);
    const SDL_Rect area{page.x - reach, page.y - reach, page.w + 2 * reach, page.h + 2 * reach};
    // The ARM11 has no integer division. Find the folds once along each axis.
    float vertical[1024];
    for (int x = 0; x < page.w; ++x) vertical[x] = fold(x, page.w, fx);
    const auto alpha = channel(light[3]);
    draw(renderer, area, [&](SDL_Color* row, int j) {
        const int y = j - reach, v = y + 53 * seed;
        const float horizontal = fold(y, page.h, fy);
        Wash wash{v};
        const auto pixel = [&](int i) -> SDL_Color {
            const int x = i - reach, u = x + 37 * seed;
            const int a = std::min(x, page.w - 1 - x), b = std::min(y, page.h - 1 - y);
            const float noise = static_cast<float>(grain(u, v)) / 256;
            const float cloud = wash.at(u);
            const float rubbed = wear * (0.65f + 2.3f * cloud + noise);
            const float inside = static_cast<float>(std::min(a, b) - std::max(0, 3 - std::max(a, b))) - rubbed + 1;
            if (inside <= 0 || x < 0 || x >= page.w) {
                if (!reach) return {};
                const float shade = std::clamp((inside + static_cast<float>(reach + 1)) / static_cast<float>(reach + 1), 0.0f, 1.0f);
                return {0, 0, 0, channel(0.6f * shade * shade * light[3])};
            }

            const float part = dx * static_cast<float>(x) + dy * static_cast<float>(y);
            float lit = 1.07f - 0.20f * part + 0.036f * (noise - 0.5f) + vertical[x] + horizontal;
            const float area_light = std::min(1.0f, 1.25f - 0.8f * part);
            if (paint[3] == 0 && inside * brown >= 1) {
                const auto base = [&](size_t k, float dark, float pale) {
                    return channel(mix(dark, pale, cloud) * lit * mix(1, light[k], area_light));
                };
                return {base(0, 0.808f, 0.918f), base(1, 0.702f, 0.847f), base(2, 0.512f, 0.686f), alpha};
            }
            if (inside < 1.2f) lit += (a < b ? x < page.w / 2 : y < page.h / 2) ? 0.16f : -0.2f;
            const float edge = std::max(0.0f, 1 - inside * brown);
            const float painted = paint[3] * (0.70f + 0.28f * cloud) * std::min(1.0f, inside * 0.6f);
            const auto colour = [&](size_t k, float dark, float pale, float rim) {
                const float paper = mix(mix(dark, pale, cloud), rim, 0.64f * edge * edge);
                const float pigment = mix(paper, paint[k] * (0.90f + 0.22f * noise), painted);
                return channel(pigment * lit * mix(1, light[k], area_light));
            };
            return {colour(0, 0.808f, 0.918f, 0.553f), colour(1, 0.702f, 0.847f, 0.376f), colour(2, 0.512f, 0.686f, 0.192f), alpha};
        };
        for (int x = 0; x < area.w; ++x) row[x] = pixel(x);
    });
}

void sort(SDL_Renderer* renderer, SDL_Texture* source) {
    int w, h, tw, th;
    if (SDL_QueryTexture(source, nullptr, nullptr, &w, &h) || w != 256 || h != w ||
        SDL_QueryTexture(SDL_GetRenderTarget(renderer), nullptr, nullptr, &tw, &th) || tw != w || th != h) return;
    read(renderer, source, {0, 0, w, h}, [](SDL_Color* row, const SDL_Rect& part, SDL_Texture* target) {
        for (int x = 0; x < part.w; ++x) row[x] = sort_pixel(row[x]);
        return !SDL_UpdateTexture(target, &part, row, part.w * 4);
    });
}

// shd_NovaInk. A byte per plan pixel is enough to read a brush-width on each side of the pen.
// The camera and clipping still come from draw_surface_part_ext, including its fractional source rectangle.
void ink(SDL_Renderer* renderer, SDL_Texture* source, SDL_Rect page, SDL_FRect part, const Uniform& plan, const Uniform& ground,
         const Uniform& wall, const Uniform& line) {
    int w, h;
    if (page.w <= 0 || page.h <= 0 || SDL_QueryTexture(source, nullptr, nullptr, &w, &h) || (w != 256 && w != 128) || w != h) return;
    const int pen = std::max(1, static_cast<int>(std::round(1 / std::max(plan[1], 0.25f))));
    const int margin = pen + 1;  // A wobble of the pen can put a sample one pixel beyond the crop.
    const SDL_Rect whole{0, 0, w, h};
    const SDL_Rect sample{static_cast<int>(std::floor(part.x)) - margin, static_cast<int>(std::floor(part.y)) - margin,
                          static_cast<int>(std::ceil(part.w)) + 2 * margin + 1, static_cast<int>(std::ceil(part.h)) + 2 * margin + 1};
    SDL_Rect crop;
    if (!SDL_IntersectRect(&whole, &sample, &crop)) return;
    w = crop.w;
    h = crop.h;
    enum Kind : Uint8 { empty, visited, stone, unknown, outline };
    std::unique_ptr<Kind[]> cells(new (std::nothrow) Kind[static_cast<size_t>(w * h)]);
    if (!cells || !read(renderer, source, crop, [&](SDL_Color* row, const SDL_Rect& piece, SDL_Texture*) {
        for (int x = 0; x < w; ++x) {
            const auto c = row[x];
            const auto most = std::max({c.r, c.g, c.b, c.a});
            const Kind kind = most < 64 ? empty : c.r == most ? visited : c.g == most ? stone : c.b == most ? unknown : outline;
            cells[static_cast<size_t>((piece.y - crop.y) * w + x)] = kind;
        }
        return true;
    })) return;
    const auto at = [&](int x, int y) {
        return x < 0 || x >= w || y < 0 || y >= h ? empty : cells[static_cast<size_t>(y * w + x)];
    };
    const bool large = plan[2] > 0;
    const int seed = static_cast<int>(plan[3]);
    const float du = part.w / static_cast<float>(page.w), dv = part.h / static_cast<float>(page.h);
    // floorf is a library call on this CPU. Negative samples are outside the plan.
    const auto cell = [](float t) {
        const int truncated = static_cast<int>(t);
        return truncated - (t < static_cast<float>(truncated));
    };
    draw(renderer, page, [&](SDL_Color* row, int y) {
        const int v = y + 29 * seed;
        const float ty = part.y + dv * (static_cast<float>(y) + 0.5f);
        Wash wash{v}, hand{v}, pressure{2 * v};
        const auto pixel = [&](int x) -> SDL_Color {
            const int u = x + 17 * seed;
            const float tx = part.x + du * (static_cast<float>(x) + 0.5f);
            const float cloud = wash.at(u);
            const int i = cell(tx + (large ? cloud - 0.5f : 0)) - crop.x;
            const int j = cell(ty + (large ? hand.at<true>(u) - 0.5f : 0)) - crop.y;
            const Kind here = at(i, j);
            const Kind a = at(i - pen, j), b = at(i + pen, j), c = at(i, j - pen), d = at(i, j + pen);
            const int around = (a != empty) + (b != empty) + (c != empty) + (d != empty);
            if (!here) return {92, 59, 31, static_cast<Uint8>(around * 24)};
            const bool been = here == visited || here == stone;
            const bool inner = large && (here == stone || here == outline) && (here != a || here != b || here != c || here != d);
            if (around < 4 || inner) {
                const float strength = been ? (large ? 1.0f : 0.75f) : (around < 4 ? 0.72f : 0.36f);
                return {channel(line[0]), channel(line[1]), channel(line[2]), channel(strength * (0.8f + 0.28f * cloud))};
            }
            if (!been) return {};
            const auto& paint = large && here == stone ? wall : ground;
            const float colour = 0.9f + 0.22f * cloud;
            const float alpha = paint[3] * (0.84f + 0.34f * pressure.at<true>(2 * u));
            return {channel(paint[0] * colour), channel(paint[1] * colour), channel(paint[2] * colour), channel(alpha)};
        };
        for (int x = 0; x < page.w; ++x) row[x] = pixel(x);
    });
}

}  // namespace beyond::parchment
#endif
