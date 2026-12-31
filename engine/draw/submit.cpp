// The part of Graphics that sends what was noted down.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

#include "core/log.h"
#include "draw/graphics.h"

#if defined(BEYOND_SDL_FLAT)
#include "draw/sdl_flat.h"
#endif

namespace beyond {

constexpr uint32_t kArrays[] = {0, 1, 2};  // place, colour and texture's place of the vertices, as make_program gives them out

void Graphics::submit() {
    if (rest_goes_ == kIsBeingDrawn) add_to_rest();
    if (!ties_.empty()) move_tied();
    if (!commands_.empty()) {
        const Stopwatch::Lap lap(driver_time);
        if (gl_.mixes_uniforms) use_settled();
        find_passes();
        if (watches_) choose_passes();
        holds_back_ ? hold_passes() : send_passes();
        commands_.clear();
        if (recordings_.empty()) barrier_ = 0;
    }
    submits_++;
    changed_ = true;
    if (!recorded_.empty() || !recordings_.empty() || rest_goes_ != kNoRest) return;  // these still need the rest
    keep_aside();
    uniform_values_.clear();
    uniform_places_.clear();
    if (!matrices_.empty()) matrices_ = {matrices_.back()};
    state_.matrices = 0;
    matrices_changed_ = true;  // The last ones need not be the present ones: they may belong to a recording.
    used_ = 0;
    const auto remove = [&](size_t slot) { keeps_removed() ? remove_later(slot, 0) : delete_texture(slot); };
    for (const size_t slot : removed_textures_) remove(slot);
    removed_textures_.clear();
    constexpr size_t kSpares = 8;
    constexpr uint32_t kLong = 600;  // pictures. Whoever makes one again and again has done so by then, and a phone has the memory of its window back.
    while (!spare_surfaces_.empty() && (spare_surfaces_.size() > kSpares || textures_[spare_surfaces_.front()].removed + kLong < picture_)) {
        remove(spare_surfaces_.front());
        spare_surfaces_.erase(spare_surfaces_.begin());
    }
    free_spares_ = spare_surfaces_.size();
}

// Those of passes_
void Graphics::send_passes() {
#if !defined(BEYOND_SDL_FLAT)
    send_vertices();
#endif
    order_passes();
    for (const int first : order_) {
        for (int number = first; number >= 0; number = passes_[index(number)].next) {
            const Pass& pass = passes_[index(number)];
            for (uint32_t i = 0; i < pass.count; i++) send(commands_[pass.first + i]);
        }
    }
}

// As long as a recording is kept, submit() cannot begin anew, and every picture would send the vertices of all pictures before it again.
void Graphics::end_picture() {
    recordings_.clear();
    release_recordings();
    submit();
}

void Graphics::suspend() {
    submit();
    began_ = kNoPicture;
#if defined(BEYOND_SDL_FLAT)
    return;
#endif
    send_target(state_);
    gl_.Disable(gl::kScissorTest);
    gl_.Disable(gl::kBlend);
    gl_.ColorMask(1, 1, 1, 1);
    for (const uint32_t place : kArrays) gl_.DisableVertexAttribArray(place);
    gl_.BindBuffer(gl::kArrayBuffer, 0);
    gl_.BindBuffer(gl::kIndexBuffer, 0);
    gl_.UseProgram(0);
}

void Graphics::resume() {
    sent_ = {};
    for (Texture& texture : textures_) texture.sampling = kUnknown;
    changed_ = true;
}

void Graphics::send_vertices() {
    // Those that were sent before and are only kept for a recording do not have to go again.
    uint32_t first = used_;
    for (const Pass& pass : passes_) {
        for (uint32_t i = 0; i < pass.count; i++) {
            const Command& command = commands_[pass.first + i];
            if (command.kind == Command::kQuads || command.kind == Command::kLines) first = std::min(first, command.first);
        }
    }
    if (first == used_) return;
    // This buffer was used some pictures ago, so it is free again. One that is too small gets new memory.
    const size_t size = used_ * sizeof(Vertex), begin = first * sizeof(Vertex);
    buffer_ = (buffer_ + 1) % kBuffers;
    gl_.BindBuffer(gl::kArrayBuffer, buffers_[buffer_]);
    if (size > buffer_sizes_[buffer_]) {
        buffer_sizes_[buffer_] = vertices_.size() * sizeof(Vertex);
        gl_.BufferData(gl::kArrayBuffer, static_cast<ptrdiff_t>(buffer_sizes_[buffer_]), nullptr, gl::kStreamDraw);
    }
    gl_.BufferSubData(gl::kArrayBuffer, static_cast<ptrdiff_t>(begin), static_cast<ptrdiff_t>(size - begin), vertices_.data() + first);
}

// --- Order -----------------------------------------------------------------------------------------------------------

void Graphics::Pass::read(int surface) {
    int* place = std::find(std::begin(reads), std::end(reads) - 1, 0);
    if (std::find(std::begin(reads), place, surface) == place) *place = surface;
}

bool Graphics::Pass::needs(int surface) const {
    if (surface == 0) return false;  // nothing can draw from the window
    for (const int read : reads) {
        if (read == 0 || read == surface) return read != 0;
    }
    return true;  // it may be one of those that found no place
}

void Graphics::find_passes() {
    passes_.clear();
    for (uint32_t i = 0; i < commands_.size(); i++) {
        const State& state = commands_[i].state;
        if (passes_.empty() || passes_.back().target != state.target) {
            passes_.emplace_back();
            passes_.back().target = state.target;
            passes_.back().first = i;
        }
        Pass& pass = passes_.back();
        pass.count++;
        if (commands_[i].kind == Command::kClear || commands_[i].kind == Command::kClearDepth) continue;
        for (const int slot : state.textures) {
            const Texture& texture = textures_[index(slot)];
            if (texture.framebuffer) pass.read(slot);
            if (texture.depths_of) pass.read(texture.depths_of);
        }
    }
}

// The graphics processor of a handheld works on one target at a time. When it goes back to a target that it has left, it must
// first load the whole picture again. Scripts often leave their target just to paint something small that they need next. Where
// nothing depends on the order, such a pass is moved before the one that it interrupts, and that one goes on afterwards. Where that
// cannot be, the one before may be able to wait.
void Graphics::order_passes() {
    order_.clear();
    for (int i = 0; i < static_cast<int>(passes_.size()); i++) {
        Pass& pass = passes_[index(i)];
        pass.last = i;
        size_t place = order_.size();
        bool joined = false;
        while (place > 0 && !joined) {
            Pass& before = passes_[index(order_[place - 1])];
            if (before.target == pass.target) {
                passes_[index(before.last)].next = i;
                before.last = i;
                for (const int surface : pass.reads) {
                    if (surface) before.read(surface);
                }
                joined = true;
            } else if (before.needs(pass.target) || pass.needs(before.target)) {
                break;
            } else {
                place--;
            }
        }
        if (!joined) joined = join_later(place, i);
        if (!joined) order_.insert(order_.begin() + static_cast<ptrdiff_t>(place), i);
    }
}

// Lets what was drawn on the target of a pass before wait until that pass, which can begin at `place`.
bool Graphics::join_later(size_t place, int number) {
    Pass& pass = passes_[index(number)];
    size_t early = place;
    while (early > 0 && passes_[index(order_[early - 1])].target != pass.target) early--;
    if (early == 0) return false;
    const int first = order_[early - 1];
    Pass& before = passes_[index(first)];
    for (size_t i = early; i < place; i++) {
        const Pass& between = passes_[index(order_[i])];
        if (between.needs(pass.target) || before.needs(between.target)) return false;
    }
    passes_[index(before.last)].next = number;
    before.last = number;
    for (const int surface : pass.reads) {
        if (surface) before.read(surface);
    }
    order_.erase(order_.begin() + static_cast<ptrdiff_t>(early - 1));
    order_.insert(order_.begin() + static_cast<ptrdiff_t>(place - 1), first);
    return true;
}

// --- State -----------------------------------------------------------------------------------------------------------

void Graphics::send(const Command& command) {
#if defined(BEYOND_SDL_FLAT)
    return flat_->send(*this, command);
#endif
    const State& state = command.state;
    if (sent_.nothing) {
        for (const uint32_t what : {gl::kDepthTest, gl::kStencilTest, gl::kCullFace, gl::kDither}) gl_.Disable(what);
        use_order(indices_);
        for (const uint32_t place : kArrays) gl_.EnableVertexAttribArray(place);
    }
    send_target(state);
    if (command.kind == Command::kClear) {
        const auto channel = [&](int shift) { return static_cast<float>(command.first >> shift & 255) / 255.0f; };
        gl_.ClearColor(channel(0), channel(8), channel(16), channel(24));
        gl_.Clear(gl::kColourBuffer);
        return;
    }
    if (command.kind == Command::kClearDepth) {
        gl_.DepthMask(1);
        gl_.Clear(gl::kDepthBuffer);
        gl_.DepthMask(sent_.state.depth & kHiding ? 1 : 0);
        return;
    }
    if (notes_ways_ && state.shader >= 0) note_drawing(command);
    send_shader(state);
    send_textures(state);
    send_blending(state);
    send_depth(state);
    sent_.nothing = false;
    constexpr uint32_t kStretch = 4 * kMostQuads;
    const Block& block = blocks_[index(command.block)];
    const uint32_t end = command.first + command.count;
    for (uint32_t at = command.first; at < end;) {
        const uint32_t first = at % kStretch, count = std::min(end - at, kStretch - first);
        const bool is_shared = command.block && block.order;
        use_vertices(command.block ? block.buffer : buffers_[buffer_], is_shared ? block.firsts[at / kStretch] : at - first, block.solid);
        if (command.kind == Command::kLines) {
            gl_.DrawArrays(gl::kLines, static_cast<int>(first), static_cast<int>(count));
        } else {
            use_order(is_shared ? block.order : state.depth & kOneSided ? turning_ : indices_);
            const void* const place = reinterpret_cast<const void*>((is_shared ? at : first) / 4 * 6 * sizeof(uint16_t));
            gl_.DrawElements(gl::kTriangles, static_cast<int>(count / 4 * 6), gl::kShort, place);
        }
        at += count;
    }
}

// Its edges are moved to the nearest edges of pixels, always in the same way, so that what fits together stays together.
Area Graphics::Detail::pixels(const Area& area) const {
    if (*this == Detail{}) return area;
    const auto place = [](int pixel, float by) { return static_cast<int>(std::floor(static_cast<float>(pixel) * by + 0.5f)); };
    const int left = place(area.x, across), top = place(area.y, down);
    return {left, top, place(area.x + area.width, across) - left, place(area.y + area.height, down) - top};
}

static bool same(const Area& a, const Area& b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

void Graphics::send_target(const State& state) {
    State& old = sent_.state;
    const bool window = state.target == 0;
    if (sent_.nothing || state.target != old.target) {
        gl_.BindFramebuffer(gl::kFramebuffer, window ? window_framebuffer_ : textures_[index(state.target)].framebuffer);
        old.target = state.target;
        old.port = old.clip = {};  // the same port lies elsewhere now, if one of the two is the window
    }
    if (sent_.nothing || state.writes != old.writes) {
        gl_.ColorMask(state.writes & 1, state.writes >> 1 & 1, state.writes >> 2 & 1, state.writes >> 3 & 1);
        old.writes = state.writes;
    }
    // A window counts its rows from below, a surface from its first row.
    const auto place = [&](const Area& area) {
        if (window) return Area{window_left_ + area.x, window_below_ + window_height_ - area.y - area.height, area.width, area.height};
        return textures_[index(state.target)].detail.pixels(area);
    };
    if (state.port.width > 0 && !same(state.port, old.port)) {
        const Area port = place(state.port);
        gl_.Viewport(port.x, port.y, port.width, port.height);
        old.port = state.port;
    }
    const bool clipping = state.clip.width > 0;
    if (sent_.nothing || clipping != sent_.clipping) clipping ? gl_.Enable(gl::kScissorTest) : gl_.Disable(gl::kScissorTest);
    sent_.clipping = clipping;
    if (clipping && !same(state.clip, old.clip)) {
        const Area clip = place(state.clip);
        gl_.Scissor(clip.x, clip.y, clip.width, clip.height);
        old.clip = state.clip;
    }
}

// Keep the names for the long pictures. On a tour, also write down each new way as in FirstUses.
void Graphics::note_drawing(const Command& command) {
    const State& state = command.state;
    const Texture& target = textures_[index(state.target)];
    const uint32_t canvas = state.target == 0 ? (window_framebuffer_ ? 4u : 0u) : target.small ? 1u : target.bright ? 2u : 3u;
    Shader& shader = shaders_[index(state.shader)];
    Shader::Way way = {canvas, state.writes, state.blending};
    if (state.blending) {
        if (state.most) way[2] = gl::kMost;
        else std::copy_n(state.factors, 4, way.begin() + 3);
    }
    if (std::find(shader.ways.begin(), shader.ways.end(), way) != shader.ways.end()) return;
    shader.ways.push_back(way);
    if (std::find(first_drawings_.begin(), first_drawings_.end(), shader.name) == first_drawings_.end()) first_drawings_.push_back(shader.name);
    if (!tells_ways_) return;
    std::string mix;
    if (!state.blending) mix = "-";
    else if (state.most) mix = "most";
    else for (const auto factor : state.factors) mix += "123456789abm?"[std::find(std::begin(kFactors), std::end(kFactors), factor) - kFactors];
    log_line("Draw way %u %d %u %s: %.*s", static_cast<unsigned>(canvas), command.kind == Command::kBlock ? 3 : 2,
             static_cast<unsigned>(state.writes), mix.c_str(),
             static_cast<int>(shader.name.size()), shader.name.data());
}

void Graphics::send_shader(const State& state) {
    Shader* shader = state.shader < 0 ? nullptr : &shaders_[index(state.shader)];
    const uint32_t program = shader ? shader->program : own_program_;
    if (sent_.nothing || program != sent_.program) gl_.UseProgram(program);
    sent_.program = program;

    const Matrices& matrices = matrices_[state.matrices];
    uint32_t& has = shader ? shader->matrices_sent : own_matrices_sent_;
    bool any = has != matrices.number;
    if (any) {
        has = matrices.number;
        if (const int one = shader ? shader->to_screen : own_matrix_; one >= 0) gl_.UniformMatrix4fv(one, 1, 0, matrices.world_view_projection.at);
        if (shader && shader->matrices >= 0) gl_.UniformMatrix4fv(shader->matrices, 5, 0, matrices.view.at);
    }
    if (!shader) return;
    // What stays as it was between two drawings of the same submit has the same place in both lists.
    const uint32_t* const places = uniform_places_.data() + state.uniforms;
    const uint32_t* const before = shader->sent_in == submits_ ? uniform_places_.data() + shader->sent_last : nullptr;
    shader->sent_in = submits_;
    shader->sent_last = state.uniforms;
    const bool anew = gl_.mixes_uniforms && !before;
    for (size_t i = 0; places != before && i < shader->uniforms.size(); i++) {
        if (before && places[i] == before[i]) continue;
        const Shader::Uniform& uniform = shader->uniforms[i];
        const uint32_t* const values = uniform_values_.data() + places[i];
        uint32_t* const sent = shader->sent.data() + uniform.first;
        if (!anew && std::memcmp(sent, values, uniform.count() * sizeof *sent) == 0) continue;
        std::copy_n(values, uniform.count(), sent);
        send_uniform(uniform, values);
        any = true;
    }
    if (any && gl_.mixes_uniforms) send_small(*shader);
}

void Graphics::send_uniform(const Shader::Uniform& uniform, const uint32_t* values) {
    if (uniform.whole) {
        const int* numbers = reinterpret_cast<const int*>(values);
        switch (uniform.parts) {
            case 1: return gl_.Uniform1iv(uniform.place, uniform.elements, numbers);
            case 2: return gl_.Uniform2iv(uniform.place, uniform.elements, numbers);
            case 3: return gl_.Uniform3iv(uniform.place, uniform.elements, numbers);
            default: return gl_.Uniform4iv(uniform.place, uniform.elements, numbers);
        }
    }
    const float* numbers = reinterpret_cast<const float*>(values);
    switch (uniform.parts) {
        case 1: return gl_.Uniform1fv(uniform.place, uniform.elements, numbers);
        case 2: return gl_.Uniform2fv(uniform.place, uniform.elements, numbers);
        case 3: return gl_.Uniform3fv(uniform.place, uniform.elements, numbers);
        default: return gl_.Uniform4fv(uniform.place, uniform.elements, numbers);
    }
}

void Graphics::bind_texture(int stage, uint32_t name) {
    if (sent_.stage != stage) gl_.ActiveTexture(gl::kTexture0 + static_cast<uint32_t>(stage));
    sent_.stage = stage;
    if (sent_.textures[stage] != name) gl_.BindTexture(gl::kTexture2D, name);
    sent_.textures[stage] = name;
}

void Graphics::send_textures(const State& state) {
    for (int stage = 0; stage < Shader::kStages; stage++) {
        if (state.textures[stage] == 0) continue;
        Texture& texture = textures_[index(state.textures[stage])];
        const uint32_t sampling = state.sampling >> (2 * stage) & 3;
        if (sent_.textures[stage] != texture.name || texture.sampling != sampling) bind_texture(stage, texture.name);
        if (texture.sampling == sampling) continue;
        texture.sampling = sampling;
        const int filter = sampling & kFiltered ? gl::kLinear : gl::kNearest;
        const int wrap = sampling & kRepeated ? gl::kRepeat : gl::kClampToEdge;
        gl_.TexParameteri(gl::kTexture2D, gl::kMinFilter, texture.has_smaller && filter == gl::kLinear ? gl::kLinearMipmapLinear : filter);
        gl_.TexParameteri(gl::kTexture2D, gl::kMagFilter, filter);
        gl_.TexParameteri(gl::kTexture2D, gl::kWrapS, wrap);
        gl_.TexParameteri(gl::kTexture2D, gl::kWrapT, wrap);
    }
}

void Graphics::send_blending(const State& state) {
    State& old = sent_.state;
    if (sent_.nothing || state.blending != old.blending) state.blending ? gl_.Enable(gl::kBlend) : gl_.Disable(gl::kBlend);
    old.blending = state.blending;
    if (sent_.nothing || state.mark != old.mark) gl_.BlendColor(0, 0, 0, static_cast<float>(state.mark) / 255);
    old.mark = state.mark;
    if (sent_.nothing || state.most != old.most) gl_.BlendEquation(state.most ? gl::kMost : gl::kAdd);
    old.most = state.most;
    if (!sent_.nothing && std::equal(state.factors, state.factors + 4, old.factors)) return;
    gl_.BlendFuncSeparate(state.factors[0], state.factors[1], state.factors[2], state.factors[3]);
    std::copy_n(state.factors, 4, old.factors);
}

void Graphics::send_depth(const State& state) {
    uint32_t& old = sent_.state.depth;
    if (!sent_.nothing && state.depth == old) return;
    if (sent_.nothing) {
        gl_.PolygonOffset(-1, -4);
        gl_.CullFace(gl::kFront);  // Rows of a surface go down, so what goes around to the left in a picture goes to the right here.
    }
    // Without the test nothing is written either.
    state.depth & kTested ? gl_.Enable(gl::kDepthTest) : gl_.Disable(gl::kDepthTest);
    state.depth & kNearer ? gl_.Enable(gl::kMoved) : gl_.Disable(gl::kMoved);
    const bool is_one_sided = (state.depth & kOneSided) != 0, is_same = (state.depth & kSameDepth) != 0;
    if (sent_.nothing || is_same != ((old & kSameDepth) != 0)) gl_.DepthFunc(is_same ? gl::kEqual : gl::kLessOrEqual);
    if (sent_.nothing || is_one_sided != ((old & kOneSided) != 0)) {
        is_one_sided ? gl_.Enable(gl::kCullFace) : gl_.Disable(gl::kCullFace);
    }
    gl_.DepthMask(state.depth & kHiding ? 1 : 0);
    old = state.depth;
}

void Graphics::use_order(uint32_t buffer) {
    if (sent_.order == buffer) return;
    sent_.order = buffer;
    gl_.BindBuffer(gl::kIndexBuffer, buffer);
}

void Graphics::use_vertices(uint32_t buffer, uint32_t first, bool solid) {
    if (sent_.buffer == buffer && sent_.first == first) return;
    sent_.buffer = buffer;
    sent_.first = first;
    gl_.BindBuffer(gl::kArrayBuffer, buffer);
    const size_t size = solid ? sizeof(Corner) : sizeof(Vertex);
    const auto say = [&](uint32_t place, int parts, uint32_t type, size_t offset) {
        const void* const at = reinterpret_cast<const void*>(first * size + offset);
        gl_.VertexAttribPointer(place, parts, type, type == gl::kByte, static_cast<int>(size), at);
    };
    say(0, solid ? 3 : 2, gl::kFloat, 0);
    say(1, 4, gl::kByte, solid ? offsetof(Corner, colour) : offsetof(Vertex, colour));
    say(2, 2, gl::kFloat, solid ? offsetof(Corner, u) : offsetof(Vertex, u));
}

}  // namespace beyond
