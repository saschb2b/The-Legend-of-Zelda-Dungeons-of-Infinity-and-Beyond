#include "draw/sdl_flat.h"

#if defined(BEYOND_SDL_FLAT)

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/log.h"

namespace beyond {

namespace {

constexpr size_t kBudget = static_cast<size_t>(BEYOND_SDL_PAGES_MB) << 20;
constexpr int kBatch = 2048;  // vertices, also on drivers with 16-bit indices

SDL_Color colour_of(uint32_t value) {
    return {static_cast<Uint8>(value), static_cast<Uint8>(value >> 8), static_cast<Uint8>(value >> 16), static_cast<Uint8>(value >> 24)};
}

Uint8 channel(float value) { return static_cast<Uint8>(std::clamp(value * 255 + 0.5f, 0.0f, 255.0f)); }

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
                const float shine = static_cast<float>(pixel[1]) / 255, edge = std::clamp((155 - pixel[0]) / 28.0f, 0.0f, 1.0f);
                const bool red = quarter && pixel[2] <= 66 * quarter;
                auto& out = result.rgba;
                out.push_back(channel(red ? 0.80f + 0.2f * shine : 0.1f + 0.39f * edge + shine * 0.25f));
                out.push_back(channel(red ? 0.05f + 0.31f * shine + 0.3f * edge : 0.07f + 0.36f * edge + shine * 0.25f));
                out.push_back(channel(red ? 0.1f + 0.24f * shine + 0.25f * edge : 0.12f + 0.4f * edge + shine * 0.25f));
                out.push_back(channel((pixel[0] - 112) / 32.0f));
            }
        }
    }
    return result;
}

