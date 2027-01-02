#include "draw/sdl_flat.h"

#if defined(BEYOND_SDL_FLAT)

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

#include "core/log.h"
#include "core/png_rows.h"
#include "draw/sdl_parchment.h"
#if defined(BEYOND_CTR_GRAPHICS)
#include "../platforms/3ds/accelerator.h"
#endif

namespace beyond {

namespace {

constexpr size_t kBudget = static_cast<size_t>(BEYOND_SDL_PAGES_MB) << 20;
constexpr int kBatch = 2048;  // vertices, also on drivers with 16-bit indices

SDL_Color colour_of(uint32_t value) {
    return {static_cast<Uint8>(value), static_cast<Uint8>(value >> 8), static_cast<Uint8>(value >> 16), static_cast<Uint8>(value >> 24)};
}

Uint8 channel(float value) { return static_cast<Uint8>(std::clamp(value * 255 + 0.5f, 0.0f, 255.0f)); }

#if defined(__3DS__)
// PixelRender.DoColor, after the palette lookup. Only touch the affected sprite, never the atlas or the room target.
void recolour(Uint8* rgb, const std::array<float, 4>& tint, float middle) {
    if (!rgb[3]) return;
    if (tint[0] == -2) {
        rgb[0] = rgb[1] = rgb[2] = channel((0.2125f * rgb[0] + 0.7154f * rgb[1] + 0.0721f * rgb[2]) / 255);
        return;
    }
    const float value = (0.299f * rgb[0] + 0.587f * rgb[1] + 0.114f * rgb[2]) / 255;
    for (size_t i = 0; i < 3; ++i) {
        if (tint[0] == -1) rgb[i] = channel(2.25f * rgb[i] / 255);
        else if (tint[0] == -3) rgb[i] = static_cast<Uint8>(255 - rgb[i]);
        else if (value < middle) rgb[i] = channel(tint[i] * (value / middle));
        else if (value < 1) rgb[i] = channel(tint[i] + (1 - tint[i]) * ((value - middle) / (1 - middle)));
    }
}

struct Flash {
    SDL_Texture* image = nullptr;

    ~Flash() {
        if (!image) return;
#if defined(BEYOND_CTR_GRAPHICS)
        ctr::discard(image);
#endif
        SDL_DestroyTexture(image);
    }

