#include "accelerator.h"

#include <3ds.h>
#include <citro3d.h>
#include "room_shader_shbin.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/log.h"
#include "panel.h"

namespace beyond::ctr {

namespace {

constexpr unsigned kBatch = 2048, kCapacity = 8192;
// Bound the cache by the space left after the LCD, command lists and sound buffers.
constexpr unsigned kKeepLinear = 384 * 1024;
constexpr unsigned kScreen = 0, kLost = ~0u;
constexpr int kRoomWidth = 256, kRoomHeight = 224;
constexpr u32 kTransfer = GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8);

struct Point {
    float x, y;
    SDL_Color colour;
    float u, v, s, t;
};

struct Canvas {
    C3D_Tex colour{};
    C3D_RenderTarget* target = nullptr;
    unsigned name = kLost;
    SDL_Texture* image = nullptr;

    bool make(int w, int h) {
        if (!C3D_TexInitVRAM(&colour, static_cast<u16>(w), static_cast<u16>(h), GPU_RGBA8)) return false;
        C3D_TexSetWrap(&colour, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
        target = C3D_RenderTargetCreateFromTex(&colour, GPU_TEXFACE_2D, 0, -1);
        return target != nullptr;
    }
    void close() {
        if (target) C3D_RenderTargetDelete(target);
        if (colour.data) C3D_TexDelete(&colour);
        *this = {};
    }
};

struct Page {
    C3D_Tex texture{};
    SDL_Texture* image = nullptr;
    int width = 0, height = 0, first = 0, last = 0;
    unsigned used = 0;
};

struct Chip {
    DVLB_s* shader = nullptr;
    shaderProgram_s program{};
    Point* points = nullptr;
    u16* indices = nullptr;
    Canvas room, lens, crop, hud, lcd;
    C3D_Tex lights{}, glass{};
    int serial = -1, glass_top = 0, glass_bottom = 0;
    float camera_x = 0, camera_y = 0;
    Page pages[80]{};
    unsigned camera = kLost, stamp = 0, used = 0;
    bool started = false, tried = false, good = false, active = false, projected = false;
    bool open();
    void begin();
    void wait();
    Canvas* find(unsigned name);
    Page* sample(SDL_Renderer* renderer, SDL_Texture* image, bool mask);
    void setup(Canvas& canvas, C3D_Tex& source, const SDL_Rect& clip, SDL_BlendMode blend, bool smooth, bool lamp = false);
    void send(unsigned count);
} chip;

SDL_Surface* screen = nullptr;

}  // namespace

void open_room(SDL_Surface* pixels) { screen = pixels; }

void close_room() {
    auto& gpu = chip;
    if (gpu.started) {
        if (gpu.active) C3D_FrameEnd(0);
        C3D_FrameBegin(0);
        C3D_FrameEnd(0);
        for (auto& page : gpu.pages) if (page.texture.data) C3D_TexDelete(&page.texture);
        for (Canvas* canvas : {&gpu.lcd, &gpu.hud, &gpu.crop, &gpu.lens, &gpu.room}) canvas->close();
        if (gpu.glass.data) C3D_TexDelete(&gpu.glass);
        if (gpu.lights.data) C3D_TexDelete(&gpu.lights);
        if (gpu.points) linearFree(gpu.points);
        if (gpu.indices) linearFree(gpu.indices);
        if (gpu.shader) {
            shaderProgramFree(&gpu.program);
            DVLB_Free(gpu.shader);
        }
        C3D_Fini();
    }
    gpu = {};
}

namespace {

bool Chip::open() {
    if (!C3D_Init(0x40000)) return false;
    started = true;
    shader = DVLB_ParseFile(reinterpret_cast<u32*>(const_cast<u8*>(room_shader_shbin)), room_shader_shbin_size);
    if (!shader || R_FAILED(shaderProgramInit(&program)) || R_FAILED(shaderProgramSetVsh(&program, &shader->DVLE[0]))) return false;
    C3D_BindProgram(&program);
    auto* attributes = C3D_GetAttrInfo();
    AttrInfo_Init(attributes);
    AttrInfo_AddLoader(attributes, 0, GPU_FLOAT, 2);
    AttrInfo_AddLoader(attributes, 1, GPU_UNSIGNED_BYTE, 4);
    AttrInfo_AddLoader(attributes, 2, GPU_FLOAT, 4);
    points = static_cast<Point*>(linearAlloc(sizeof(Point) * kCapacity));
    indices = static_cast<u16*>(linearAlloc(sizeof(u16) * kCapacity / 4 * 6));
    if (!points || !indices) return false;
    u16* out = indices;
    for (unsigned i = 0; i < kCapacity; i += 4) {
        for (unsigned corner : {0u, 1u, 2u, 3u, 2u, 0u}) *out++ = static_cast<u16>(i + corner);
    }
    C3D_CullFace(GPU_CULL_NONE);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    auto* buffers = C3D_GetBufInfo();
    BufInfo_Init(buffers);
    if (BufInfo_Add(buffers, points, sizeof(Point), 3, 0x210) < 0) return false;
    // Reserve the largest contiguous allocation before any of the smaller colour buffers.
    if (!C3D_TexInitVRAM(&pages[0].texture, 1024, 1024, GPU_RGBA5551)) return false;
    lcd.target = C3D_RenderTargetCreate(kHeight, kTop, GPU_RB_RGBA8, -1);
    if (!lcd.target || !room.make(512, 256) || !lens.make(256, 256) || !crop.make(256, 256) || !hud.make(512, 64)) return false;
    if (!C3D_TexInit(&lights, 64, 64, GPU_RGBA8) ||
        (!C3D_TexInit(&glass, 256, 256, GPU_RGBA8) && !C3D_TexInitVRAM(&glass, 256, 256, GPU_RGBA8))) return false;
    std::memset(glass.data, 0, 256 * 256 * sizeof(uint32_t));
    C3D_TexFlush(&glass);
    C3D_TexSetFilter(&lights, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&lights, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    return true;
}

void Chip::begin() {
    C3D_FrameBegin(0);
    if (lcd.target->linked) C3D_RenderTargetDetachOutput(lcd.target);
    used = 0;
    ++stamp;
    active = true;
}

void Chip::wait() {
    if (active) C3D_FrameEnd(0);
    begin();
}

Canvas* Chip::find(unsigned name) {
    for (Canvas* canvas : {&room, &crop, &hud, &lcd}) if (canvas->name == name) return canvas;
    return nullptr;
}

}  // namespace

void begin_room(unsigned name) {
    auto& gpu = chip;
    if (!gpu.tried) {
        if (!gpu.open()) {
            close_room();
            log_line("The 3DS graphics buffers were unavailable. Using SDL.");
        } else gpu.good = true;
        gpu.tried = true;
    }
    if (!gpu.good || !name) return;
    if (!gpu.active) gpu.begin();
    gpu.camera = name;
    gpu.projected = false;
}

namespace {

// A texture consists of 8 by 8 tiles, in Morton order within a tile. The first
// byte of an SDL pixel is the last byte in a PICA RGBA8 word. The first
// texture row in memory is the last one in the sampler.
constexpr unsigned spread(unsigned i) { return (i & 1) | ((i & 2) << 1) | ((i & 4) << 2); }
constexpr unsigned offset(unsigned x, unsigned y, unsigned width) {
    return (y & ~7u) * width + (x & ~7u) * 8 + spread(x) + 2 * spread(y);
}

int size_for(int dimension) {
    int value = 8;
    while (value < dimension) value *= 2;
    return value;
}

bool upload(SDL_Renderer* renderer, Page& page) {
    SDL_Texture* before = SDL_GetRenderTarget(renderer);
    if (SDL_SetRenderTarget(renderer, page.image)) return false;
    bool ok = true;
    const unsigned stride = page.texture.width;
    alignas(32) uint32_t rows[8][1024];
    for (int first = page.first & ~7; first < page.last; first += 8) {
        const SDL_Rect box{0, first, page.width, std::min(8, page.height - first)};
        if (SDL_RenderReadPixels(renderer, &box, SDL_PIXELFORMAT_RGBA32, rows, sizeof rows[0])) {
            ok = false;
            break;
        }
        for (int y = 0; y < box.h; ++y) {
            for (int x = 0; x < box.w; ++x) {
                const auto at = offset(static_cast<unsigned>(x), static_cast<unsigned>(page.texture.height - 1 - first - y), stride);
                const uint32_t pixel = __builtin_bswap32(rows[y][x]);
                if (page.texture.fmt == GPU_RGBA8) static_cast<uint32_t*>(page.texture.data)[at] = pixel;
                else if (page.texture.fmt == GPU_A8) static_cast<uint8_t*>(page.texture.data)[at] = static_cast<uint8_t>(pixel);
                else {
                    const uint32_t packed = ((pixel >> 16) & 0xf800) | ((pixel >> 13) & 0x7c0) | ((pixel >> 10) & 0x3e) | ((pixel >> 7) & 1);
                    static_cast<uint16_t*>(page.texture.data)[at] = static_cast<uint16_t>(packed);
                }
            }
        }
    }
    SDL_SetRenderTarget(renderer, before);
    if (ok) {
        C3D_TexFlush(&page.texture);
        page.first = page.height;
        page.last = 0;
    }
    return ok;
}

Page* Chip::sample(SDL_Renderer* renderer, SDL_Texture* image, bool mask) {
    for (Page& page : pages) {
        if (page.image != image) continue;
        if (page.last > page.first) {
            if (page.used == stamp) wait();
            if (!upload(renderer, page)) return nullptr;
        }
        page.used = stamp;
        return &page;
    }
    int w = 0, h = 0;
    if (SDL_QueryTexture(image, nullptr, nullptr, &w, &h) || w < 1 || h < 1 || w > 1024 || h > 1024) return nullptr;
    Page* slot = nullptr;
    // The compact tile sheet has a single alpha bit. It gets a dedicated 2 MiB page in VRAM.
    // Other pages can move out only after the list that samples them has finished.
    if (w == 1000 && h == 1000) {
        slot = &pages[0];
        if (slot->used == stamp) wait();
    } else {
        const auto width = static_cast<u16>(size_for(w)), height = static_cast<u16>(size_for(h));
        const auto format = mask ? GPU_A8 : GPU_RGBA8;
        const u32 bytes = static_cast<u32>(width) * height * (mask ? 1u : 4u);
        for (;;) {
            Page* oldest = nullptr;
            for (Page& page : pages) {
                if (&page == pages || page.used == stamp) continue;
                if (!page.texture.data) {
                    if (!slot) slot = &page;
                    continue;
                }
                if (!oldest || page.used < oldest->used) oldest = &page;
            }
            if (slot && ((linearSpaceFree() > bytes + kKeepLinear &&
                          C3D_TexInit(&slot->texture, width, height, format)) ||
                         C3D_TexInitVRAM(&slot->texture, width, height, format))) break;
            if (!oldest) return nullptr;
            C3D_TexDelete(&oldest->texture);
            *oldest = {};
        }
    }
    C3D_TexSetWrap(&slot->texture, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    slot->image = image;
    slot->width = w;
    slot->height = h;
    slot->first = 0;
    slot->last = h;
    slot->used = stamp;
    return upload(renderer, *slot) ? slot : nullptr;
}

void Chip::setup(Canvas& canvas, C3D_Tex& source, const SDL_Rect& clip, SDL_BlendMode blend, bool smooth, bool lamp) {
    C3D_FrameDrawOn(canvas.target);
    if (clip.w > 0) {
        const int right = clip.x + clip.w, bottom = clip.y + clip.h;
        auto edge = [](int at) { return static_cast<u32>(std::max(0, at)); };
        if (&canvas == &lcd) C3D_SetScissor(GPU_SCISSOR_NORMAL, edge(kHeight - bottom), edge(kTop - right), edge(kHeight - clip.y), edge(kTop - clip.x));
        else C3D_SetScissor(GPU_SCISSOR_NORMAL, edge(clip.x), edge(clip.y), edge(right), edge(bottom));
    } else C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
    const auto filter = smooth ? GPU_LINEAR : GPU_NEAREST;
    C3D_TexSetFilter(&source, filter, filter);
    C3D_TexBind(0, &source);
    if (lamp) C3D_TexBind(1, &lights);
    auto* effect = C3D_GetTexEnv(0);
    C3D_TexEnvInit(effect);
    C3D_TexEnvSrc(effect, C3D_Both, GPU_TEXTURE0, lamp ? GPU_TEXTURE1 : GPU_PRIMARY_COLOR);
    C3D_TexEnvFunc(effect, C3D_Both, GPU_MODULATE);
    if (lamp) C3D_TexEnvScale(effect, C3D_RGB, GPU_TEVSCALE_2);
    GPU_BLENDFACTOR in = GPU_SRC_ALPHA, out = GPU_ONE_MINUS_SRC_ALPHA;
    GPU_BLENDFACTOR alpha = GPU_ONE, rest = GPU_ONE_MINUS_SRC_ALPHA;
    if (blend == SDL_BLENDMODE_NONE) in = GPU_ONE, out = rest = GPU_ZERO;
    else if (blend == SDL_BLENDMODE_ADD) out = rest = GPU_ONE, alpha = GPU_ZERO;
    else if (blend == SDL_BLENDMODE_MOD) in = alpha = GPU_ZERO, out = GPU_SRC_COLOR, rest = GPU_ONE;
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, in, out, alpha, rest);
}

void Chip::send(unsigned count) {
    C3D_DrawElements(GPU_TRIANGLES, static_cast<int>(count / 4 * 6), C3D_UNSIGNED_SHORT, indices + used / 4 * 6);
    used += count;
}

}  // namespace

void changed(SDL_Texture* image, int first, int height) {
    if (!chip.good || !image) return;
    for (Page& page : chip.pages) {
        if (page.image != image) continue;
        page.first = std::min(page.first, std::max(0, first));
        page.last = std::max(page.last, std::min(page.height, first + height));
        break;
    }
}

void discard(SDL_Texture* image) {
    if (!chip.good || !image) return;
    for (Page& page : chip.pages) {
        if (page.image == image) page.image = nullptr;
    }
    for (Canvas* canvas : {&chip.room, &chip.hud, &chip.crop}) if (canvas->image == image) canvas->name = kLost;
}

void resolve(unsigned target, SDL_Texture* image) {
    if (!chip.good) return;
    auto* canvas = chip.find(target);
    if (!canvas) return;
    chip.wait();
    auto& buffer = canvas->target->frameBuf;
    const auto* pixels = static_cast<const uint32_t*>(buffer.colorBuf);
    int w = kTop, h = kHeight;
    if (image) SDL_QueryTexture(image, nullptr, nullptr, &w, &h);
    uint32_t row[512];
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const unsigned u = static_cast<unsigned>(image ? x : kHeight - 1 - y);
            const unsigned v = static_cast<unsigned>(image ? buffer.height - 1 - y : x);
            row[x] = __builtin_bswap32(pixels[offset(u, v, buffer.width)]);
        }
        if (image) {
            const SDL_Rect line{0, y, w, 1};
            SDL_UpdateTexture(image, &line, row, w * 4);
        } else std::memcpy(static_cast<u8*>(screen->pixels) + screen->pitch * y, row, sizeof(uint32_t) * kTop);
    }
    canvas->name = kLost;
    changed(image, 0, h);
}

