// The part of Graphics that keeps textures, surfaces and blocks.
#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/log.h"
#include "draw/graphics.h"

namespace beyond {

size_t Graphics::new_texture(int width, int height, const void* pixels, bool small) {
    size_t slot = textures_.size();
    if (free_textures_.empty()) {
        textures_.emplace_back();
    } else {
        slot = free_textures_.back();
        free_textures_.pop_back();
    }
    Texture& texture = textures_[slot];
    texture.width = std::clamp(width, 1, largest_texture_);
    texture.height = std::clamp(height, 1, largest_texture_);
    texture.small = small;
    gl_.GenTextures(1, &texture.name);
    bind_texture(0, texture.name);
    gl_.TexParameteri(gl::kTexture2D, gl::kMinFilter, gl::kNearest);
    gl_.TexParameteri(gl::kTexture2D, gl::kMagFilter, gl::kNearest);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapS, gl::kClampToEdge);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapT, gl::kClampToEdge);
    set_pixels(texture, texture.width, texture.height, pixels);
    return slot;
}

// Of the texture that is bound
void Graphics::set_pixels(const Texture& texture, int width, int height, const void* pixels) {
    const uint32_t colours = texture.small ? gl::kRgb : gl::kRgba;
    gl_.TexImage2D(gl::kTexture2D, 0, static_cast<int>(colours), width, height, 0, colours, texture.small ? gl::kShort565 : gl::kByte, pixels);
}

void Graphics::delete_texture(size_t slot) {
    Texture& texture = textures_[slot];
    if (!texture.name) return;
    std::replace(sent_.textures, sent_.textures + Shader::kStages, texture.name, 0u);
    if (texture.framebuffer) gl_.DeleteFramebuffers(1, &texture.framebuffer);
    gl_.DeleteTextures(1, &texture.name);
    const int uses = texture.uses;
    texture = {};
    texture.uses = uses;
    free_textures_.push_back(slot);
}

int Graphics::add_texture(const Pixels& picture) {
    return number_of(static_cast<int>(new_texture(picture.width, picture.height, picture.rgba.data())));
}

void Graphics::add_smaller(int texture) {
    const size_t slot = slot_of(texture);
    const auto is_power = [](int side) { return (side & (side - 1)) == 0; };
    Texture& one = textures_[slot];
    if (slot == 0 || !is_power(one.width) || !is_power(one.height) || one.detail != Detail{}) return;
    submit();
    bind_texture(0, one.name);
    gl_.GenerateMipmap(gl::kTexture2D);
    one.has_smaller = true;
    one.sampling = kUnknown;
}

int Graphics::add_small_texture(int width, int height, const uint16_t* pixels) { return number_of(static_cast<int>(new_texture(width, height, pixels, true))); }

int Graphics::add_empty_texture(int width, int height, bool small) { return number_of(static_cast<int>(new_texture(width, height, nullptr, small))); }

void Graphics::fill_texture(int texture, int first, int rows, const void* pixels) {
    const size_t slot = slot_of(texture);
    if (slot == 0) return;
    const Texture& one = textures_[slot];
    if (first < 0 || rows <= 0 || first + rows > one.height) return;
    bind_texture(0, one.name);
    gl_.TexSubImage2D(gl::kTexture2D, 0, 0, first, one.width, rows, one.small ? gl::kRgb : gl::kRgba, one.small ? gl::kShort565 : gl::kByte, pixels);
}

void Graphics::set_white(int texture, int x, int y) {
    const size_t slot = slot_of(texture);
    if (slot == 0) return;
    Texture& one = textures_[slot];
    one.white_u = (static_cast<float>(x) + 0.5f) / static_cast<float>(one.width);
    one.white_v = (static_cast<float>(y) + 0.5f) / static_cast<float>(one.height);
    plain_ = static_cast<int>(slot);
}

void Graphics::remove_texture(int texture) {
    const size_t slot = slot_of(texture);
    if (slot == 0) return;
    const int place = static_cast<int>(slot);
    if (state_.target == place || std::any_of(targets_.begin(), targets_.end(), [&](const Target& one) { return one.surface == place; })) {
        log_line("a surface that is set as target cannot be removed");
        return;
    }
    // From now on its number names nothing. But what is noted down may still need the texture itself.
    textures_[slot].uses = (textures_[slot].uses + 1) % (kPlaces / 2);
    (textures_[slot].framebuffer ? spare_surfaces_ : removed_textures_).push_back(slot);
    if (recorded_.empty()) free_spares_ = spare_surfaces_.size();
}

// --- Surfaces --------------------------------------------------------------------------------------------------------

int Graphics::add_surface(int width, int height) { return add_surface(width, height, false); }
int Graphics::add_small_surface(int width, int height) { return add_surface(width, height, true); }