    bool make(SDL_Renderer* renderer, SDL_Texture* sheet, std::vector<SDL_Vertex>& quad, const std::array<float, 4>& tint) {
        int w, h;
        if (SDL_QueryTexture(sheet, nullptr, nullptr, &w, &h)) return false;
        const float width = static_cast<float>(w), height = static_cast<float>(h);
        int x = w, y = h, right = 0, bottom = 0;
        for (const auto& v : quad) {
            const float u = v.tex_coord.x * width, t = v.tex_coord.y * height;
            x = std::min(x, static_cast<int>(std::floor(u)));
            y = std::min(y, static_cast<int>(std::floor(t)));
            right = std::max(right, static_cast<int>(std::ceil(u)));
            bottom = std::max(bottom, static_cast<int>(std::ceil(t)));
        }
        // Keep the staging allocation bounded even for full-screen effects.
        const SDL_Rect box{x, y, right - x, bottom - y};
        if (box.w < 1 || box.h < 1 || box.w > 128 || box.h > 128) return false;
        SDL_Texture* before = SDL_GetRenderTarget(renderer);
        const size_t bytes = static_cast<size_t>(box.w * box.h * 4);
        std::unique_ptr<Uint8[]> rgba(new (std::nothrow) Uint8[bytes]);
        if (!rgba || before == sheet || SDL_SetRenderTarget(renderer, sheet)) return false;
        const int error = SDL_RenderReadPixels(renderer, &box, SDL_PIXELFORMAT_RGBA32, rgba.get(), box.w * 4);
        if (SDL_SetRenderTarget(renderer, before) || error) return false;
        const float middle = 0.299f * tint[0] + 0.587f * tint[1] + 0.114f * tint[2];
        for (size_t i = 0; i < bytes; i += 4) recolour(rgba.get() + i, tint, middle);
        image = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, box.w, box.h);
        if (!image || SDL_UpdateTexture(image, nullptr, rgba.get(), box.w * 4)) return false;
        for (auto& v : quad) {
            v.tex_coord.x = (v.tex_coord.x * width - static_cast<float>(x)) / static_cast<float>(box.w);
            v.tex_coord.y = (v.tex_coord.y * height - static_cast<float>(y)) / static_cast<float>(box.h);
        }
        return true;
    }
};
#endif

void colour(SDL_Renderer* renderer, SDL_Color value) { SDL_SetRenderDrawColor(renderer, value.r, value.g, value.b, value.a); }

// All the amounts of life the game can show, side by side. Red stores the outline and blue the level of the liquid.
constexpr int kHearts = 5;

Pixels hearts(const Pixels& source) {
    Pixels result{source.width * kHearts, source.height, {}};
    result.rgba.reserve(source.rgba.size() * kHearts);
    for (int y = 0; y < source.height; ++y) {
        for (int quarter = 0; quarter < kHearts; ++quarter) {
            for (int x = 0; x < source.width; ++x) {
                const auto* pixel = source.rgba.data() + static_cast<size_t>(y * source.width + x) * 4;
#if defined(__3DS__)
                // shd_NovaHeart at the native status bar size. Bake the five fill levels once.
                const float sdf = static_cast<float>(pixel[0]) / 255, shine = static_cast<float>(pixel[1]) / 255;
                const float in = (sdf - 0.5f) * 3, edge = std::clamp(in - 0.6f, 0.0f, 1.0f);
                const float rim = 1 - edge * edge * (3 - 2 * edge), glint = std::max(shine - 0.62f, 0.0f);
                const float full = quarter ? std::clamp((static_cast<float>(quarter) * 0.26f - static_cast<float>(pixel[2]) / 255) * 14 + 0.5f, 0.0f, 1.0f) : 0;
                const float opacity = std::clamp(in + 0.5f, 0.0f, 1.0f) * (1 - 0.28f * (1 - rim) * (1 - full));
                const float alpha = opacity + 0.6f * (1 - opacity) * std::clamp((sdf - 0.12f) * 2.6f, 0.0f, 1.0f);
                const auto part = [&](float dark, float light, float red, float border) {
                    const float empty = dark + (light - dark) * rim * 0.75f + shine * 0.25f;
                    const float filled = red + (border - red) * rim * 0.55f;
                    return channel((empty + (filled - empty) * full) * opacity / std::max(alpha, 0.001f));
                };
                result.rgba.push_back(part(0.10f, 0.62f, 0.80f + 0.2f * shine + 0.4f * glint, 1));
                result.rgba.push_back(part(0.07f, 0.56f, 0.05f + 0.31f * shine + 1.5f * glint, 0.72f));
                result.rgba.push_back(part(0.12f, 0.66f, 0.10f + 0.24f * shine + 1.5f * glint, 0.62f));
                result.rgba.push_back(channel(alpha));
#else
                const float shine = static_cast<float>(pixel[1]) / 255, edge = std::clamp((155 - pixel[0]) / 28.0f, 0.0f, 1.0f);
                const bool red = quarter && pixel[2] <= 66 * quarter;
                auto& out = result.rgba;
                out.push_back(channel(red ? 0.80f + 0.2f * shine : 0.1f + 0.39f * edge + shine * 0.25f));
                out.push_back(channel(red ? 0.05f + 0.31f * shine + 0.3f * edge : 0.07f + 0.36f * edge + shine * 0.25f));
                out.push_back(channel(red ? 0.1f + 0.24f * shine + 0.25f * edge : 0.12f + 0.4f * edge + shine * 0.25f));
                out.push_back(channel((pixel[0] - 112) / 32.0f));
#endif
            }
        }
    }
    return result;
}

// The selection is four corners, never a solid panel over the selected words.
template <typename Fill, typename Triangle>
void light_shape(const SDL_FRect& box, const std::array<float, 4>& look, Fill&& fill, Triangle&& triangle) {
    const float left = box.x, right = left + box.w, top = box.y, bottom = top + box.h;
    const float x = left + box.w / 2, y = top + box.h / 2;
    const float thick = std::max(1.0f, look[0] * look[3]);
    if (look[2] > 0) {
        const float arm = std::min({look[0] * look[2], box.w / 2, box.h / 2});
        for (const float a : {left, right - arm}) {
            for (const float b : {top, bottom - thick}) {
                const SDL_FRect line{a, b, arm, thick};
                fill(line);
            }
        }
        for (const float a : {left, right - thick}) {
            for (const float b : {top, bottom - arm}) {
                const SDL_FRect line{a, b, thick, arm};
                fill(line);
            }
        }
        return;
    }
    if (look[2] == 0) {
        const SDL_FRect line{left, y - thick / 2, box.w, thick};
        fill(line);
        triangle({x, top}, {x + box.h / 2, y}, {x, bottom});
        triangle({x, top}, {x - box.h / 2, y}, {x, bottom});
    } else if (look[3] < 2.5f) {
        const bool down = look[3] < 1.5f;
        triangle({left, down ? top : bottom}, {right, down ? top : bottom}, {x, down ? bottom : top});
    } else {
        const bool east = look[3] < 3.5f;
        triangle({east ? left : right, top}, {east ? left : right, bottom}, {east ? right : left, y});
    }
}

// SDL software recognises rectangles by their screen corners alone. It truncates the source
// edges and reads only one diagonal, which loses quarter turns. Tile blocks have exact texel edges.
void draw_tiles(SDL_Renderer* renderer, SDL_Texture* image, const SDL_Vertex* vertices, uint32_t count) {
    int width = 0, height = 0;
    SDL_QueryTexture(image, nullptr, nullptr, &width, &height);
    SDL_SetTextureColorMod(image, vertices->color.r, vertices->color.g, vertices->color.b);
    SDL_SetTextureAlphaMod(image, vertices->color.a);
    for (uint32_t at = 0; at + 3 < count; at += 4) {
        const SDL_Vertex* quad = vertices + at;
        const auto& a = quad[0];
        const auto& c = quad[2];
#if defined(__3DS__)
        if (at && std::memcmp(&a.color, &quad[-4].color, sizeof a.color)) {
            SDL_SetTextureColorMod(image, a.color.r, a.color.g, a.color.b);
            SDL_SetTextureAlphaMod(image, a.color.a);
        }
#endif
        const int ax = static_cast<int>(std::lround(a.tex_coord.x * static_cast<float>(width)));
        const int ay = static_cast<int>(std::lround(a.tex_coord.y * static_cast<float>(height)));
        const int cx = static_cast<int>(std::lround(c.tex_coord.x * static_cast<float>(width)));
        const int cy = static_cast<int>(std::lround(c.tex_coord.y * static_cast<float>(height)));
        const SDL_Rect source{std::min(ax, cx), std::min(ay, cy), std::abs(ax - cx), std::abs(ay - cy)};
        const bool turned = a.tex_coord.x == quad[1].tex_coord.x;
        const bool mirror = ax > cx, flip = (ay > cy) != turned;
        const float wide = c.position.x - a.position.x, high = c.position.y - a.position.y;
        const float offset = turned ? (wide - high) / 2 : 0;
        const SDL_FRect destination{a.position.x + offset, a.position.y - offset, turned ? high : wide, turned ? wide : high};
        const auto how = static_cast<SDL_RendererFlip>((mirror ? SDL_FLIP_HORIZONTAL : 0) | (flip ? SDL_FLIP_VERTICAL : 0));
        if (turned || flip || mirror) SDL_RenderCopyExF(renderer, image, &source, &destination, turned ? 90 : 0, nullptr, how);
        else SDL_RenderCopyF(renderer, image, &source, &destination);
    }
}

}  // namespace

