// The part of Graphics that keeps textures, surfaces and blocks.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

#include "core/log.h"
#include "draw/graphics.h"
#include "draw/shared_corners.h"

#if defined(BEYOND_SDL_FLAT)
#include "draw/sdl_flat.h"
#endif

namespace beyond {

size_t Graphics::new_place(int width, int height, bool small) {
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
    return slot;
}

// Also once more, for one that was lost. A driver leaves room for smaller copies if the filter asks for them before the pixels come.
void Graphics::make_texture(Texture& texture, const void* pixels, bool has_room) {
#if defined(BEYOND_SDL_FLAT)
    return flat_->make(texture, pixels, false);
#endif
    gl_.GenTextures(1, &texture.name);
    bind_texture(0, texture.name);
    gl_.TexParameteri(gl::kTexture2D, gl::kMinFilter, has_room ? gl::kLinearMipmapLinear : gl::kNearest);
    gl_.TexParameteri(gl::kTexture2D, gl::kMagFilter, gl::kNearest);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapS, gl::kClampToEdge);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapT, gl::kClampToEdge);
    texture.sampling = has_room ? kUnknown : 0;
    set_pixels(texture, pixels);
    if (!texture.has_smaller) return;
    gl_.GenerateMipmap(gl::kTexture2D);
    texture.sampling = kUnknown;
}

// Of the texture that is bound
void Graphics::set_pixels(const Texture& texture, const void* pixels) {
    const uint32_t colours = texture.small ? gl::kRgb : gl::kRgba, kind = texture.small ? gl::kShort565 : texture.bright ? gl::kHalfFloat : gl::kByte;
    const Area all = texture.detail.pixels({0, 0, texture.width, texture.height});
    gl_.TexImage2D(gl::kTexture2D, 0, static_cast<int>(texture.bright ? gl::kRgbaHalfFloats : colours), std::max(all.width, 1), std::max(all.height, 1), 0, colours, kind, pixels);
}

void Graphics::delete_texture(size_t slot) {
    Texture& texture = textures_[slot];
    if (texture.width == 0) return;
#if defined(BEYOND_SDL_FLAT)
    flat_->remove(texture.name);
#else
    if (texture.framebuffer) gl_.DeleteFramebuffers(1, &texture.framebuffer);
    if (texture.name) {
        std::replace(sent_.textures, sent_.textures + Shader::kStages, texture.name, uint32_t{0});
        gl_.DeleteTextures(1, &texture.name);
    }
#endif
    const int depths = texture.depths;
    const int uses = texture.uses;
    texture = {};
    texture.uses = uses;
    free_textures_.push_back(slot);
    if (depths) delete_texture(index(depths));
}

int Graphics::add_texture(int width, int height, bool small, const void* pixels) {
    const size_t slot = new_place(width, height, small);
    Texture& texture = textures_[slot];
    const uint8_t* const bytes = static_cast<const uint8_t*>(pixels);
    if (keeps_) texture.copy.assign(bytes, bytes + static_cast<size_t>(texture.width) * static_cast<size_t>(texture.height) * (small ? 2 : 4));
    make_texture(texture, pixels);
    return number_of(static_cast<int>(slot));
}

int Graphics::add_texture(const Pixels& picture) { return add_texture(picture.width, picture.height, false, picture.rgba.data()); }
int Graphics::add_small_texture(int width, int height, const uint16_t* pixels) { return add_texture(width, height, true, pixels); }

int Graphics::add_empty_texture(int width, int height, bool small, bool comes_again) {
    const size_t slot = new_place(width, height, small);
    Texture& texture = textures_[slot];
    if (keeps_ && !comes_again) texture.copy.resize(static_cast<size_t>(texture.width) * static_cast<size_t>(texture.height) * (small ? 2 : 4));
    make_texture(texture, nullptr);
#if defined(__3DS__)
    if (!flat_->images_[texture.name].texture) {
        remove_texture(number_of(static_cast<int>(slot)));
        return 0;
    }
#endif
    return number_of(static_cast<int>(slot));
}

