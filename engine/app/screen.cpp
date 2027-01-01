#include "app/screen.h"

#if !defined(BEYOND_SDL_FLAT)

#include <algorithm>
#include <cstddef>
#include <utility>

#include "draw/shader.h"
#include "system/platform.h"

namespace beyond {

namespace {

// A square over the whole window. The place in the picture is turned around its middle.
constexpr const char* kVertexShader = R"(
attribute vec2 in_Position;
uniform mat4 turn;
varying vec2 place;
void main() {
    gl_Position = vec4(in_Position, 0.0, 1.0);
    place = (turn * vec4(in_Position, 0.0, 1.0)).xy * 0.5 + 0.5;
}
)";
constexpr const char* kFragmentShader = R"(
precision mediump float;
varying vec2 place;
uniform sampler2D picture;
void main() {
    gl_FragColor = vec4(texture2D(picture, place).rgb, 1.0);
}
)";

}  // namespace

bool Screen::start(Window& window, std::string& error) {
    window_ = &window;
    const char* missing = gl_.load(Window::find_function);
    if (missing) {
        error = std::string("OpenGL has no ") + missing;
        return false;
    }
    finish_ = reinterpret_cast<decltype(finish_)>(Window::find_function("glFinish"));
    flush_ = reinterpret_cast<decltype(flush_)>(Window::find_function("glFlush"));
    int framebuffer = 0;
    gl_.GetIntegerv(gl::kFramebufferBinding, &framebuffer);
    bound_ = window_framebuffer_ = static_cast<uint32_t>(framebuffer);
    is_among_windows_ = has_windows();

    program_ = make_program(gl_, "of the display", kVertexShader, kFragmentShader);
    if (!program_) {
        error = "OpenGL cannot translate the shader that shows a picture";
        return false;
    }
    turn_place_ = gl_.GetUniformLocation(program_, "turn");
    constexpr float kCorners[] = {-1, -1, 1, -1, -1, 1, 1, 1};
    gl_.GenBuffers(1, &corners_);
    gl_.BindBuffer(gl::kArrayBuffer, corners_);
    gl_.BufferData(gl::kArrayBuffer, sizeof kCorners, kCorners, gl::kStaticDraw);
    gl_.BindBuffer(gl::kArrayBuffer, 0);

    hdr_.start(gl_, window);
    gl_.GenTextures(1, &texture_);
    gl_.GenFramebuffers(1, &framebuffer_);
    turned_ = window.takes_copies();
    if (!turned_) return true;
    begin();
    if (!can_paint_) error = "OpenGL cannot draw into a texture of the window's size";
    return can_paint_;
}

void Screen::stop() {
    if (!program_) return;
    hdr_.stop();
    gl_.BindFramebuffer(gl::kFramebuffer, window_framebuffer_);
    if (framebuffer_) gl_.DeleteFramebuffers(1, &framebuffer_);
    gl_.DeleteTextures(1, &texture_);
    gl_.DeleteBuffers(1, &corners_);
    gl_.DeleteProgram(program_);
    *this = {};
}

bool Screen::renew(std::string& error) {
    Window& window = *window_;
    const HdrDisplay* const display = hdr_.pretended();
    const HdrDisplay pretended = display ? *display : HdrDisplay{};
    hdr_.stop();
    *this = {};
    if (!start(window, error)) return false;
    if (display) hdr_.pretend(pretended);
    return true;
}

std::string Screen::text(uint32_t what) const {
    const GlText letters = gl_.GetString(what);
    return letters ? reinterpret_cast<const char*>(letters) : "";
}

std::string Screen::chip() const {
    const std::string hidden = hidden_chip_name();
    return hidden.empty() ? text(gl::kRenderer) : hidden;
}

// Gives the texture the size of the picture. False if the driver cannot draw into one like that.
bool Screen::resize() {
    if (width_ == window_->whole_width() && height_ == window_->whole_height()) return can_paint_;
    width_ = window_->whole_width();
    height_ = window_->whole_height();
    kept_ = false;
    gl_.ActiveTexture(gl::kTexture0);
    gl_.BindTexture(gl::kTexture2D, texture_);
    // Every device can draw into one with alpha.
    gl_.TexImage2D(gl::kTexture2D, 0, static_cast<int>(gl::kRgba), width_, height_, 0, gl::kRgba, gl::kByte, nullptr);
    gl_.TexParameteri(gl::kTexture2D, gl::kMinFilter, gl::kNearest);
    gl_.TexParameteri(gl::kTexture2D, gl::kMagFilter, gl::kNearest);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapS, gl::kClampToEdge);
    gl_.TexParameteri(gl::kTexture2D, gl::kWrapT, gl::kClampToEdge);
    gl_.BindFramebuffer(gl::kFramebuffer, framebuffer_);
    gl_.FramebufferTexture2D(gl::kFramebuffer, gl::kColourAttachment, gl::kTexture2D, texture_, 0);
    can_paint_ = gl_.CheckFramebufferStatus(gl::kFramebuffer) == gl::kFramebufferComplete;
    return can_paint_;
}

void Screen::begin() {
    if (!std::exchange(begun_, true)) {
        hdr_.follow();
        is_aside_ = turned_ || keeps_;
    }
    if (hdr_.is_on()) {
        bound_ = hdr_.begin();
        return;
    }
    is_aside_ = is_aside_ && resize();
    bound_ = is_aside_ ? framebuffer_ : window_framebuffer_;
    gl_.BindFramebuffer(gl::kFramebuffer, bound_);
}