bool SdlFlat::open(OpenGL::Find find, int& largest, std::string& error) {
    renderer_ = static_cast<SDL_Renderer*>(find("SDL_Renderer"));
    SDL_RendererInfo info{};
    if (!renderer_ || SDL_GetRendererInfo(renderer_, &info) || !SDL_RenderTargetSupported(renderer_)) {
        error = "SDL cannot draw into textures";
        return false;
    }
    software_ = (info.flags & SDL_RENDERER_SOFTWARE) != 0;
    largest = std::min(info.max_texture_width, info.max_texture_height);
    if (!largest) largest = 4096;  // SDL software renderer has no limit of its own
    for (int i = 0; i < kBatch; i += 4) indices_.insert(indices_.end(), {i, i + 1, i + 2, i + 3, i + 2, i});
    return true;
}

uint32_t SdlFlat::next() {
    if (!spare_.empty()) {
        const uint32_t name = spare_.back();
        spare_.pop_back();
        return name;
    }
    images_.emplace_back();
    return static_cast<uint32_t>(images_.size() - 1);
}

int Graphics::add_page(int width, int height, std::function<bool(Pixels&)> decode) {
    if (width > largest_texture_ || height > largest_texture_) return 0;
    const size_t slot = new_place(width, height, false);
    const uint32_t name = textures_[slot].name = flat_->next();
    flat_->images_[name].decode = std::move(decode);
    return number_of(static_cast<int>(slot));
}

void SdlFlat::make(Graphics::Texture& texture, const void* pixels, bool surface) {
    if (!texture.name) texture.name = next();
    if (surface) texture.framebuffer = texture.name;
    Image& image = images_[texture.name];
#if defined(BEYOND_CTR_GRAPHICS)
    ctr::discard(image.texture.get());
#endif
    if (image.texture && SDL_GetRenderTarget(renderer_) == image.texture.get()) target(0);
    image.texture.reset();
    image.bytes = 0;
    image.width = image.height = 0;
    image.small = false;
    const Area all = texture.detail.pixels({0, 0, texture.width, texture.height});
    const bool small = texture.small && !surface;
#if defined(__3DS__)
    // NovaUI_MakeBackdrop, parchment and plan need about 1.3 MiB together after Status.
    // The title and tabs reuse the older letter sheets, so reclaim cold sprites first.
    if (surface && texture.width == 512 && texture.height == 384) {
        constexpr size_t kMap = 1536u << 10;
        trim(kBudget - std::min(kBudget, kMap), true);
    }
    // Both the chip and the room builder read the tile sheet through SDL_RenderReadPixels.
    constexpr auto access = SDL_TEXTUREACCESS_TARGET;
#else
    const auto access = surface ? SDL_TEXTUREACCESS_TARGET : SDL_TEXTUREACCESS_STATIC;
#endif
    image.texture.reset(SDL_CreateTexture(renderer_, small ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_RGBA32,
                                          access, all.width, all.height));
    if (!image.texture) {
        texture.framebuffer = 0;  // A failed surface must not accept a drawing target.
        log_line("SDL: cannot make a %d x %d texture: %s", all.width, all.height, SDL_GetError());
        return;
    }
    image.bytes = static_cast<size_t>(all.width) * static_cast<size_t>(all.height) * (small ? 2 : 4);
    image.width = all.width;
    image.height = all.height;
    image.small = small;
    if (pixels) fill(texture.name, all, pixels, small);
}

void SdlFlat::remove(uint32_t name) {
    if (!name) return;
    for (Palette& palette : colours_) {
        if (palette.source != name && palette.table != name) continue;
        const uint32_t page = palette.page;
        palette = {};
        remove(page);
    }
    Image& image = images_[name];
#if defined(BEYOND_CTR_GRAPHICS)
    ctr::discard(image.texture.get());
#endif
    if (image.texture && SDL_GetRenderTarget(renderer_) == image.texture.get()) target(0);
    if (image.replaceable()) pages_ -= image.bytes;
    image = {};
    spare_.push_back(name);
}

size_t SdlFlat::memory() const {
    size_t bytes = 0;
    for (const Image& image : images_) bytes += image.bytes;
    return bytes;
}

void SdlFlat::fill(uint32_t name, const Area& part, const void* pixels, bool small) {
    const SDL_Rect box{part.x, part.y, part.width, part.height};
#if defined(BEYOND_CTR_GRAPHICS)
    ctr::resolve(name, images_[name].texture.get());
    ctr::changed(images_[name].texture.get(), part.y, part.height);
#endif
    if (SDL_UpdateTexture(images_[name].texture.get(), &box, pixels, part.width * (small ? 2 : 4))) log_line("SDL: %s", SDL_GetError());
}

// Like the flat picture's PixelRender, replace only matches from the first column and keep the sprite's alpha.
// A palette can change with the room. Its coloured page shares the same eviction budget as all the original pages.
uint32_t SdlFlat::colours(uint32_t source, uint32_t table, const std::array<float, 4>& box, float column) {
    if (!images_[source].decode || !images_[table].decode) return source;
    Palette* place = &colours_.front();
    for (Palette& palette : colours_) {
        if (palette.source == source && palette.table == table && palette.box == box && palette.column == column) return palette.page;
        if (images_[palette.page].last < images_[place->page].last) place = &palette;
    }
    remove(place->page);
    const uint32_t page = next();
    *place = {source, table, page, box, column};
    images_[page].decode = [this, source, table, box, column](Pixels& sprite) {
        struct Row {
            Uint8 from[4], to[3];
        };
        std::array<Row, 32> rows;
        std::array<bool, 256> reds{};
        size_t count = 0;
        {
            Pixels palette;
            if (!images_[table].decode(palette)) return false;
            const auto across = [&](float u) { return static_cast<int>(std::lround(u * static_cast<float>(palette.width) - 0.5f)); };
            const int left = across(box[0]), top = static_cast<int>(box[1] * static_cast<float>(palette.height));
            const int end = static_cast<int>(std::lround(box[3] * static_cast<float>(palette.height)));
            const int at = static_cast<int>(std::floor(column));
            const float part = column - static_cast<float>(at);
            if (left < 0 || top < 0 || end > palette.height || left + at + (part > 0) >= palette.width) return false;
            for (int y = top; y < end && count < rows.size(); ++y) {
                const auto* colour = palette.rgba.data() + static_cast<size_t>(y * palette.width + left) * 4;
                auto& row = rows[count++];
                reds[colour[0]] = true;
                std::copy_n(colour, 4, row.from);
                const auto* picked = colour + at * 4;
                for (int i = 0; i < 3; ++i) {
                    const float more = part > 0 ? part * (picked[i + 4] - picked[i]) : 0;
                    row.to[i] = static_cast<Uint8>(picked[i] + more + 0.5f);
                }
            }
        }
        if (!images_[source].decode(sprite)) return false;
        for (size_t i = 0; i < sprite.rgba.size(); i += 4) {
            auto* pixel = sprite.rgba.data() + i;
            if (!pixel[3] || !reds[pixel[0]]) continue;
            for (size_t j = 0; j < count; ++j) {
                if (std::memcmp(pixel, rows[j].from, 4)) continue;
                std::copy_n(rows[j].to, 3, pixel);
                break;
            }
        }
        return true;
    };
    return page;
}