void Graphics::fill_texture(int texture, const Area& part, const void* pixels) {
    const size_t slot = slot_of(texture);
    Texture& one = textures_[slot];
    if (slot == 0 || part.x < 0 || part.y < 0 || part.width <= 0 || part.height <= 0 || part.x + part.width > one.width || part.y + part.height > one.height) return;
    if (is_held(slot)) send_held();
    bring_back(one);
    if (watches_) one.changed = ++serial_;
    const size_t bytes = one.small ? 2 : 4, line = static_cast<size_t>(part.width) * bytes, whole = static_cast<size_t>(one.width) * bytes;
    for (size_t row = 0; !one.copy.empty() && row < static_cast<size_t>(part.height); row++) {
        std::memcpy(&one.copy[(static_cast<size_t>(part.y) + row) * whole + static_cast<size_t>(part.x) * bytes], static_cast<const uint8_t*>(pixels) + row * line, line);
    }
#if defined(BEYOND_SDL_FLAT)
    return flat_->fill(one.name, part, pixels, one.small);
#endif
    bind_texture(0, one.name);
    gl_.TexSubImage2D(gl::kTexture2D, 0, part.x, part.y, part.width, part.height, one.small ? gl::kRgb : gl::kRgba, one.small ? gl::kShort565 : gl::kByte, pixels);
}

void Graphics::add_smaller(int texture) {
#if defined(BEYOND_SDL_FLAT)
    return;
#endif
    const size_t slot = slot_of(texture);
    const auto is_power = [](int side) { return (side & (side - 1)) == 0; };
    if (slot == 0 || !is_power(width(texture)) || !is_power(height(texture)) || textures_[slot].detail != Detail{}) return;
    submit_for(slot);
    if (gl_.is_nouveau && is_surface(texture)) make_room(texture);
    Texture& one = textures_[slot];
    bring_back(one);
    draw_after_all(slot);
    bind_texture(0, one.name);
    gl_.GenerateMipmap(gl::kTexture2D);
    one.has_smaller = true;
    one.sampling = kUnknown;
}

// Draws a surface into a texture that has room for its smaller copies from the beginning, and gives it that one (OpenGL::is_nouveau).
void Graphics::make_room(int surface) {
    const size_t from = slot_of(surface), to = new_place(width(surface), height(surface), textures_[from].small);
    make_surface(to, nullptr, true);
    const int larger = number_of(static_cast<int>(to));
    copy(larger, 0, 0, surface, {0, 0, width(surface), height(surface)});
    submit_for(from);
    std::swap(textures_[from].name, textures_[to].name);
    std::swap(textures_[from].framebuffer, textures_[to].framebuffer);
    textures_[from].sampling = textures_[to].sampling = kUnknown;
    sent_.state.target = kNoTarget;
    remove_texture(larger);
}

// What is drawn with it now is not what it should be. That is worth a line, and one of them says enough.
void Graphics::tell_lost(const Texture& surface) {
    if (std::exchange(told_lost_, true)) return;
    log_line("something is drawn with a surface of %d x %d that has lost its picture with the context", surface.width, surface.height);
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
    textures_[slot].removed = picture_;
    // Nobody makes a very large one again and again, and beside the one that comes in its place there may be no memory left for it.
    constexpr size_t kLarge = 40u << 20;  // bytes, more than a picture of 3840x2160 has
    const bool waits = textures_[slot].framebuffer && !textures_[slot].depths && textures_[slot].bytes() < kLarge;
    (waits ? spare_surfaces_ : removed_textures_).push_back(slot);
    if (recorded_.empty() && rest_goes_ == kNoRest) free_spares_ = spare_surfaces_.size();
}

size_t Graphics::memory() const {
#if defined(BEYOND_SDL_FLAT)
    return flat_->memory();
#endif
    size_t bytes = 0;
    for (const Texture& one : textures_) {
        if (one.name) bytes += one.bytes();
    }
    return bytes;
}

size_t Graphics::corners_memory() const {
    size_t bytes = 0;
    for (const Block& one : blocks_) {
        if (one.buffer) bytes += one.bytes;
    }
    for (const size_t size : buffer_sizes_) bytes += size;
    return bytes;
}

// --- Surfaces --------------------------------------------------------------------------------------------------------

#if defined(__3DS__)
// NovaPicture and oRender's mosaic draw at four times the room's pixel size. Allocate that room and
// the two side panels at their native resolution from the start. Keep the HUD and the map pixel for pixel.
static Graphics::Detail initial_detail(int width, int height) {
    if ((width == 1600 && height == 900) || (width == 1024 && height == 896)) return {0.25f, 0.25f};
    // NovaUI_MakeBackdrop reduces this temporary blur pass to 160 x 120. Keep it smaller than the LCD.
    if (width == 512 && height == 384) return {0.5f, 0.5f};
    return {};
}
#else
static Graphics::Detail initial_detail(int, int) { return {}; }
#endif

int Graphics::add_surface(int width, int height) { return add_surface(width, height, false); }
int Graphics::add_small_surface(int width, int height) { return add_surface(width, height, true); }

