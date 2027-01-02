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
// One full tile row of the widest RGBA8 texture. All copies are multiples of a whole 8x8 tile.
constexpr unsigned kStageBytes = 1024 * 8 * sizeof(u32);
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
    u32* stage = nullptr;
    Canvas room, lens, crop, hud, lcd;
    C3D_Tex lights{}, glass{};
    int serial = -1, glass_top = 0, glass_bottom = 0;
    float camera_x = 0, camera_y = 0, half_scale = 0, half_step = 0;
    float half_table[kRoomHeight]{};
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
        if (gpu.stage) linearFree(gpu.stage);
        if (gpu.shader) {
            shaderProgramFree(&gpu.program);
            DVLB_Free(gpu.shader);
        }
        C3D_Fini();
    }
    gpu = {};
}

namespace {

// Inside a frame even C3D_SyncTextureCopy queues its source for later. Submit the pending
// draws once, then use synchronous transfers so the CPU can reuse one small linear buffer.
struct Transfer {
    bool resume;
    explicit Transfer(bool needed) : resume(needed && chip.active) {
        if (resume) {
            C3D_FrameEnd(0);
            chip.active = false;
        }
    }
    ~Transfer() {
        if (resume) chip.begin();
    }
};

// The CPU can only write the linear variant of a texture. VRAM is an opaque GX endpoint.
// SDL rows run down the image, the 8-row Morton bands run up the texture.
template <class Write>
bool write_rows(C3D_Tex& texture, int first, int last, const Write& write) {
    const bool video = reinterpret_cast<uintptr_t>(texture.data) - OS_VRAM_VADDR < OS_VRAM_SIZE;
    const unsigned pitch = texture.size / texture.height;
    const int rows = static_cast<int>(kStageBytes / (8 * pitch)) * 8;
    if (rows < 8 || first < 0 || last > texture.height) return false;
    Transfer transfer(video);
    for (int start = first & ~7; start < last; start += rows) {
        const int end = std::min((last + 7) & ~7, start + rows);
        auto* destination = static_cast<u8*>(texture.data) + static_cast<unsigned>(texture.height - end) * pitch;
        auto* data = video ? reinterpret_cast<u8*>(chip.stage) : destination;
        for (int y = start; y < end; y += 8) {
            if (!write(y, data + static_cast<unsigned>(end - y - 8) * pitch)) return false;
        }
        if (video) {
            const unsigned bytes = static_cast<unsigned>(end - start) * pitch;
            if (R_FAILED(GSPGPU_FlushDataCache(chip.stage, bytes))) return false;
            C3D_SyncTextureCopy(chip.stage, 0, reinterpret_cast<u32*>(destination), 0, bytes, GX_TRANSFER_RAW_COPY(1));
        }
    }
    if (!video) C3D_TexFlush(&texture);
    return true;
}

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
    stage = static_cast<u32*>(linearMemAlign(kStageBytes, 0x80));
    if (!points || !indices || !stage) return false;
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
    // Leave VRAM unfragmented for the render targets and large texture pages; flat tile sheets allocate on demand.
    lcd.target = C3D_RenderTargetCreate(kHeight, kTop, GPU_RB_RGBA8, -1);
    if (!lcd.target || !room.make(512, 256) || !lens.make(512, 256) || !crop.make(256, 256) || !hud.make(512, 64)) return false;
    if (!C3D_TexInit(&lights, 128, 64, GPU_RGBA8) ||
        (!C3D_TexInit(&glass, 256, 256, GPU_RGBA8) && !C3D_TexInitVRAM(&glass, 256, 256, GPU_RGBA8))) return false;
    if (!write_rows(glass, 0, 256, [](int, u8* band) {
            std::memset(band, 0, 256 * 8 * sizeof(u32));
            return true;
        })) return false;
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

// Within an 8x8 PICA200 tile, Morton index m maps to (lx, ly) with ly = 7 - y because rows are flipped.
struct MortonTable {
    uint8_t x[64]{};
    uint8_t y[64]{};
    constexpr MortonTable() {
        for (unsigned m = 0; m < 64; ++m) {
            x[m] = static_cast<uint8_t>((m & 1u) | ((m & 4u) >> 1) | ((m & 16u) >> 2));
            const unsigned ly = ((m & 2u) >> 1) | ((m & 8u) >> 2) | ((m & 32u) >> 3);
            y[m] = static_cast<uint8_t>(7u - ly);
        }
    }
};
constexpr MortonTable kMorton{};

int size_for(int dimension) {
    int value = 8;
    while (value < dimension) value *= 2;
    return value;
}

bool alloc_page(C3D_Tex& tex, u16 width, u16 height, GPU_TEXCOLOR format, u32 bytes) {
    const auto try_linear = [&] { return linearSpaceFree() > bytes + kKeepLinear && C3D_TexInit(&tex, width, height, format); };
    const auto try_vram = [&] { return C3D_TexInitVRAM(&tex, width, height, format); };
    // Keep VRAM contiguous for 1 MiB+ texture pages so four 512x512 RGBA8 sheets stay resident;
    // smaller sheets (including the 512 KiB A8 font) prefer linear RAM first.
    if (bytes >= 1024u * 1024u) return try_vram() || try_linear();
    return try_linear() || try_vram();
}

bool upload(SDL_Renderer* renderer, Page& page) {
    SDL_Texture* before = SDL_GetRenderTarget(renderer);
    if (SDL_SetRenderTarget(renderer, page.image)) return false;
    const int row_stride = page.width;
    // Keep the 8-row staging buffer tightly packed to stay inside ARM11's 32 KiB L1 D-cache.
    alignas(32) uint32_t rows[8 * 1024];
    const bool ok = write_rows(page.texture, page.first, page.last, [&](int first, u8* band) {
        const SDL_Rect box{0, first, page.width, std::min(8, page.height - first)};
        if (SDL_RenderReadPixels(renderer, &box, SDL_PIXELFORMAT_RGBA32, rows, row_stride * 4)) return false;
        const bool full_h = box.h == 8;
        if (!full_h || box.w != page.texture.width) std::memset(band, 0, 8 * (page.texture.size / page.texture.height));
        if (page.texture.fmt == GPU_RGBA8) {
            auto* base_dst = reinterpret_cast<uint32_t*>(band);
            for (int tx = 0; tx < box.w; tx += 8) {
                uint32_t* dst = base_dst + static_cast<unsigned>(tx) * 8u;
                if (full_h && tx + 8 <= box.w) {
                    uint32_t tile[64];
                    for (unsigned m = 0; m < 64; ++m) {
                        tile[m] = __builtin_bswap32(rows[static_cast<unsigned>(kMorton.y[m]) * static_cast<unsigned>(row_stride) +
                                                         static_cast<unsigned>(tx + kMorton.x[m])]);
                    }
                    std::memcpy(dst, tile, sizeof tile);
                } else {
                    for (unsigned m = 0; m < 64; ++m) {
                        const int y = kMorton.y[m], x = tx + kMorton.x[m];
                        if (y < box.h && x < box.w) dst[m] = __builtin_bswap32(rows[y * row_stride + x]);
                    }
                }
            }
        } else if (page.texture.fmt == GPU_A8) {
            auto* base_dst = band;
            for (int tx = 0; tx < box.w; tx += 8) {
                uint8_t* dst = base_dst + static_cast<unsigned>(tx) * 8u;
                if (full_h && tx + 8 <= box.w) {
                    uint32_t tile[16];
                    for (unsigned m = 0; m < 64; m += 4) {
                        const uint32_t b0 = rows[static_cast<unsigned>(kMorton.y[m]) * static_cast<unsigned>(row_stride) + static_cast<unsigned>(tx + kMorton.x[m])] >> 24;
                        const uint32_t b1 = rows[static_cast<unsigned>(kMorton.y[m + 1]) * static_cast<unsigned>(row_stride) + static_cast<unsigned>(tx + kMorton.x[m + 1])] >> 24;
                        const uint32_t b2 = rows[static_cast<unsigned>(kMorton.y[m + 2]) * static_cast<unsigned>(row_stride) + static_cast<unsigned>(tx + kMorton.x[m + 2])] >> 24;
                        const uint32_t b3 = rows[static_cast<unsigned>(kMorton.y[m + 3]) * static_cast<unsigned>(row_stride) + static_cast<unsigned>(tx + kMorton.x[m + 3])] >> 24;
                        tile[m >> 2] = b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
                    }
                    std::memcpy(dst, tile, sizeof tile);
                } else {
                    for (unsigned m = 0; m < 64; ++m) {
                        const int y = kMorton.y[m], x = tx + kMorton.x[m];
                        if (y < box.h && x < box.w) dst[m] = static_cast<uint8_t>(rows[y * row_stride + x] >> 24);
                    }
                }
            }
        } else {
            auto* base_dst = reinterpret_cast<uint16_t*>(band);
            for (int tx = 0; tx < box.w; tx += 8) {
                uint16_t* dst = base_dst + static_cast<unsigned>(tx) * 8u;
                if (full_h && tx + 8 <= box.w) {
                    uint16_t tile[64];
                    for (unsigned m = 0; m < 64; ++m) {
                        const uint32_t pixel = __builtin_bswap32(rows[static_cast<unsigned>(kMorton.y[m]) * static_cast<unsigned>(row_stride) +
                                                                      static_cast<unsigned>(tx + kMorton.x[m])]);
                        tile[m] = static_cast<uint16_t>(((pixel >> 16) & 0xf800) | ((pixel >> 13) & 0x7c0) | ((pixel >> 10) & 0x3e) | ((pixel >> 7) & 1));
                    }
                    std::memcpy(dst, tile, sizeof tile);
                } else {
                    for (unsigned m = 0; m < 64; ++m) {
                        const int y = kMorton.y[m], x = tx + kMorton.x[m];
                        if (y < box.h && x < box.w) {
                            const uint32_t pixel = __builtin_bswap32(rows[y * row_stride + x]);
                            dst[m] = static_cast<uint16_t>(((pixel >> 16) & 0xf800) | ((pixel >> 13) & 0x7c0) | ((pixel >> 10) & 0x3e) | ((pixel >> 7) & 1));
                        }
                    }
                }
            }
        }
        return true;
    });
    SDL_SetRenderTarget(renderer, before);
    if (ok) {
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
    const auto width = static_cast<u16>(size_for(w)), height = static_cast<u16>(size_for(h));
    // The compact tile sheet has a single alpha bit.
    const bool tiles = w == 1000 && h == 1000;
    const auto format = tiles ? GPU_RGBA5551 : mask ? GPU_A8 : GPU_RGBA8;
    const u32 bytes = static_cast<u32>(width) * height * (mask ? 1u : tiles ? 2u : 4u);
    Page* slot = nullptr;
    bool waited = false;
    for (;;) {
        Page* dead = nullptr;
        Page* oldest = nullptr;
        slot = nullptr;
        for (Page& page : pages) {
            if (!page.texture.data) {
                if (!slot) slot = &page;
                continue;
            }
            if (page.used == stamp) continue;
            if (!page.image) {
                if (!dead) dead = &page;
                continue;
            }
            if (!oldest || page.used < oldest->used) oldest = &page;
        }
        if (slot && alloc_page(slot->texture, width, height, format, bytes)) break;
        if (dead) {
            C3D_TexDelete(&dead->texture);
            *dead = {};
            continue;
        }
        if (oldest) {
            C3D_TexDelete(&oldest->texture);
            *oldest = {};
            continue;
        }
        if (waited) return nullptr;
        // Flush the active batch without resolving VRAM render targets so earlier-in-frame pages can be reclaimed.
        wait();
        waited = true;
    }
    C3D_TexSetWrap(&slot->texture, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    slot->image = image;
    slot->width = w;
    slot->height = h;
    slot->first = 0;
    slot->last = h;
    if (!upload(renderer, *slot)) return nullptr;
    slot->used = stamp;
    return slot;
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
        if (page.image != image) continue;
        if (page.texture.data && page.used != chip.stamp) {
            C3D_TexDelete(&page.texture);
            page = {};
        } else {
            page.image = nullptr;
        }
    }
    for (Canvas* canvas : {&chip.room, &chip.hud, &chip.crop}) if (canvas->image == image) canvas->name = kLost;
}

void resolve(unsigned target, SDL_Texture* image) {
    if (!chip.good) return;
    auto* canvas = chip.find(target);
    if (!canvas) return;
    const auto& buffer = canvas->target->frameBuf;
    int w = kTop, h = kHeight;
    if (image && SDL_QueryTexture(image, nullptr, nullptr, &w, &h)) return;
    // Render targets live in VRAM too. Copy complete tile rows, then undo the
    // LCD rotation or the texture's vertical flip on the CPU in linear memory.
    Transfer transfer(true);
    const unsigned stride = buffer.width;
    const unsigned rows = kStageBytes / (stride * 8 * sizeof(u32)) * 8;
    for (unsigned first = 0; first < buffer.height; first += rows) {
        const unsigned count = std::min(rows, buffer.height - first);
        const unsigned bytes = stride * count * sizeof(u32);
        auto* source = static_cast<u32*>(buffer.colorBuf) + first * stride;
        if (R_FAILED(GSPGPU_FlushDataCache(chip.stage, bytes))) break;
        C3D_SyncTextureCopy(source, 0, chip.stage, 0, bytes, GX_TRANSFER_RAW_COPY(1));
        if (R_FAILED(GSPGPU_InvalidateDataCache(chip.stage, bytes))) break;
        if (image) {
            uint32_t row[512];
            for (unsigned i = 0; i < count; ++i) {
                const int y = buffer.height - 1 - static_cast<int>(first + i);
                if (y >= h) continue;
                for (int x = 0; x < w; ++x) row[x] = __builtin_bswap32(chip.stage[offset(static_cast<unsigned>(x), i, stride)]);
                const SDL_Rect line{0, y, w, 1};
                SDL_UpdateTexture(image, &line, row, w * 4);
            }
        } else {
            for (int y = 0; y < kHeight; ++y) {
                auto* row = reinterpret_cast<u32*>(static_cast<u8*>(screen->pixels) + screen->pitch * y);
                const auto u = static_cast<unsigned>(kHeight - 1 - y);
                for (unsigned i = 0; i < count; ++i) row[first + i] = __builtin_bswap32(chip.stage[offset(u, i, stride)]);
            }
        }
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
    if (target) {
        for (unsigned i = 0; i < count; ++i) {
            const auto& point = vertices[i];
            out[i] = {point.position.x * dx - 1.0f, point.position.y * dy - 1.0f, point.color, point.tex_coord.x * u, point.tex_coord.y * v, 0, 0};
        }
    } else {
        for (unsigned i = 0; i < count; ++i) {
            const auto& point = vertices[i];
            out[i] = {1.0f - point.position.y * dx, 1.0f - point.position.x * dy, point.color, point.tex_coord.x * u, point.tex_coord.y * v, 0, 0};
        }
    }
    gpu.send(count);
    return true;
}

bool project_room(const Lens& lens) {
    const int left = lens.left, top = lens.top;
    const int margin = std::clamp(lens.margin, 0, std::min({64, left, 512 - left - kRoomWidth}));
    const int src_w = kRoomWidth + 2 * margin;
    auto& gpu = chip;
    if (!gpu.active || gpu.camera == kLost || gpu.room.name != gpu.camera) return false;
    if (gpu.used + 12 + 4 * kRoomHeight > kCapacity || C3D_GetCmdBufUsage() > 0.8f) gpu.wait();
    // Pack only the active light columns into 8x8 Morton tiles sequentially for cache-friendly writes.
    const unsigned pad_cols = static_cast<unsigned>(std::min(16, (margin + 3) / 4 + 1));
    const unsigned col_begin = (16u - pad_cols) & ~7u;
    const unsigned col_end = std::min(104u, (80u + pad_cols + 8u) & ~7u);
    auto* field = static_cast<uint32_t*>(gpu.lights.data);
    uint32_t band[8][104];
    for (unsigned by = 0; by < 64; by += 8) {
        if (by > 56) break;
        for (unsigned ry = 0; ry < 8; ++ry) {
            const unsigned sy = std::min(by + ry, 55u);
            const uint32_t* mid = lens.lights[sy];
            const uint32_t* lwing = lens.left_lights ? lens.left_lights[sy] : nullptr;
            const uint32_t* rwing = lens.right_lights ? lens.right_lights[sy] : nullptr;
            uint32_t* dst = band[ry];
            for (unsigned c = col_begin; c < 16u; ++c) dst[c] = __builtin_bswap32(lwing ? lwing[c] : mid[0]);
            for (unsigned c = 0; c < 64u; ++c) dst[c + 16u] = __builtin_bswap32(mid[c]);
            const unsigned r_end = std::min(col_end, 96u);
            for (unsigned c = 80u; c < r_end; ++c) dst[c] = __builtin_bswap32(rwing ? rwing[c - 80u] : mid[63]);
            const uint32_t right_edge = __builtin_bswap32(rwing ? rwing[15] : mid[63]);
            for (unsigned c = 96u; c < col_end; ++c) dst[c] = right_edge;
        }
        auto* tile_row = field + (56u - by) * 128u;
        for (unsigned tx = col_begin; tx < col_end; tx += 8) {
            uint32_t tile[64];
            for (unsigned m = 0; m < 64; ++m) tile[m] = band[kMorton.y[m]][tx + kMorton.x[m]];
            std::memcpy(tile_row + tx * 8u, tile, sizeof tile);
        }
    }
    C3D_TexFlush(&gpu.lights);
    constexpr SDL_Color white{255, 255, 255, 255};
    const auto corner = [&](int x, int y) {
        const float u = static_cast<float>(left - margin + x) / 512.0f;
        const float v = static_cast<float>(top + y) / 256.0f;
        const float s = static_cast<float>(x + 64 - margin) / 512.0f;
        const float t = static_cast<float>(y) / 256.0f;
        return Point{static_cast<float>(x) / 256.0f - 1.0f, static_cast<float>(y) / 128.0f - 1.0f, white, u, v, s, t};
    };
    // Modulate RGB with the bilinear field. Scaling the product by two leaves headroom for lamps.
    gpu.setup(gpu.lens, gpu.room.colour, {}, SDL_BLENDMODE_NONE, false, true);
    auto* out = gpu.points + gpu.used;
    out[0] = corner(0, 0);
    out[1] = corner(src_w, 0);
    out[2] = corner(src_w, kRoomHeight);
    out[3] = corner(0, kRoomHeight);
    unsigned lit_verts = 4;
    if (margin == 0) {
        // Legacy callers without horizontal margins expect clamped right-edge texels when scale < 1.
        const float edge_u = (static_cast<float>(left + kRoomWidth) - 0.5f) / 512.0f;
        const float edge_s = (64.0f + static_cast<float>(kRoomWidth) - 0.5f) / 512.0f;
        const auto pad = [&](int x, int y) {
            const float v = static_cast<float>(top + y) / 256.0f;
            const float t = static_cast<float>(y) / 256.0f;
            return Point{static_cast<float>(x) / 256.0f - 1.0f, static_cast<float>(y) / 128.0f - 1.0f, white, edge_u, v, edge_s, t};
        };
        out[4] = pad(kRoomWidth, 0);
        out[5] = pad(kRoomWidth + 64, 0);
        out[6] = pad(kRoomWidth + 64, kRoomHeight);
        out[7] = pad(kRoomWidth, kRoomHeight);
        lit_verts = 8;
    }
    gpu.send(lit_verts);
    // Each line sees the width at its own depth, reading into the unclipped side margins when margin > 0.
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
    if (gpu.half_scale != lens.scale || gpu.half_step != lens.step) {
        gpu.half_scale = lens.scale;
        gpu.half_step = lens.step;
        for (int line = 0; line < kRoomHeight; ++line) {
            gpu.half_table[line] = (static_cast<float>(kRoomWidth / 2) / (lens.scale + lens.step * static_cast<float>(line))) / 512.0f;
        }
    }
    out = gpu.points + gpu.used;
    const float center_u = static_cast<float>(margin + kRoomWidth / 2) / 512.0f;
    const float px0 = static_cast<float>(left) / 256.0f - 1.0f;
    const float px1 = static_cast<float>(left + kRoomWidth) / 256.0f - 1.0f;
    for (int line = 0; line < kRoomHeight; ++line) {
        const float half = gpu.half_table[line];
        const float blur = static_cast<float>(std::clamp((std::abs(line - kRoomHeight / 2) - 78) / 11, 0, 3)) / 512.0f;
        const auto ink = lens.haze[line];
        const SDL_Color haze{static_cast<u8>(ink), static_cast<u8>(ink >> 8), static_cast<u8>(ink >> 16), 255};
        const float ul = center_u - half, ur = center_u + half;
        const float v0 = static_cast<float>(line) / 256.0f, v1 = static_cast<float>(line + 1) / 256.0f;
        const float py0 = static_cast<float>(top + line) / 128.0f - 1.0f, py1 = static_cast<float>(top + line + 1) / 128.0f - 1.0f;
        *out++ = {px0, py0, haze, ul, v0, ul + blur, v0};
        *out++ = {px1, py0, haze, ur, v0, ur + blur, v0};
        *out++ = {px1, py1, haze, ur, v1, ur + blur, v1};
        *out++ = {px0, py1, haze, ul, v1, ul + blur, v1};
    }
    gpu.send(4 * kRoomHeight);
    C3D_TexEnvInit(C3D_GetTexEnv(1));
    C3D_TexEnvInit(C3D_GetTexEnv(2));
    C3D_TexBind(1, &gpu.lights);
    C3D_TexBind(2, &gpu.lights);
    // The frame and glass cover the wall. A shaft of light adds to whatever stands in front of it.
    if (lens.windows && lens.window_bottom > lens.window_top) {
        if (gpu.serial != lens.serial || gpu.camera_x != lens.camera_x || gpu.camera_y != lens.camera_y) {
            const int first = std::max(0, std::min(lens.window_top, gpu.glass_top));
            const int last = std::min(kRoomHeight, std::max(lens.window_bottom, gpu.glass_bottom));
            const bool ok = write_rows(gpu.glass, first, last, [&](int start, u8* band_out) {
                auto* pane = reinterpret_cast<uint32_t*>(band_out);
                for (int y = start; y < start + 8; ++y) {
                    uint32_t row[kRoomWidth]{};
                    if (y >= lens.window_top && y < lens.window_bottom) lens.windows(lens.owner, y, row);
                    for (unsigned x = 0; x < kRoomWidth; ++x) pane[offset(x, 7u - static_cast<unsigned>(y - start), 256)] = __builtin_bswap32(row[x]);
                }
                return true;
            });
            if (!ok) return false;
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