#if defined(__3DS__)
void SdlFlat::stream_page(Graphics& graphics, int texture, Bytes file, bool letters) {
    const auto& page = graphics.textures_[graphics.slot_of(texture)];
    auto& image = graphics.flat_->images_[page.name];
    image.file = file;
    image.glyphs = letters;
}

// The large letter sheets exceed the chip's 1024-pixel limit. Read them before the heap fragments.
// Keep coverage at half resolution, leaving the glyph positions and advances in logical pixels.
void SdlFlat::prepare_letters(Graphics& graphics, int texture, std::string_view sheet) {
    if (sheet != "sNovaSans" && sheet != "sNovaSerif") return;
    auto& page = graphics.textures_[graphics.slot_of(texture)];
    if ((page.width <= 1024 && page.height <= 1024) || page.width % 2 || page.height % 2) return;
    auto& image = graphics.flat_->images_[page.name];
    if (!image.decode || !image.alpha.empty()) return;
    Pixels pixels;
    if (!image.decode(pixels) || pixels.width != page.width || pixels.height != page.height) return;
    const int width = page.width / 2, height = page.height / 2;
    std::vector<uint8_t> alpha(static_cast<size_t>(width) * static_cast<size_t>(height));
    size_t i = 0;
    for (int y = 0; y < page.height; y += 2) {
        const auto* top = pixels.rgba.data() + static_cast<size_t>(y * page.width) * 4 + 3;
        const auto* bottom = top + page.width * 4;
        for (int x = 0; x < page.width * 4; x += 8) {
            alpha[i++] = static_cast<uint8_t>((top[x] + top[x + 4] + bottom[x] + bottom[x + 4] + 2) / 4);
        }
    }
    page.detail = {0.5f, 0.5f};
    image.glyphs = true;
    image.alpha = std::move(alpha);
    image.decode = {};
}

void Graphics::read_tile(int texture, const Area& part, uint32_t* pixels) {
    auto& flat = *flat_;
    auto* before = SDL_GetRenderTarget(flat.renderer_);
    const auto& page = textures_[slot_of(texture)];
    if (flat.picture(page, false)) flat.read(page.name, part, reinterpret_cast<uint8_t*>(pixels));
    SDL_SetRenderTarget(flat.renderer_, before);
}

// The tile page and its temporary PNG fit together while the heap is still in large pieces. By the time the
// first room opens, even ten free megabytes can be too fragmented for the four-megabyte SDL texture.
// Count it in the same budget and evict it last. No extra copy or permanent reservation outside the cache.
void SdlFlat::prepare_tiles(Graphics& graphics, int texture) {
    auto& flat = *graphics.flat_;
    const auto& page = graphics.textures_[graphics.slot_of(texture)];
    if (flat.picture(page, false)) flat.images_[page.name].last = UINT64_MAX;
}

// The builder needs large temporary arrays. Reclaim already-removed textures and idle spare
// surfaces not referenced by queued commands, then drop the room's replaceable sprites.
// The HUD needs the same lettering in the next room. Reallocating it between the 512-square
// sprite sheets can fragment the heap and make them evict one another every frame. Leave
// lettering in the regular cache, still eligible for eviction under pressure.
void SdlFlat::before_room(Graphics& graphics) {
    if (!graphics.flat_) return;
    if (graphics.recorded_.empty() && graphics.recordings_.empty() && graphics.rest_goes_ == Graphics::kNoRest && !graphics.keeps_removed()) {
        const auto in_use = [&](size_t slot) {
            const int place = static_cast<int>(slot);
            for (const Graphics::Command& cmd : graphics.commands_) {
                if (cmd.state.target == place) return true;
                if (cmd.is_clearing()) continue;
                for (const int tex : cmd.state.textures) {
                    if (tex == place) return true;
                }
            }
            return false;
        };
        for (size_t i = graphics.removed_textures_.size(); i-- > 0;) {
            const size_t slot = graphics.removed_textures_[i];
            if (in_use(slot)) continue;
            graphics.removed_textures_.erase(graphics.removed_textures_.begin() + static_cast<ptrdiff_t>(i));
            graphics.delete_texture(slot);
        }
        if (graphics.holds_back_ || graphics.held_.empty()) {
            for (size_t i = graphics.free_spares_; i-- > 0;) {
                const size_t slot = graphics.spare_surfaces_[i];
                if (in_use(slot)) continue;
                graphics.spare_surfaces_.erase(graphics.spare_surfaces_.begin() + static_cast<ptrdiff_t>(i));
                graphics.free_spares_--;
                graphics.delete_texture(slot);
            }
        }
    }
    graphics.flat_->trim(0, true);
}
#endif

void SdlFlat::trim(size_t limit, [[maybe_unused]] bool keep_letters, std::unique_ptr<SDL_Texture, Free>* reuse, int want_w, int want_h, bool want_small) {
    while (pages_ > limit) {
        Image* oldest = nullptr;
        for (Image& other : images_) {
#if defined(__3DS__)
            if (keep_letters && other.glyphs) continue;
#endif
            if (other.replaceable() && other.texture && other.last != UINT64_MAX && (!oldest || other.last < oldest->last)) oldest = &other;
        }
        if (!oldest) break;
        pages_ -= oldest->bytes;
#if defined(BEYOND_CTR_GRAPHICS)
        ctr::discard(oldest->texture.get());
#endif
        if (SDL_GetRenderTarget(renderer_) == oldest->texture.get()) target(0);
        if (reuse && !*reuse && oldest->width == want_w && oldest->height == want_h && oldest->small == want_small) {
            *reuse = std::move(oldest->texture);
        } else {
            oldest->texture.reset();
        }
        oldest->bytes = 0;
        oldest->width = oldest->height = 0;
        oldest->small = false;
    }
}