int Graphics::add_surface(int width, int height, bool small) {
    const Detail wanted = initial_detail(width, height);
    // Some objects make a surface and remove it again in every picture. Those get the same one each time.
    size_t slot = 0;
    const bool are_free = holds_back_ || held_.empty();  // What is held back may still need them, unless this one comes after it.
    for (size_t i = 0; are_free && i < free_spares_; i++) {
        const Texture& spare = textures_[spare_surfaces_[i]];
        if (spare.width != width || spare.height != height || spare.small != small || spare.bright || spare.detail != wanted) continue;
        if (watches_ && spare.removed + 2 > picture_) continue;  // What is left out still draws with it.
        slot = spare_surfaces_[i];
        spare_surfaces_.erase(spare_surfaces_.begin() + static_cast<ptrdiff_t>(i));
        free_spares_--;
        break;
    }
    if (slot == 0) {
        slot = new_place(width, height, small);
        textures_[slot].detail = wanted;
        make_surface(slot, nullptr);
    }
    if (std::exchange(textures_[slot].has_smaller, false)) textures_[slot].sampling = kUnknown;  // those of its last picture
    textures_[slot].fate = Fate::kBlank;
    textures_[slot].is_fleeting = textures_[slot].is_covered = false;
    empty_surface(slot);
    return number_of(static_cast<int>(slot));
}

void Graphics::make_surface(size_t slot, const void* pixels, bool has_room) {
    Texture& texture = textures_[slot];
#if defined(BEYOND_SDL_FLAT)
    return flat_->make(texture, pixels, true);
#endif
    make_texture(texture, pixels, has_room);
    gl_.GenFramebuffers(1, &texture.framebuffer);
    gl_.BindFramebuffer(gl::kFramebuffer, texture.framebuffer);
    sent_.state.target = kNoTarget;
    gl_.FramebufferTexture2D(gl::kFramebuffer, gl::kColourAttachment, gl::kTexture2D, texture.name, 0);
    if (texture.depths) give_depths(slot);
    if (texture.small && gl_.CheckFramebufferStatus(gl::kFramebuffer) != gl::kFramebufferComplete) {
        // Not every device draws on small ones. Then it gets all colours.
        texture.small = false;
        set_pixels(texture, nullptr);
    }
    if (gl_.CheckFramebufferStatus(gl::kFramebuffer) != gl::kFramebufferComplete) {
        log_line("cannot draw on a surface of %d x %d", texture.width, texture.height);
    }
}

int Graphics::add_depth(int surface) {
#if defined(BEYOND_SDL_FLAT)
    return 0;
#endif
    if (!is_surface(surface)) return 0;
    const size_t slot = slot_of(surface);
    if (!textures_[slot].depths) {
        submit();
        const size_t place = new_place(textures_[slot].width, textures_[slot].height, false);
        textures_[place].depths_of = static_cast<int>(slot);
        textures_[slot].depths = static_cast<int>(place);
        gl_.BindFramebuffer(gl::kFramebuffer, textures_[slot].framebuffer);
        sent_.state.target = kNoTarget;
        give_depths(slot);
        depths_work_ = gl_.CheckFramebufferStatus(gl::kFramebuffer) == gl::kFramebufferComplete;
        if (!depths_work_) log_line("there are no depths for a surface here");
    }
    return number_of(textures_[slot].depths);
}

bool Graphics::has_depths() {
    if (!tried_depths_) {
        tried_depths_ = true;
        const int surface = add_surface(4, 4);
        add_depth(surface);
        remove_texture(surface);
    }
    return depths_work_;
}

// Of the surface that is bound
void Graphics::give_depths(size_t slot) {
    Texture& texture = textures_[index(textures_[slot].depths)];
    const Area all = textures_[slot].detail.pixels({0, 0, textures_[slot].width, textures_[slot].height});
    if (!texture.name) gl_.GenTextures(1, &texture.name);
    bind_texture(0, texture.name);
    gl_.TexParameteri(gl::kTexture2D, gl::kMinFilter, gl::kNearest);
    gl_.TexParameteri(gl::kTexture2D, gl::kMagFilter, gl::kNearest);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapS, gl::kClampToEdge);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapT, gl::kClampToEdge);
    texture.sampling = 0;
    gl_.TexImage2D(gl::kTexture2D, 0, static_cast<int>(gl_.is_es ? gl::kDepths : gl::kDepths24), std::max(all.width, 1), std::max(all.height, 1), 0, gl::kDepths, gl::kWhole, nullptr);
    gl_.FramebufferTexture2D(gl::kFramebuffer, gl::kDepthAttachment, gl::kTexture2D, texture.name, 0);
}