// The selection is four corners, never a solid panel over the selected words.
void light_shape(SDL_Renderer* renderer, const SDL_FRect& box, const std::array<float, 4>& look, SDL_Color ink) {
    const float left = box.x, right = left + box.w, top = box.y, bottom = top + box.h;
    const float x = left + box.w / 2, y = top + box.h / 2;
    const float thick = std::max(1.0f, look[0] * look[3]);
    colour(renderer, ink);
    if (look[2] > 0) {
        const float arm = std::min({look[0] * look[2], box.w / 2, box.h / 2});
        for (const float a : {left, right - arm}) {
            for (const float b : {top, bottom - thick}) {
                const SDL_FRect line{a, b, arm, thick};
                SDL_RenderFillRectF(renderer, &line);
            }
        }
        for (const float a : {left, right - thick}) {
            for (const float b : {top, bottom - arm}) {
                const SDL_FRect line{a, b, thick, arm};
                SDL_RenderFillRectF(renderer, &line);
            }
        }
        return;
    }
    const auto triangle = [&](SDL_FPoint a, SDL_FPoint b, SDL_FPoint c) {
        const SDL_Vertex corners[] = {{a, ink, {}}, {b, ink, {}}, {c, ink, {}}};
        SDL_RenderGeometry(renderer, nullptr, corners, 3, nullptr, 0);
    };
    if (look[2] == 0) {
        const SDL_FRect line{left, y - thick / 2, box.w, thick};
        SDL_RenderFillRectF(renderer, &line);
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
    if (image.texture && SDL_GetRenderTarget(renderer_) == image.texture.get()) target(0);
    image.texture.reset();
    const Area all = texture.detail.pixels({0, 0, texture.width, texture.height});
    const bool small = texture.small && !surface;
    image.texture.reset(SDL_CreateTexture(renderer_, small ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_RGBA32,
                                          surface ? SDL_TEXTUREACCESS_TARGET : SDL_TEXTUREACCESS_STATIC, all.width, all.height));
    if (!image.texture) {
        texture.framebuffer = 0;  // A failed surface must not accept a drawing target.
        log_line("SDL: cannot make a %d x %d texture: %s", all.width, all.height, SDL_GetError());
        return;
    }
    image.bytes = static_cast<size_t>(all.width) * static_cast<size_t>(all.height) * (small ? 2 : 4);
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
    if (image.texture && SDL_GetRenderTarget(renderer_) == image.texture.get()) target(0);
    if (image.decode) pages_ -= image.bytes;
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
// The tile page and its temporary PNG fit together while the heap is still in large pieces. By the time the
// first room opens, even ten free megabytes can be too fragmented for the four-megabyte SDL texture.
// Count it in the same budget and evict it last. No extra copy or permanent reservation outside the cache.
void SdlFlat::prepare_tiles(Graphics& graphics, int texture) {
    auto& flat = *graphics.flat_;
    const auto& page = graphics.textures_[graphics.slot_of(texture)];
    if (flat.picture(page, false)) flat.images_[page.name].last = UINT64_MAX;
}
#endif

// Discard pages before decoding the next. Surfaces and pictures made by scripts are never evicted.
SDL_Texture* SdlFlat::picture(const Graphics::Texture& texture, bool heart) {
    Image& image = images_[texture.name];
    if (image.last != UINT64_MAX) image.last = ++clock_;
    if (image.texture || !image.decode) return image.texture.get();
    const size_t bytes = texture.bytes() * (heart ? kHearts : 1);
    while (pages_ && pages_ + bytes > kBudget) {
        Image* oldest = nullptr;
        for (Image& other : images_) {
            if (other.decode && other.texture && (!oldest || other.last < oldest->last)) oldest = &other;
        }
        if (!oldest) break;
        pages_ -= oldest->bytes;
        oldest->texture.reset();
        oldest->bytes = 0;
    }
    Pixels page;
    if (!image.decode(page) || page.width != texture.width || page.height != texture.height) {
        log_line("SDL: cannot read a %d x %d page", texture.width, texture.height);
        return nullptr;
    }
    auto now = texture;
    if (heart) {
        page = hearts(page);
        now.width = page.width;
    }
    make(now, page.rgba.data(), false);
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
        shader.samplers = {"gm_BaseTexture", "u_palTexture"};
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
    if (command.kind == Command::kClear) {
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
    const bool pixel = name == "shd_PixelRender";
    const Uint8 alpha = pixel ? channel(uniform(0)[0]) : 255;
    if (shader && !shader->uniforms.empty() && !pixel) {
        const auto area = uniform(0), look = uniform(1), fill_colour = uniform(2), line = uniform(3), light = uniform(4), shape = uniform(5);
        const auto a = point(area[0], area[1]), b = point(area[2], area[3]);
        const SDL_FRect bounds{std::min(a.x, b.x), std::min(a.y, b.y), std::abs(b.x - a.x), std::abs(b.y - a.y)};
        if (name == "shd_NovaShade") colour(renderer_, colour_of(source->colour));
        else if (name == "shd_NovaLight") {
            return light_shape(renderer_, bounds, look, {channel(light[0]), channel(light[1]), channel(light[2]), channel(look[1])});
        } else if (name == "shd_NovaWritten") colour(renderer_, {218, 196, 155, channel(look[1])});
        else colour(renderer_, {channel(fill_colour[0]), channel(fill_colour[1]), channel(fill_colour[2]), channel(fill_colour[3] * look[1])});
        SDL_RenderFillRectF(renderer_, &bounds);
        if (line[3] > 0 && shape[2] > 0) {
            colour(renderer_, {channel(line[0]), channel(line[1]), channel(line[2]), channel(line[3] * look[1])});
            SDL_RenderDrawRectF(renderer_, &bounds);
        }
        return;
    }
    if (command.kind == Command::kLines) {
        for (uint32_t i = 0; i + 1 < command.count; i += 2) {
            colour(renderer_, colour_of(source[i].colour));
            const auto a = point(source[i].x, source[i].y), b = point(source[i + 1].x, source[i + 1].y);
            SDL_RenderDrawLineF(renderer_, a.x, a.y, b.x, b.y);
        }
        return;
    }

    const auto& texture = graphics.textures_[static_cast<size_t>(state.textures[0])];
    const bool heart = name == "shd_NovaHeart";
    SDL_Texture* image = nullptr;
    if (pixel && uniform(1)[0] != 0 && uniform(3)[0] > 0) {
        const auto& palette = graphics.textures_[static_cast<size_t>(state.textures[1])];
        auto painted = texture;
        painted.name = colours(texture.name, palette.name, uniform(2), uniform(3)[0]);
        image = picture(painted, false);
    } else image = picture(texture, heart);
    if (!image) return;
    SDL_SetTextureBlendMode(image, blend);
    const bool smooth = name == "shd_NovaSerif" || name == "shd_NovaGlyph" || name == "shd_NovaHeart" || (state.sampling & Graphics::kFiltered);
    SDL_SetTextureScaleMode(image, smooth ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
    for (uint32_t base = 0; base < command.count; base += kBatch) {
        const auto count = std::min<uint32_t>(command.count - base, kBatch);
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
        if (software_ && command.block) {
            draw_tiles(renderer_, image, vertices_.data(), count);
            continue;
        }
        if (SDL_RenderGeometry(renderer_, image, vertices_.data(), static_cast<int>(count), indices_.data(), static_cast<int>(count / 4 * 6))) {
            log_line("SDL geometry: %s", SDL_GetError());
        }
    }
}

}  // namespace beyond
#endif
