#include "draw/graphics.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <type_traits>
#include <utility>

#if defined(BEYOND_SDL_FLAT)
#include "draw/sdl_flat.h"
#endif

namespace beyond {

bool Graphics::start(OpenGL::Find find, std::string& error, bool fine_colours) {
    notes_ways_ = tells_ways_ = std::getenv("BEYOND_DRAW_WAYS") != nullptr;
    gl_.fine_colours = fine_colours;
    if (!open(find, error)) return false;
    vertices_.resize(kMostQuads);
    white_ = add_texture({1, 1, {255, 255, 255, 255}});
    set_white(white_, 0, 0);
    return true;
}

// What it needs in every context
bool Graphics::open(OpenGL::Find find, std::string& error) {
#if defined(BEYOND_SDL_FLAT)
    flat_ = std::make_shared<SdlFlat>();
    can_be_bright_ = false;
    tried_depths_ = true;
    return flat_->open(find, largest_texture_, error);
#else
    if (const char* missing = gl_.load(find)) {
        error = std::string("OpenGL has no ") + missing;
        return false;
    }
    own_program_ = make_program(gl_, "of the engine", R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 transform;
varying vec2 place;
varying vec4 colour;
void main() {
    gl_Position = transform * vec4(in_Position, 0.0, 1.0);
    place = in_TextureCoord;
    colour = in_Colour;
}
)", R"(
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
varying vec2 place;
varying vec4 colour;
uniform sampler2D picture;
void main() {
    gl_FragColor = colour * texture2D(picture, place);  // HDR: of a finished picture it hands on what is brighter than white (shader.cpp)
}
)");
    if (!own_program_) {
        error = "OpenGL cannot translate the engine's own shader";
        return false;
    }
    own_matrix_ = gl_.GetUniformLocation(own_program_, "transform");
    int largest = 0;
    gl_.GetIntegerv(gl::kMaxTextureSize, &largest);
    if (largest < 1) {
        gl_.DeleteProgram(own_program_);
        own_program_ = 0;
        error = "OpenGL did not give a texture size";
        return false;
    }
    largest_texture_ = largest;
    int for_corners = 0, for_all = 0;
    gl_.GetIntegerv(gl::kMaxCornerTextures, &for_corners);
    gl_.GetIntegerv(gl::kMaxTextures, &for_all);
    corners_read_ = for_corners >= Shader::kOfCorners && for_all >= Shader::kStages;
    int framebuffer = 0;  // some systems draw their windows through one that is not 0
    gl_.GetIntegerv(gl::kFramebufferBinding, &framebuffer);
    window_framebuffer_ = static_cast<uint32_t>(framebuffer);
    gl_.PixelStorei(gl::kUnpackAlignment, 1);
    gl_.PixelStorei(gl::kPackAlignment, 1);

    // GameMaker's quads are the triangles 0 1 2 and 2 3 0. That decides which pixel of a texture is taken where the middle of a
    // pixel of the target lies exactly between two. The second one is turned around here, which changes nothing in that, because
    // Mesa's software renderer would otherwise draw both as one rectangle with another choice. It did not for GameMaker.
    std::vector<uint16_t> corners;
    corners.reserve(6 * kMostQuads);
    for (int quad = 0; quad < kMostQuads; quad++) {
        for (const int corner : {0, 1, 2, 3, 2, 0}) corners.push_back(static_cast<uint16_t>(4 * quad + corner));
    }
    const auto keep = [&](uint32_t& buffer) {
        gl_.GenBuffers(1, &buffer);
        gl_.BindBuffer(gl::kIndexBuffer, buffer);
        gl_.BufferData(gl::kIndexBuffer, static_cast<ptrdiff_t>(corners.size() * sizeof corners[0]), corners.data(), gl::kStaticDraw);
    };
    keep(indices_);
    for (size_t second = 3; second < corners.size(); second += 6) std::swap(corners[second], corners[second + 1]);
    keep(turning_);
    gl_.GenBuffers(kBuffers, buffers_);
    return true;
#endif
}

// The old names mean nothing in the new context, or something else. So they are only forgotten here.
bool Graphics::renew(OpenGL::Find find, std::string& error) {
    constexpr uint32_t kLately = 20;  // submits, which are some pictures
    again_.clear();
    for (size_t i = 0; i < shaders_.size(); i++) {
        if (shaders_[i].noted_in + kLately > submits_) again_.push_back(static_cast<int>(i));
        shaders_[i].lose();
    }
    programs_.take_ready();
    std::vector<size_t> surfaces;
    for (size_t slot = 1; slot < textures_.size(); slot++) {
        Texture& texture = textures_[slot];
        if (texture.framebuffer) surfaces.push_back(slot);
        texture.name = texture.framebuffer = 0;
    }
    for (Block& block : blocks_) block.buffer = block.order = 0;
    sent_ = {};
    own_matrices_sent_ = 0;
    std::fill(std::begin(buffer_sizes_), std::end(buffer_sizes_), size_t{0});
    // Nothing of what was noted down can be sent any more.
    while (reset_target()) {}
    commands_.clear();
    recordings_.clear();
    forget_rest();
    release_recordings();
    for (const size_t slot : spare_surfaces_) delete_texture(slot);
    spare_surfaces_.clear();
    for (const Removed& one : later_) delete_texture(one.slot);
    later_.clear();
    left_out_.clear();
    aside_ = {};
    held_.clear();
    holds_back_ = false;
    // The driver begins anew as well. So the first picture waits for each kind of drawing again (wait_for), or all of its work would come in one piece.
    tried_.clear();
    looks_ = {};
    submit();

    if (!open(find, error)) {
        for (const size_t slot : surfaces) textures_[slot].framebuffer = 1;  // any number: the next context has to know that these are surfaces
        return false;
    }
    keep_only_its_own();
    told_lost_ = false;
    for (const size_t slot : surfaces) {
        Texture& texture = textures_[slot];
        if (texture.width == 0) continue;  // that was a spare one
        if (texture.fate == Fate::kGone) {
            texture.uses = (texture.uses + 1) % (kPlaces / 2);
            delete_texture(slot);
            continue;
        }
        const bool is_saved = texture.fate == Fate::kSaved && !texture.copy.empty(), had_picture = !texture.is_blank;
        make_surface(slot, is_saved ? texture.copy.data() : nullptr);
        if (is_saved) continue;
        empty_surface(slot);
        texture.is_lost = had_picture;
    }
    set_shader(state_.shader);
    return true;
}

bool Graphics::prepare_again() {
    while (!again_.empty() && is_prepared(again_.back())) again_.pop_back();
    for (const int shader : again_) {
        if (prepare_shader(shader)) break;  // else the system has it under way, and the next one can begin
    }
    return !again_.empty();
}

void Graphics::not_again(const std::vector<int>& shaders) {
    const auto is_one = [&](int shader) { return std::find(shaders.begin(), shaders.end(), shader) != shaders.end(); };
    again_.erase(std::remove_if(again_.begin(), again_.end(), is_one), again_.end());
}

void Graphics::stop() {
#if !defined(BEYOND_SDL_FLAT)
    if (!own_program_) return;
    forget_programs();
    for (size_t slot = 1; slot < textures_.size(); slot++) delete_texture(slot);
    for (const Block& block : blocks_) {
        if (block.buffer) gl_.DeleteBuffers(1, &block.buffer);
        if (block.order) gl_.DeleteBuffers(1, &block.order);
    }
    for (const Removed& one : later_) {
        if (one.buffer) gl_.DeleteBuffers(1, &one.buffer);
    }
    for (const Held& part : held_) {
        if (part.buffer) gl_.DeleteBuffers(1, &part.buffer);
    }
    for (const Shader& shader : shaders_) {
        if (shader.program) gl_.DeleteProgram(shader.program);
        for (const uint32_t half : shader.halves) {
            if (half) gl_.DeleteShader(half);
        }
    }
    gl_.DeleteBuffers(kBuffers, buffers_);
    gl_.DeleteBuffers(1, &indices_);
    gl_.DeleteBuffers(1, &turning_);
    gl_.DeleteProgram(own_program_);
#endif
    *this = {};
}

void Graphics::set_window(int width, int height) {
    if (width == window_width_ && height == window_height_) return;
    submit();
    sent_.state.target = kNoTarget;  // its rows are counted from below, so every port has to be sent again
    window_width_ = width;
    window_height_ = height;
    if (state_.target == 0) set_view(0, 0, static_cast<float>(width), static_cast<float>(height), {0, 0, width, height});
}

void Graphics::set_window_framebuffer(uint32_t framebuffer) {
    if (framebuffer == window_framebuffer_) return;
    submit();
    sent_.state.target = kNoTarget;
    window_framebuffer_ = framebuffer;
}

void Graphics::set_window_place(int left, int below) {
    if (left == window_left_ && below == window_below_) return;
    submit();
    sent_.state.target = kNoTarget;
    window_left_ = left;
    window_below_ = below;
}

// --- Where the drawing goes ------------------------------------------------------------------------------------------

Graphics::Target Graphics::present_target() const {
    return {state_.target, state_.port, state_.clip, matrix_[kView], matrix_[kProjection]};
}

void Graphics::use_target(const Target& target) {
    state_.target = target.surface;
    state_.port = target.port;
    state_.clip = target.clip;
    matrix_[kView] = target.view;
    matrix_[kProjection] = target.projection;
    change_matrices();
}

bool Graphics::set_target(int surface) {
    if (!is_surface(surface)) return false;
    targets_.push_back(present_target());
    const size_t slot = slot_of(surface);
    const Area all{0, 0, textures_[slot].width, textures_[slot].height};
    const float width = static_cast<float>(all.width), height = static_cast<float>(all.height);
    use_target({static_cast<int>(slot), all, {}, view_matrix(0, 0, width, height), projection_matrix(width, height, false)});
    return true;
}

bool Graphics::reset_target() {
    if (targets_.empty()) return false;
    use_target(targets_.back());
    targets_.pop_back();
    return true;
}

void Graphics::limit_view(const Area& part) {
    limited_ = part.width ? state_.target : -1;
    limit_ = part;
    set_clip(part);
}

void Graphics::set_clip(const Area& part) {
    state_.clip = part;
    if (state_.target == limited_) {
        if (part.width == 0) state_.clip = limit_;
        else {
            const int x = std::max(part.x, limit_.x), y = std::max(part.y, limit_.y);
            const int right = std::min(part.x + part.width, limit_.x + limit_.width), bottom = std::min(part.y + part.height, limit_.y + limit_.height);
            // Width zero means no scissor, height zero clips everything.
            state_.clip = right > x && bottom > y ? Area{x, y, right - x, bottom - y} : Area{0, 0, 1, 0};
        }
    }
    changed_ = true;
}

void Graphics::set_view(float x, float y, float width, float height, const Area& port) {
    Texture& target = textures_[static_cast<size_t>(state_.target)];
    if (port.width < target.width || port.height < target.height) target.port = port;
    use_target({state_.target, port, port, view_matrix(x, y, width, height), projection_matrix(width, height, state_.target == 0)});
    if (state_.target == limited_) set_clip(port);
    matrix_[kWorld] = {};
}

Rectangle Graphics::visible() const {
    const Matrix all = matrix_[kWorld] * matrix_[kView] * matrix_[kProjection];
    const float a = all.at[0], b = all.at[1], c = all.at[4], d = all.at[5], area = a * d - b * c;
    if (!(std::fabs(area) > 0)) return {};
    Rectangle seen;
    for (int corner = 0; corner < 4; corner++) {
        const float x = (corner % 2 ? 1.0f : -1.0f) - all.at[12], y = (corner / 2 ? 1.0f : -1.0f) - all.at[13];
        const float across = (x * d - y * c) / area, down = (y * a - x * b) / area;
        if (corner == 0) seen = {across, down, across, down};
        seen = {std::min(seen.left, across), std::min(seen.top, down), std::max(seen.right, across), std::max(seen.bottom, down)};
    }
    return seen;
}

bool Graphics::is_beside(const Vertex* corners, int count) {
    if (!recordings_.empty()) return false;
    if (!seen_) seen_ = visible();
    const Rectangle& seen = *seen_;
    const auto all = [&](auto is_past) { return std::all_of(corners, corners + count, is_past); };
    return all([&](const Vertex& at) { return at.x <= seen.left; }) || all([&](const Vertex& at) { return at.x >= seen.right; }) ||
           all([&](const Vertex& at) { return at.y <= seen.top; }) || all([&](const Vertex& at) { return at.y >= seen.bottom; });
}

void Graphics::set_matrix(MatrixKind kind, const Matrix& matrix) {
    matrix_[kind] = matrix;
    change_matrices();
}

void Graphics::change_matrices() {
    changed_ = matrices_changed_ = true;
    seen_.reset();
}

// --- State -----------------------------------------------------------------------------------------------------------

void Graphics::set_blend_mode(int mode) {
    switch (mode) {
        case 1: return set_blend_factors(5, 2, 5, 2);
        case 2: return set_blend_factors(5, 4, 5, 4);
        case 3: return set_blend_factors(1, 4, 1, 4);
        default: return set_blend_factors(5, 6, 5, 6);
    }
}

void Graphics::set_blend_factors(int source, int target, int source_alpha, int target_alpha) {
    const int numbers[] = {source, target, source_alpha, target_alpha};
    for (int i = 0; i < 4; i++) state_.factors[i] = kFactors[std::clamp(numbers[i], 1, 11) - 1];
    state_.most = 0;
    changed_ = true;
}

void Graphics::set_blend_most() {
    set_blend_factors(2, 4, 2, 6);
    state_.most = gl_.keeps_most ? 1 : 0;
}

void Graphics::set_alpha_mark(float mark) {
    state_.factors[2] = gl::kConstantAlpha;
    state_.factors[3] = gl::kOneMinusSourceAlpha;
    state_.mark = static_cast<uint32_t>(std::lrint(255 * std::clamp(mark, 0.0f, 1.0f)));
    changed_ = true;
}

void Graphics::set_blending(bool on) {
    state_.blending = on;
    changed_ = true;
}

void Graphics::set_colour_writes(bool red, bool green, bool blue, bool alpha) {
    state_.writes = (red ? 1u : 0u) | (green ? 2u : 0u) | (blue ? 4u : 0u) | (alpha ? 8u : 0u);
    changed_ = true;
}

void Graphics::set_depth(uint32_t how) {
    state_.depth = how;
    changed_ = true;
}

void Graphics::clear_depth() { note(Command::kClearDepth, state_.textures[0]); }

void Graphics::set_filter(bool on) {
    filter_ = on;
    changed_ = true;
}

Graphics::Settings Graphics::settings() const {
    Settings settings;
    settings.state = state_;
    settings.filter = filter_;
    std::copy_n(matrix_, 3, settings.matrix);
    std::copy_n(stage_textures_, Shader::kStages, settings.stage_textures);
    std::copy_n(stage_sampling_, Shader::kStages, settings.stage_sampling);
    return settings;
}

void Graphics::set_settings(const Settings& settings) {
    state_ = settings.state;
    filter_ = settings.filter;
    std::copy_n(settings.matrix, 3, matrix_);
    std::copy_n(settings.stage_textures, Shader::kStages, stage_textures_);
    std::copy_n(settings.stage_sampling, Shader::kStages, stage_sampling_);
    change_matrices();
}

// --- Shaders ---------------------------------------------------------------------------------------------------------

int Graphics::add_shader(std::string_view name, std::string_view vertex, std::string_view fragment) {
    Shader shader;
    shader.name = name;
    shader.vertex = vertex;
    shader.fragment = fragment;
#if defined(BEYOND_SDL_FLAT)
    SdlFlat::prepare(shader);
#endif
    shaders_.push_back(std::move(shader));
    return static_cast<int>(shaders_.size() - 1);
}

int Graphics::add_variant(int original, std::string_view name, std::string_view vertex, std::string_view fragment) {
    const int number = add_shader(name, vertex, fragment);
    shaders_.back().original = original;
    return number;
}

int Graphics::find_shader(std::string_view name) const {
    for (size_t i = 0; i < shaders_.size(); i++) {
        if (shaders_[i].name == name) return static_cast<int>(i);
    }
    return -1;
}

std::vector<int> Graphics::find_shaders(std::string_view begin) const {
    std::vector<int> found;
    for (size_t i = 0; i < shaders_.size(); i++) {
        if (shaders_[i].name.substr(0, begin.size()) == begin) found.push_back(static_cast<int>(i));
    }
    return found;
}

Shader* Graphics::working_shader(int shader) {
    if (shader < 0 || index(shader) >= shaders_.size()) return nullptr;
    Shader& one = shaders_[index(shader)];
    if (!one.is_done()) {
        const Stopwatch::Lap lap(late_time);
        late_shaders_.push_back(one.name);
        while (!one.is_done()) one.prepare(gl_, programs_, true);
        end_shader(one);
    }
    return one.condition == Shader::kReady ? &one : nullptr;
}

void Graphics::end_shader(Shader& shader) {
    if (shader.program) sent_.program = shader.program;
    if (const Shader* const original = working_shader(shader.original)) shader.share_with(*original);
    if (gl_.mixes_uniforms) find_switches(shader);
}

// Android does it, and Mesa does, but not on the Switch. AMD's own driver for Windows does it too, and is slow with what it gave out: with our file every
// start would wait for 7 seconds. KeptPrograms finds out about all others.
static bool is_kept_by_system([[maybe_unused]] const std::string& maker) {
#if defined(__ANDROID__)
    return true;
#elif defined(__SWITCH__)
    return false;
#else
    return maker.find("Mesa") != maker.npos || maker.find("ATI Technologies") != maker.npos;
#endif
}

// Whose translated programs these are: the driver, its version and ours
std::string Graphics::maker() const {
#if defined(BEYOND_SDL_FLAT)
    return "SDL";
#endif
    std::string maker;
    for (const uint32_t what : {gl::kVendor, gl::kRenderer, gl::kVersion}) {
        const uint8_t* const text = gl_.GetString(what);
        maker.append(text ? reinterpret_cast<const char*>(text) : "").append(", ");
    }
    return maker + version_;
}

Graphics::Keeping Graphics::keep_programs(std::vector<uint8_t> file, std::string_view version, bool anyway) {
    version_ = version;
    if (!anyway && is_kept_by_system(maker())) return Keeping::kBySystem;
    if (!gl_.ProgramBinary) return Keeping::kNowhere;
    programs_.open(std::move(file), maker());
    return keeps_programs() ? Keeping::kHere : Keeping::kBySystem;
}

// The other kind of OpenGL cannot take back what this one has translated (Window::make_context), so it begins with none.
void Graphics::keep_only_its_own() {
    if (!keeps_programs() || programs_.is_of(maker())) return;
    programs_.close();
    if (gl_.ProgramBinary) programs_.open({}, maker());
}

void Graphics::take_over(Graphics& other) {
    for (Shader& shader : other.shaders_) {
        if (shader.condition != Shader::kReady) continue;
        programs_.add_ready(shader.key_in(other.gl_), shader.program);
        shader.lose();
    }
}

void Graphics::forget_programs() {
    for (const uint32_t program : programs_.take_ready()) gl_.DeleteProgram(program);
    programs_.close();
}

Graphics::Prepared Graphics::count_prepared() const {
    Prepared count;
    for (const Shader& shader : shaders_) {
        count.all += shader.is_done();
        count.kept += shader.was_kept;
    }
    return count;
}

int Graphics::count_under_way() const {
    if (!gl_.on_the_side) return 0;
    return static_cast<int>(std::count_if(shaders_.begin(), shaders_.end(), [](const Shader& shader) { return shader.is_under_way(); }));
}

bool Graphics::finish_shaders() {
    bool goes_on = false;
    for (Shader& shader : shaders_) {
        if (!shader.is_under_way()) continue;
        shader.prepare(gl_, programs_, false);
        if (shader.is_done()) end_shader(shader);
        else goes_on = true;
    }
    return goes_on;
}

void Graphics::clear_uniforms(int shader) {
    if (shader < 0) return;
    shaders_[index(shader)].clear();
    changed_ = true;
}

// Even where this driver does not announce parallel compilation it can link many at once. The first
// question about any program stops the caller until the driver has finished the whole batch.
bool Graphics::sends_together() const {
#if defined(BEYOND_XBOX)
    return maker().find("D3D12") != std::string::npos;
#elif defined(_WIN64)
    return maker().find("Radeon") != std::string::npos;
#else
    return false;
#endif
}

bool Graphics::send_ahead(int shader) {
    if (shader < 0) return false;
    const Shader& one = shaders_[index(shader)];
    if (one.condition >= Shader::kJoined) return false;
    // A variant takes its uniforms from the original. Let the usual queue finish that one first.
    if (one.original >= 0 && !shaders_[index(one.original)].is_done()) return send_ahead(one.original);
    return prepare_shader(shader);
}

bool Graphics::prepare_shader(int shader) {
    if (is_prepared(shader)) return false;
    if (shaders_[index(shader)].is_done()) return prepare_settled(shader);
    Shader& one = shaders_[index(shader)];
    // What it was made from comes first, because it takes over that one's uniforms.
    if (one.original >= 0 && !shaders_[index(one.original)].is_done()) return prepare_shader(one.original);
    const bool worked = one.prepare(gl_, programs_, false);
    if (one.is_done()) end_shader(one);
    return worked;
}

void Graphics::set_shader(int shader) {
    state_.shader = shader_works(shader) ? shader : -1;
    changed_ = true;
}

int Graphics::find_uniform(int shader, std::string_view name) {
    const Shader* one = working_shader(shader);
    return one ? one->find_uniform(name) : -1;
}

int Graphics::find_sampler(int shader, std::string_view name) {
    const Shader* one = working_shader(shader);
    return one ? one->find_sampler(name) : -1;
}

void Graphics::set_stage(int stage, int texture, uint32_t sampling) {
    if (stage < 1 || stage >= Shader::kStages) return;  // stage 0 has the picture that is drawn
    stage_textures_[stage] = texture;
    stage_sampling_[stage] = sampling;
    changed_ = true;
}

// --- Drawing ---------------------------------------------------------------------------------------------------------

// The command for what is drawn now: the last one again if nothing has changed that matters to it, otherwise a new one.
Graphics::Command& Graphics::note(Command::Kind kind, int slot) {
    std::vector<Command>& commands = noted();
    if (changed_ || slot != state_.textures[0]) {
        changed_ = false;
        state_.textures[0] = slot;
        const uint32_t usual = filter_ ? kFiltered : 0;
        state_.sampling = usual;
        Shader* shader = state_.shader < 0 ? nullptr : &shaders_[index(state_.shader)];
        for (int stage = 1; stage < Shader::kStages; stage++) {
            const bool used = shader && index(stage) < shader->samplers.size();
            state_.textures[stage] = used ? readable(stage_textures_[stage]) : 0;
            if (used) state_.sampling |= (stage_sampling_[stage] ? stage_sampling_[stage] : usual) << (2 * stage);
        }
        if (matrices_changed_) note_matrices();
        if (shader) note_uniforms(*shader);
    }
    static_assert(std::has_unique_object_representations_v<State>);
    if (commands.size() <= barrier_ || commands.back().kind != kind || std::memcmp(&commands.back().state, &state_, sizeof state_) != 0) {
        commands.push_back({kind, used_, 0, state_, 0, tie_});
        change(state_.target);
    }
    return commands.back();
}

void Graphics::note_matrices() {
    matrices_changed_ = false;
    note_matrices(matrix_[kView], matrix_[kProjection], matrix_[kWorld]);
    state_.matrices = static_cast<uint32_t>(matrices_.size() - 1);
}

// They are the last of matrices_ afterwards.
void Graphics::note_matrices(const Matrix& view, const Matrix& projection, const Matrix& world) {
    Matrices next{matrices_number_, view, projection, world, {}, {}};
    next.world_view = next.world * next.view;
    next.world_view_projection = next.world_view * next.projection;
    if (matrices_.empty() || std::memcmp(&next, &matrices_.back(), sizeof next) != 0) {
        next.number = ++matrices_number_;
        matrices_.push_back(next);
    }
}

// Every command knows the place of each uniform's numbers, so commands can change their order. A uniform that is different from
// the shader's last command gets a new place in a new list. A command without a difference gets the same list.
void Graphics::note_uniforms(Shader& shader) {
    const size_t count = shader.uniforms.size();
    const auto note_values = [&](size_t number) {
        const uint32_t* wanted = shader.wanted.data() + shader.uniforms[number].first;
        uniform_places_[shader.noted + number] = static_cast<uint32_t>(uniform_values_.size());
        uniform_values_.insert(uniform_values_.end(), wanted, wanted + shader.uniforms[number].count());
    };
    const size_t end = uniform_places_.size();
    if (shader.noted_in != submits_) {
        uniform_places_.resize(end + count);
        shader.noted = end;
        shader.noted_in = submits_;
        for (size_t number = 0; number < count; number++) note_values(number);
    }
    for (const int number : shader.touched) {
        Shader::Uniform& uniform = shader.uniforms[index(number)];
        uniform.touched = false;
        const uint32_t* noted = uniform_values_.data() + uniform_places_[shader.noted + index(number)];
        if (std::memcmp(shader.wanted.data() + uniform.first, noted, uniform.count() * sizeof *noted) == 0) continue;
        if (uniform_places_.size() == end) {
            uniform_places_.resize(end + count);
            std::copy_n(uniform_places_.data() + shader.noted, count, uniform_places_.data() + end);
            shader.noted = end;
        }
        note_values(index(number));
    }
    shader.touched.clear();
    state_.uniforms = static_cast<uint32_t>(shader.noted);
}

Vertex* Graphics::collect(Command::Kind kind, int texture, uint32_t count) {
    // A corner in the list of triangles has 16 bits, so a command stays within a stretch of 65536 vertices.
    constexpr uint32_t kStretch = 4 * kMostQuads;
    // Whoever builds a floor draws some 100,000 tiles in one go. In parts they need a tenth of the memory, here and in the graphics chip.
#if defined(__3DS__)
    // Floor generation draws the whole dungeon map one pixel at a time. Submit in
    // the space already allocated at startup instead of growing to 131072 corners.
    constexpr uint32_t kBatch = kMostQuads;
#else
    constexpr uint32_t kBatch = 2 * kStretch;
#endif
    if (used_ + count > kBatch && recorded_.empty() && recordings_.empty() && rest_goes_ == kNoRest) submit();
    const int slot = readable(texture);
    std::vector<Command>& commands = noted();
    const bool joins = !changed_ && slot == state_.textures[0] && commands.size() > barrier_ && commands.back().kind == kind;
    Command* command = joins ? &commands.back() : &note(kind, slot);
    if (command->count > 0 && command->first / kStretch != (used_ + count - 1) / kStretch) {
        commands.push_back({kind, used_, 0, command->state, 0, tie_});
        command = &commands.back();
    }
    if (command->count == 0) {
        used_ = (used_ + 3) & ~3u;  // quads begin at every fourth vertex
        if (used_ / kStretch != (used_ + count - 1) / kStretch) used_ = (used_ / kStretch + 1) * kStretch;
        command->first = used_;
    }
    if (used_ + count > vertices_.size()) vertices_.resize(std::max<size_t>(2 * vertices_.size(), used_ + count));
    Vertex* room = vertices_.data() + used_;
    used_ += count;
    command->count += count;
    return room;
}

Graphics::Plain Graphics::plain() const {
    const int slot = textures_[index(state_.textures[0])].white_u >= 0 ? state_.textures[0] : plain_;
    const Texture& texture = textures_[index(slot)];
    return {number_of(slot), texture.white_u, texture.white_v};
}

void Graphics::clear(uint32_t colour) { note(Command::kClear, state_.textures[0]).first = colour; }

void Graphics::draw_block(int block, int texture) {
    if (block <= 0 || index(block) >= blocks_.size()) return;
    draw_part(block, 0, static_cast<uint32_t>(blocks_[index(block)].quads), texture);
}

void Graphics::draw_mesh(int mesh, uint32_t first_quad, uint32_t quads, int texture) {
    if (mesh > 0 && index(mesh) < blocks_.size()) draw_part(mesh, first_quad, quads, texture);
}

void Graphics::draw_part(int block, uint32_t first, uint32_t quads, int texture) {
    if (quads == 0) return;
    Block& one = blocks_[index(block)];
    one.used = submits_;
    if (!one.buffer) {
        fill(one, one.copy.data(), one.copy.size());
        put_in_order(one, one.order_copy);
    }
    Command* command = &note(Command::kBlock, readable(texture));
    if (command->count > 0) {
        if (command->block == block && command->first + command->count == 4 * first) {
            command->count += 4 * quads;
            return;
        }
        noted().push_back(Command(*command));
        command = &noted().back();
    }
    command->block = block;
    command->first = 4 * first;
    command->count = 4 * quads;
}

}  // namespace beyond