int Graphics::add_surface(int width, int height, bool small) {
    // Some objects make a surface and remove it again in every picture. Those get the same one each time.
    size_t slot = 0;
    for (size_t i = 0; i < free_spares_; i++) {
        const Texture& spare = textures_[spare_surfaces_[i]];
        if (spare.width != width || spare.height != height || spare.small != small || spare.detail != Detail{}) continue;
        slot = spare_surfaces_[i];
        spare_surfaces_.erase(spare_surfaces_.begin() + static_cast<ptrdiff_t>(i));
        free_spares_--;
        break;
    }
    if (slot == 0) {
        slot = new_texture(width, height, nullptr, small);
        Texture& texture = textures_[slot];
        gl_.GenFramebuffers(1, &texture.framebuffer);
        gl_.BindFramebuffer(gl::kFramebuffer, texture.framebuffer);
        sent_.state.target = kNoTarget;
        gl_.FramebufferTexture2D(gl::kFramebuffer, gl::kColourAttachment, gl::kTexture2D, texture.name, 0);
        if (small && gl_.CheckFramebufferStatus(gl::kFramebuffer) != gl::kFramebufferComplete) {
            // Not every device draws on small ones. Then it gets all colours.
            texture.small = false;
            set_pixels(texture, texture.width, texture.height, nullptr);
        }
        if (gl_.CheckFramebufferStatus(gl::kFramebuffer) != gl::kFramebufferComplete) {
            log_line("cannot draw on a surface of %d x %d", texture.width, texture.height);
        }
    }
    empty_surface(slot);
    return number_of(static_cast<int>(slot));
}

void Graphics::empty_surface(size_t slot) {
    State state;
    state.target = static_cast<int>(slot);
    noted().push_back({Command::kClear, 0, 0, state});
    changed_ = true;
}

size_t Graphics::count_surfaces() const {
    const auto is_one = [](const Texture& texture) { return texture.framebuffer != 0; };
    return static_cast<size_t>(std::count_if(textures_.begin(), textures_.end(), is_one)) - spare_surfaces_.size();
}

void Graphics::resize_surface(int surface, int width, int height) {
    if (!is_surface(surface)) return;
    submit();
    const size_t slot = slot_of(surface);
    Texture& texture = textures_[slot];
    texture.width = std::clamp(width, 1, largest_texture_);
    texture.height = std::clamp(height, 1, largest_texture_);
    texture.detail = {};
    texture.port = {};
    give_pixels(slot);
}

void Graphics::set_detail(int surface, Detail detail) {
    if (!is_surface(surface)) return;
    const size_t slot = slot_of(surface);
    Texture& texture = textures_[slot];
    const auto fits = [&](float wanted, int side) { return std::clamp(wanted, 0.0f, static_cast<float>(largest_texture_) / static_cast<float>(side)); };
    detail = {fits(detail.across, texture.width), fits(detail.down, texture.height)};
    if (texture.detail == detail) return;
    submit();
    texture.detail = detail;
    give_pixels(slot);
}

Rectangle Graphics::share(int texture, const Rectangle& part) const {
    const Texture& one = textures_[slot_of(texture)];
    const Area &port = one.port, pixels = one.detail.pixels(port);
    const Rectangle place{static_cast<float>(port.x), static_cast<float>(port.y), static_cast<float>(port.x + port.width), static_cast<float>(port.y + port.height)};
    const bool is_port = port.width > 0 && part.left == place.left && part.top == place.top && part.right == place.right && part.bottom == place.bottom;
    if (is_port && one.detail != Detail{}) {
        const Area all = one.detail.pixels({0, 0, one.width, one.height});
        const float u = 1 / static_cast<float>(all.width), v = 1 / static_cast<float>(all.height);
        return {static_cast<float>(pixels.x) * u, static_cast<float>(pixels.y) * v, static_cast<float>(pixels.x + pixels.width) * u,
                static_cast<float>(pixels.y + pixels.height) * v};
    }
    const float u = 1 / static_cast<float>(one.width), v = 1 / static_cast<float>(one.height);
    return {part.left * u, part.top * v, part.right * u, part.bottom * v};
}

void Graphics::give_pixels(size_t slot) {
    Texture& texture = textures_[slot];
    if (texture.has_smaller) texture.sampling = kUnknown;
    texture.has_smaller = false;
    const Area all = texture.detail.pixels({0, 0, texture.width, texture.height});
    bind_texture(0, texture.name);
    set_pixels(texture, std::max(all.width, 1), std::max(all.height, 1), nullptr);
    sent_.state.port = sent_.state.clip = {};  // the same port is another part of it now
    empty_surface(slot);
}