void Screen::clear() {
    gl_.BindFramebuffer(gl::kFramebuffer, bound_);
    gl_.Disable(gl::kScissorTest);
    gl_.ColorMask(1, 1, 1, 1);
    gl_.ClearColor(0, 0, 0, 1);
    gl_.Clear(gl::kColourBuffer);
}

Pixels Screen::read() {
    Pixels pixels{window_->whole_width(), window_->whole_height(), {}};
    const size_t row = 4 * static_cast<size_t>(pixels.width), rows = static_cast<size_t>(pixels.height);
    pixels.rgba.resize(row * rows);
    gl_.BindFramebuffer(gl::kFramebuffer, bound_);
    gl_.PixelStorei(gl::kPackAlignment, 1);
    // The party draws its hearts over every view at the end. Photograph the lower display separately, the way Android shows it.
    const Companion& lower = window_->companion;
    if (lower.texture && environment("BEYOND_TEST_COMPANION") == "1") {
        paint(lower.texture, &lower);
        gl_.read(0, 0, pixels.width, pixels.height, pixels.rgba.data());
        gl_.BindFramebuffer(gl::kFramebuffer, bound_);
    } else if (hdr_.is_on()) hdr_.read(pixels.rgba.data());
    else gl_.read(0, 0, pixels.width, pixels.height, pixels.rgba.data());
    // OpenGL begins at the bottom. The display does not know transparency.
    for (size_t y = 0; y < rows / 2; y++) {
        const auto upper = pixels.rgba.begin() + static_cast<std::ptrdiff_t>(y * row);
        std::swap_ranges(upper, upper + static_cast<std::ptrdiff_t>(row), pixels.rgba.end() - static_cast<std::ptrdiff_t>((y + 1) * row));
    }
    for (size_t i = 3; i < pixels.rgba.size(); i += 4) pixels.rgba[i] = 255;
    return pixels;
}

// Draws a texture over the whole window.
void Screen::paint(uint32_t texture, const Companion* lower) {
    gl_.BindFramebuffer(gl::kFramebuffer, window_framebuffer_);
    gl_.Viewport(0, 0, lower ? lower->width : window_->pixel_width(), lower ? lower->height : window_->pixel_height());
    for (const uint32_t state : {gl::kBlend, gl::kScissorTest, gl::kCullFace, gl::kDepthTest, gl::kStencilTest, gl::kDither}) gl_.Disable(state);
    gl_.ColorMask(1, 1, 1, 1);
    gl_.UseProgram(program_);
    // Where a corner of the window finds its colour: turning the picture clockwise means to look the other way round.
    const int turn = lower ? 0 : window_->turn();
    const float cosine = turn == 0 ? 1.0f : turn == 180 ? -1.0f : 0.0f, sine = turn == 90 ? 1.0f : turn == 270 ? -1.0f : 0.0f;
    // A script surface begins at the top, the texture of the window at the bottom.
    const float matrix[16] = {cosine, sine, 0, 0, -sine, lower ? -1.0f : cosine, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    gl_.UniformMatrix4fv(turn_place_, 1, 0, matrix);
    gl_.ActiveTexture(gl::kTexture0);
    gl_.BindTexture(gl::kTexture2D, texture);
    gl_.BindBuffer(gl::kArrayBuffer, corners_);
    gl_.EnableVertexAttribArray(0);
    gl_.VertexAttribPointer(0, 2, gl::kFloat, 0, 0, nullptr);
    constexpr uint32_t kTriangleStrip = 5;
    gl_.DrawArrays(kTriangleStrip, 0, 4);
    gl_.BindBuffer(gl::kArrayBuffer, 0);
}

// Whoever draws leaves some alpha behind, often less than 1. Where windows lie over each other a system could look at that and let shine through what lies
// behind. We have not seen one do so: this is only to be safe.
void Screen::make_opaque() {
    if (!is_among_windows_) return;
    gl_.BindFramebuffer(gl::kFramebuffer, window_framebuffer_);
    gl_.Disable(gl::kScissorTest);
    gl_.ColorMask(0, 0, 0, 1);
    gl_.ClearColor(0, 0, 0, 1);
    gl_.Clear(gl::kColourBuffer);
    gl_.ColorMask(1, 1, 1, 1);
}

void Screen::show() {
    begun_ = false;
    Companion& lower = window_->companion;
    if (const uint32_t texture = std::exchange(lower.texture, 0u); texture && lower.begin()) {
        paint(texture, &lower);
        lower.end();
        gl_.BindFramebuffer(gl::kFramebuffer, bound_);
    }
    if (hdr_.is_on()) {
        kept_ = false;
        if (hdr_.show()) return;
        paint(hdr_.texture());
        window_->swap();
        return hdr_.leave();
    }
    kept_ = is_aside_;
    if (is_aside_) paint(texture_);
    else make_opaque();
    window_->swap();
    hdr_.leave();
}

bool Screen::show_again() {
    if (hdr_.is_on()) return hdr_.show_again();
    if (!kept_ || width_ != window_->whole_width() || height_ != window_->whole_height()) return false;
    paint(texture_);
    window_->swap();
    return true;
}

void Screen::wait() {
    if (finish_) finish_();
}

void Screen::start_chip() {
    if (flush_) flush_();
}

}  // namespace beyond
#endif