// Discard pages before decoding the next. Reuse matching evicted SDL textures and allocate the
// persistent texture before decoding the temporary PNG so freed decode buffers sit at the top
// of the arena instead of trapping holes below retained pages. Surfaces and script pictures are
// never evicted.
SDL_Texture* SdlFlat::picture(const Graphics::Texture& texture, bool heart, int rows) {
    Image& image = images_[texture.name];
#if defined(__3DS__)
    // Only draws with known UVs can request a prefix of a sheet. Direct reads and the
    // palette path need the full image. Never shrink it until the cache evicts it.
    if (image.texture && (image.file.size || !image.alpha.empty())) {
        const int full = image.alpha.empty() ? texture.height : texture.height / 2;
        if (image.height < (rows ? rows : full)) {
#if defined(BEYOND_CTR_GRAPHICS)
            ctr::discard(image.texture.get());
#endif
            image.texture.reset();
            pages_ -= image.bytes;
            image.bytes = 0;
            image.width = image.height = 0;
        }
    }
#endif
    if (image.last != UINT64_MAX) image.last = ++clock_;
    if (image.texture || !image.replaceable()) return image.texture.get();
    const Area size = texture.detail.pixels({0, 0, texture.width, texture.height});
    const int target_w = heart ? size.width * kHearts : size.width;
    const int target_h = rows ? rows : size.height;
    const size_t bytes = static_cast<size_t>(target_w) * static_cast<size_t>(target_h) * 4;
    std::unique_ptr<SDL_Texture, Free> reused;
    trim(kBudget - std::min(kBudget, bytes), false, &reused, target_w, target_h, false);
    const auto create = [&](bool quiet) {
        if (reused) {
            image.texture = std::move(reused);
            image.bytes = bytes;
            image.width = target_w;
            image.height = target_h;
            image.small = false;
            SDL_SetTextureColorMod(image.texture.get(), 255, 255, 255);
            SDL_SetTextureAlphaMod(image.texture.get(), 255);
            return true;
        }
#if defined(__3DS__)
        constexpr auto access = SDL_TEXTUREACCESS_TARGET;
#else
        constexpr auto access = SDL_TEXTUREACCESS_STATIC;
#endif
        image.texture.reset(SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, access, target_w, target_h));
        if (!image.texture) {
            if (!quiet) log_line("SDL: cannot make a %d x %d texture: %s", target_w, target_h, SDL_GetError());
            return false;
        }
        image.bytes = bytes;
        image.width = target_w;
        image.height = target_h;
        image.small = false;
        return true;
    };
    if (!create(pages_ > 0)) {
        trim(0, false, &reused, target_w, target_h, false);
        if (!create(false)) return nullptr;
    }
#if defined(__3DS__)
    if (!image.alpha.empty()) {
        if (heart || image.alpha.size() != static_cast<size_t>(target_w) * static_cast<size_t>(size.height)) {
#if defined(BEYOND_CTR_GRAPHICS)
            ctr::discard(image.texture.get());
#endif
            image.texture.reset();
            image.bytes = 0;
            image.width = image.height = 0;
            image.small = false;
            log_line("SDL: cannot read a %d x %d page", texture.width, texture.height);
            return nullptr;
        }
        // Stream half-resolution letter coverage row by row without allocating a full RGBA buffer.
        uint8_t row[1024 * 4];
        for (int y = 0; y < target_h; ++y) {
            const uint8_t* src = image.alpha.data() + static_cast<size_t>(y) * static_cast<size_t>(target_w);
            for (int x = 0; x < target_w; x += 1024) {
                const int chunk = std::min(1024, target_w - x);
                for (int i = 0; i < chunk; ++i) {
                    row[i * 4 + 0] = 255;
                    row[i * 4 + 1] = 255;
                    row[i * 4 + 2] = 255;
                    row[i * 4 + 3] = src[x + i];
                }
                const SDL_Rect box{x, y, chunk, 1};
                if (SDL_UpdateTexture(image.texture.get(), &box, row, chunk * 4)) log_line("SDL: %s", SDL_GetError());
            }
        }
#if defined(BEYOND_CTR_GRAPHICS)
        ctr::changed(image.texture.get(), 0, target_h);
#endif
        pages_ += image.bytes;
        return image.texture.get();
    }
#endif
    Pixels page;
#if defined(__3DS__)
    // Opening Status can need another 512-square sheet while four others are still being drawn.
    // Upload it in place. Palette swaps, patches and hearts still use their own decoders.
    const bool streamed = image.file.size && !heart;
    const auto upload = [](void* target, int y, Bytes row) {
        const SDL_Rect box{0, y, static_cast<int>(row.size / 4), 1};
        auto& page_image = *static_cast<Image*>(target);
        if (y >= page_image.height) return true;
        if (!page_image.glyphs) return !SDL_UpdateTexture(page_image.texture.get(), &box, row.data, static_cast<int>(row.size));
        // sNovaLetters stores coverage in red. The PNG predictor still needs its unmodified row.
        SDL_Color letters[1024];
        if (box.w > 1024) return false;
        for (int x = 0; x < box.w; ++x) letters[x] = {255, 255, 255, row.data[4 * x]};
        return !SDL_UpdateTexture(page_image.texture.get(), &box, letters, static_cast<int>(row.size));
    };
    if (streamed && read_png_rows(image.file, target_w, size.height, &image, upload)) {
#if defined(BEYOND_CTR_GRAPHICS)
        ctr::changed(image.texture.get(), 0, target_h);
#endif
        pages_ += image.bytes;
        return image.texture.get();
    }
#else
    constexpr bool streamed = false;