bool clear(unsigned target, SDL_Texture* image, uint32_t ink) {
    auto& gpu = chip;
    auto* previous = gpu.good ? gpu.find(target) : nullptr;
    if (previous) previous->name = kLost;
    if (!gpu.active || gpu.camera == kLost) return false;
    int w = kTop, h = kHeight;
    if (image && SDL_QueryTexture(image, nullptr, nullptr, &w, &h)) return false;
    Canvas* canvas = nullptr;
    if (!target) canvas = &gpu.lcd;
    else if (target == gpu.camera && w <= 512 && h <= 256) canvas = &gpu.room;
    else if (w == 320 && h == 64) canvas = &gpu.hud;
    else if (gpu.projected && w == kRoomWidth && h == kRoomHeight) canvas = &gpu.crop;
    if (!canvas) return false;
    if (canvas->name != kLost && canvas->name != target) resolve(canvas->name, canvas->image);
    if (C3D_GetCmdBufUsage() > 0.8f) gpu.wait();
    canvas->name = target;
    canvas->image = image;
    C3D_RenderTargetClear(canvas->target, C3D_CLEAR_COLOR, __builtin_bswap32(ink), 0);
    return true;
}

bool draw(unsigned target, SDL_Texture* image, SDL_Renderer* renderer, SDL_Texture* source, const SDL_Vertex* vertices,
          unsigned count, const SDL_Rect& clip, SDL_BlendMode blend, bool smooth, bool mask) {
    auto& gpu = chip;
    if (!gpu.active || gpu.camera == kLost || !count || count > kBatch || count % 4) return false;
    Canvas* canvas = gpu.find(target);
    if (!canvas || canvas->image != image) return false;
    if (clip.w > 0 && clip.h <= 0) return true;
    if (gpu.used + count > kCapacity || C3D_GetCmdBufUsage() > 0.8f) gpu.wait();
    C3D_Tex* sampler = nullptr;
    int w = 0, h = 0;
    for (Canvas* from : {&gpu.room, &gpu.crop, &gpu.hud}) {
        if (from->name == kLost || from->image != source) continue;
        if (from == canvas || SDL_QueryTexture(source, nullptr, nullptr, &w, &h)) return false;
        sampler = &from->colour;
        break;
    }
    if (!sampler) {
        Page* page = gpu.sample(renderer, source, mask);
        if (!page) return false;
        sampler = &page->texture;
        w = page->width;
        h = page->height;
    }
    gpu.setup(*canvas, *sampler, clip, blend, smooth);
    if (sampler->fmt == GPU_A8) {
        auto* effect = C3D_GetTexEnv(0);
        C3D_TexEnvSrc(effect, C3D_RGB, GPU_PRIMARY_COLOR);
        C3D_TexEnvFunc(effect, C3D_RGB, GPU_REPLACE);
    }
    const float u = static_cast<float>(w) / sampler->width, v = static_cast<float>(h) / sampler->height;
    const auto& buffer = canvas->target->frameBuf;
    const float dx = 2.0f / buffer.width, dy = 2.0f / buffer.height;
    auto* out = gpu.points + gpu.used;
    for (unsigned i = 0; i < count; ++i) {
        const auto& point = vertices[i];
        const float x = point.position.x, y = point.position.y;
        const float px = target ? x * dx - 1 : 1 - y * dx;
        const float py = target ? y * dy - 1 : 1 - x * dy;
        out[i] = {px, py, point.color, point.tex_coord.x * u, point.tex_coord.y * v, 0, 0};
    }
    gpu.send(count);
    return true;
}