void Graphics::empty_surface(size_t slot) {
    State state;
    state.target = static_cast<int>(slot);
    noted().push_back({Command::kClear, 0, 0, state});
    changed_ = true;
    textures_[slot].copy.clear();  // A new or resized surface cannot use the picture of its predecessor.
    textures_[slot].is_blank = textures_[slot].is_changed = true;
    textures_[slot].is_lost = false;
}

void Graphics::set_fate(int surface, Fate fate) {
    if (is_surface(surface)) textures_[slot_of(surface)].fate = fate;
}

bool Graphics::save_pictures(size_t bytes) {
    size_t done = 0;
    for (size_t slot = 1; keeps_ && done < bytes && slot < textures_.size(); slot++) {
        Texture& texture = textures_[slot];
        if (!texture.framebuffer || texture.fate != Fate::kSaved || !texture.is_changed || texture.small || texture.bright || texture.detail != Detail{}) continue;
        // A removed one waits for the next that wants a surface of its size.
        if (std::find(spare_surfaces_.begin(), spare_surfaces_.end(), slot) != spare_surfaces_.end()) continue;
        texture.is_changed = false;
        texture.copy.resize(static_cast<size_t>(texture.width) * static_cast<size_t>(texture.height) * 4);
        if (done == 0) submit();
        read_sent(number_of(static_cast<int>(slot)), {0, 0, texture.width, texture.height}, texture.copy.data());
        done += texture.copy.size();
    }
    return done > 0;
}

size_t Graphics::count_surfaces() const {
    const auto is_one = [](const Texture& texture) { return texture.framebuffer != 0; };
    return static_cast<size_t>(std::count_if(textures_.begin(), textures_.end(), is_one)) - spare_surfaces_.size();
}

void Graphics::resize_surface(int surface, int width, int height) {
    if (!is_surface(surface)) return;
    const size_t slot = slot_of(surface);
    submit_drawn(slot);
    Texture& texture = textures_[slot];
    texture.width = std::clamp(width, 1, largest_texture_);
    texture.height = std::clamp(height, 1, largest_texture_);
    texture.detail = initial_detail(width, height);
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
    submit_drawn(slot);
    texture.detail = detail;
    give_pixels(slot);
}

void Graphics::set_bright(int surface, bool is_bright) {
    if (!is_surface(surface) || this->is_bright(surface) == is_bright || (is_bright && !can_be_bright_)) return;
    const size_t slot = slot_of(surface);
    submit_drawn(slot);
    Texture& texture = textures_[slot];
    texture.bright = is_bright;
    give_pixels(slot);
    gl_.BindFramebuffer(gl::kFramebuffer, texture.framebuffer);
    sent_.state.target = kNoTarget;
    if (!is_bright || gl_.CheckFramebufferStatus(gl::kFramebuffer) == gl::kFramebufferComplete) return;
    log_line("nothing can be drawn with colours brighter than white here");
    texture.bright = can_be_bright_ = false;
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
    if (watches_) texture.changed = ++serial_;
    texture.echoes = kAll;
#if defined(BEYOND_SDL_FLAT)
    flat_->make(texture, nullptr, true);
#else
    bind_texture(0, texture.name);
    set_pixels(texture, nullptr);
#endif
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
    const Stopwatch::Lap lap(driver_time);
    submit();
    if (is_surface(surface) && detail(surface) != Detail{}) read_coarse(surface, part, rgba);
    else read_sent(surface, part, rgba);
}

void Graphics::read_sent(int surface, const Area& part, uint8_t* rgba) {
    const bool window = surface == 0;
    if (!window && !is_surface(surface)) return;
    if (is_held(slot_of(surface))) send_held();
    draw_after_all(slot_of(surface));
    has_missed_ = has_missed_ || textures_[slot_of(surface)].echoes < kEchoes;
#if defined(BEYOND_SDL_FLAT)
    return flat_->read(window ? 0 : textures_[slot_of(surface)].name, part, rgba);
#endif
    gl_.BindFramebuffer(gl::kFramebuffer, window ? window_framebuffer_ : textures_[slot_of(surface)].framebuffer);
    sent_.state.target = kNoTarget;
    const int x = window ? window_left_ + part.x : part.x;
    const int y = window ? window_below_ + window_height_ - part.y - part.height : part.y;
    if (is_bright(surface)) gl_.read_bright(x, y, part.width, part.height, rgba);
    else gl_.read(x, y, part.width, part.height, rgba);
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
#if defined(__3DS__)
    set_detail(whole, {});  // read() needs every logical pixel, even for a whole room
#endif
    copy(whole, 0, 0, surface, part);
    read(whole, {0, 0, part.width, part.height}, rgba);
    remove_texture(whole);
}