#endif
    if (streamed || !image.decode || !image.decode(page) || page.width != size.width || page.height != size.height) {
#if defined(BEYOND_CTR_GRAPHICS)
        ctr::discard(image.texture.get());
#endif
        image.texture.reset();
        image.bytes = 0;
        image.width = image.height = 0;
        image.small = false;
        log_line("SDL: cannot read a %d x %d page", texture.width, texture.height);
        return nullptr;
    }
    if (heart) page = hearts(page);
    fill(texture.name, {0, 0, target_w, target_h}, page.rgba.data(), false);
    pages_ += image.bytes;
    return image.texture.get();
}

bool SdlFlat::target(uint32_t name) {
    SDL_Texture* texture = images_[name].texture.get();
    if (name && !texture) return false;
    if (SDL_GetRenderTarget(renderer_) == texture || !SDL_SetRenderTarget(renderer_, texture)) return true;
    log_line("SDL: cannot draw on a surface: %s", SDL_GetError());
    return false;
}

void SdlFlat::read(uint32_t name, const Area& part, uint8_t* pixels) {
    const SDL_Rect box{part.x, part.y, part.width, part.height};
#if defined(BEYOND_CTR_GRAPHICS)
    ctr::resolve(name, images_[name].texture.get());
#endif
    if (!target(name) || SDL_RenderReadPixels(renderer_, &box, SDL_PIXELFORMAT_RGBA32, pixels, part.width * 4)) {
        log_line("SDL: cannot read a surface: %s", SDL_GetError());
    }
}

// The letter sheets store coverage or distance in red. Convert once on upload, before the renderer tints the letters.
void SdlFlat::letters(Pixels& page, std::string_view sheet) {
    const bool distance = sheet == "sNovaSans" || sheet == "sNovaSerif";
    if (!distance && sheet != "sNovaLetters") return;
    for (size_t i = 0; i < page.rgba.size(); i += 4) {
        auto* pixel = page.rgba.data() + i;
        pixel[3] = distance ? static_cast<uint8_t>(std::clamp((pixel[0] - 112) * 8, 0, 255)) : pixel[0];
        pixel[0] = pixel[1] = pixel[2] = 255;
    }
}

// Only uniforms that have a fixed-function equivalent take space. All other effects fall back to the original sprite.
void SdlFlat::prepare(Shader& shader) {
    shader.condition = Shader::kReady;
    const auto add = [&](const char* name) {
        Shader::Uniform uniform;
        uniform.name = name;
        uniform.parts = 4;
        uniform.first = shader.wanted.size();
        shader.uniforms.push_back(uniform);
        shader.wanted.resize(uniform.first + 4);
    };
    const auto name = shader.name;
    if (name == "shd_PixelRender") {
        add("Alpha");
        add("PaletteStatus");
        add("u_Uvs");
        add("u_paletteId");
#if defined(__3DS__)
        add("Color_Status");
        add("Color_Tint");
#endif
        shader.samplers = {"gm_BaseTexture", "u_palTexture"};
#if defined(__3DS__)
    } else if (name == "shd_NovaParchment") {
        add("u_Place");
        add("u_Sheet");
        add("u_Look");
        add("u_Light");
        add("u_Paint");
    } else if (name == "shd_NovaPlan") {
        shader.samplers = {"gm_BaseTexture"};
    } else if (name == "shd_NovaInk") {
        add("u_Size");
        add("u_Plan");
        add("u_Ground");
        add("u_Wall");
        add("u_Line");
        shader.samplers = {"gm_BaseTexture"};
#endif
    } else if (name == "shd_NovaPanel" || name == "shd_NovaLight" || name == "shd_NovaShade" || name == "shd_NovaWritten") {
        add("u_Box");
        add("u_Look");
        add("u_Glass");
        add("u_Line");
        add("u_Colour");
        add("u_Shape");
    } else if (name != "shd_NovaLetters" && name != "shd_NovaSerif" && name != "shd_NovaHeart" && name != "shd_NovaGlyph" &&
               name != "shd_NovaSpark" && name != "shd_NovaSoft" && name != "shd_NovaLogo" && name != "shd_NovaLogoGate" && name != "shd_NovaStage") {
        shader.condition = Shader::kBroken;
    }
    if (!shader.uniforms.empty()) shader.answers.resize(16);
}