bool project_room(const Lens& lens) {
    const int left = lens.left, top = lens.top;
    auto& gpu = chip;
    if (!gpu.active || gpu.camera == kLost || gpu.room.name != gpu.camera) return false;
    if (gpu.used + 8 + 4 * kRoomHeight > kCapacity || C3D_GetCmdBufUsage() > 0.8f) gpu.wait();
    auto* field = static_cast<uint32_t*>(gpu.lights.data);
    for (unsigned y = 0; y <= 56; ++y) {
        const uint32_t* src = lens.lights[std::min(y, 55u)];
        const unsigned ty = 63 - y;
        uint32_t* row_out = field + (ty & ~7u) * 64 + 2 * spread(ty);
        for (unsigned x = 0; x < 64; ++x) row_out[(x & ~7u) * 8 + spread(x)] = __builtin_bswap32(src[x]);
    }
    C3D_TexFlush(&gpu.lights);
    constexpr SDL_Color white{255, 255, 255, 255};
    const auto corner = [&](int x, int y) {
        const float u = static_cast<float>(x) / 256, v = static_cast<float>(y) / 256;
        return Point{u * 2 - 1, v * 2 - 1, white, static_cast<float>(left + x) / 512, static_cast<float>(top + y) / 256, u, v};
    };
    // Modulate RGB with the bilinear field. Scaling the product by two leaves headroom for lamps.
    gpu.setup(gpu.lens, gpu.room.colour, {}, SDL_BLENDMODE_NONE, false, true);
    auto* out = gpu.points + gpu.used;
    out[0] = corner(0, 0);
    out[1] = corner(kRoomWidth, 0);
    out[2] = corner(kRoomWidth, kRoomHeight);
    out[3] = corner(0, kRoomHeight);
    gpu.send(4);
    // Each line sees the width at its own depth. The last texel stretches into the margins.
    gpu.setup(gpu.room, gpu.lens.colour, {}, SDL_BLENDMODE_NONE, false);
    // The two outside samples each contribute one quarter. In focus all three coincide.
    C3D_TexBind(1, &gpu.lens.colour);
    C3D_TexBind(2, &gpu.lens.colour);
    auto* sides = C3D_GetTexEnv(0);
    C3D_TexEnvSrc(sides, C3D_Alpha, GPU_TEXTURE0);
    C3D_TexEnvFunc(sides, C3D_Alpha, GPU_REPLACE);
    C3D_TexEnvSrc(sides, C3D_RGB, GPU_TEXTURE1, GPU_TEXTURE2, GPU_CONSTANT);
    C3D_TexEnvColor(sides, 0x80808080);
    C3D_TexEnvFunc(sides, C3D_RGB, GPU_INTERPOLATE);
    auto* middle = C3D_GetTexEnv(1);
    C3D_TexEnvInit(middle);
    C3D_TexEnvSrc(middle, C3D_RGB, GPU_TEXTURE0, GPU_PREVIOUS, GPU_CONSTANT);
    C3D_TexEnvColor(middle, 0x80808080);
    C3D_TexEnvFunc(middle, C3D_RGB, GPU_INTERPOLATE);
    auto* air = C3D_GetTexEnv(2);
    C3D_TexEnvInit(air);
    C3D_TexEnvSrc(air, C3D_RGB, GPU_PREVIOUS, GPU_PRIMARY_COLOR);
    C3D_TexEnvFunc(air, C3D_RGB, GPU_ADD);
    out = gpu.points + gpu.used;
    for (int line = 0; line < kRoomHeight; ++line) {
        const float half = 0.5f / (lens.scale + lens.step * static_cast<float>(line));
        const float blur = static_cast<float>(std::clamp((std::abs(line - kRoomHeight / 2) - 78) / 11, 0, 3)) / 256;
        const auto ink = lens.haze[line];
        const SDL_Color haze{static_cast<u8>(ink), static_cast<u8>(ink >> 8), static_cast<u8>(ink >> 16), 255};
        const auto end = [&](int x, int y, float u) {
            const float v = static_cast<float>(y) / 256;
            return Point{static_cast<float>(left + x) / 256 - 1, static_cast<float>(top + y) / 128 - 1, haze, u, v, u + blur, v};
        };
        *out++ = end(0, line, 0.5f - half);
        *out++ = end(kRoomWidth, line, 0.5f + half);
        *out++ = end(kRoomWidth, line + 1, 0.5f + half);
        *out++ = end(0, line + 1, 0.5f - half);
    }
    gpu.send(4 * kRoomHeight);
    C3D_TexEnvInit(C3D_GetTexEnv(1));
    C3D_TexEnvInit(C3D_GetTexEnv(2));
    C3D_TexBind(1, &gpu.lights);
    C3D_TexBind(2, &gpu.lights);
    // The frame and glass cover the wall. A shaft of light adds to whatever stands in front of it.
    if (lens.windows && lens.window_bottom > lens.window_top) {
        if (gpu.serial != lens.serial || gpu.camera_x != lens.camera_x || gpu.camera_y != lens.camera_y) {
            auto* pane = static_cast<uint32_t*>(gpu.glass.data);
            const int first = std::max(0, std::min(lens.window_top, gpu.glass_top));
            const int last = std::min(kRoomHeight, std::max(lens.window_bottom, gpu.glass_bottom));
            for (int y = first; y < last; ++y) {
                const unsigned ty = 255u - static_cast<unsigned>(y);
                uint32_t* row_out = pane + (ty & ~7u) * 256 + 2 * spread(ty);
                if (y < lens.window_top || y >= lens.window_bottom) {
                    for (unsigned x = 0; x < kRoomWidth; ++x) row_out[(x & ~7u) * 8 + spread(x)] = 0;
                    continue;
                }
                uint32_t row[kRoomWidth]{};
                lens.windows(lens.owner, y, row);
                for (unsigned x = 0; x < kRoomWidth; ++x) row_out[(x & ~7u) * 8 + spread(x)] = __builtin_bswap32(row[x]);
            }
            C3D_TexFlush(&gpu.glass);
            gpu.serial = lens.serial;
            gpu.camera_x = lens.camera_x;
            gpu.camera_y = lens.camera_y;
            gpu.glass_top = lens.window_top;
            gpu.glass_bottom = lens.window_bottom;
        }
        gpu.setup(gpu.room, gpu.glass, {}, SDL_BLENDMODE_BLEND, false);
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ONE_MINUS_SRC_ALPHA, GPU_ONE, GPU_ONE_MINUS_SRC_ALPHA);
        const auto edge = [&](int x, int y) {
            return Point{static_cast<float>(left + x) / 256 - 1, static_cast<float>(top + y) / 128 - 1, white,
                         static_cast<float>(x) / 256, static_cast<float>(y) / 256, 0, 0};
        };
        const int y0 = std::max(0, lens.window_top), y1 = std::min(kRoomHeight, lens.window_bottom);
        out = gpu.points + gpu.used;
        out[0] = edge(0, y0);
        out[1] = edge(kRoomWidth, y0);
        out[2] = edge(kRoomWidth, y1);
        out[3] = edge(0, y1);
        gpu.send(4);
    } else gpu.serial = -1;
    gpu.projected = true;
    return true;
}

bool present_room() {
    auto& gpu = chip;
    if (!gpu.active) return false;
    const bool native = gpu.lcd.name == kScreen;
    if (native) C3D_RenderTargetSetOutput(gpu.lcd.target, GFX_TOP, GFX_LEFT, kTransfer);
    C3D_FrameEnd(0);
    gpu.active = false;
    gpu.camera = gpu.lcd.name = kLost;
    return native;
}

}  // namespace beyond::ctr
