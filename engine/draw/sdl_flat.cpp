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
        log_line("SDL: cannot make a %d x %d texture: %s", all.width, all.height, SDL_GetError());
        return;
    }
    image.bytes = static_cast<size_t>(all.width) * static_cast<size_t>(all.height) * (small ? 2 : 4);
    if (pixels) fill(texture.name, all, pixels, small);
}

void SdlFlat::remove(uint32_t name) {
    if (!name) return;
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

// Discard pages before decoding the next. Surfaces and pictures made by scripts are never evicted.
SDL_Texture* SdlFlat::picture(const Graphics::Texture& texture) {
    Image& image = images_[texture.name];
    image.last = ++clock_;
    if (image.texture || !image.decode) return image.texture.get();
    while (pages_ && pages_ + texture.bytes() > kBudget) {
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
    const bool heart = sheet == "sNovaHeart", distance = sheet == "sNovaSans" || sheet == "sNovaSerif";
    if (!heart && !distance && sheet != "sNovaLetters") return;
    for (size_t i = 0; i < page.rgba.size(); i += 4) {
        auto* pixel = page.rgba.data() + i;
        pixel[3] = distance || heart ? static_cast<uint8_t>(std::clamp((pixel[0] - 112) * 8, 0, 255)) : pixel[0];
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
    if (name == "shd_NovaPanel" || name == "shd_NovaLight" || name == "shd_NovaShade" || name == "shd_NovaWritten") {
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
    if (shader && !shader->uniforms.empty()) {
        const auto uniform = [&](size_t i) {
            std::array<float, 4> values{};
            const auto first = graphics.uniform_places_[state.uniforms + i];
            std::memcpy(values.data(), &graphics.uniform_values_[first], sizeof values);
            return values;
        };
        const auto area = uniform(0), look = uniform(1), fill_colour = uniform(2), line = uniform(3), light = uniform(4), shape = uniform(5);
        const auto a = point(area[0], area[1]), b = point(area[2], area[3]);
        const SDL_FRect bounds{std::min(a.x, b.x), std::min(a.y, b.y), std::abs(b.x - a.x), std::abs(b.y - a.y)};
        if (name == "shd_NovaShade") colour(renderer_, colour_of(source->colour));
        else if (name == "shd_NovaLight") colour(renderer_, {channel(light[0]), channel(light[1]), channel(light[2]), channel(look[1])});
        else if (name == "shd_NovaWritten") colour(renderer_, {218, 196, 155, channel(look[1])});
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
    SDL_Texture* image = picture(texture);
    if (!image) return;
    SDL_SetTextureBlendMode(image, blend);
    const bool smooth = name == "shd_NovaSerif" || name == "shd_NovaGlyph" || name == "shd_NovaHeart" || (state.sampling & Graphics::kFiltered);
    SDL_SetTextureScaleMode(image, smooth ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
    for (uint32_t base = 0; base < command.count; base += kBatch) {
        const auto count = std::min<uint32_t>(command.count - base, kBatch);
        vertices_.resize(count);
        for (uint32_t i = 0; i < count; i++) {
            const Vertex& v = source[base + i];
            auto tint = colour_of(v.colour);
            if (name == "shd_NovaLogo") tint = {255, 255, 255, static_cast<Uint8>(tint.r * tint.a / 255)};
            if (name == "shd_NovaHeart") {
                const float full = static_cast<float>(tint.r) / 255;
                tint = {channel(0.35f + 0.65f * full), channel(0.30f - 0.2f * full), channel(0.41f - 0.25f * full), tint.a};
            }
            vertices_[i] = {point(v.x, v.y), tint, {std::clamp(v.u, 0.0f, 1.0f), std::clamp(v.v, 0.0f, 1.0f)}};
        }
        if (SDL_RenderGeometry(renderer_, image, vertices_.data(), static_cast<int>(count), indices_.data(), static_cast<int>(count / 4 * 6))) {
            log_line("SDL geometry: %s", SDL_GetError());
        }
    }
}

}  // namespace beyond
#endif