void SdlFlat::send(const Graphics& graphics, const Graphics::Command& command) {
    using Command = Graphics::Command;
    const auto& state = command.state;
    const auto& canvas = graphics.textures_[static_cast<size_t>(state.target)];
    if (!target(canvas.name)) return;
#if defined(BEYOND_CTR_GRAPHICS)
    SDL_Texture* output = images_[canvas.name].texture.get();
    const auto software = [&] {
        ctr::resolve(canvas.name, output);
        ctr::changed(output, 0, canvas.height);
    };
#endif
    if (command.kind == Command::kClear) {
#if defined(BEYOND_CTR_GRAPHICS)
        if (ctr::clear(canvas.name, output, command.first)) return;
        software();
#endif
        colour(renderer_, colour_of(command.first));
        SDL_RenderClear(renderer_);
        return;
    }
    if (!command.count || !(state.writes & 7) || command.kind == Command::kClearDepth) return;
    const auto& matrix = graphics.matrices_[state.matrices].world_view_projection.at;
    const Area port = canvas.detail.pixels(state.port);
    const float across = static_cast<float>(port.width) / 2, down = static_cast<float>(port.height) / 2;
    const auto point = [&](float x, float y) {
        const float u = matrix[0] * x + matrix[4] * y + matrix[12], v = matrix[1] * x + matrix[5] * y + matrix[13];
        const float left = static_cast<float>(port.x) + across * (1 + u), top = static_cast<float>(port.y) + down * (state.target ? 1 + v : 1 - v);
        // SDL's software renderer truncates. A room starting at row 8 can otherwise land at 7.999999 and lose a row.
        return software_ ? SDL_FPoint{std::round(left), std::round(top)} : SDL_FPoint{left, top};
    };
    const Area clip = canvas.detail.pixels(state.clip);
    const SDL_Rect box{clip.x, clip.y, clip.width, clip.height};
    SDL_RenderSetClipRect(renderer_, clip.width > 0 ? &box : nullptr);

    SDL_BlendMode blend = SDL_BLENDMODE_BLEND;
    if (!state.blending || (state.factors[0] == gl::kOne && state.factors[1] == gl::kZero)) blend = SDL_BLENDMODE_NONE;
    else if (state.factors[1] == gl::kOne) blend = SDL_BLENDMODE_ADD;
    else if (state.factors[0] == gl::kTargetColour) blend = SDL_BLENDMODE_MOD;
    SDL_SetRenderDrawBlendMode(renderer_, blend);

    const auto& block = graphics.blocks_[static_cast<size_t>(command.block)];
    if (block.solid) return;
    const Vertex* source = (command.block ? block.flat : graphics.vertices_).data() + command.first;
    const Shader* shader = state.shader >= 0 ? &graphics.shaders_[static_cast<size_t>(state.shader)] : nullptr;
    const auto name = shader ? shader->name : std::string_view();
    if (name == "shd_NovaSpark" || name == "shd_NovaSoft" || name == "shd_NovaStage") return;
    const auto uniform = [&](size_t i) {
        std::array<float, 4> values{};
        const auto first = graphics.uniform_places_[state.uniforms + i];
        std::memcpy(values.data(), &graphics.uniform_values_[first], sizeof values);
        return values;
    };
#if defined(__3DS__)
    // These are cached UI passes. Never sample the LCD or feed a render target back into itself.
    if (name == "shd_NovaParchment" || name == "shd_NovaPlan" || name == "shd_NovaInk") {
        if (!state.target || command.block || command.count != 4) return;
        const auto bounds = [&](SDL_FPoint a, SDL_FPoint b) {
            return SDL_Rect{static_cast<int>(a.x), static_cast<int>(a.y), static_cast<int>(b.x - a.x), static_cast<int>(b.y - a.y)};
        };
        if (name == "shd_NovaParchment") {
            const auto place = uniform(0), sheet = uniform(1);
            const auto page = bounds(point(place[0], place[1]), point(place[0] + sheet[0], place[1] + sheet[1]));
#if defined(BEYOND_CTR_GRAPHICS)
            software();
#endif
            return parchment::paper(renderer_, page, sheet, uniform(2), uniform(3), uniform(4));
        }
        const auto& input = graphics.textures_[static_cast<size_t>(state.textures[0])];
        if (!input.framebuffer || input.name == canvas.name) return;
        SDL_Texture* plan = images_[input.name].texture.get();
        if (!plan) return;
#if defined(BEYOND_CTR_GRAPHICS)
        ctr::resolve(input.name, plan);
        software();
#endif
        if (name == "shd_NovaPlan") return parchment::sort(renderer_, plan);
        const auto& a = source[0];
        const auto& b = source[2];
        const float size = uniform(0)[0];
        const SDL_FRect part{a.u * size, a.v * size, (b.u - a.u) * size, (b.v - a.v) * size};
        return parchment::ink(renderer_, plan, bounds(point(a.x, a.y), point(b.x, b.y)), part, uniform(1), uniform(2), uniform(3), uniform(4));
    }
#endif
    const bool pixel = name == "shd_PixelRender";
    const Uint8 alpha = pixel ? channel(uniform(0)[0]) : 255;
    if (shader && !shader->uniforms.empty() && !pixel) {
        const auto area = uniform(0), look = uniform(1), fill_colour = uniform(2), line = uniform(3), light = uniform(4), shape = uniform(5);
        const auto a = point(area[0], area[1]), b = point(area[2], area[3]);
        const SDL_FRect bounds{std::min(a.x, b.x), std::min(a.y, b.y), std::abs(b.x - a.x), std::abs(b.y - a.y)};
        SDL_Color ink;
        if (name == "shd_NovaShade") ink = colour_of(source->colour);
        else if (name == "shd_NovaLight") ink = {channel(light[0]), channel(light[1]), channel(light[2]), channel(look[1])};
        else if (name == "shd_NovaWritten") ink = {218, 196, 155, channel(look[1])};
        else ink = {channel(fill_colour[0]), channel(fill_colour[1]), channel(fill_colour[2]), channel(fill_colour[3] * look[1])};
        const bool border = line[3] > 0 && shape[2] > 0;
        const SDL_Color edge{channel(line[0]), channel(line[1]), channel(line[2]), channel(line[3] * look[1])};
#if defined(BEYOND_CTR_GRAPHICS)
        // The HUD, prompts and selection corners can all stay on the chip. Pulling back the whole
        // top screen for a single line would also make every following glyph a software draw.
        const auto& white = graphics.textures_[graphics.slot_of(graphics.white_)];
        const SDL_FPoint uv{white.white_u, white.white_v};
        SDL_Vertex corners[8 * 4];  // at most four pairs of selection arms
        unsigned many = 0;
        const auto vertex = [&](float x, float y, SDL_Color value) { corners[many++] = {{x, y}, value, uv}; };
        const auto rect = [&](const SDL_FRect& r, SDL_Color value) {
            if (r.w <= 0 || r.h <= 0) return;
            vertex(r.x, r.y, value);
            vertex(r.x + r.w, r.y, value);
            vertex(r.x + r.w, r.y + r.h, value);
            vertex(r.x, r.y + r.h, value);
        };
        if (name == "shd_NovaLight") {
            light_shape(bounds, look, [&](const SDL_FRect& r) { rect(r, ink); }, [&](SDL_FPoint x, SDL_FPoint y, SDL_FPoint z) {
                for (auto v : {x, y, z, z}) vertex(v.x, v.y, ink);
            });
        } else {
            rect(bounds, ink);
            if (border) {
                for (const float x : {bounds.x, bounds.x + bounds.w - 1}) rect({x, bounds.y, 1, bounds.h}, edge);
                for (const float y : {bounds.y, bounds.y + bounds.h - 1}) rect({bounds.x + 1, y, bounds.w - 2, 1}, edge);
            }
        }
        if (!many || ctr::draw(canvas.name, output, renderer_, images_[white.name].texture.get(), corners, many, box, blend, false)) return;
        software();
#endif
        colour(renderer_, ink);
        if (name == "shd_NovaLight") {
            return light_shape(bounds, look, [&](const SDL_FRect& r) { SDL_RenderFillRectF(renderer_, &r); },
                               [&](SDL_FPoint x, SDL_FPoint y, SDL_FPoint z) {
                                   const SDL_Vertex triangle[] = {{x, ink, {}}, {y, ink, {}}, {z, ink, {}}};
                                   SDL_RenderGeometry(renderer_, nullptr, triangle, 3, nullptr, 0);
                               });
        }
        SDL_RenderFillRectF(renderer_, &bounds);
        if (border) {
            colour(renderer_, edge);
            SDL_RenderDrawRectF(renderer_, &bounds);
        }
        return;
    }
    if (command.kind == Command::kLines) {
#if defined(BEYOND_CTR_GRAPHICS)
        software();
#endif
        for (uint32_t i = 0; i + 1 < command.count; i += 2) {
            colour(renderer_, colour_of(source[i].colour));
            const auto a = point(source[i].x, source[i].y), b = point(source[i + 1].x, source[i + 1].y);
            SDL_RenderDrawLineF(renderer_, a.x, a.y, b.x, b.y);
        }
        return;
    }

    const auto& texture = graphics.textures_[static_cast<size_t>(state.textures[0])];
    const bool heart = name == "shd_NovaHeart";
    const bool paletted = pixel && uniform(1)[0] != 0 && uniform(3)[0] > 0;
    int rows = 0;
#if defined(__3DS__)
    // The full alpha sheet or compressed PNG stays available. A 512-square Status sheet
    // needs only its first 223 rows here, and the common map lettering fits in 320 rows.
    // Upload more in bands as other sprites and languages need them. Include a filter row.
    int full = 0;
    const auto& sheet = images_[texture.name];
    const bool font = !sheet.alpha.empty();
    const bool atlas = sheet.file.size && !sheet.glyphs && texture.width == 512 && texture.height == 512;
    if (!paletted && !heart && (font || atlas)) {
        full = font ? texture.height / 2 : texture.height;
        if (sheet.height < full) {
            float last = 0;
            for (uint32_t j = 0; j < command.count; ++j) last = std::max(last, source[j].v);
            const int edge = static_cast<int>(std::ceil(std::min(last, 1.0f) * static_cast<float>(full))) + 1;
            const int band = font ? 64 : 128;
            rows = std::min(full, std::max(font ? 320 : 256, (edge + band - 1) & -band));
        }
    }
#endif
    SDL_Texture* image = nullptr;
    if (paletted) {
        const auto& palette = graphics.textures_[static_cast<size_t>(state.textures[1])];
        auto painted = texture;
        painted.name = colours(texture.name, palette.name, uniform(2), uniform(3)[0]);
        image = picture(painted, false);
    } else image = picture(texture, heart, rows);
    if (!image) return;
    SDL_SetTextureBlendMode(image, blend);
    const bool smooth = name == "shd_NovaSerif" || name == "shd_NovaGlyph" || name == "shd_NovaHeart" || (state.sampling & Graphics::kFiltered);
    SDL_SetTextureScaleMode(image, smooth ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
    uint32_t batch = kBatch;
#if defined(__3DS__)
    // Color_Status is set with shader_set_uniform_i. Float denormals can flush to zero on ARM.
    const bool recoloured = pixel && !command.block && graphics.uniform_values_[graphics.uniform_places_[state.uniforms + 4]] != 0;
    if (recoloured) batch = 4;
#endif
    for (uint32_t base = 0; base < command.count; base += batch) {
        const auto count = std::min<uint32_t>(command.count - base, batch);
        vertices_.resize(count);
        for (uint32_t i = 0; i < count; i++) {
            const Vertex& v = source[base + i];
            auto tint = pixel ? SDL_Color{255, 255, 255, alpha} : colour_of(v.colour);
#if defined(__3DS__)
            if (command.block && pixel) {
                tint = colour_of(v.colour);
                tint.a = alpha;
            }
#endif
            if (name == "shd_NovaLogo") tint = {255, 255, 255, static_cast<Uint8>(tint.r * tint.a / 255)};
            float u = std::clamp(v.u, 0.0f, 1.0f);
            if (heart) {
                u = (u + std::round(static_cast<float>(tint.r) * 4 / 255)) / kHearts;
                tint = {255, 255, 255, tint.a};
            }
            vertices_[i] = {point(v.x, v.y), tint, {u, std::clamp(v.v, 0.0f, 1.0f)}};
        }
#if defined(__3DS__)
        // Recover the source row before normalising it again. A rounded scale can move a glyph by one pixel.
        if (rows && sheet.height < full) {
            for (auto& vertex : vertices_) vertex.tex_coord.y = vertex.tex_coord.y * static_cast<float>(full) / static_cast<float>(sheet.height);
        }
#endif
        SDL_Texture* sampled = image;
#if defined(__3DS__)
        Flash flash;
        if (recoloured && flash.make(renderer_, image, vertices_, uniform(5))) {
            sampled = flash.image;
            SDL_SetTextureBlendMode(sampled, blend);
            SDL_SetTextureScaleMode(sampled, smooth ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
        }
#endif
#if defined(BEYOND_CTR_GRAPHICS)
        const bool mask = images_[texture.name].glyphs;
        if (ctr::draw(canvas.name, output, renderer_, sampled, vertices_.data(), count, box, blend, smooth, mask)) continue;
        ctr::resolve(texture.name, image);
        ctr::resolve(canvas.name, output);
        if (command.block) {
            float first = vertices_[0].position.y, last = first;
            for (const auto& vertex : vertices_) {
                first = std::min(first, vertex.position.y);
                last = std::max(last, vertex.position.y);
            }
            ctr::changed(output, static_cast<int>(first), static_cast<int>(last - first));
        } else ctr::changed(output, 0, canvas.height);
#endif
        if (software_ && command.block) {
            draw_tiles(renderer_, image, vertices_.data(), count);
            continue;
        }
        if (SDL_RenderGeometry(renderer_, sampled, vertices_.data(), static_cast<int>(count), indices_.data(), static_cast<int>(count / 4 * 6))) {
            log_line("SDL geometry: %s", SDL_GetError());
        }
    }
}

}  // namespace beyond
#endif