// --- Blocks ----------------------------------------------------------------------------------------------------------

size_t Graphics::new_block() {
    size_t number = 1;
    while (number < blocks_.size() && blocks_[number].exists) number++;
    if (number == blocks_.size()) blocks_.emplace_back();
    blocks_[number].exists = true;
    return number;
}

// Also once more, for one that was lost
void Graphics::fill(Block& block, const void* corners, size_t size) {
    if (size == 0) return;
#if defined(BEYOND_SDL_FLAT)
    if (!block.solid) {
        const auto* points = static_cast<const Vertex*>(corners);
        block.flat.assign(points, points + size / sizeof(Vertex));
        block.bytes = size;
    }
    block.buffer = 1;
    return;
#endif
    if (keeps_removed() && block.buffer) remove_later(0, std::exchange(block.buffer, 0u));
    if (!block.buffer) gl_.GenBuffers(1, &block.buffer);
    gl_.BindBuffer(gl::kArrayBuffer, block.buffer);
    gl_.BufferData(gl::kArrayBuffer, static_cast<ptrdiff_t>(size), corners, gl::kStaticDraw);
    const uint8_t* const bytes = static_cast<const uint8_t*>(corners);
    if (keeps_ && bytes != block.copy.data()) block.copy.assign(bytes, bytes + size);
    block.bytes = size;
}

void Graphics::put_in_order(Block& block, const std::vector<uint16_t>& order) {
#if defined(BEYOND_SDL_FLAT)
    return;
#endif
    if (order.empty()) return;
    gl_.GenBuffers(1, &block.order);
    use_order(block.order);
    gl_.BufferData(gl::kIndexBuffer, static_cast<ptrdiff_t>(order.size() * sizeof order[0]), order.data(), gl::kStaticDraw);
    if (keeps_ && &order != &block.order_copy) block.order_copy = order;
    block.bytes += order.size() * sizeof order[0];
}

int Graphics::add_block() { return static_cast<int>(new_block()); }

int Graphics::add_mesh(const Corner* corners, size_t quads, bool one_sided) {
    const size_t number = new_block();
    Block& block = blocks_[number];
    block.quads = static_cast<int>(quads);
    block.solid = true;
    SharedCorners shared = share_corners(corners, quads, kMostQuads, one_sided);
    if (shared.order.empty()) {
        fill(block, corners, 4 * quads * sizeof *corners);
    } else {
        fill(block, shared.corners.data(), shared.corners.size() * sizeof *corners);
        put_in_order(block, shared.order);
        block.firsts = std::move(shared.firsts);
    }
    return static_cast<int>(number);
}

void Graphics::fill_mesh(int mesh, const Corner* corners, size_t quads) {
    Block& one = blocks_[index(mesh)];
    if (one.used == submits_) submit();  // what is noted down still needs the old corners
    one.quads = static_cast<int>(quads);
    fill(one, corners, 4 * quads * sizeof *corners);
}

size_t Graphics::bytes_of(int block) const { return blocks_[index(block)].bytes; }

size_t Graphics::count_blocks() const {
    return static_cast<size_t>(std::count_if(blocks_.begin(), blocks_.end(), [](const Block& block) { return block.exists; }));
}

// Another one may get its name.
void Graphics::delete_buffer(uint32_t buffer) {
#if defined(BEYOND_SDL_FLAT)
    return;
#endif
    if (sent_.buffer == buffer) sent_.buffer = 0;
    if (sent_.order == buffer) sent_.order = 0;
    gl_.DeleteBuffers(1, &buffer);
}

bool Graphics::is_waiting(int block) const { return blocks_[index(block)].used == submits_; }

void Graphics::remove_block(int block) {
    if (block <= 0 || index(block) >= blocks_.size() || !blocks_[index(block)].exists) return;
    Block& one = blocks_[index(block)];
    if (is_waiting(block)) submit();
    for (const uint32_t buffer : {one.buffer, one.order}) {
        if (buffer) keeps_removed() ? remove_later(0, buffer) : delete_buffer(buffer);
    }
    one = {};
}

void Graphics::fill_block(int block, const Vertex* vertices, int quads) {
    Block& one = blocks_[index(block)];
    if (one.used == submits_) submit();  // what is noted down still needs the old vertices
    one.quads = quads;
    fill(one, vertices, sizeof *vertices * 4 * static_cast<size_t>(quads));
}

}  // namespace beyond