void Graphics::copy(int surface, int x, int y, int source, const Area& part) {
    if (slot_of(source) == 0 || !set_target(surface)) return;
    const State state = state_;
    const Matrix world = matrix_[kWorld];
    const bool filtered = filter_;
    state_.shader = -1;
    set_blending(false);
    set_colour_writes(true, true, true, true);
    set_filter(false);
    set_matrix(kWorld, {});

    const float left = static_cast<float>(x), top = static_cast<float>(y);
    const float right = static_cast<float>(x + part.width), bottom = static_cast<float>(y + part.height);
    const Rectangle from = share(source, {static_cast<float>(part.x), static_cast<float>(part.y), static_cast<float>(part.x + part.width),
                                          static_cast<float>(part.y + part.height)});
    Vertex* corner = quads(1, source);
    corner[0] = {left, top, 0xffffffff, from.left, from.top};
    corner[1] = {right, top, 0xffffffff, from.right, from.top};
    corner[2] = {right, bottom, 0xffffffff, from.right, from.bottom};
    corner[3] = {left, bottom, 0xffffffff, from.left, from.bottom};

    state_ = state;
    filter_ = filtered;
    set_matrix(kWorld, world);
    reset_target();
}

void Graphics::read(int surface, const Area& part, uint8_t* rgba) {
    submit();
    if (is_surface(surface) && detail(surface) != Detail{}) read_coarse(surface, part, rgba);
    else read_sent(surface, part, rgba);
}

void Graphics::read_sent(int surface, const Area& part, uint8_t* rgba) {
    const bool window = surface == 0;
    if (!window && !is_surface(surface)) return;
    gl_.BindFramebuffer(gl::kFramebuffer, window ? window_framebuffer_ : textures_[slot_of(surface)].framebuffer);
    sent_.state.target = kNoTarget;
    const int x = window ? window_left_ + part.x : part.x;
    const int y = window ? window_below_ + window_height_ - part.y - part.height : part.y;
    gl_.ReadPixels(x, y, part.width, part.height, gl::kRgba, gl::kByte, rgba);
    if (!window) return;
    const size_t row = static_cast<size_t>(part.width) * 4;  // OpenGL gives a window's lowest row first
    for (int i = 0; i < part.height / 2; i++) {
        uint8_t* first = rgba + static_cast<size_t>(i) * row;
        std::swap_ranges(first, first + row, rgba + static_cast<size_t>(part.height - 1 - i) * row);
    }
}

// A surface with other pixels is drawn on one with those that its size names first.
void Graphics::read_coarse(int surface, const Area& part, uint8_t* rgba) {
    const int whole = add_surface(part.width, part.height);
    copy(whole, 0, 0, surface, part);
    read(whole, {0, 0, part.width, part.height}, rgba);
    remove_texture(whole);
}

// --- Blocks ----------------------------------------------------------------------------------------------------------

size_t Graphics::new_block() {
    size_t number = 1;
    while (number < blocks_.size() && blocks_[number].buffer) number++;
    if (number == blocks_.size()) blocks_.emplace_back();
    gl_.GenBuffers(1, &blocks_[number].buffer);
    return number;
}

int Graphics::add_block() { return static_cast<int>(new_block()); }

int Graphics::add_mesh(const Corner* corners, size_t quads) {
    const size_t number = new_block();
    blocks_[number].quads = static_cast<int>(quads);
    blocks_[number].solid = true;
    gl_.BindBuffer(gl::kArrayBuffer, blocks_[number].buffer);
    gl_.BufferData(gl::kArrayBuffer, static_cast<ptrdiff_t>(4 * quads * sizeof *corners), corners, gl::kStaticDraw);
    return static_cast<int>(number);
}

size_t Graphics::count_blocks() const {
    return static_cast<size_t>(std::count_if(blocks_.begin(), blocks_.end(), [](const Block& block) { return block.buffer != 0; }));
}

void Graphics::remove_block(int block) {
    if (block <= 0 || index(block) >= blocks_.size() || !blocks_[index(block)].buffer) return;
    if (blocks_[index(block)].used == submits_) submit();
    if (sent_.buffer == blocks_[index(block)].buffer) sent_.buffer = 0;
    gl_.DeleteBuffers(1, &blocks_[index(block)].buffer);
    blocks_[index(block)] = {};
}

void Graphics::fill_block(int block, const Vertex* vertices, int quads) {
    Block& one = blocks_[index(block)];
    if (one.used == submits_) submit();  // what is noted down still needs the old vertices
    one.quads = quads;
    if (quads == 0) return;
    gl_.BindBuffer(gl::kArrayBuffer, one.buffer);
    gl_.BufferData(gl::kArrayBuffer, static_cast<ptrdiff_t>(sizeof *vertices) * 4 * quads, vertices, gl::kStaticDraw);
}

}  // namespace beyond
